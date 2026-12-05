/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of match recordings at the forwards of etf2l-tournament-state (game over,
 * midgame end, reset, map change) and of the demo file names and the record
 * path cvars.
 */

// ------------------------------------------------------- match recordings

public void Test_FirstRoundStartsAMatchRecording() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	Assert.StrEqual(g_LastTvRecord, MATCH_DEMO);
	char path[PLATFORM_MAX_PATH];
	Assert.Equal(RecordingKind(path, sizeof(path)), ETF2LSourceTVKind_Match);
	Assert.StrEqual(path, MATCH_DEMO);
	Assert.ClientReceived(player, RunnerMessage_Chat, "[ETF2L|SourceTV] Recording started at ");
}

public void Test_StopRecordRunsBeforeEveryRecording() {
	ConnectSourceTV();
	StartMatchRecording();
	Assert.StrEqual(g_TvCommands, "stop|record " ... MATCH_DEMO ... "|");
}

public void Test_NothingIsRecordedWithoutSourceTV() {
	int admin = ConnectAdmin();
	StartMatchRecording();
	Assert.StrEqual(g_TvCommands, "", "no tv_record ran");
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "SourceTV is not active, nothing is recorded");
}

public void Test_RecordingWithoutItsFileIsReportedToTheAdmins() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	int player = ConnectPlayer();
	g_CreateDemoFiles = false;
	StartMatchRecording();
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Unable to start recording, see console for details");
	Assert.ClientReceived(admin, RunnerMessage_Console, "did not create the demo");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Chat, "Unable to start recording"),
	             "only admins are told");
}

public void Test_GameOverStopsTheRecordingAfterTheStopDelay() {
	ConnectSourceTV();
	StartMatchRecording();
	FireMatchEnd(false);
	char path[PLATFORM_MAX_PATH];
	float seconds;
	int rounds;
	bool stopping;
	Assert.Equal(ETF2LSourceTV_GetRecording(path, sizeof(path), seconds, rounds, stopping), ETF2LSourceTVKind_Match);
	Assert.True(stopping, "the recording is stopping");
	Runner.Seconds(4.9);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_Match, "still recording within the stop delay");
	Runner.Seconds(0.2);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.StrContains(g_TvCommands, MATCH_DEMO ... "|stop|");
}

public void Test_StopIsAnnouncedWithRoundsAndSize() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	g_RoundsPlayed = 3;
	FireMatchEnd(true);
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Assert.ClientReceived(player, RunnerMessage_Chat, "Recording stopped: " ... MATCH_DEMO ... " (3 rounds, 0.0 MB)");
}

public void Test_GameOverUploadsTheDemo() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	RouteUploadSuccess();
	RecordAndUploadMatch();
	Assert.Equal(UploadRequests(), 1);
	Assert.ClientReceived(player, RunnerMessage_Chat, "Uploading demo match-cp_badlands.dem");
	Assert.ClientReceived(player, RunnerMessage_Chat, "Demo uploaded: " ... DEMO_URL);
}

public void Test_MidgameEndWithEnoughRoundsUploadsAtOnce() {
	ConnectSourceTV();
	RouteUploadSuccess();
	StartMatchRecording();
	g_RoundsPlayed = 1;
	FireMatchEnd(true);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None, "stopped at once");
	Runner.Seconds(UPLOAD_SECONDS);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_MidgameEndWithTooFewRoundsIsNotUploaded() {
	ConnectSourceTV();
	RouteUploadSuccess();
	StartMatchRecording();
	SetCvar("sm_etf2l_sourcetv_min_rounds", "3");
	g_RoundsPlayed = 2;
	FireMatchEnd(true);
	Runner.Seconds(GAME_OVER_UPLOAD_SECONDS);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.Equal(UploadRequests(), 0);
	Assert.True(FileExists(MATCH_DEMO), "the demo is kept");
}

public void Test_ResetWithLittleFootageDeletesTheDemo() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	Runner.Seconds(10.0);
	FireMatchReset();
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.ClientReceived(player, RunnerMessage_Chat,
	                      "The match was reset, discarded " ... MATCH_DEMO ... " (under 60 seconds)");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Assert.False(FileExists(MATCH_DEMO), "the demo is deleted");
}

