/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The game's stand-in: a small entity world behind the SDKTools natives
 * this plugin provides and mocks of the core's entity natives; players'
 * eyes and the point their crosshair hits; the beams sent to them; and
 * HookEvent, mocked to record the events the plugin hooks.
 */

// ------------------------------------------------------------ entity world

// Every entity of the fake world: a class name, props by "name#element"
// and the key values it was given.
char g_ClassName[MAX_FAKE_ENTITIES][64];
bool g_Removed[MAX_FAKE_ENTITIES];
StringMap g_Props[MAX_FAKE_ENTITIES];
StringMap g_KeyValues[MAX_FAKE_ENTITIES];
bool g_Spawned[MAX_FAKE_ENTITIES];
float g_TeleportOrigin[MAX_FAKE_ENTITIES][3];
float g_TeleportAngles[MAX_FAKE_ENTITIES][3];
int g_NextEntity = FIRST_FAKE_ENTITY;

// Where each client's eyes are and look, and what the crosshair hits.
float g_EyePosition[MAXPLAYERS + 1][3];
float g_EyeAngles[MAXPLAYERS + 1][3];
float g_AbsOrigin[MAXPLAYERS + 1][3];
bool g_AimHits = true;
float g_AimPoint[3];
float g_AimNormal[3];

// The beams sent, and to whom the last one went.
int g_BeamCount;
int g_BeamClient;

// The events the plugin hooked, by name.
ArrayList g_HookedEvents;
// The SetTransmit hook of each entity, and the plugin it belongs to.
Function g_TransmitHook[MAX_FAKE_ENTITIES];
Handle g_HookingPlugin;
// The clients the core takes for SourceTV and Replay.
int g_SourceTVClient;
int g_ReplayClient;
// The userid of the fake event a test hands to an event handler.
int g_EventUserId;

void CreateGameNatives() {
	CreateNative("CreateEntityByName", Native_CreateEntityByName);
	CreateNative("DispatchKeyValue", Native_DispatchKeyValue);
	CreateNative("DispatchKeyValueFloat", Native_DispatchKeyValueFloat);
	CreateNative("DispatchSpawn", Native_DispatchSpawn);
	CreateNative("TeleportEntity", Native_TeleportEntity);
	CreateNative("FindEntityByClassname", Native_FindEntityByClassname);
	CreateNative("GetClientEyePosition", Native_GetClientEyePosition);
	CreateNative("GetClientEyeAngles", Native_GetClientEyeAngles);
	CreateNative("TR_TraceRayFilter", Native_Nothing);
	CreateNative("TR_DidHit", Native_DidHit);
	CreateNative("TR_GetEndPosition", Native_GetEndPosition);
	CreateNative("TR_GetPlaneNormal", Native_GetPlaneNormal);
	CreateNative("TE_Start", Native_Nothing);
	CreateNative("TE_WriteVector", Native_Nothing);
	CreateNative("TE_WriteNum", Native_Nothing);
	CreateNative("TE_WriteFloat", Native_Nothing);
	CreateNative("TE_Send", Native_TE_Send);
	CreateNative("SDKHook", Native_SDKHook);
}

void MockGameNatives() {
	for (int entity = 0; entity < MAX_FAKE_ENTITIES; entity++) {
		g_Props[entity] = new StringMap();
		g_KeyValues[entity] = new StringMap();
	}
	g_HookedEvents = new ArrayList(ByteCountToCells(64));
	Runner.MockNative("GetEntProp", Mock_GetEntProp);
	Runner.MockNative("GetEntPropVector", Mock_GetEntPropVector);
	Runner.MockNative("GetEntPropString", Mock_GetEntPropString);
	Runner.MockNative("SetEntProp", Mock_SetEntProp);
	Runner.MockNative("SetEntPropFloat", Mock_SetEntProp);
	Runner.MockNative("SetEntPropEnt", Mock_SetEntProp);
	Runner.MockNative("SetEntPropVector", Mock_SetEntPropVector);
	Runner.MockNative("EntIndexToEntRef", Mock_EntIndexToEntRef);
	Runner.MockNative("EntRefToEntIndex", Mock_EntRefToEntIndex);
	Runner.MockNative("IsValidEntity", Mock_IsValidEntity);
	Runner.MockNative("RemoveEntity", Mock_RemoveEntity);
	Runner.MockNative("GetClientAbsOrigin", Mock_GetClientAbsOrigin);
	Runner.MockNative("HookEvent", Mock_HookEvent);
	Runner.MockNative("IsClientSourceTV", Mock_IsClientSourceTV);
	Runner.MockNative("IsClientReplay", Mock_IsClientReplay);
	Runner.MockNative("Event.GetInt", Mock_EventGetInt);
	for (int entity = 0; entity < MAX_FAKE_ENTITIES; entity++) {
		g_TransmitHook[entity] = INVALID_FUNCTION;
	}
}

