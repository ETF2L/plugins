/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The planned rigs live: whether they run, and the poses of the planned shot
 * on air written into the frames SourceTV still holds and into the demo.
 *
 * A planned rig's path is planned at the broadcast tick from the known
 * future, so its entities cannot be moved live: the frames that show them were
 * captured tv_delay ago. Every director step writes the planned shot's poses
 * from the tick it decided for to PLANNED_POSE_AHEAD_SECONDS after it, one per
 * tick, through cinema.inc (stvcameras for the spectators, demoadddata for the
 * demo); later poses are planned anew before they air. A new scene is held at
 * its first pose from the broadcast tick on, so its entity pair is in place
 * before the cut that the pre-roll sends later.
 *
 * The planned rigs run while sm_etf2l_director_planned_rigs is 1 and
 * stvcameras rewrites frames; otherwise the director runs the causal rigs. A
 * broken stvcameras throws a native error in the middle of a write, which
 * ends the step; the next step finds the write unfinished and goes causal for
 * the rest of the map. While the planned rigs run, tv_snapshotrate is 66 so
 * that spectators with competitive interpolation settings see them move
 * smoothly; the previous value comes back when they stop, also when the
 * director is disabled (mode "off" until its next step).
 *
 * rigs.inc keeps the rig entities through round restarts. Should they be
 * removed anyway, the frames SourceTV still holds of the removed ones cannot
 * be rewritten any more, and the new ones are in no
 * frame before their spawn (their index may belong to another entity there),
 * so the director runs the causal rigs from the step that finds them gone
 * until the broadcast reaches the tick they were spawned again at.
 */

#if defined _etf2l_director_planned_included
#endinput
#endif
#define _etf2l_director_planned_included

#include <tf2director>
#include <etf2l-director/rigs>
#include <etf2l-director/cinema>

#define PLANNED_POSE_AHEAD_SECONDS 0.75
#define PLANNED_SNAPSHOT_RATE 66

enum PlannedMode {
	PlannedMode_Off, // the director does not run
	PlannedMode_On,
	PlannedMode_CvarOff,          // sm_etf2l_director_planned_rigs 0
	PlannedMode_NoStvCameras,     // stvcameras is not loaded
	PlannedMode_StvCamerasFailed, // stvcameras broke during this map
	PlannedMode_Respawning        // the rig entities are newer than the broadcast
}

static PlannedMode s_Mode = PlannedMode_Off;
static bool s_StvCamerasFailed = false;
// Set while poses are written; still set at the next step if stvcameras
// threw a native error in between.
static bool s_Writing = false;
static bool s_ToldFailure = false;
// tv_snapshotrate before the planned rigs set it, -1 while they did not.
static int s_SavedSnapshotRate = -1;
static int s_LastLivePoses = 0;
static int s_LastDemoPoses = 0;
// The server tick the planned rig entities were last spawned at.
static int s_SpawnTick = 0;

/**
 * A new map: stvcameras gets another chance.
 */
void Planned_OnMapStart() {
	s_StvCamerasFailed = false;
	s_Writing = false;
	s_ToldFailure = false;
	s_LastLivePoses = 0;
	s_LastDemoPoses = 0;
	s_SpawnTick = 0;
}

/**
 * The mode of the planned rigs.
 */
PlannedMode Planned_Mode() {
	return s_Mode;
}

/**
 * Whether the planned rigs run.
 */
bool Planned_IsOn() {
	return s_Mode == PlannedMode_On;
}

/**
 * The mode as status shows it.
 */
void Planned_ModeName(PlannedMode mode, char[] name, int length) {
	switch (mode) {
		case PlannedMode_Off: {
			strcopy(name, length, "off");
		}
		case PlannedMode_On: {
			strcopy(name, length, "planned");
		}
		case PlannedMode_CvarOff: {
			strcopy(name, length, "causal (cvar off)");
		}
		case PlannedMode_NoStvCameras: {
			strcopy(name, length, "causal (no stvcameras)");
		}
		case PlannedMode_StvCamerasFailed: {
			strcopy(name, length, "causal (stvcameras failed)");
		}
		case PlannedMode_Respawning: {
			strcopy(name, length, "causal (rigs respawned)");
		}
	}
}

/**
 * How many poses the last step wrote live and into the demo.
 */
void Planned_LastPoses(int &live, int &demo) {
	live = s_LastLivePoses;
	demo = s_LastDemoPoses;
}

/**
 * Works out whether the planned rigs run, before the director step of
 * spectators at broadcastTick. Returns true when that changed: the caller
 * gives the director the settings anew and forgets the shot on air, so the
 * next step cuts on the rigs of the new mode.
 */
