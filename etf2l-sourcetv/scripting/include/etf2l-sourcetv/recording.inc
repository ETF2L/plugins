/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The recording the plugin makes, match or manual: starting and stopping it
 * with the engine's tv_record and tv_stoprecord, the match events of
 * etf2l-tournament-state that drive match recordings (its forwards, which the
 * plugin file passes on), and the tv_record and tv_stoprecord of others (a
 * foreign recording, only noted).
 */

#if defined _etf2l_sourcetv_recording_included
#endinput
#endif
#define _etf2l_sourcetv_recording_included

// tv_record runs from the command buffer, so whether it started a demo is
// checked this much later.
#define RECORD_CHECK_SECONDS 1.0
#define FOREIGN_ROUNDS -1

enum struct Recording {
	ETF2LSourceTVKind kind;
	char path[PLATFORM_MAX_PATH]; // relative to the game directory, with .dem
	int startTimestamp;           // GetTime
	float startEngineTime;
	int manualRounds;
	int starterUserId;    // 0 for the server console
	char starterAuth[32]; // empty for the server console
	bool isStopping;      // the match is over, the stop delay runs
}

Recording g_recording;
Handle g_hStopTimer = null;

// The demo of a tv_record seen from outside the plugin, noted only; its
// path as the demo list writes it (NormalizeDemoPath).
char g_sForeignDemo[PLATFORM_MAX_PATH];
// Tells a confirmation timer whether its recording is still the current one.
int g_iRecordingSerial = 0;

// The demo of the last finished recording, as it was recorded.
static char s_sLastDemo[PLATFORM_MAX_PATH];

void Recording_Init() {
	RegServerCmd("tv_record", Command_TvRecord);
	RegServerCmd("tv_stoprecord", Command_TvStopRecord);
	HookEvent("teamplay_round_win", Event_RoundWin);
}

void Recording_OnMapStart() {
	// ETF2LTournament_OnEnd or ETF2LTournament_OnReset always comes at the map
	// end; a match recording left over means the forward never arrived.
	if (g_recording.kind == ETF2LSourceTVKind_Match) {
		char shownDemo[SHOWN_PATH_LENGTH];
		ETF2L_Escape(g_recording.path, shownDemo, sizeof(shownDemo));
		ETF2L_LogError("Match recording %s outlived the map without a match end, not uploading it", shownDemo);
		FinishRecording(false);
	}
}

// A recording whose match is over is finished and uploaded; a manual one is
// finished and its upload hint held for the next map (hint.inc). A running
// match recording is finished by ETF2LTournament_OnEnd or
// ETF2LTournament_OnReset, which etf2l-tournament-state calls at the map
// end. A foreign recording ends here too: the engine stops SourceTV's demo
// at every level change (CHLTVServer::Changelevel).
void Recording_OnMapEnd() {
	// TIMER_FLAG_NO_MAPCHANGE kills it.
	g_hStopTimer = null;
	if (g_sForeignDemo[0] != '\0') {
		AnnounceForeignStop();
	}

	if (g_recording.isStopping) {
		FinishRecording(true, true);
		return;
	}
	if (g_recording.kind == ETF2LSourceTVKind_Manual) {
		FinishRecording(false, true);
	}
}

// -----------------------------------------------------------------------
// The match, as the plugin file passes on etf2l-tournament-state's forwards
// -----------------------------------------------------------------------

// The first round of a match starts its recording, after a manual one or one
// whose match is over.
void Recording_OnFirstRoundStart() {
	if (g_recording.kind == ETF2LSourceTVKind_Manual) {
		FinishRecording(false);
	}
	if (g_recording.isStopping) {
		delete g_hStopTimer;
		FinishRecording(true);
	}
	StartRecording(ETF2LSourceTVKind_Match, 0);
}

// A reset match's recording is kept with enough footage, else discarded. A
// recording whose match ended at game over belongs to that match, not to
// the next one being reset in its stop delay.
void Recording_OnMatchReset() {
	if (g_recording.kind != ETF2LSourceTVKind_Match || g_recording.isStopping) {
		return;
	}

	float footage = GetEngineTime() - g_recording.startEngineTime;
	float minFootage = g_cvarMinFootage.FloatValue;
	if (footage >= minFootage) {
		FinishRecording(false);
		return;
	}

	char demo[PLATFORM_MAX_PATH];
	strcopy(demo, sizeof(demo), g_recording.path);
	StopEngineRecording();
	ClearRecording();
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	ETF2L_PrintToChatAll("{warning}%t", "Recording discarded", shownDemo, RoundToFloor(minFootage));
	ETF2L_LogInfo("Match reset, discarding %s (%.0f seconds of footage)", shownDemo, footage);

	// Deleted once tv_stoprecord ran and closed it.
	DataPack pack = new DataPack();
	pack.WriteString(demo);
	CreateTimer(RECORD_CHECK_SECONDS, Timer_DeleteDiscardedDemo, pack, TIMER_DATA_HNDL_CLOSE);
}