static any Native_Nothing(Handle plugin, int numParams) {
	return 0;
}

static any Native_CreateEntityByName(Handle plugin, int numParams) {
	char className[64];
	GetNativeString(1, className, sizeof(className));
	// The game names a prop_dynamic_override as the class it creates.
	if (StrEqual(className, "prop_dynamic_override")) {
		strcopy(className, sizeof(className), "prop_dynamic");
	}
	return CreateFakeEntity(className);
}

static any Native_DispatchKeyValue(Handle plugin, int numParams) {
	int entity = GetNativeCell(1);
	char key[64];
	GetNativeString(2, key, sizeof(key));
	char value[PLATFORM_MAX_PATH];
	GetNativeString(3, value, sizeof(value));
	g_KeyValues[entity].SetString(key, value);
	if (StrEqual(key, "targetname")) {
		SetPropString(entity, "m_iName", value);
	}
	return true;
}

static any Native_DispatchKeyValueFloat(Handle plugin, int numParams) {
	int entity = GetNativeCell(1);
	char key[64];
	GetNativeString(2, key, sizeof(key));
	char value[32];
	FloatToString(GetNativeCell(3), value, sizeof(value));
	g_KeyValues[entity].SetString(key, value);
	return true;
}

static any Native_DispatchSpawn(Handle plugin, int numParams) {
	g_Spawned[GetNativeCell(1)] = true;
	return true;
}

static any Native_TeleportEntity(Handle plugin, int numParams) {
	int entity = GetNativeCell(1);
	GetNativeArray(2, g_TeleportOrigin[entity], 3);
	if (!IsNativeParamNullVector(3)) {
		GetNativeArray(3, g_TeleportAngles[entity], 3);
	}
	return 0;
}

static any Native_FindEntityByClassname(Handle plugin, int numParams) {
	char className[64];
	GetNativeString(2, className, sizeof(className));
	int start = GetNativeCell(1);
	for (int entity = start < FIRST_FAKE_ENTITY ? FIRST_FAKE_ENTITY : start + 1; entity < g_NextEntity; entity++) {
		if (!g_Removed[entity] && StrEqual(g_ClassName[entity], className)) {
			return entity;
		}
	}
	return -1;
}

static any Native_GetClientEyePosition(Handle plugin, int numParams) {
	SetNativeArray(2, g_EyePosition[GetNativeCell(1)], 3);
	return 0;
}

static any Native_GetClientEyeAngles(Handle plugin, int numParams) {
	SetNativeArray(2, g_EyeAngles[GetNativeCell(1)], 3);
	return true;
}

static any Native_DidHit(Handle plugin, int numParams) {
	return g_AimHits;
}

static any Native_GetEndPosition(Handle plugin, int numParams) {
	SetNativeArray(1, g_AimPoint, 3);
	return 0;
}

static any Native_GetPlaneNormal(Handle plugin, int numParams) {
	SetNativeArray(2, g_AimNormal, 3);
	return 0;
}

static any Native_SDKHook(Handle plugin, int numParams) {
	if (view_as<SDKHookType>(GetNativeCell(2)) == SDKHook_SetTransmit) {
		g_TransmitHook[GetNativeCell(1)] = GetNativeFunction(3);
		g_HookingPlugin = plugin;
	}
	return 0;
}

static any Native_TE_Send(Handle plugin, int numParams) {
	int clients[1];
	GetNativeArray(1, clients, 1);
	g_BeamClient = clients[0];
	g_BeamCount++;
	return 0;
}

// --------------------------------------------------------- entity natives

static void PropKey(const char[] prop, int element, char[] key, int maxlength) {
	FormatEx(key, maxlength, "%s#%d", prop, element);
}

static any Mock_GetEntProp(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	return GetProp(call.Arg(1), prop);
}

static any Mock_GetEntPropVector(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	float vector[3];
	GetPropVector(call.Arg(1), prop, vector);
	call.SetArgArray(4, vector, 3);
	return 0;
}

