/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The game's stand-in: a small entity world behind mocks of the entity
 * property natives and the SDKTools natives the plugin calls, and the game
 * events behind mocks of HookEvent, CreateEvent and the Event methods.
 */

// ------------------------------------------------------------ entity world

// Every entity of the fake world, players included: a class name and props
// by "name#element".
char g_ClassName[MAX_FAKE_ENTITIES][64];
// Entities the plugin removed, which no longer count as valid.
bool g_Removed[MAX_FAKE_ENTITIES];
StringMap g_Props[MAX_FAKE_ENTITIES];
int g_NextEntity = FIRST_FAKE_ENTITY;
// The game has no free edict: CreateEntityByName fails.
bool g_EdictsExhausted;
int g_RoundState = ROUND_STATE_RUNNING;
int g_SecondaryWeapon[MAXPLAYERS + 1] = {-1, ...};
float g_LastTeleport[MAX_FAKE_ENTITIES][3];
char g_Model[MAX_FAKE_ENTITIES][PLATFORM_MAX_PATH];
// The game events the plugin hooked, by name.
ArrayList g_HookedEvents;
// The values of the fake event a test hands to an event handler.
StringMap g_EventValues;
// The event the plugin builds with CreateEvent, as "<name> key=value ...".
char g_BuildingEvent[256];

// ================================================================ the game

void CreateGameNatives() {
	CreateNative("GameRules_GetProp", Native_GameRules_GetProp);
	CreateNative("GetClientEyeAngles", Native_GetClientEyeAngles);
	CreateNative("GetClientEyePosition", Native_GetClientEyePosition);
	CreateNative("GetPlayerWeaponSlot", Native_GetPlayerWeaponSlot);
	CreateNative("FindEntityByClassname", Native_FindEntityByClassname);
	CreateNative("CreateEntityByName", Native_CreateEntityByName);
	CreateNative("DispatchKeyValue", Native_DispatchKeyValue);
	CreateNative("DispatchSpawn", Native_True);
	CreateNative("TeleportEntity", Native_TeleportEntity);
	CreateNative("SDKHook", Native_Nothing);
	CreateNative("SDKCall", Native_Nothing);
	CreateNative("StartPrepSDKCall", Native_Nothing);
	CreateNative("PrepSDKCall_SetFromConf", Native_False);
	CreateNative("PrepSDKCall_AddParameter", Native_Nothing);
	CreateNative("EndPrepSDKCall", Native_Nothing);
	CreateNative("TR_PointOutsideWorld", Native_False);
	CreateNative("DynamicDetour.FromConf", Native_Nothing);
}

static any Native_True(Handle plugin, int numParams) {
	return true;
}

static any Native_GameRules_GetProp(Handle plugin, int numParams) {
	char prop[64];
	GetNativeString(1, prop, sizeof(prop));
	if (StrEqual(prop, "m_iRoundState")) {
		return g_RoundState;
	}
	return ThrowNativeError(SP_ERROR_NATIVE, "no stand-in for the game rules prop %s", prop);
}

static any Native_GetClientEyeAngles(Handle plugin, int numParams) {
	float angles[3];
	GetPropVector(GetNativeCell(1), "eye_angles", angles);
	SetNativeArray(2, angles, 3);
	return true;
}

static any Native_GetClientEyePosition(Handle plugin, int numParams) {
	float position[3];
	GetPropVector(GetNativeCell(1), "eye_position", position);
	SetNativeArray(2, position, 3);
	return 0;
}

static any Native_GetPlayerWeaponSlot(Handle plugin, int numParams) {
	int client = GetNativeCell(1);
	return GetNativeCell(2) == 1 ? g_SecondaryWeapon[client] : -1;
}

static any Native_FindEntityByClassname(Handle plugin, int numParams) {
	char className[64];
	GetNativeString(2, className, sizeof(className));
	int start = GetNativeCell(1);
	for (int entity = start < FIRST_FAKE_ENTITY ? FIRST_FAKE_ENTITY : start + 1; entity < g_NextEntity; entity++) {
		if (StrEqual(g_ClassName[entity], className)) {
			return entity;
		}
	}
	return -1;
}

static any Native_CreateEntityByName(Handle plugin, int numParams) {
	char className[64];
	GetNativeString(1, className, sizeof(className));
	return g_EdictsExhausted ? -1 : CreateFakeEntity(className);
}

static any Native_DispatchKeyValue(Handle plugin, int numParams) {
	int entity = GetNativeCell(1);
	char key[64];
	GetNativeString(2, key, sizeof(key));
	if (StrEqual(key, "model")) {
		GetNativeString(3, g_Model[entity], sizeof(g_Model[]));
	}
	return true;
}

static any Native_TeleportEntity(Handle plugin, int numParams) {
	int entity = GetNativeCell(1);
	GetNativeArray(2, g_LastTeleport[entity], 3);
	return 0;
}

// --------------------------------------------------------- entity natives

