/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of manual and foreign recordings with the upload hint, and of the
 * status and the command line.
 */

// ------------------------------------------------------ manual recordings

public void Test_AdminStartsAManualRecording() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	char path[PLATFORM_MAX_PATH];
	Assert.Equal(RecordingKind(path, sizeof(path)), ETF2LSourceTVKind_Manual);
	Assert.StrEqual(path, MANUAL_DEMO);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Recording started at ");
}

public void Test_PlayerCannotStartARecording() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_record start");
	Runner.Frames(2);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.ClientReceived(player, RunnerMessage_Any, "You need to be admin to start recording demos manually");
}

public void Test_AdminOverrideGrantsTheCommands() {
	ConnectSourceTV();
	AddCommandOverride("sm_etf2l_sourcetv_admin", Override_Command, ADMFLAG_KICK);
	int kicker = Runner.ConnectClient("kicker", PLAYER_STEAMID);
	SetUserFlagBits(kicker, ADMFLAG_KICK);
	Runner.ClientCommand(kicker, "sm_record start");
	Runner.Frames(2);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_Manual);
}

public void Test_StoppedManualRecordingGivesItsStarterTheUploadHint() {
	ConnectSourceTV();
	RouteUploadSuccess();
	int admin = ConnectAdmin();
	int other = ConnectAdmin("other", "STEAM_0:1:1003");
	Runner.ClientCommand(admin, "sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.ClientCommand(admin, "sm_record stop");
	Runner.Seconds(UPLOAD_SECONDS);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Upload " ... MANUAL_DEMO ... " with !record upload");
	Assert.False(Runner.ClientReceived(other, RunnerMessage_Chat, "with !record upload"), "only the starter");
	Assert.Equal(UploadRequests(), 0, "a manual recording is not uploaded on its own");
}

public void Test_UploadHintGoesToTheAdminsWhenTheStarterLeft() {
	ConnectSourceTV();
	int starter = ConnectAdmin();
	int other = ConnectAdmin("other", "STEAM_0:1:1003");
	Runner.ClientCommand(starter, "sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.Disconnect(starter);
	ETF2LSourceTV_StopRecording();
	Assert.ClientReceived(other, RunnerMessage_Chat, "Upload " ... MANUAL_DEMO ... " with !record upload");
}

public void Test_UploadHintAfterAMapChangeGoesToTheReturningStarter() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.ChangeMap(OTHER_MAP);
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None, "the map change ended it");
	ConnectAdmin("other", "STEAM_0:1:1003");
	int returned = ConnectAdmin();
	Assert.ClientReceived(returned, RunnerMessage_Chat, "Upload " ... MANUAL_DEMO ... " with !record upload");
}

public void Test_UploadHintAfterAMapChangeGoesToTheAdminsAfterAMinute() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.ChangeMap(OTHER_MAP);
	int other = ConnectAdmin("other", "STEAM_0:1:1003");
	Assert.False(Runner.ClientReceived(other, RunnerMessage_Chat, "with !record upload"), "waits for the starter");
	Runner.Seconds(60.5);
	Assert.ClientReceived(other, RunnerMessage_Chat, "Upload " ... MANUAL_DEMO ... " with !record upload");
}

public void Test_UploadHintOfTheConsoleGoesToTheFirstAdminJoining() {
	ConnectSourceTV();
	Runner.Command("sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.ChangeMap(OTHER_MAP);
	int player = ConnectPlayer();
	int admin = ConnectAdmin();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Upload " ... MANUAL_DEMO ... " with !record upload");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Chat, "with !record upload"));
}

public void Test_UploadHintHeldForTheNextMapEndsWithIt() {
	ConnectSourceTV();
	Runner.Command("sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.ChangeMap(OTHER_MAP);
	Runner.ChangeMap(THIRD_MAP);
	int admin = ConnectAdmin();
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "with !record upload"), "the hint ended");
}

public void Test_StopRefusesAMatchRecording() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	StartMatchRecording();
	Runner.ClientCommand(admin, "sm_record stop");
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_Match);
	Assert.ClientReceived(admin, RunnerMessage_Any, "A match is being recorded, the recording stops with the match");
}

public void Test_StartRefusesASecondRecording() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.ClientCommand(admin, "sm_record start");
	Assert.ClientReceived(admin, RunnerMessage_Any, "Already recording " ... MANUAL_DEMO);
}

public void Test_StopWithoutARecordingSaysSo() {
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record stop");
	Assert.ClientReceived(admin, RunnerMessage_Any, "Nothing is being recorded");
}

public void Test_ManualRecordingCountsTheRoundsWon() {
	ConnectSourceTV();
	Runner.Command("sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	FireRoundWin();
	FireRoundWin();
	char path[PLATFORM_MAX_PATH];
	float seconds;
	int rounds;
	bool stopping;
	ETF2LSourceTV_GetRecording(path, sizeof(path), seconds, rounds, stopping);
	Assert.Equal(rounds, 2);
}

// ------------------------------------------------------ foreign recordings

public void Test_ForeignRecordingIsNotedAndAnnounced() {
	int player = ConnectPlayer();
	Runner.Command("tv_record foreign");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	char foreign[PLATFORM_MAX_PATH];
	Assert.True(ETF2LSourceTV_GetForeignDemo(foreign, sizeof(foreign)));
	Assert.StrEqual(foreign, "foreign.dem");
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None, "not the plugin's own");
	Assert.ClientReceived(player, RunnerMessage_Chat, "Recording started at ");
}