static any Mock_GetEntPropString(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	char key[80];
	PropKey(prop, 0, key, sizeof(key));
	char value[PLATFORM_MAX_PATH];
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

static any Mock_SetEntPropVector(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	float vector[3];
	call.GetArgArray(4, vector, 3);
	SetPropVector(call.Arg(1), prop, vector);
	return 0;
}

static any Mock_EntIndexToEntRef(RunnerCall call) {
	return call.Arg(1) | REF_FLAG;
}

static any Mock_EntRefToEntIndex(RunnerCall call) {
	int entity = EntityOf(call.Arg(1));
	return IsFakeEntity(entity) ? entity : INVALID_ENT_REFERENCE;
}

static any Mock_IsValidEntity(RunnerCall call) {
	return IsFakeEntity(EntityOf(call.Arg(1)));
}

static any Mock_RemoveEntity(RunnerCall call) {
	int entity = call.Arg(1);
	if (!IsFakeEntity(entity)) {
		return ThrowNativeError(SP_ERROR_NATIVE, "entity %d is not there to remove", entity);
	}
	g_Removed[entity] = true;
	return 0;
}

static any Mock_GetClientAbsOrigin(RunnerCall call) {
	call.SetArgArray(2, g_AbsOrigin[call.Arg(1)], 3);
	return 0;
}

static any Mock_IsClientSourceTV(RunnerCall call) {
	return g_SourceTVClient != 0 && call.Arg(1) == g_SourceTVClient;
}

static any Mock_IsClientReplay(RunnerCall call) {
	return g_ReplayClient != 0 && call.Arg(1) == g_ReplayClient;
}

static any Mock_EventGetInt(RunnerCall call) {
	return g_EventUserId;
}

/**
 * Whether the game would send the entity to the client: its SetTransmit
 * hook lets it through.
 */
bool IsSentTo(int entity, int client) {
	if (g_TransmitHook[entity] == INVALID_FUNCTION) {
		SetFailState("entity %d has no SetTransmit hook", entity);
	}
	Call_StartFunction(g_HookingPlugin, g_TransmitHook[entity]);
	Call_PushCell(entity);
	Call_PushCell(client);
	Action result;
	Call_Finish(result);
	return result == Plugin_Continue;
}

static any Mock_HookEvent(RunnerCall call) {
	char name[64];
	call.GetArgString(1, name, sizeof(name));
	g_HookedEvents.PushString(name);
	return 0;
}

// --------------------------------------------------------- world helpers

static int EntityOf(int reference) {
	if (reference == INVALID_ENT_REFERENCE) {
		return -1;
	}
	return reference & REF_FLAG ? reference & ~REF_FLAG : reference;
}

bool IsFakeEntity(int entity) {
	return entity >= FIRST_FAKE_ENTITY && entity < g_NextEntity && !g_Removed[entity];
}

int CreateFakeEntity(const char[] className) {
	if (g_NextEntity >= MAX_FAKE_ENTITIES) {
		SetFailState("the fake world is full");
	}
	int entity = g_NextEntity++;
	strcopy(g_ClassName[entity], sizeof(g_ClassName[]), className);
	return entity;
}

any GetProp(int entity, const char[] prop) {
	char key[80];
	PropKey(prop, 0, key, sizeof(key));
	any value = 0;
	g_Props[entity].GetValue(key, value);
	return value;
}

void SetProp(int entity, const char[] prop, any value) {
	char key[80];
	PropKey(prop, 0, key, sizeof(key));
	g_Props[entity].SetValue(key, value);
}

void GetPropVector(int entity, const char[] prop, float vector[3]) {
	char key[80];
	PropKey(prop, 0, key, sizeof(key));
	vector = NULL_VECTOR;
	g_Props[entity].GetArray(key, vector, 3);
}

static void SetPropVector(int entity, const char[] prop, const float vector[3]) {
	char key[80];
	PropKey(prop, 0, key, sizeof(key));
	g_Props[entity].SetArray(key, vector, 3);
}

void SetPropString(int entity, const char[] prop, const char[] value) {
	char key[80];
	PropKey(prop, 0, key, sizeof(key));
	g_Props[entity].SetString(key, value);
}

/**
 * A team's spawn point, as the map has it.
 */
void AddSpawnPoint(int team, float x, float y) {
	int entity = CreateFakeEntity("info_player_teamspawn");
	float origin[3];
	origin[0] = x;
	origin[1] = y;
	SetPropVector(entity, "m_vecAbsOrigin", origin);
	SetProp(entity, "m_iTeamNum", team);
}

/**
 * The client's eyes and where they look, which the move panel's directions
 * follow.
 */
void SetEyes(int client, const float position[3], const float angles[3]) {
	g_EyePosition[client] = position;
	g_EyeAngles[client] = angles;
	g_AbsOrigin[client] = position;
	g_AbsOrigin[client][2] -= 64.0;
}

/**
 * What every crosshair hits.
 */
void SetAim(const float point[3], const float normal[3]) {
	g_AimHits = true;
	g_AimPoint = point;
	g_AimNormal = normal;
}

/**
 * What every crosshair hits, by its coordinates.
 */
void SetAimAt(float x, float y, float z, float normalX, float normalY, float normalZ) {
	float point[3];
	point[0] = x;
	point[1] = y;
	point[2] = z;
	float normal[3];
	normal[0] = normalX;
	normal[1] = normalY;
	normal[2] = normalZ;
	SetAim(point, normal);
}

void AimAtNothing() {
	g_AimHits = false;
}