// A reset comes within a minute of the match's start, so a demo has enough
// footage to be kept only below the default of sm_etf2l_sourcetv_min_footage.
public void Test_ResetWithEnoughFootageKeepsTheDemoWithoutUpload() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_min_footage", "5");
	StartMatchRecording();
	Runner.Seconds(5.0);
	FireMatchReset();
	Runner.Seconds(UPLOAD_SECONDS);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.True(FileExists(MATCH_DEMO), "six seconds are enough");
	Assert.Equal(UploadRequests(), 0);
}

public void Test_ResetOfTheNextMatchInTheStopDelayKeepsTheUpload() {
	ConnectSourceTV();
	RouteUploadSuccess();
	StartMatchRecording();
	Runner.Seconds(60.0);
	FireMatchEnd(false);
	FireMatchStart();
	FireMatchReset();
	Runner.Seconds(GAME_OVER_UPLOAD_SECONDS);
	Assert.Equal(UploadRequests(), 1, "the ended match is uploaded");
}

public void Test_MatchEndedMidgameByAMapChangeIsUploaded() {
	ConnectSourceTV();
	RouteUploadSuccess();
	g_RoundsPlayed = 1;
	StartMatchRecording();
	Runner.ChangeMap(OTHER_MAP);
	Runner.Seconds(UPLOAD_SECONDS);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_MatchRecordingWithoutMatchEndAtMapEndIsNotUploaded() {
	ConnectSourceTV();
	RouteUploadSuccess();
	StartMatchRecording();
	Runner.ChangeMap(OTHER_MAP);
	Runner.Seconds(UPLOAD_SECONDS);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.Equal(UploadRequests(), 0);
	char last[PLATFORM_MAX_PATH];
	Assert.True(ETF2LSourceTV_GetLastDemo(last, sizeof(last)));
	Assert.StrEqual(last, MATCH_DEMO);
}

public void Test_FirstRoundEndsAManualRecording() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	StartMatchRecording();
	char path[PLATFORM_MAX_PATH];
	Assert.Equal(RecordingKind(path, sizeof(path)), ETF2LSourceTVKind_Match);
	Assert.StrEqual(path, MATCH_DEMO);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Upload " ... MANUAL_DEMO ... " with !record upload");
}

public void Test_NewMatchDuringTheStopDelayUploadsTheEndedOneAfterIt() {
	ConnectSourceTV();
	RouteUploadSuccess();
	StartMatchRecording();
	FireMatchEnd(false);
	Runner.Seconds(1.0);
	FireMatchStart();
	FireFirstRoundStart();
	Runner.Seconds(UPLOAD_SECONDS);
	Assert.Equal(UploadRequests(), 0, "not during the new match");
	Assert.True(ETF2LSourceTV_IsUploading(), "the upload stays queued");
	char path[PLATFORM_MAX_PATH];
	Assert.Equal(RecordingKind(path, sizeof(path)), ETF2LSourceTVKind_Match);
	Assert.StrEqual(path, "demos/match-cp_badlands-2.dem", "the new match has a recording of its own");
	FireMatchEnd(false);
	Runner.Seconds(1.0);
	Assert.Equal(UploadRequests(), 1, "the ended match is uploaded once the new one is over");
}

// ------------------------------------------------------- demo file names

public void Test_DefaultFileNameHasTheDateAndTheMap() {
	ConnectSourceTV();
	FindConVar("sm_etf2l_sourcetv_filename").RestoreDefault();
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	StartMatchRecording();
	char prefix[64];
	FormatEx(prefix, sizeof(prefix), "demos/match-%s-", date);
	Assert.Equal(StrContains(g_LastTvRecord, prefix), 0, "%s starts with %s", g_LastTvRecord, prefix);
	Assert.StrContains(g_LastTvRecord, "-cp_badlands.dem");
	Assert.Equal(strlen(g_LastTvRecord), strlen("demos/match-20261130-120000-cp_badlands.dem"));
}

public void Test_TeamNamesAreCleanedForFileNames() {
	ConnectSourceTV();
	SetCvar("sm_etf2l_sourcetv_filename", "#red-vs-#blue");
	SetCvar("mp_tournament_redteamname", "Eight Bit Heroes");
	SetCvar("mp_tournament_blueteamname", "..::Crit Happens::..");
	StartMatchRecording();
	Assert.StrEqual(g_LastTvRecord, "demos/eight_bit_heroes-vs-crit_happens.dem");
}

