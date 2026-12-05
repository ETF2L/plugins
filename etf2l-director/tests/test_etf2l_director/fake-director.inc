/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The tf2director stand-in: a recording fake of every TF2Director_* native.
 * It keeps what the plugin gives it and answers with the shot a test queued.
 */

// ------------------------------------------------------------- tf2director

enum struct RecordedFact {
	int tick;
	FactKind kind;
	int actor;
	int affected;
	int amount;
	int point;
	int team;
	int detail;
}

enum struct RecordedSample {
	int client;
	int tick;
	float origin[3];
	int health;
	int team;
	int class; // a TFClassType, as PlayerSample keeps it
	bool alive;
	int healers;
	float uberCharge;
	float angles[2];
	bool onGround;
}

int g_ResetCount;
char g_ResetMap[64];
float g_ResetTickInterval;
int g_SetSettingsCount;
float g_Settings[8];
float g_BroadcastDelay = -1.0;
ArrayList g_Cameras;
ArrayList g_ControlPoints;
ArrayList g_Facts;
ArrayList g_Samples;
ObjectiveSample g_LastObjective;
int g_ObjectiveCount;
int g_StepRigsCount;
int g_RigPoseRig = NO_RIG;
float g_RigOrigin[3];
float g_RigLook[3];
float g_RigDebugLook[3];
float g_RigDebugDistance;

// The decision the next TF2Director_Decide returns, then Keep.
DirectorDecision g_PendingDecision = DirectorDecision_Keep;
Shot g_PendingShot;
ArrayList g_DecidedTicks;
// The broadcast tick SourceTV was at when the director decided.
int g_LastDecideBroadcastTick;
int g_CutDecidedTick = -1;
Shot g_DecidedShot;
bool g_HasDecidedShot;
Shot g_ShotOnAir;
bool g_IsShotOnAir;
int g_StartShotCount;
int g_ForgetCount;
int g_FinishStepCount;
// The broadcast tick the history was last pruned at, -1 before.
int g_PrunedTick = -1;
int g_ShotBroadcastsCount;
bool g_LastAfterFixedShot;
int g_LastModeResetTarget;
int g_LastRigCamera;
int g_LastRigLook;
// The planned shot TF2Director_GetPlannedShot reports on air, while set: the
// first planned rig on its pair 0, its scene begun at broadcast tick 0.
bool g_PlannedShotOnAir;

int g_OpenLogCount;
bool g_OpenLogSucceeds = true;
char g_OpenLogDemo[PLATFORM_MAX_PATH];
int g_OpenLogTick;
float g_OpenLogDelay;
float g_OpenLogTickInterval;
char g_OpenLogMap[64];
bool g_IsLogOpen;
int g_CloseLogCount;
bool g_CloseLogSucceeds = true;

DirectorReplayResult g_ReplayResult = DirectorReplay_Done;
char g_ReplayMap[64] = "cp_badlands";
char g_ReplayTimeline[PLATFORM_MAX_PATH];
char g_ReplayOutput[PLATFORM_MAX_PATH];
int g_ReplayCount;
// The planned rigs setting the replay's director took.
float g_ReplayPlannedRigs = -1.0;

// ============================================================ tf2director