void MockEntityNatives() {
	Runner.MockNative("GetEntProp", Mock_GetEntProp);
	Runner.MockNative("GetEntPropFloat", Mock_GetEntPropFloat);
	Runner.MockNative("GetEntPropVector", Mock_GetEntPropVector);
	Runner.MockNative("GetEntPropString", Mock_GetEntPropString);
	Runner.MockNative("SetEntProp", Mock_SetEntProp);
	Runner.MockNative("SetEntPropFloat", Mock_SetEntProp);
	Runner.MockNative("SetEntData", Mock_Nothing);
	Runner.MockNative("ChangeEdictState", Mock_Nothing);
	Runner.MockNative("GetEntityFlags", Mock_GetEntityFlags);
	Runner.MockNative("GetEntityNetClass", Mock_GetEntityNetClass);
	Runner.MockNative("FindSendPropInfo", Mock_FindPropInfo);
	Runner.MockNative("FindDataMapInfo", Mock_FindPropInfo);
	Runner.MockNative("EntIndexToEntRef", Mock_EntIndexToEntRef);
	Runner.MockNative("EntRefToEntIndex", Mock_EntRefToEntIndex);
	Runner.MockNative("IsValidEntity", Mock_IsValidEntity);
	Runner.MockNative("PrecacheModel", Mock_PrecacheModel);
	Runner.MockNative("RemoveEntity", Mock_RemoveEntity);
	Runner.MockNative("GetClientAbsOrigin", Mock_GetClientAbsOrigin);
}

static any Mock_Nothing(RunnerCall call) {
	return 0;
}

static void PropKey(const char[] prop, int element, char[] key, int maxlength) {
	FormatEx(key, maxlength, "%s#%d", prop, element);
}

static any Mock_GetEntProp(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	return GetProp(call.Arg(1), prop, call.ArgCount >= 5 ? call.Arg(5) : 0);
}

static any Mock_GetEntPropFloat(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	return GetProp(call.Arg(1), prop, call.ArgCount >= 4 ? call.Arg(4) : 0);
}

static any Mock_GetEntPropVector(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	float vector[3];
	GetPropVector(call.Arg(1), prop, vector, call.ArgCount >= 5 ? call.Arg(5) : 0);
	call.SetArgArray(4, vector, 3);
	return 0;
}

static any Mock_GetEntPropString(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	char key[80];
	PropKey(prop, call.ArgCount >= 6 ? call.Arg(6) : 0, key, sizeof(key));
	char value[64];
	g_Props[call.Arg(1)].GetString(key, value, sizeof(value));
	call.SetArgString(4, value, call.Arg(5));
	return strlen(value);
}

static any Mock_SetEntProp(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	SetProp(call.Arg(1), prop, call.Arg(4));
	return 0;
}

static any Mock_GetEntityFlags(RunnerCall call) {
	return GetProp(call.Arg(1), "m_fFlags");
}

static any Mock_GetEntityNetClass(RunnerCall call) {
	call.SetArgString(2, "CFakeEntity", call.Arg(3));
	return true;
}

// Every prop exists, at offset 100 (FindSendPropInfo's local offset too).
static any Mock_FindPropInfo(RunnerCall call) {
	if (call.ArgCount >= 5) {
		call.SetArgRef(5, 100);
	}
	return 100;
}

static any Mock_EntIndexToEntRef(RunnerCall call) {
	return call.Arg(1) | REF_FLAG;
}

static any Mock_EntRefToEntIndex(RunnerCall call) {
	int entity = EntityOf(call.Arg(1));
	return IsFakeEntity(entity) ? entity : INVALID_ENT_REFERENCE;
}

static any Mock_IsValidEntity(RunnerCall call) {
	int entity = EntityOf(call.Arg(1));
	return IsFakeEntity(entity) || (entity > 0 && entity <= MaxClients && IsClientInGame(entity));
}

static any Mock_PrecacheModel(RunnerCall call) {
	return 1;
}

static any Mock_GetClientAbsOrigin(RunnerCall call) {
	float origin[3];
	GetPropVector(call.Arg(1), "m_vecOrigin", origin);
	call.SetArgArray(2, origin, 3);
	return 0;
}

// --------------------------------------------------------- world helpers

static int EntityOf(int reference) {
	if (reference == INVALID_ENT_REFERENCE) {
		return -1;
	}
	return reference & REF_FLAG ? reference & ~REF_FLAG : reference;
}

static bool IsFakeEntity(int entity) {
	return entity >= FIRST_FAKE_ENTITY && entity < g_NextEntity && !g_Removed[entity];
}

static any Mock_RemoveEntity(RunnerCall call) {
	int entity = call.Arg(1);
	if (!IsFakeEntity(entity)) {
		return ThrowNativeError(SP_ERROR_NATIVE, "entity %d is not there to remove", entity);
	}
	g_Removed[entity] = true;
	return 0;
}

int CreateFakeEntity(const char[] className) {
	if (g_NextEntity >= MAX_FAKE_ENTITIES) {
		SetFailState("the fake world is full");
	}
	int entity = g_NextEntity++;
	strcopy(g_ClassName[entity], sizeof(g_ClassName[]), className);
	return entity;
}

