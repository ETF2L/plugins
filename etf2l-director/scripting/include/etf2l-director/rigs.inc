/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Camera rigs: moving cameras that SourceTV clients interpolate smoothly.
 *
 * A rig is a pair of invisible entities, a camera and a point it looks at,
 * that the server moves every tick. A chase shot on the camera entity with
 * the look entity as second target and a distance of 0 puts the HLTV client's
 * camera exactly at the camera entity, looking at the look entity, and since
 * both are ordinary networked entities their motion is interpolated by every
 * client between snapshots. They are moved with the game's SetAbsOrigin
 * (gamedata), since a teleport would turn that interpolation off; only a
 * rig's jump teleports them. Shots on a rig are therefore smooth camera
 * paths, not a series of jumps.
 *
 * Rig 0 is the wide rig, which frames the fight (or the contested point) from
 * above and behind the attacking team. Rig N for a client N follows that
 * player over the shoulder, smoothed so that flicks of the mouse do not whip
 * the view, and pulls back from the body when the player dies. The point rig
 * (RIG_POINT, after the clients' rigs) frames a capture from behind the
 * capturing team, looking along its push, on a slow arc around the point.
 *
 * A rig program is a function of the subject's state and its own smoothed
 * state, stepped forward in time; the programs are the tf2director
 * extension's. Live, this plugin gives it the players' eyes every tick and
 * moves the rigs' entities to the poses it steps them to; the replay steps
 * the same programs over the recorded samples, so its decisions see the same
 * rigs. Every half second each rig's pose is sampled into the extension's
 * store with whether it is usable (it sees its subject) and whether it
 * jumped, which the director reads at the broadcast tick: rigs run at the
 * server tick, so the director knows how a rig will behave over a whole shot
 * before cutting to it.
 */

#if defined _etf2l_director_rigs_included
#endinput
#endif
#define _etf2l_director_rigs_included

#include <etf2l-common/detours>

#include <sdktools>
#include <sdkhooks>
#include <dhooks>
#include <tf2director>

#define RIG_MODEL "models/items/ammopack_small.mdl"

static int s_CameraEntity[RIG_COUNT];
static int s_LookEntity[RIG_COUNT];
// The planned rigs' entities: two camera/look pairs per type, moved only in
// SourceTV's held frames and the demo (planned.inc), never live.
static int s_PlannedCamera[PLANNED_RIG_TYPES][PLANNED_RIG_PAIRS];
static int s_PlannedLook[PLANNED_RIG_TYPES][PLANNED_RIG_PAIRS];
// The jump flagged until the rig's next sample was teleported already.
static bool s_TeleportedJump[RIG_COUNT];
// CBaseEntity::SetAbsOrigin of the gamedata, null without it.
static Handle s_SetAbsOrigin = null;
// The reference of the rig entity at each entity index, for the round
// cleanup's detour; INVALID_ENT_REFERENCE where none is.
static int s_RigReferenceAt[2048];

#define RIG_GAMEDATA "etf2l-director.games"

/**
 * Prepares SetAbsOrigin and the detour that keeps the rigs through round
 * restarts; what is missing is logged.
 */
void Rigs_Init() {
	GameData gamedata = new GameData(RIG_GAMEDATA);
	s_SetAbsOrigin = PrepareSetAbsOrigin(gamedata);
	if (s_SetAbsOrigin == null) {
		ETF2L_LogError(
			"CBaseEntity::SetAbsOrigin not found in gamedata/%s.txt (Linux servers only), camera rigs stutter",
			RIG_GAMEDATA);
	}
	KeepRigsThroughRoundRestarts(gamedata);
	delete gamedata;
	for (int entity = 0; entity < sizeof(s_RigReferenceAt); entity++) {
		s_RigReferenceAt[entity] = INVALID_ENT_REFERENCE;
	}
	Rigs_ForgetEntities();
}

// A round restart removes every entity the game does not keep, the rigs' too:
// the planned rigs' would then be missing from the frames SourceTV still holds
// of the round's start. The detour keeps them; it stays enabled for the
// plugin's life. Without it, or without the gamedata, that is logged.
static void KeepRigsThroughRoundRestarts(GameData gamedata) {
	if (gamedata == null) {
		ETF2L_LogError("CTFGameRules::RoundCleanupShouldIgnore not detoured without gamedata/%s.txt: " ...
		               "a round restart removes the camera rigs' entities",
		               RIG_GAMEDATA);
		return;
	}
	Detours_Try(gamedata, "etf2l-director::CTFGameRules::RoundCleanupShouldIgnore", Detour_RoundCleanupShouldIgnore,
	            INVALID_FUNCTION, "a round restart removes the camera rigs' entities");
}

public MRESReturn Detour_RoundCleanupShouldIgnore(Address gameRules, DHookReturn result, DHookParam params) {
	if (params.IsNull(1) || !IsRigEntity(params.Get(1))) {
		return MRES_Ignored;
	}
	result.Value = true;
	return MRES_Supercede;
}

static bool IsRigEntity(int entity) {
	return entity > 0 && entity < sizeof(s_RigReferenceAt) && s_RigReferenceAt[entity] != INVALID_ENT_REFERENCE &&
		s_RigReferenceAt[entity] == EntIndexToEntRef(entity);
}

/**
 * On a new map the old entities are gone.
 */
void Rigs_ForgetEntities() {
	for (int rig = 0; rig < RIG_COUNT; rig++) {
		s_CameraEntity[rig] = INVALID_ENT_REFERENCE;
		s_LookEntity[rig] = INVALID_ENT_REFERENCE;
		s_TeleportedJump[rig] = false;
	}
	for (int type = 0; type < PLANNED_RIG_TYPES; type++) {
		for (int pair = 0; pair < PLANNED_RIG_PAIRS; pair++) {
			s_PlannedCamera[type][pair] = INVALID_ENT_REFERENCE;
			s_PlannedLook[type][pair] = INVALID_ENT_REFERENCE;
		}
	}
}

/**
 * Removes every rig entity, when the plugin ends: nothing would hide them from
 * the players or keep them through a round restart any more, and a reloaded
 * plugin spawns its own.
 */
void Rigs_RemoveEntities() {
	for (int rig = 0; rig < RIG_COUNT; rig++) {
		RemoveRigEntity(s_CameraEntity[rig]);
		RemoveRigEntity(s_LookEntity[rig]);
	}
	for (int type = 0; type < PLANNED_RIG_TYPES; type++) {
		for (int pair = 0; pair < PLANNED_RIG_PAIRS; pair++) {
			RemoveRigEntity(s_PlannedCamera[type][pair]);
			RemoveRigEntity(s_PlannedLook[type][pair]);
		}
	}
	Rigs_ForgetEntities();
}

static void RemoveRigEntity(int reference) {
	if (IsValidRigEntity(reference)) {
		RemoveEntity(EntRefToEntIndex(reference));
	}
}

/**
 * Spawns every planned rig entity that is not there: at the map's start, and
 * again after a round restart removed them. Returns true when it spawned one;
 * one that cannot be spawned is tried again at the next call.
 */
bool Rigs_SpawnPlanned() {
	float origin[3];
	bool spawned = false;
	for (int type = 0; type < PLANNED_RIG_TYPES; type++) {
		for (int pair = 0; pair < PLANNED_RIG_PAIRS; pair++) {
			if (!IsValidRigEntity(s_PlannedCamera[type][pair])) {
				s_PlannedCamera[type][pair] = SpawnRigEntity(origin);
				spawned |= IsValidRigEntity(s_PlannedCamera[type][pair]);
			}
			if (!IsValidRigEntity(s_PlannedLook[type][pair])) {
				s_PlannedLook[type][pair] = SpawnRigEntity(origin);
				spawned |= IsValidRigEntity(s_PlannedLook[type][pair]);
			}
		}
	}
	return spawned;
}

/**
 * The camera and look entity of a planned rig's pair; false when they are
 * not there.
 */
bool Rigs_PlannedEntities(int rig, int pair, int &camera, int &look) {
	int type = rig - PLANNED_RIG_FIRST;
	if (type < 0 || type >= PLANNED_RIG_TYPES || pair < 0 || pair >= PLANNED_RIG_PAIRS) {
		return false;
	}
	if (!IsValidRigEntity(s_PlannedCamera[type][pair]) || !IsValidRigEntity(s_PlannedLook[type][pair])) {
		return false;
	}
	camera = EntRefToEntIndex(s_PlannedCamera[type][pair]);
	look = EntRefToEntIndex(s_PlannedLook[type][pair]);
	return true;
}

/**
 * Precaches the rigs' model for the map.
 */
void Rigs_Precache() {
	PrecacheModel(RIG_MODEL, true);
}

// --------------------------------------------------------------- stepping

/**
 * Steps every rig to tick, dt seconds after the previous step: the follow
 * rigs from the players' eyes, and the rig entities moved (and spawned when
 * a rig starts).
 */
void Rigs_Step(int tick, float dt) {
	for (int client = 1; client <= MaxClients; client++) {
		SetLiveSubject(client);
	}
	TF2Director_StepRigs(tick, dt);
	ApplyRigEntities();
}

// A follow rig's subject: a player on RED or BLU.
static void SetLiveSubject(int client) {
	bool present = IsClientInGame(client) && !IsClientSourceTV(client) && !IsClientReplay(client) &&
		GetClientTeam(client) >= 2;
	if (!present) {
		return;
	}

	float eye[3];
	GetClientEyePosition(client, eye);
	float eyeAngles[3];
	GetClientEyeAngles(client, eyeAngles);
	float angles[2];
	angles[0] = eyeAngles[0];
	angles[1] = eyeAngles[1];
	TF2Director_SetRigSubject(client, IsPlayerAlive(client), (GetEntityFlags(client) & FL_ONGROUND) != 0, eye,
	                          angles);
}

// ---------------------------------------------------------------- entities

/**
 * The camera entity of a rig for a chase shot, -1 if it has none. Rig
 * entities are spawned when a rig starts running, never for a shot: viewers
 * watch tv_delay behind the server, so an entity spawned for a shot would
 * reach them only that much later.
 */
int Rigs_CameraEntity(int rig) {
	if (rig < 0 || rig >= RIG_COUNT || !IsValidRigEntity(s_CameraEntity[rig])) {
		return -1;
	}

	return EntRefToEntIndex(s_CameraEntity[rig]);
}

/**
 * The look-at entity of a rig, -1 if it has none.
 */
int Rigs_LookEntity(int rig) {
	if (rig < 0 || rig >= RIG_COUNT || !IsValidRigEntity(s_LookEntity[rig])) {
		return -1;
	}

	return EntRefToEntIndex(s_LookEntity[rig]);
}

// Spawns the entities of a running rig that has none yet. They stay for the
// map, also while the rig does not run.
static void EnsureRigEntities(int rig, const float origin[3], const float look[3]) {
	if (!IsValidRigEntity(s_CameraEntity[rig])) {
		s_CameraEntity[rig] = SpawnRigEntity(origin);
	}
	if (!IsValidRigEntity(s_LookEntity[rig])) {
		s_LookEntity[rig] = SpawnRigEntity(look);
	}
}

static bool IsValidRigEntity(int reference) {
	return reference != INVALID_ENT_REFERENCE && EntRefToEntIndex(reference) != INVALID_ENT_REFERENCE;
}

// An invisible, non-solid model only SourceTV receives. It needs a model and
// must count as drawn on the client, or the client does not interpolate it.
static int SpawnRigEntity(const float position[3]) {
	int entity = CreateEntityByName("prop_dynamic_override");
	if (entity == -1) {
		ETF2L_LogError("Cannot create a camera rig entity");
		return INVALID_ENT_REFERENCE;
	}

	DispatchKeyValue(entity, "model", RIG_MODEL);
	DispatchKeyValue(entity, "solid", "0");
	DispatchKeyValue(entity, "disableshadows", "1");
	DispatchKeyValue(entity, "disablereceiveshadows", "1");
	DispatchKeyValue(entity, "rendermode", "1");
	DispatchKeyValue(entity, "renderamt", "0");
	DispatchSpawn(entity);
	SetEntityRenderMode(entity, RENDER_TRANSCOLOR);
	SetEntityRenderColor(entity, 255, 255, 255, 0);

	float origin[3];
	origin = position;
	origin[2] -= RIG_VIEW_HEIGHT;
	TeleportEntity(entity, origin, NULL_VECTOR, NULL_VECTOR);

	SDKHook(entity, SDKHook_SetTransmit, Hook_RigTransmit);
	int reference = EntIndexToEntRef(entity);
	s_RigReferenceAt[entity] = reference;
	return reference;
}

public Action Hook_RigTransmit(int entity, int client) {
	return IsClientSourceTV(client) ? Plugin_Continue : Plugin_Handled;
}

static void ApplyRigEntities() {
	float newestPlayerTime = NewestPlayerSimulationTime();
	for (int rig = 0; rig < RIG_COUNT; rig++) {
		float origin[3];
		float look[3];
		bool jumped;
		if (!TF2Director_GetRigPose(rig, origin, look, jumped)) {
			continue;
		}

		EnsureRigEntities(rig, origin, look);
		// A jump is a cut for the clients; it stays flagged until the next
		// sample, so only its first tick teleports.
		bool isJump = jumped && !s_TeleportedJump[rig];
		s_TeleportedJump[rig] = jumped;
		float simulationTime = RigSimulationTime(rig, newestPlayerTime);
		MoveRigEntity(s_CameraEntity[rig], origin, isJump, simulationTime);
		MoveRigEntity(s_LookEntity[rig], look, isJump, simulationTime);
	}
}

// Clients interpolate an entity by its simulation time, and the players'
// runs a snapshot ahead of the game time the engine gives other entities.
// Rigs are placed from the players' positions, so they take the players'
// clock and the camera does not trail them: a follow rig its player's, the
// wide and the point rig the newest of all players (the game time without
// any).
static float RigSimulationTime(int rig, float newestPlayerTime) {
	bool followsPlayer = rig >= 1 && rig <= MaxClients && IsClientInGame(rig);
	if (followsPlayer) {
		return GetEntPropFloat(rig, Prop_Data, "m_flSimulationTime");
	}
	return newestPlayerTime;
}

// The newest simulation time of all players, the game time without any; read
// once per server tick for every rig.
static float NewestPlayerSimulationTime() {
	float newest = GetGameTime();
	bool hasPlayer = false;
	for (int client = 1; client <= MaxClients; client++) {
		if (!IsClientInGame(client) || IsClientSourceTV(client) || IsClientReplay(client)) {
			continue;
		}
		float time = GetEntPropFloat(client, Prop_Data, "m_flSimulationTime");
		newest = hasPlayer ? (time > newest ? time : newest) : time;
		hasPlayer = true;
	}
	return newest;
}

// Moves a rig entity on with SetAbsOrigin, which the clients interpolate.
// TeleportEntity would mark every move as a teleport, after which a client
// stops interpolating the entity and the camera jumps from snapshot to
// snapshot; it is used for the rig's jumps, and without the gamedata.
static void MoveRigEntity(int reference, const float position[3], bool isJump, float simulationTime) {
	int entity = EntRefToEntIndex(reference);
	if (entity == INVALID_ENT_REFERENCE) {
		return;
	}

	float origin[3];
	origin = position;
	origin[2] -= RIG_VIEW_HEIGHT;
	if (isJump || s_SetAbsOrigin == null) {
		TeleportEntity(entity, origin, NULL_VECTOR, NULL_VECTOR);
	} else {
		SDKCall(s_SetAbsOrigin, entity, origin);
	}
	// A float in the entity, networked as a tick: set through the datamap,
	// marked changed for the network.
	SetEntPropFloat(entity, Prop_Data, "m_flSimulationTime", simulationTime);
	ChangeEdictState(entity, GetEntSendPropOffs(entity, "m_flSimulationTime", true));
}

static Handle PrepareSetAbsOrigin(GameData gamedata) {
	if (gamedata == null) {
		return null;
	}
	StartPrepSDKCall(SDKCall_Entity);
	if (!PrepSDKCall_SetFromConf(gamedata, SDKConf_Signature, "CBaseEntity::SetAbsOrigin")) {
		return null;
	}
	PrepSDKCall_AddParameter(SDKType_Vector, SDKPass_ByRef);
	return EndPrepSDKCall();
}