public void Test_ForeignRecordingNameShowsAsWritten() {
	int player = ConnectPlayer();
	Runner.Command("tv_record \"{admin}x:smile:\"");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.Command("tv_stoprecord");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Assert.ClientReceived(player, RunnerMessage_Chat, "Recording stopped: {admin}x:smile:.dem (0.0 MB)");
}

public void Test_OwnRecordingEndsAForeignOne() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	Runner.Command("tv_record foreign");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	StartMatchRecording();
	char foreign[PLATFORM_MAX_PATH];
	Assert.False(ETF2LSourceTV_GetForeignDemo(foreign, sizeof(foreign)));
	Assert.ClientReceived(player, RunnerMessage_Chat, "Recording stopped: foreign.dem (0.0 MB)");
}

public void Test_TvStopRecordEndsAForeignRecording() {
	int player = ConnectPlayer();
	Runner.Command("tv_record foreign");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.Command("tv_stoprecord");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	char foreign[PLATFORM_MAX_PATH];
	Assert.False(ETF2LSourceTV_GetForeignDemo(foreign, sizeof(foreign)));
	Assert.ClientReceived(player, RunnerMessage_Chat, "Recording stopped: foreign.dem (0.0 MB)");
}

public void Test_MapChangeEndsAForeignRecording() {
	Runner.Command("tv_record foreign");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.ChangeMap(OTHER_MAP);
	char foreign[PLATFORM_MAX_PATH];
	Assert.False(ETF2LSourceTV_GetForeignDemo(foreign, sizeof(foreign)));
}

public void Test_TvStopRecordDoesNotStopAMatchRecording() {
	ConnectSourceTV();
	StartMatchRecording();
	Runner.Command("tv_stoprecord");
	Assert.ConsoleContains("A match is being recorded, the recording stops with the match");
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_Match);
}

public void Test_TvStopRecordDuringAManualRecordingPointsToRecordStop() {
	ConnectSourceTV();
	Runner.Command("sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.Command("tv_stoprecord");
	Assert.ConsoleContains("A manual recording is running, stop it with sm_etf2l_sourcetv stop");
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_Manual);
}

// ----------------------------------------------------------------- status

public void Test_StatusIsForEveryone() {
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_record status");
	Assert.ClientReceived(player, RunnerMessage_Any, "Not recording");
}

public void Test_StatusShowsTheRecording() {
	ConnectSourceTV();
	StartMatchRecording();
	g_RoundsPlayed = 2;
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record status");
	Assert.StrContains(output, "Recording match demo " ... MATCH_DEMO);
	Assert.StrContains(output, "0.0 MB, started ");
	Assert.StrContains(output, "2 rounds");
}

public void Test_StatusShowsTheManualRecording() {
	ConnectSourceTV();
	Runner.Command("sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record status");
	Assert.StrContains(output, "Recording manual demo " ... MANUAL_DEMO);
	Assert.StrContains(output, "0.0 MB, started ");
	Assert.StrContains(output, "0 rounds");
}

public void Test_StatusShowsTheStopDelay() {
	ConnectSourceTV();
	StartMatchRecording();
	FireMatchEnd(false);
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record status");
	Assert.StrContains(output, "The match is over, the recording stops in a moment");
}

public void Test_StatusShowsTheLastDemoWithItsUpload() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_compress", "0");
	RecordAndUploadMatch();
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record status");
	Assert.StrContains(output, "Last demo: " ... MATCH_DEMO ... ", uploaded to " ... DEMO_URL);
}

public void Test_StatusShowsTheForeignRecording() {
	Runner.Command("tv_record foreign");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record status");
	Assert.StrContains(output, "Not recording (foreign recording: foreign.dem)");
}

public void Test_ServerConsoleWithoutACommandGetsTheStatus() {
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_sourcetv");
	Assert.StrContains(output, "[ETF2L|SourceTV] Not recording");
}

public void Test_WrongCommandLineIsAnsweredWithTheHelp() {
	char output[4096];
	Runner.CommandOutput(output, sizeof(output), "sm_record nonsense");
	Assert.StrContains(output, "setnotuploaded");
}

public void Test_HelpListsEveryCommand() {
	char output[4096];
	Runner.CommandOutput(output, sizeof(output), "sm_record --help");
	static const char commands[][] = {"status", "start", "stop", "list", "upload", "setuploaded", "setnotuploaded",
	                                  "mapchange"};
	for (int i = 0; i < sizeof(commands); i++) {
		Assert.StrContains(output, commands[i]);
	}
}

public void Test_UnknownMapChangeActionIsAnsweredWithTheHelp() {
	char output[4096];
	Runner.CommandOutput(output, sizeof(output), "sm_record mapchange later");
	Assert.StrContains(output, "later");
	Assert.StrContains(output, "cancel");
}

static any Mock_ReplyToChat(RunnerCall call) {
	return SM_REPLY_TO_CHAT;
}

// A chat trigger such as !record runs the command with its replies to chat.
public void Test_ChatAnswersHaveThePrefixInFront() {
	int player = ConnectPlayer();
	Runner.MockNative("GetCmdReplySource", Mock_ReplyToChat);
	Runner.ClientCommand(player, "sm_record status");
	Runner.ClientCommand(player, "sm_record start");
	Assert.ClientReceived(player, RunnerMessage_Chat, "[ETF2L|SourceTV] Not recording");
	Assert.ClientReceived(player, RunnerMessage_Chat,
	                      "[ETF2L|SourceTV] You need to be admin to start recording demos manually");
}