public void Test_EmptyTeamNameBecomesTheTeamColor() {
	ConnectSourceTV();
	SetCvar("sm_etf2l_sourcetv_filename", "#red-vs-#blu");
	SetCvar("mp_tournament_redteamname", "   ");
	SetCvar("mp_tournament_blueteamname", "!!!");
	StartMatchRecording();
	Assert.StrEqual(g_LastTvRecord, "demos/red-vs-blu.dem");
}

public void Test_ExistingDemoNameGetsANumber() {
	ConnectSourceTV();
	WriteDemo(MATCH_DEMO);
	StartMatchRecording();
	Assert.StrEqual(g_LastTvRecord, "demos/match-cp_badlands-2.dem");
}

public void Test_CompressedDemoOfTheNameCountsAsExisting() {
	ConnectSourceTV();
	WriteDemo(MATCH_DEMO ... ".zst");
	StartMatchRecording();
	Assert.StrEqual(g_LastTvRecord, "demos/match-cp_badlands-2.dem");
}

public void Test_PathPlaceholdersMakeTheirDirectories() {
	ConnectSourceTV();
	SetCvar("sm_etf2l_sourcetv_path", "demos/#map");
	StartMatchRecording();
	Assert.StrEqual(g_LastTvRecord, "demos/cp_badlands/match-cp_badlands.dem");
	Assert.True(DirExists("demos/cp_badlands"));
}

public void Test_RecordedDemoHasThePathTheListGivesIt() {
	ConnectSourceTV();
	SetCvar("sm_etf2l_sourcetv_path", ".//demos/");
	StartMatchRecording();
	Assert.StrEqual(g_LastTvRecord, MATCH_DEMO);
	ArrayList demos = ETF2LSourceTV_ListDemos();
	ETF2LSourceTVDemo listed;
	demos.GetArray(0, listed);
	delete demos;
	Assert.StrEqual(listed.path, MATCH_DEMO);
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState(listed.path, url, sizeof(url)), ETF2LSourceTVDemo_Recording);
}

public void Test_PathWithAPlaceholderInItsFirstDirectoryIsRefused() {
	SetCvar("sm_etf2l_sourcetv_path", "#map/demos");
	char value[64];
	FindConVar("sm_etf2l_sourcetv_path").GetString(value, sizeof(value));
	Assert.StrEqual(value, "demos");
	Assert.ConsoleContains(
		"sm_etf2l_sourcetv_path must not have a placeholder in its first directory, keeping \"demos\"");
}

public void Test_PathWithAQuoteIsRefused() {
	SetCvar("sm_etf2l_sourcetv_path", "demos\"x");
	char value[64];
	FindConVar("sm_etf2l_sourcetv_path").GetString(value, sizeof(value));
	Assert.StrEqual(value, "demos");
	Assert.ConsoleContains(
		"sm_etf2l_sourcetv_path must not contain quotes, semicolons or control characters, keeping \"demos\"");
}

public void Test_PathWithASemicolonIsRefused() {
	SetCvar("sm_etf2l_sourcetv_path", "demos;quit");
	char value[64];
	FindConVar("sm_etf2l_sourcetv_path").GetString(value, sizeof(value));
	Assert.StrEqual(value, "demos");
}

public void Test_RefusedPathKeepsAValueShownAsWritten() {
	SetCvar("sm_etf2l_sourcetv_path", "{admin}x:smile:");
	SetCvar("sm_etf2l_sourcetv_path", "demos;quit");
	Assert.ConsoleContains("control characters, keeping \"{admin}x:smile:\"");
}

public void Test_FileNameTemplateWithASlashIsRefused() {
	SetCvar("sm_etf2l_sourcetv_manual_filename", "x/manual");
	char value[64];
	FindConVar("sm_etf2l_sourcetv_manual_filename").GetString(value, sizeof(value));
	Assert.StrEqual(value, "manual-#map");
}

public void Test_InvalidPathFromBeforeTheStartIsRestored() {
	char value[64];
	FindConVar("sm_etf2l_sourcetv_path").GetString(value, sizeof(value));
	Assert.StrEqual(value, "demos");
}