// Once the demo is final (waiting.inc): a rewrite would bring it back.
public Action Timer_DeleteDiscardedDemo(Handle timer, DataPack pack) {
	pack.Reset();
	char demo[PLATFORM_MAX_PATH];
	pack.ReadString(demo, sizeof(demo));
	WhenDemoIsFinal(demo, DeleteDiscardedDemo, 0);
	return Plugin_Stop;
}

static void DeleteDiscardedDemo(const char[] demo, any data) {
	if (!DeleteFile(demo)) {
		char shownDemo[SHOWN_PATH_LENGTH];
		ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
		ETF2L_LogError("Could not delete the demo %s of a reset match", shownDemo);
	}
}

// A match ended midgame is uploaded with enough rounds; at game over the
// recording goes on for the stop delay and is uploaded.
void Recording_OnMatchEnd(bool endedMidgame) {
	if (g_recording.kind != ETF2LSourceTVKind_Match || g_recording.isStopping) {
		return;
	}

	if (endedMidgame) {
		FinishRecording(ETF2LTournament.GetRoundsPlayed() >= g_cvarMinRounds.IntValue);
		return;
	}

	g_recording.isStopping = true;
	g_hStopTimer = CreateTimer(g_cvarStopDelay.FloatValue, Timer_StopAfterGameOver, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_StopAfterGameOver(Handle timer) {
	g_hStopTimer = null;
	FinishRecording(true);
	return Plugin_Stop;
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast) {
	if (g_recording.kind == ETF2LSourceTVKind_Manual) {
		g_recording.manualRounds++;
	}
}

// -----------------------------------------------------------------------
// Starting and stopping
// -----------------------------------------------------------------------

// Starts a recording of the given kind; caller is the client who asked, 0
// for the server, a match or another plugin. Announced once the demo file
// exists, the admins and the log are told when it does not. Without the
// SourceTV bot nothing is recorded and the admins and the log are told.
void StartRecording(ETF2LSourceTVKind kind, int caller) {
	if (!IsSourceTVActive()) {
		ETF2L_LogError("SourceTV is not active, nothing is recorded");
		PrintToAdmins("{error}", "SourceTV inactive");
		return;
	}

	int startTimestamp = GetTime();
	char path[PLATFORM_MAX_PATH];
	BuildDemoPath(kind == ETF2LSourceTVKind_Match ? g_cvarFilename : g_cvarManualFilename, startTimestamp, path,
	              sizeof(path));
	CreateDirectories(path);

	StopEngineRecording();
	// Always with .dem: the engine adds it only to names without any extension.
	StrCat(path, sizeof(path), ".dem");
	RunOwnCommand("tv_record", "\"%s\"", path);

	g_recording.kind = kind;
	strcopy(g_recording.path, sizeof(g_recording.path), path);
	g_recording.startTimestamp = startTimestamp;
	g_recording.startEngineTime = GetEngineTime();
	g_recording.manualRounds = 0;
	g_recording.starterUserId = caller > 0 ? GetClientUserId(caller) : 0;
	g_recording.starterAuth[0] = '\0';
	if (caller > 0) {
		GetClientAuthId(caller, AuthId_Steam2, g_recording.starterAuth, sizeof(g_recording.starterAuth));
	}
	g_recording.isStopping = false;

	CreateTimer(RECORD_CHECK_SECONDS, Timer_ConfirmRecording, ++g_iRecordingSerial, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_ConfirmRecording(Handle timer, int serial) {
	if (serial != g_iRecordingSerial || g_recording.kind == ETF2LSourceTVKind_None) {
		return Plugin_Stop;
	}

	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(g_recording.path, shownDemo, sizeof(shownDemo));
	if (!FileExists(g_recording.path)) {
		ETF2L_LogError("Recording %s did not start, see the tv_record output above", shownDemo);
		PrintToAdmins("{error}", "Recording failed");
		PrintDetailsToAdmins("tv_record %s did not create the demo, see the server console", shownDemo);
		ClearRecording();
		return Plugin_Stop;
	}

	char time[16];
	FormatTime(time, sizeof(time), "%H:%M:%S", g_recording.startTimestamp);
	ETF2L_PrintToChatAll("{success}%t", "Recording started", time);
	ETF2L_LogInfo("Recording started: %s", shownDemo);
	return Plugin_Stop;
}

// Stops the recording, announces it and, as asked, queues its upload. A
// manual recording's upload hint goes out through hint.inc; atMapEnd holds
// it for the next map.
void FinishRecording(bool upload, bool atMapEnd = false) {
	if (g_recording.kind == ETF2LSourceTVKind_None) {
		return;
	}

	Recording finished;
	finished = g_recording;
	StopEngineRecording();
	AnnounceStopLater(finished.path, CurrentRounds());
	strcopy(s_sLastDemo, sizeof(s_sLastDemo), finished.path);
	ClearRecording();

	if (upload) {
		QueueUpload(finished.path, g_cvarUploadDelay.FloatValue, true);
	}
	if (finished.kind == ETF2LSourceTVKind_Manual) {
		Hint_ManualRecordingFinished(finished.path, finished.starterUserId, finished.starterAuth, atMapEnd);
	}
}

// Announced once tv_stoprecord ran and the file has its final size; rounds
// is FOREIGN_ROUNDS for a foreign recording.
void AnnounceStopLater(const char[] demo, int rounds) {
	DataPack pack = new DataPack();
	pack.WriteString(demo);
	pack.WriteCell(rounds);
	CreateTimer(RECORD_CHECK_SECONDS, Timer_AnnounceStop, pack, TIMER_DATA_HNDL_CLOSE);
}

public Action Timer_AnnounceStop(Handle timer, DataPack pack) {
	pack.Reset();
	char demo[PLATFORM_MAX_PATH];
	pack.ReadString(demo, sizeof(demo));
	int rounds = pack.ReadCell();

	char size[32];
	FormatFileSize(FileSize(demo), size, sizeof(size));
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	if (rounds == FOREIGN_ROUNDS) {
		ETF2L_PrintToChatAll("%t", "Foreign recording stopped", shownDemo, size);
		ETF2L_LogInfo("Foreign recording stopped: %s (%s)", shownDemo, size);
		return Plugin_Stop;
	}
	ETF2L_PrintToChatAll("%t", "Recording stopped", shownDemo, rounds, size);
	ETF2L_LogInfo("Recording stopped: %s (%d rounds, %s)", shownDemo, rounds, size);
	return Plugin_Stop;
}

// The demo of the last finished recording, or its compressed demo once only
// that is left; false when none finished since the plugin loaded.
bool GetLastDemo(char[] path, int maxlen) {
	if (s_sLastDemo[0] == '\0') {
		path[0] = '\0';
		return false;
	}
	CurrentDemoFile(s_sLastDemo, path, maxlen);
	return true;
}

void ClearRecording() {
	g_iRecordingSerial++;
	Recording empty;
	g_recording = empty;
}

void StopEngineRecording() {
	RunOwnCommand("tv_stoprecord", "");

	if (g_sForeignDemo[0] == '\0') {
		return;
	}
	AnnounceForeignStop();
}

int CurrentRounds() {
	if (g_recording.kind == ETF2LSourceTVKind_Match) {
		return ETF2LTournament.GetRoundsPlayed();
	}
	return g_recording.manualRounds;
}

// Whether the demo is being written, by the plugin's recording or by a
// foreign one.
bool IsRecording(const char[] demo) {
	if (g_sForeignDemo[0] != '\0' && StrEqual(demo, g_sForeignDemo)) {
		return true;
	}
	return g_recording.kind != ETF2LSourceTVKind_None && StrEqual(demo, g_recording.path);
}

bool IsSourceTVActive() {
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client) && IsClientSourceTV(client)) {
			return true;
		}
	}
	return false;
}

// -----------------------------------------------------------------------
// Foreign tv_record and tv_stoprecord
// -----------------------------------------------------------------------

public Action Command_TvRecord(int args) {
	if (TakeOwnCommand("tv_record")) {
		return Plugin_Continue;
	}
	if (g_recording.kind != ETF2LSourceTVKind_None || args < 1) {
		return Plugin_Continue;
	}

	char demo[PLATFORM_MAX_PATH];
	GetCmdArg(1, demo, sizeof(demo));
	NormalizeDemoPath(demo, sizeof(demo));
	AddDemoExtensionLikeEngine(demo, sizeof(demo));

	DataPack pack = new DataPack();
	pack.WriteString(demo);
	CreateTimer(RECORD_CHECK_SECONDS, Timer_CheckForeignStart, pack, TIMER_FLAG_NO_MAPCHANGE | TIMER_DATA_HNDL_CLOSE);
	return Plugin_Continue;
}

public Action Timer_CheckForeignStart(Handle timer, DataPack pack) {
	pack.Reset();
	char demo[PLATFORM_MAX_PATH];
	pack.ReadString(demo, sizeof(demo));
	if (g_recording.kind != ETF2LSourceTVKind_None || !FileExists(demo)) {
		return Plugin_Stop;
	}

	strcopy(g_sForeignDemo, sizeof(g_sForeignDemo), demo);
	char time[16];
	FormatTime(time, sizeof(time), "%H:%M:%S");
	ETF2L_PrintToChatAll("{success}%t", "Recording started", time);
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	ETF2L_LogInfo("Foreign recording started: %s", shownDemo);
	return Plugin_Stop;
}

public Action Command_TvStopRecord(int args) {
	if (TakeOwnCommand("tv_stoprecord")) {
		return Plugin_Continue;
	}

	if (g_recording.kind == ETF2LSourceTVKind_Match) {
		ETF2L_PrintToServer("{warning}%t", "Match being recorded");
		return Plugin_Handled;
	}
	if (g_recording.kind == ETF2LSourceTVKind_Manual) {
		ETF2L_PrintToServer("{muted}%t", "Use record stop");
		return Plugin_Handled;
	}
	if (g_sForeignDemo[0] != '\0') {
		AnnounceForeignStop();
	}
	return Plugin_Continue;
}

void AnnounceForeignStop() {
	AnnounceStopLater(g_sForeignDemo, FOREIGN_ROUNDS);
	g_sForeignDemo[0] = '\0';
}
