/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The tests' shared helpers: the plugin's forwards and timers called
 * directly, the recording, players, and what the fakes recorded.
 */

// ================================================================ helpers

Handle DirectorPlugin() {
	Handle plugin = FindPluginByFile(PLUGIN_FILE);
	if (plugin == null) {
		SetFailState("%s is not loaded", PLUGIN_FILE);
	}
	return plugin;
}

void CallForward(const char[] name) {
	Handle plugin = DirectorPlugin();
	Call_StartFunction(plugin, GetFunctionByName(plugin, name));
	Call_Finish();
}

// SourceTV Manager's SourceTV_OnStartRecording.
void StartRecording(const char[] demo) {
	g_SourceTVRecording = true;
	strcopy(g_DemoFileName, sizeof(g_DemoFileName), demo);
	Handle plugin = DirectorPlugin();
	Call_StartFunction(plugin, GetFunctionByName(plugin, "SourceTV_OnStartRecording"));
	Call_PushCell(0);
	Call_PushString(demo);
	Call_Finish();
}

// SourceTV Manager's SourceTV_OnStopRecording.
void StopRecording() {
	g_SourceTVRecording = false;
	Handle plugin = DirectorPlugin();
	Call_StartFunction(plugin, GetFunctionByName(plugin, "SourceTV_OnStopRecording"));
	Call_PushCell(0);
	Call_PushString(g_DemoFileName);
	Call_PushCell(0);
	Call_Finish();
}

// A recording with demo events: SourceTV Manager's forward, then
// demoadddata's.
void StartDemoRecording() {
	StartRecording("demos/match.dem");
	CallForward("OnDemoRecordingStarted");
}

void StopDemoRecording() {
	StopRecording();
	CallForward("OnDemoRecordingStopped");
}

void StartSourceTV() {
	g_SourceTVActive = true;
	Runner.Seconds(1.5);
}

// stvcameras counts as loaded: the planned rigs spawn their entities at the
// first step and run once the broadcast has passed their spawn.
void StartPlannedRigs() {
	g_StvCamerasLoaded = true;
	StartSourceTV();
	Runner.Seconds(g_SourceTVDelay + 0.5);
}

// The engine's tv_snapshotrate, which smrunner does not have.
ConVar CreateSnapshotRate(int value) {
	char text[16];
	IntToString(value, text, sizeof(text));
	return CreateConVar("tv_snapshotrate", text, "SourceTV's snapshots per second");
}

// The next director step cuts to the shot.
void QueueCut(const Shot shot) {
	g_PendingShot = shot;
	g_PendingDecision = DirectorDecision_Cut;
}

void MakeChaseShot(Shot shot, int target, float duration, const char[] reason) {
	shot.kind = ShotKind_Chase;
	shot.target = target;
	shot.duration = duration;
	strcopy(shot.reason, sizeof(shot.reason), reason);
}

void MakeFixedShot(Shot shot, const float position[3], const float angles[3], float fov, int target) {
	shot.kind = ShotKind_Fixed;
	shot.position = position;
	shot.angles = angles;
	shot.fov = fov;
	shot.target = target;
	shot.duration = 5.0;
	strcopy(shot.reason, sizeof(shot.reason), "captured");
}

void MakeRigShot(Shot shot, int rig) {
	shot.kind = ShotKind_Rig;
	shot.rig = rig;
	shot.duration = 8.0;
	strcopy(shot.reason, sizeof(shot.reason), "idle");
}

void GetLastSent(SentShot sent) {
	Assert.True(g_SentShots.Length > 0, "a shot went to SourceTV Manager");
	g_SentShots.GetArray(g_SentShots.Length - 1, sent);
}

void GetLastFact(RecordedFact fact) {
	Assert.Equal(g_Facts.Length, 1, "one fact");
	g_Facts.GetArray(0, fact);
}

// The last player sample of a client.
bool FindLastSample(int client, RecordedSample sample) {
	for (int index = g_Samples.Length - 1; index >= 0; index--) {
		g_Samples.GetArray(index, sample);
		if (sample.client == client) {
			return true;
		}
	}
	return false;
}

bool DemoEventsContain(const char[] text) {
	for (int index = 0; index < g_DemoEvents.Length; index++) {
		char entry[256];
		g_DemoEvents.GetString(index, entry, sizeof(entry));
		if (StrContains(entry, text) != -1) {
			return true;
		}
	}
	return false;
}

bool SharedLogContains(const char[] text) {
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "logs/etf2l_%s.log", date);
	File file = OpenFile(path, "r");
	if (file == null) {
		return false;
	}
	char line[512];
	bool found = false;
	while (!found && file.ReadLine(line, sizeof(line))) {
		found = StrContains(line, text) != -1;
	}
	delete file;
	return found;
}

void EnableDebugLog() {
	Runner.Command("sm_etf2l_log_level debug");
}

int ConnectAdmin(const char[] name, int flags) {
	int client = Runner.ConnectClient(name);
	SetUserFlagBits(client, flags);
	return client;
}

int ConnectPlayer(const char[] name, int team) {
	int client = Runner.ConnectClient(name);
	Runner.SetClientTeam(client, team);
	return client;
}
