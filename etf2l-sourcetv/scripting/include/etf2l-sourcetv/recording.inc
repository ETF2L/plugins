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

Recording g_Recording;
Handle g_StopTimer = null;

// The demo of a tv_record seen from outside the plugin, noted only; its
// path as the demo list writes it (NormalizeDemoPath).
char g_ForeignDemo[PLATFORM_MAX_PATH];
// Tells a confirmation timer whether its recording is still the current one.
int g_RecordingSerial = 0;

// The demo of the last finished recording, as it was recorded.
static char s_LastDemo[PLATFORM_MAX_PATH];

/**
 * Takes over tv_record and tv_stoprecord and counts round wins.
 */
void Recording_Init() {
	RegServerCmd("tv_record", Command_TvRecord);
	RegServerCmd("tv_stoprecord", Command_TvStopRecord);
	HookEvent("teamplay_round_win", Event_RoundWin);
}

/**
 * Finishes, without an upload, a match recording that outlived its map.
 */
void Recording_OnMapStart() {
	// ETF2LTournament_OnEnd or ETF2LTournament_OnReset always comes at the map
	// end; a match recording left over means the forward never arrived.
	if (g_Recording.kind == ETF2LSourceTVKind_Match) {
		char shownDemo[SHOWN_PATH_LENGTH];
		ETF2L_Escape(g_Recording.path, shownDemo, sizeof(shownDemo));
		ETF2L_LogError("Match recording %s outlived the map without a match end, not uploading it", shownDemo);
		Recording_Finish(false);
	}
}

/**
 * A recording whose match is over is finished and uploaded; a manual one is
 * finished and its upload hint held for the next map (hint.inc). A running
 * match recording is finished by ETF2LTournament_OnEnd or
 * ETF2LTournament_OnReset, which etf2l-tournament-state calls at the map
 * end. A foreign recording ends here too: the engine stops SourceTV's demo
 * at every level change (CHLTVServer::Changelevel).
 */
void Recording_OnMapEnd() {
	// TIMER_FLAG_NO_MAPCHANGE kills it.
	g_StopTimer = null;
	if (g_ForeignDemo[0] != '\0') {
		AnnounceForeignStop();
	}

	if (g_Recording.isStopping) {
		Recording_Finish(true, true);
		return;
	}
	if (g_Recording.kind == ETF2LSourceTVKind_Manual) {
		Recording_Finish(false, true);
	}
}

// -----------------------------------------------------------------------
// The match, as the plugin file passes on etf2l-tournament-state's forwards
// -----------------------------------------------------------------------

/**
 * The first round of a match starts its recording, after a manual one or one
 * whose match is over.
 */
void Recording_OnFirstRoundStart() {
	if (g_Recording.kind == ETF2LSourceTVKind_Manual) {
		Recording_Finish(false);
	}
	if (g_Recording.isStopping) {
		delete g_StopTimer;
		Recording_Finish(true);
	}
	Recording_Start(ETF2LSourceTVKind_Match, 0);
}

/**
 * A reset match's recording is kept with enough footage, else discarded. A
 * recording whose match ended at game over belongs to that match, not to
 * the next one being reset in its stop delay.
 */
void Recording_OnMatchReset() {
	if (g_Recording.kind != ETF2LSourceTVKind_Match || g_Recording.isStopping) {
		return;
	}

	float footage = GetEngineTime() - g_Recording.startEngineTime;
	float minFootage = g_CvarMinFootage.FloatValue;
	if (footage >= minFootage) {
		Recording_Finish(false);
		return;
	}

	char demo[PLATFORM_MAX_PATH];
	strcopy(demo, sizeof(demo), g_Recording.path);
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
	Waiting_WhenDemoIsFinal(demo, DeleteDiscardedDemo, 0);
	return Plugin_Stop;
}

static void DeleteDiscardedDemo(const char[] demo, any data) {
	if (!DeleteFile(demo)) {
		char shownDemo[SHOWN_PATH_LENGTH];
		ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
		ETF2L_LogError("Could not delete the demo %s of a reset match", shownDemo);
	}
}

