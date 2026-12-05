/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The SourceTV Manager, stvcameras and demoadddata stand-ins: SourceTV's
 * state, the forced shots it was sent, the poses written into its frames and
 * the demo events with their demo ticks.
 */

// --------------------------------------------------------- SourceTV Manager

enum struct SentShot {
	bool isFixed;
	int target1;
	int target2;
	int distance;
	int phi;
	int theta;
	bool inEye;
	float position[3];
	float angles[3];
	int target;
	float fov;
	float holdSeconds;
	int broadcastTick;
}

bool g_SourceTVActive;
bool g_SourceTVRecording;
bool g_SourceTVAcceptsShots = true;
float g_SourceTVDelay = 1.0;
char g_DemoFileName[PLATFORM_MAX_PATH] = "demos/match.dem";
ArrayList g_SentShots;

// ---------------------------------------------------------------- stvcameras

// stvcameras counts as loaded (a mock of GetFeatureStatus answers for its
// native, which this plugin always provides).
bool g_StvCamerasLoaded;
// StvCameras_SetOrigin throws, as with SourceTV frames that do not match its
// gamedata.
bool g_StvCamerasBroken;
int g_StvCamerasPoseCount;
int g_StvCamerasLastEntity = -1;

// --------------------------------------------------------------- demoadddata

ArrayList g_DemoEvents; // "<demo tick> <name> key=value ..."

// ======================================================= SourceTV Manager

void CreateSourceTVNatives() {
	CreateNative("SourceTV_IsActive", Native_SourceTV_IsActive);
	CreateNative("SourceTV_IsRecording", Native_SourceTV_IsRecording);
	CreateNative("SourceTV_GetDemoFileName", Native_SourceTV_GetDemoFileName);
	CreateNative("SourceTV_GetBroadcastTick", Native_SourceTV_GetBroadcastTick);
	CreateNative("SourceTV_GetDelay", Native_SourceTV_GetDelay);
	CreateNative("SourceTV_GetRecordingTick", Native_Nothing);
	CreateNative("SourceTV_ForceChaseCameraShot", Native_SourceTV_ForceChaseCameraShot);
	CreateNative("SourceTV_ForceFixedCameraShot", Native_SourceTV_ForceFixedCameraShot);
}

// tv_delay behind the server tick, as SourceTV broadcasts.
int BroadcastTick() {
	return GetGameTickCount() - RoundToFloor(g_SourceTVDelay / GetTickInterval());
}

static any Native_SourceTV_IsActive(Handle plugin, int numParams) {
	return g_SourceTVActive;
}

static any Native_SourceTV_IsRecording(Handle plugin, int numParams) {
	return g_SourceTVRecording;
}

static any Native_SourceTV_GetDemoFileName(Handle plugin, int numParams) {
	SetNativeString(1, g_DemoFileName, GetNativeCell(2));
	return true;
}

static any Native_SourceTV_GetBroadcastTick(Handle plugin, int numParams) {
	return BroadcastTick();
}

static any Native_SourceTV_GetDelay(Handle plugin, int numParams) {
	return g_SourceTVDelay;
}

static any Native_SourceTV_ForceChaseCameraShot(Handle plugin, int numParams) {
	SentShot sent;
	sent.target1 = GetNativeCell(1);
	sent.target2 = GetNativeCell(2);
	sent.distance = GetNativeCell(3);
	sent.phi = GetNativeCell(4);
	sent.theta = GetNativeCell(5);
	sent.inEye = GetNativeCell(6);
	sent.holdSeconds = GetNativeCell(7);
	sent.broadcastTick = BroadcastTick();
	g_SentShots.PushArray(sent);
	return g_SourceTVAcceptsShots;
}

static any Native_SourceTV_ForceFixedCameraShot(Handle plugin, int numParams) {
	SentShot sent;
	sent.isFixed = true;
	GetNativeArray(1, sent.position, 3);
	GetNativeArray(2, sent.angles, 3);
	sent.target = GetNativeCell(3);
	sent.fov = GetNativeCell(4);
	sent.holdSeconds = GetNativeCell(5);
	sent.broadcastTick = BroadcastTick();
	g_SentShots.PushArray(sent);
	return g_SourceTVAcceptsShots;
}

// ============================================================= demoadddata

any Native_DemoAddEvent(Handle plugin, int numParams) {
	char entry[256];
	FormatEx(entry, sizeof(entry), "%d %s", GetNativeCell(2), g_BuildingEvent);
	g_DemoEvents.PushString(entry);
	return DemoEvent_Added;
}

// ============================================================= stvcameras

void CreateStvCamerasNatives() {
	CreateNative("StvCameras_SetOrigin", Native_StvCameras_SetOrigin);
}

void MockStvCamerasFeature() {
	Runner.MockNative("GetFeatureStatus", Mock_GetFeatureStatus);
}

static any Mock_GetFeatureStatus(RunnerCall call) {
	char name[64];
	call.GetArgString(2, name, sizeof(name));
	if (call.Arg(1) == view_as<int>(FeatureType_Native) && StrEqual(name, "StvCameras_SetOrigin")) {
		return g_StvCamerasLoaded ? FeatureStatus_Available : FeatureStatus_Unavailable;
	}
	return call.CallOriginal();
}

static any Native_StvCameras_SetOrigin(Handle plugin, int numParams) {
	if (g_StvCamerasBroken) {
		return ThrowNativeError(SP_ERROR_NATIVE, "SourceTV's frames do not match the gamedata");
	}
	g_StvCamerasPoseCount++;
	g_StvCamerasLastEntity = GetNativeCell(1);
	return true;
}