void CreateDirectorNatives() {
	CreateNative("TF2Director_Reset", Native_Reset);
	CreateNative("TF2Director_SetSettings", Native_SetSettings);
	CreateNative("TF2Director_SetBroadcastDelay", Native_SetBroadcastDelay);
	CreateNative("TF2Director_AddCamera", Native_AddCamera);
	CreateNative("TF2Director_CameraCount", Native_CameraCount);
	CreateNative("TF2Director_GetCamera", Native_GetCamera);
	CreateNative("TF2Director_ClearControlPoints", Native_ClearControlPoints);
	CreateNative("TF2Director_AddControlPoint", Native_AddControlPoint);
	CreateNative("TF2Director_ControlPointCount", Native_ControlPointCount);
	CreateNative("TF2Director_FindCameraForPoint", Native_FindCameraForPoint);
	CreateNative("TF2Director_AddFact", Native_AddFact);
	CreateNative("TF2Director_FactCount", Native_FactCount);
	CreateNative("TF2Director_FirstFactAtOrAfter", Native_FactCount);
	CreateNative("TF2Director_AddSample", Native_AddSample);
	CreateNative("TF2Director_AddObjective", Native_AddObjective);
	CreateNative("TF2Director_GetObjectiveAt", Native_False);
	CreateNative("TF2Director_PruneHistory", Native_PruneHistory);
	CreateNative("TF2Director_SetRigSubject", Native_Nothing);
	CreateNative("TF2Director_StepRigs", Native_StepRigs);
	CreateNative("TF2Director_GetRigPose", Native_GetRigPose);
	CreateNative("TF2Director_RigClearChoices", Native_RigClearChoices);
	CreateNative("TF2Director_Decide", Native_Decide);
	CreateNative("TF2Director_StartShot", Native_StartShot);
	CreateNative("TF2Director_ForgetCurrentShot", Native_ForgetCurrentShot);
	CreateNative("TF2Director_FinishStep", Native_FinishStep);
	CreateNative("TF2Director_GetPlannedShot", Native_GetPlannedShot);
	CreateNative("TF2Director_GetPlannedPose", Native_GetPlannedPose);
	CreateNative("TF2Director_GetStepTimes", Native_GetStepTimes);
	CreateNative("TF2Director_GetCurrentShot", Native_GetCurrentShot);
	CreateNative("TF2Director_ShotBroadcasts", Native_ShotBroadcasts);
	CreateNative("TF2Director_OpenLog", Native_OpenLog);
	CreateNative("TF2Director_CloseLog", Native_CloseLog);
	CreateNative("TF2Director_IsLogOpen", Native_IsLogOpen);
	CreateNative("TF2Director_Replay", Native_Replay);
}

any Native_Nothing(Handle plugin, int numParams) {
	return 0;
}

any Native_False(Handle plugin, int numParams) {
	return false;
}

static any Native_Reset(Handle plugin, int numParams) {
	g_ResetCount++;
	GetNativeString(1, g_ResetMap, sizeof(g_ResetMap));
	g_ResetTickInterval = GetNativeCell(2);
	g_Cameras.Clear();
	g_ControlPoints.Clear();
	g_IsShotOnAir = false;
	g_IsLogOpen = false;
	return 0;
}

// The extension's own check: a shortest shot longer than the longest is an
// error, and the settings stay as they were.
static any Native_SetSettings(Handle plugin, int numParams) {
	if (view_as<float>(GetNativeCell(2)) > view_as<float>(GetNativeCell(3))) {
		return ThrowNativeError(SP_ERROR_NATIVE, "the shortest shot is longer than the longest");
	}
	g_SetSettingsCount++;
	g_Settings[0] = GetNativeCell(1);        // lead time
	g_Settings[1] = GetNativeCell(2);        // shortest shot
	g_Settings[2] = GetNativeCell(3);        // longest shot
	g_Settings[3] = float(GetNativeCell(4)); // map cameras
	g_Settings[4] = GetNativeCell(5);        // capture radius
	g_Settings[5] = float(GetNativeCell(6)); // capture push
	g_Settings[6] = float(GetNativeCell(7)); // planned rigs
	g_Settings[7] = GetNativeCell(8);        // longest flight
	return 0;
}

static any Native_SetBroadcastDelay(Handle plugin, int numParams) {
	g_BroadcastDelay = GetNativeCell(1);
	return 0;
}

static any Native_AddCamera(Handle plugin, int numParams) {
	MapCamera camera;
	GetNativeArray(1, camera, sizeof(camera));
	g_Cameras.PushArray(camera);
	return 0;
}

static any Native_CameraCount(Handle plugin, int numParams) {
	return g_Cameras.Length;
}

static any Native_GetCamera(Handle plugin, int numParams) {
	int index = GetNativeCell(1);
	if (index < 0 || index >= g_Cameras.Length) {
		return false;
	}
	MapCamera camera;
	g_Cameras.GetArray(index, camera);
	SetNativeArray(2, camera, sizeof(camera));
	return true;
}

static any Native_ClearControlPoints(Handle plugin, int numParams) {
	g_ControlPoints.Clear();
	return 0;
}

static any Native_AddControlPoint(Handle plugin, int numParams) {
	float position[3];
	GetNativeArray(1, position, sizeof(position));
	return g_ControlPoints.PushArray(position);
}

static any Native_ControlPointCount(Handle plugin, int numParams) {
	return g_ControlPoints.Length;
}

static any Native_FindCameraForPoint(Handle plugin, int numParams) {
	return NO_CAMERA;
}