any GetProp(int entity, const char[] prop, int element = 0) {
	char key[80];
	PropKey(prop, element, key, sizeof(key));
	any value = 0;
	g_Props[entity].GetValue(key, value);
	return value;
}

void SetProp(int entity, const char[] prop, any value, int element = 0) {
	char key[80];
	PropKey(prop, element, key, sizeof(key));
	g_Props[entity].SetValue(key, value);
}

static void GetPropVector(int entity, const char[] prop, float vector[3], int element = 0) {
	char key[80];
	PropKey(prop, element, key, sizeof(key));
	vector = NULL_VECTOR;
	g_Props[entity].GetArray(key, vector, 3);
}

void SetPropVector(int entity, const char[] prop, const float vector[3], int element = 0) {
	char key[80];
	PropKey(prop, element, key, sizeof(key));
	g_Props[entity].SetArray(key, vector, 3);
}

static void SetPropString(int entity, const char[] prop, const char[] value) {
	char key[80];
	PropKey(prop, 0, key, sizeof(key));
	g_Props[entity].SetString(key, value);
}

int AddControlPointEntity(const char[] name, int pointIndex) {
	int entity = CreateFakeEntity("team_control_point");
	SetPropString(entity, "m_iName", name);
	SetProp(entity, "m_iPointIndex", pointIndex);
	return entity;
}

int AddObserverPoint(const float origin[3], const float angles[3], float fov, bool welcome, bool disabled,
                     const char[] pointName) {
	int entity = CreateFakeEntity("info_observer_point");
	SetPropVector(entity, "m_vecAbsOrigin", origin);
	SetPropVector(entity, "m_angAbsRotation", angles);
	SetProp(entity, "m_flFOV", fov);
	SetProp(entity, "m_bDefaultWelcome", welcome);
	SetProp(entity, "m_bDisabled", disabled);
	SetPropString(entity, "m_iszAssociateTeamEntityName", pointName);
	return entity;
}

// The objective resource with points at x = 0, 1000, 2000, ... owned by
// the teams given.
int AddObjectiveResource(const int[] owners, int count) {
	int resource = CreateFakeEntity("tf_objective_resource");
	SetProp(resource, "m_iNumControlPoints", count);
	for (int index = 0; index < count; index++) {
		float position[3];
		position[0] = float(index) * 1000.0;
		position[2] = 64.0;
		SetPropVector(resource, "m_vCPPositions", position, index);
		SetProp(resource, "m_iOwner", owners[index], index);
	}
	return resource;
}

// ----------------------------------------------------------------- events

void MockEventNatives() {
	Runner.MockNative("HookEvent", Mock_HookEvent);
	Runner.MockNative("Event.GetInt", Mock_EventGetInt);
	Runner.MockNative("Event.GetBool", Mock_EventGetInt);
	Runner.MockNative("Event.GetString", Mock_EventGetString);
	Runner.MockNative("CreateEvent", Mock_CreateEvent);
	Runner.MockNative("Event.SetInt", Mock_EventSetInt);
	Runner.MockNative("Event.SetFloat", Mock_EventSetFloat);
	Runner.MockNative("Event.Cancel", Mock_Nothing);
}

static any Mock_HookEvent(RunnerCall call) {
	char name[64];
	call.GetArgString(1, name, sizeof(name));
	g_HookedEvents.PushString(name);
	return 0;
}

static any Mock_EventGetInt(RunnerCall call) {
	char key[64];
	call.GetArgString(2, key, sizeof(key));
	any value = call.ArgCount >= 3 ? call.Arg(3) : 0;
	g_EventValues.GetValue(key, value);
	return value;
}

static any Mock_EventGetString(RunnerCall call) {
	char key[64];
	call.GetArgString(2, key, sizeof(key));
	char value[128];
	g_EventValues.GetString(key, value, sizeof(value));
	call.SetArgString(3, value, call.Arg(4));
	return 0;
}

static any Mock_CreateEvent(RunnerCall call) {
	call.GetArgString(1, g_BuildingEvent, sizeof(g_BuildingEvent));
	return FAKE_EVENT;
}

static any Mock_EventSetInt(RunnerCall call) {
	char key[64];
	call.GetArgString(2, key, sizeof(key));
	Format(g_BuildingEvent, sizeof(g_BuildingEvent), "%s %s=%d", g_BuildingEvent, key, call.Arg(3));
	return 0;
}

static any Mock_EventSetFloat(RunnerCall call) {
	char key[64];
	call.GetArgString(2, key, sizeof(key));
	Format(g_BuildingEvent, sizeof(g_BuildingEvent), "%s %s=%.1f", g_BuildingEvent, key, view_as<float>(call.Arg(3)));
	return 0;
}

// Calls one of the plugin's event handlers with the values set before.
void CallEventHandler(const char[] handler, const char[] name) {
	Handle plugin = DirectorPlugin();
	Call_StartFunction(plugin, GetFunctionByName(plugin, handler));
	Call_PushCell(FAKE_EVENT);
	Call_PushString(name);
	Call_PushCell(false);
	Call_Finish();
}

void SetEventValue(const char[] key, any value) {
	g_EventValues.SetValue(key, value);
}