bool Planned_UpdateMode(bool wanted, int broadcastTick) {
	if (s_Writing) {
		s_Writing = false;
		s_StvCamerasFailed = true;
		if (!s_ToldFailure) {
			s_ToldFailure = true;
			ETF2L_LogError(
				"stvcameras failed to rewrite SourceTV's frames: " ...
				"the director runs the causal rigs for the rest of the map");
		}
	}

	PlannedMode mode = PlannedMode_On;
	if (!wanted) {
		mode = PlannedMode_CvarOff;
	} else if (!ETF2L_IsPluginNativeAvailable("StvCameras_SetOrigin")) {
		mode = PlannedMode_NoStvCameras;
	} else if (s_StvCamerasFailed) {
		mode = PlannedMode_StvCamerasFailed;
	}

	if (mode == PlannedMode_On && Rigs_SpawnPlanned()) {
		s_SpawnTick = GetGameTickCount();
	}
	if (mode == PlannedMode_On && broadcastTick <= s_SpawnTick) {
		mode = PlannedMode_Respawning;
	}
	if (mode == s_Mode) {
		return false;
	}

	s_Mode = mode;
	ApplySnapshotRate();
	char name[32];
	Planned_ModeName(mode, name, sizeof(name));
	ETF2L_LogDebug("Camera rigs: %s", name);
	return true;
}

/**
 * The director stopped: no rigs run until its next step works the mode out.
 */
void Planned_Stop() {
	s_Mode = PlannedMode_Off;
	ApplySnapshotRate();
}

/**
 * Gives tv_snapshotrate back, when the plugin ends.
 */
void Planned_RestoreSnapshotRate() {
	if (s_SavedSnapshotRate < 0) {
		return;
	}
	ConVar rate = FindConVar("tv_snapshotrate");
	if (rate != null) {
		rate.IntValue = s_SavedSnapshotRate;
	}
	s_SavedSnapshotRate = -1;
}

static void ApplySnapshotRate() {
	if (s_Mode != PlannedMode_On && s_Mode != PlannedMode_Respawning) {
		Planned_RestoreSnapshotRate();
		return;
	}
	ConVar rate = FindConVar("tv_snapshotrate");
	if (rate == null || s_SavedSnapshotRate >= 0) {
		return;
	}
	s_SavedSnapshotRate = rate.IntValue;
	rate.IntValue = PLANNED_SNAPSHOT_RATE;
}

/**
 * The camera and look entity of the planned shot on air, the pair its scene
 * took, and the broadcast tick that scene began at. False without a planned
 * shot on air, or when the pair's entities are gone.
 */
bool Planned_EntitiesOnAir(int &camera, int &look, int &sceneStartTick) {
	int rig;
	int pair;
	return TF2Director_GetPlannedShot(rig, pair, sceneStartTick) && Rigs_PlannedEntities(rig, pair, camera, look);
}

/**
 * Writes the poses of the planned shot on air after the director step that
 * decided for decidedTick, spectators being at broadcastTick: from
 * decidedTick (from broadcastTick for a scene that went on air at this step)
 * to PLANNED_POSE_AHEAD_SECONDS after it.
 */
void Planned_WritePoses(int broadcastTick, int decidedTick) {
	s_LastLivePoses = 0;
	s_LastDemoPoses = 0;
	if (s_Mode != PlannedMode_On) {
		return;
	}
	int camera;
	int look;
	int sceneStartTick;
	if (!Planned_EntitiesOnAir(camera, look, sceneStartTick)) {
		return;
	}

	int fromTick = sceneStartTick == decidedTick ? broadcastTick : decidedTick;
	int toTick = decidedTick + RoundToCeil(PLANNED_POSE_AHEAD_SECONDS / GetTickInterval());
	s_Writing = true;
	for (int tick = fromTick; tick <= toTick; tick++) {
		float origin[3];
		float lookAt[3];
		if (!TF2Director_GetPlannedPose(tick, origin, lookAt)) {
			continue;
		}
		origin[2] -= RIG_VIEW_HEIGHT;
		lookAt[2] -= RIG_VIEW_HEIGHT;
		CountSides(Cinema_SetOrigin(camera, tick, origin) & Cinema_SetOrigin(look, tick, lookAt));
	}
	s_Writing = false;
}

static void CountSides(CinemaSide sides) {
	if (sides & Cinema_Live) {
		s_LastLivePoses++;
	}
	if (sides & Cinema_Demo) {
		s_LastDemoPoses++;
	}
}