/**
 * A match ended midgame is uploaded with enough rounds; at game over the
 * recording goes on for the stop delay and is uploaded.
 */
void Recording_OnMatchEnd(bool endedMidgame) {
	if (g_Recording.kind != ETF2LSourceTVKind_Match || g_Recording.isStopping) {
		return;
	}

	if (endedMidgame) {
		Recording_Finish(ETF2LTournament.GetRoundsPlayed() >= g_CvarMinRounds.IntValue);
		return;
	}

	g_Recording.isStopping = true;
	g_StopTimer = CreateTimer(g_CvarStopDelay.FloatValue, Timer_StopAfterGameOver, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_StopAfterGameOver(Handle timer) {
	g_StopTimer = null;
	Recording_Finish(true);
	return Plugin_Stop;
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast) {
	if (g_Recording.kind == ETF2LSourceTVKind_Manual) {
		g_Recording.manualRounds++;
	}
}

// -----------------------------------------------------------------------
// Starting and stopping
// -----------------------------------------------------------------------

/**
 * Starts a recording of the given kind; caller is the client who asked, 0
 * for the server, a match or another plugin. Announced once the demo file
 * exists, the admins and the log are told when it does not. Without the
 * SourceTV bot nothing is recorded and the admins and the log are told.
 */
void Recording_Start(ETF2LSourceTVKind kind, int caller) {
	if (!Recording_IsSourceTVActive()) {
		ETF2L_LogError("SourceTV is not active, nothing is recorded");
		Messages_PrintToAdmins("{error}", "SourceTV inactive");
		return;
	}

	int startTimestamp = GetTime();
	char path[PLATFORM_MAX_PATH];
	Demos_BuildPath(kind == ETF2LSourceTVKind_Match ? g_CvarFilename : g_CvarManualFilename, startTimestamp, path,
	                sizeof(path));
	Demos_CreateParentDirectories(path);

	StopEngineRecording();
	// Always with .dem: the engine adds it only to names without any extension.
	StrCat(path, sizeof(path), ".dem");
	OwnCommands_Run("tv_record", "\"%s\"", path);

	g_Recording.kind = kind;
	strcopy(g_Recording.path, sizeof(g_Recording.path), path);
	g_Recording.startTimestamp = startTimestamp;
	g_Recording.startEngineTime = GetEngineTime();
	g_Recording.manualRounds = 0;
	g_Recording.starterUserId = caller > 0 ? GetClientUserId(caller) : 0;
	g_Recording.starterAuth[0] = '\0';
	if (caller > 0) {
		GetClientAuthId(caller, AuthId_Steam2, g_Recording.starterAuth, sizeof(g_Recording.starterAuth));
	}
	g_Recording.isStopping = false;

	CreateTimer(RECORD_CHECK_SECONDS, Timer_ConfirmRecording, ++g_RecordingSerial, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_ConfirmRecording(Handle timer, int serial) {
	if (serial != g_RecordingSerial || g_Recording.kind == ETF2LSourceTVKind_None) {
		return Plugin_Stop;
	}

	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(g_Recording.path, shownDemo, sizeof(shownDemo));
	if (!FileExists(g_Recording.path)) {
		ETF2L_LogError("Recording %s did not start, see the tv_record output above", shownDemo);
		Messages_PrintToAdmins("{error}", "Recording failed");
		Messages_PrintDetailsToAdmins("tv_record %s did not create the demo, see the server console", shownDemo);
		ClearRecording();
		return Plugin_Stop;
	}

	char time[16];
	FormatTime(time, sizeof(time), "%H:%M:%S", g_Recording.startTimestamp);
	ETF2L_PrintToChatAll("{success}%t", "Recording started", time);
	ETF2L_LogInfo("Recording started: %s", shownDemo);
	return Plugin_Stop;
}

/**
 * Stops the recording, announces it and, as asked, queues its upload. A
 * manual recording's upload hint goes out through hint.inc; atMapEnd holds
 * it for the next map.
 */
void Recording_Finish(bool upload, bool atMapEnd = false) {
	if (g_Recording.kind == ETF2LSourceTVKind_None) {
		return;
	}

	Recording finished;
	finished = g_Recording;
	StopEngineRecording();
	AnnounceStopLater(finished.path, Recording_CurrentRounds());
	strcopy(s_LastDemo, sizeof(s_LastDemo), finished.path);
	ClearRecording();

	if (upload) {
		Uploads_Queue(finished.path, g_CvarUploadDelay.FloatValue, true);
	}
	if (finished.kind == ETF2LSourceTVKind_Manual) {
		Hint_ManualRecordingFinished(finished.path, finished.starterUserId, finished.starterAuth, atMapEnd);
	}
}

/**
 * Announced once tv_stoprecord ran and the file has its final size; rounds
 * is FOREIGN_ROUNDS for a foreign recording.
 */
static void AnnounceStopLater(const char[] demo, int rounds) {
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

/**
 * The demo of the last finished recording, or its compressed demo once only
 * that is left; false when none finished since the plugin loaded.
 */
bool Recording_GetLastDemo(char[] path, int maxlength) {
	if (s_LastDemo[0] == '\0') {
		path[0] = '\0';
		return false;
	}
	Demos_CurrentFile(s_LastDemo, path, maxlength);
	return true;
}

static void ClearRecording() {
	g_RecordingSerial++;
	Recording empty;
	g_Recording = empty;
}

static void StopEngineRecording() {
	OwnCommands_Run("tv_stoprecord", "");

	if (g_ForeignDemo[0] == '\0') {
		return;
	}
	AnnounceForeignStop();
}

/**
 * The rounds of the running recording: the match's, or those of a manual
 * one.
 */
int Recording_CurrentRounds() {
	if (g_Recording.kind == ETF2LSourceTVKind_Match) {
		return ETF2LTournament.GetRoundsPlayed();
	}
	return g_Recording.manualRounds;
}

/**
 * Whether the demo is being written, by the plugin's recording or by a
 * foreign one.
 */
bool Recording_IsRunning(const char[] demo) {
	if (g_ForeignDemo[0] != '\0' && StrEqual(demo, g_ForeignDemo)) {
		return true;
	}
	return g_Recording.kind != ETF2LSourceTVKind_None && StrEqual(demo, g_Recording.path);
}

/**
 * Whether SourceTV's bot is in game.
 */
bool Recording_IsSourceTVActive() {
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
	if (OwnCommands_Take("tv_record")) {
		return Plugin_Continue;
	}
	if (g_Recording.kind != ETF2LSourceTVKind_None || args < 1) {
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
	if (g_Recording.kind != ETF2LSourceTVKind_None || !FileExists(demo)) {
		return Plugin_Stop;
	}

	strcopy(g_ForeignDemo, sizeof(g_ForeignDemo), demo);
	char time[16];
	FormatTime(time, sizeof(time), "%H:%M:%S");
	ETF2L_PrintToChatAll("{success}%t", "Recording started", time);
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	ETF2L_LogInfo("Foreign recording started: %s", shownDemo);
	return Plugin_Stop;
}

public Action Command_TvStopRecord(int args) {
	if (OwnCommands_Take("tv_stoprecord")) {
		return Plugin_Continue;
	}

	if (g_Recording.kind == ETF2LSourceTVKind_Match) {
		ETF2L_PrintToServer("{warning}%t", "Match being recorded");
		return Plugin_Handled;
	}
	if (g_Recording.kind == ETF2LSourceTVKind_Manual) {
		ETF2L_PrintToServer("{muted}%t", "Use record stop");
		return Plugin_Handled;
	}
	if (g_ForeignDemo[0] != '\0') {
		AnnounceForeignStop();
	}
	return Plugin_Continue;
}

static void AnnounceForeignStop() {
	AnnounceStopLater(g_ForeignDemo, FOREIGN_ROUNDS);
	g_ForeignDemo[0] = '\0';
}