static any Native_AddFact(Handle plugin, int numParams) {
	RecordedFact fact;
	fact.tick = GetNativeCell(1);
	fact.kind = GetNativeCell(2);
	fact.actor = GetNativeCell(3);
	fact.affected = GetNativeCell(4);
	fact.amount = GetNativeCell(5);
	fact.point = GetNativeCell(6);
	fact.team = GetNativeCell(7);
	fact.detail = GetNativeCell(8);
	g_Facts.PushArray(fact);
	return 0;
}

static any Native_FactCount(Handle plugin, int numParams) {
	return g_Facts.Length;
}

static any Native_AddSample(Handle plugin, int numParams) {
	PlayerSample sample;
	GetNativeArray(2, sample, sizeof(sample));
	RecordedSample recorded;
	recorded.client = GetNativeCell(1);
	recorded.tick = sample.tick;
	recorded.origin = sample.origin;
	recorded.health = sample.health;
	recorded.team = sample.team;
	recorded.class = sample.class;
	recorded.alive = sample.alive;
	recorded.healers = sample.healers;
	recorded.uberCharge = sample.uberCharge;
	recorded.angles = sample.angles;
	recorded.onGround = sample.onGround;
	g_Samples.PushArray(recorded);
	return 0;
}

static any Native_AddObjective(Handle plugin, int numParams) {
	GetNativeArray(1, g_LastObjective, sizeof(g_LastObjective));
	g_ObjectiveCount++;
	return 0;
}

static any Native_StepRigs(Handle plugin, int numParams) {
	g_StepRigsCount++;
	return false;
}

static any Native_GetRigPose(Handle plugin, int numParams) {
	if (GetNativeCell(1) != g_RigPoseRig) {
		return false;
	}
	SetNativeArray(2, g_RigOrigin, 3);
	SetNativeArray(3, g_RigLook, 3);
	SetNativeCellRef(4, false);
	return true;
}

static any Native_RigClearChoices(Handle plugin, int numParams) {
	GetNativeArray(1, g_RigDebugLook, 3);
	g_RigDebugDistance = GetNativeCell(2);
	SetNativeCellRef(3, 2);
	return 5;
}

static any Native_Decide(Handle plugin, int numParams) {
	int decidedTick = GetNativeCell(1);
	g_DecidedTicks.Push(decidedTick);
	g_LastDecideBroadcastTick = BroadcastTick();
	DirectorDecision decision = g_PendingDecision;
	g_PendingDecision = DirectorDecision_Keep;
	if (decision == DirectorDecision_Keep) {
		return decision;
	}
	g_CutDecidedTick = decidedTick;
	g_DecidedShot = g_PendingShot;
	g_HasDecidedShot = true;
	SetNativeArray(2, g_PendingShot, sizeof(g_PendingShot));
	return decision;
}

static any Native_StartShot(Handle plugin, int numParams) {
	if (!g_HasDecidedShot) {
		return ThrowNativeError(SP_ERROR_NATIVE, "no decided shot waits");
	}
	g_StartShotCount++;
	g_ShotOnAir = g_DecidedShot;
	g_IsShotOnAir = true;
	g_HasDecidedShot = false;
	return 0;
}

static any Native_ForgetCurrentShot(Handle plugin, int numParams) {
	g_ForgetCount++;
	g_IsShotOnAir = false;
	g_HasDecidedShot = false;
	return 0;
}

static any Native_GetPlannedShot(Handle plugin, int numParams) {
	if (!g_PlannedShotOnAir) {
		return false;
	}
	SetNativeCellRef(1, PLANNED_RIG_FIRST);
	SetNativeCellRef(2, 0);
	SetNativeCellRef(3, 0);
	return true;
}

// Every tick of the planned shot has a pose: the camera at the tick's x.
static any Native_GetPlannedPose(Handle plugin, int numParams) {
	if (!g_PlannedShotOnAir) {
		return false;
	}
	float origin[3];
	origin[0] = float(GetNativeCell(1));
	origin[2] = 200.0;
	SetNativeArray(2, origin, 3);
	float look[3] = {0.0, 0.0, 100.0};
	SetNativeArray(3, look, 3);
	return true;
}

static any Native_PruneHistory(Handle plugin, int numParams) {
	g_PrunedTick = GetNativeCell(1);
	return 0;
}

static any Native_FinishStep(Handle plugin, int numParams) {
	g_FinishStepCount++;
	return 0;
}

static any Native_GetStepTimes(Handle plugin, int numParams) {
	SetNativeCellRef(1, 0.0);
	SetNativeCellRef(2, 0.0);
	SetNativeCellRef(3, 0.0);
	return 0;
}

static any Native_GetCurrentShot(Handle plugin, int numParams) {
	if (!g_IsShotOnAir) {
		return false;
	}
	ShotOnAir onAir;
	onAir.camera = NO_CAMERA;
	onAir.score = 42.0;
	SetNativeArray(1, g_ShotOnAir, sizeof(g_ShotOnAir));
	SetNativeArray(2, onAir, sizeof(onAir));
	return true;
}

// The fake's broadcasts: a chase shot follows its targets (first person in
// the eye), a rig shot is a chase on its camera entity looking at its look
// entity, a fixed shot after a fixed shot is preceded by a chase on the mode
// reset target.
static any Native_ShotBroadcasts(Handle plugin, int numParams) {
	Shot shot;
	GetNativeArray(1, shot, sizeof(shot));
	g_ShotBroadcastsCount++;
	g_LastAfterFixedShot = GetNativeCell(2);
	g_LastModeResetTarget = GetNativeCell(3);
	g_LastRigCamera = GetNativeCell(4);
	g_LastRigLook = GetNativeCell(5);

	Broadcast first;
	if (shot.kind == ShotKind_Rig) {
		if (g_LastRigCamera <= 0) {
			return 0;
		}
		MakeChase(first, g_LastRigCamera, g_LastRigLook, 0, false);
		SetNativeArray(6, first, sizeof(first));
		return 1;
	}
	if (shot.kind != ShotKind_Fixed) {
		MakeChase(first, shot.target, shot.target2, shot.kind == ShotKind_FirstPerson ? 0 : 96,
		          shot.kind == ShotKind_FirstPerson);
		SetNativeArray(6, first, sizeof(first));
		return 1;
	}
	if (!g_LastAfterFixedShot) {
		MakeFixed(first, shot);
		SetNativeArray(6, first, sizeof(first));
		return 1;
	}
	MakeChase(first, g_LastModeResetTarget, 0, 0, false);
	Broadcast second;
	MakeFixed(second, shot);
	SetNativeArray(6, first, sizeof(first));
	SetNativeArray(7, second, sizeof(second));
	return 2;
}

static void MakeChase(Broadcast broadcast, int target1, int target2, int distance, bool inEye) {
	broadcast.isFixed = false;
	broadcast.target1 = target1;
	broadcast.target2 = target2;
	broadcast.distance = distance;
	broadcast.phi = 20;
	broadcast.theta = 30;
	broadcast.inEye = inEye;
}

static void MakeFixed(Broadcast broadcast, const Shot shot) {
	broadcast.isFixed = true;
	broadcast.position = shot.position;
	broadcast.angles = shot.angles;
	broadcast.fov = shot.fov;
	broadcast.target = shot.target;
}

static any Native_OpenLog(Handle plugin, int numParams) {
	g_OpenLogCount++;
	GetNativeString(1, g_OpenLogDemo, sizeof(g_OpenLogDemo));
	g_OpenLogTick = GetNativeCell(2);
	g_OpenLogDelay = GetNativeCell(3);
	g_OpenLogTickInterval = GetNativeCell(4);
	GetNativeString(5, g_OpenLogMap, sizeof(g_OpenLogMap));
	g_IsLogOpen = g_OpenLogSucceeds;
	return g_OpenLogSucceeds;
}

static any Native_CloseLog(Handle plugin, int numParams) {
	g_CloseLogCount++;
	g_IsLogOpen = false;
	return g_CloseLogSucceeds;
}

static any Native_IsLogOpen(Handle plugin, int numParams) {
	return g_IsLogOpen;
}

static any Native_Replay(Handle plugin, int numParams) {
	g_ReplayCount++;
	g_ReplayPlannedRigs = g_Settings[6];
	GetNativeString(1, g_ReplayTimeline, sizeof(g_ReplayTimeline));
	GetNativeString(2, g_ReplayOutput, sizeof(g_ReplayOutput));
	DirectorReplay run;
	run.firstTick = 100;
	run.lastTick = 200;
	run.facts = 3;
	run.samples = 4;
	run.objectives = 5;
	run.cuts = 6;
	strcopy(run.map, sizeof(run.map), g_ReplayMap);
	SetNativeArray(4, run, sizeof(run));
	return g_ReplayResult;
}
