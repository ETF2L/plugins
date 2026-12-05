/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the command: status, rigdebug and replay, with their access.
 */

// --------------------------------------------------------------- commands

public void Test_StatusNeedsTheGenericFlag() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "You may not see the director's status.");
}

public void Test_StatusOverrideReplacesTheGenericFlag() {
	AddCommandOverride("sm_etf2l_director_admin", Override_Command, ADMFLAG_CUSTOM1);
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_CUSTOM1);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "SourceTV is not active.");
}

public void Test_StatusTellsWhenSourceTVIsInactive() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "SourceTV is not active.");
}

public void Test_StatusIsTheDefault() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "SourceTV is not active.");
}

public void Test_StatusShowsTheDirector() {
	StartSourceTV();
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any,
	                      PREFIX ... "enabled=1 delay=1.0s lead=2.0s shot_length=4.0-10.0s server_tick=");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "recording=- timeline_log=0");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "demo_events=0 queued_broadcasts=0 tail_until=0");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Camera rigs: causal (no stvcameras)");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Director steps this map: 0");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Timeline facts=0");
}

public void Test_StatusShowsTheRecording() {
	StartSourceTV();
	StartRecording("demos/match.dem");
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "recording=demos/match.dem timeline_log=1");
}

public void Test_StatusShowsTheCodesOfTheDemoNameAsText() {
	StartSourceTV();
	StartRecording("demos/{red}:star:.dem");
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "recording=demos/{red}:star:.dem timeline_log=1");
}

public void Test_StatusShowsTheCausalRigsWhenTheCvarIsOff() {
	Runner.Command("sm_etf2l_director_planned_rigs 0");
	StartSourceTV();
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Camera rigs: causal (cvar off)");
}

public void Test_StatusShowsTheShotOnAir() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.6);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	char expected[96];
	FormatEx(expected, sizeof(expected), PREFIX ... "Current shot: chase target=%d camera=-1 reason=fight score=42",
	         kaiser);
	Assert.ClientReceived(kaiser, RunnerMessage_Any, expected);
}

public void Test_StatusTellsWhenNoShotIsOnAir() {
	StartSourceTV();
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Current shot: none");
}

public void Test_StatusListsThePointsAndCameras() {
	int owners[2] = {TEAM_RED, TEAM_BLUE};
	AddObjectiveResource(owners, 2);
	AddControlPointEntity("cp_mid", 1);
	float origin[3] = {100.0, 200.0, 300.0};
	float angles[3] = {10.0, 90.0, 0.0};
	AddObserverPoint(origin, angles, 70.0, true, false, "cp_mid");
	Runner.ChangeMap("cp_badlands");
	StartSourceTV();
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any,
	                      PREFIX ... "Point 1 at 1000 0 64 owner=3 locked=0 camera_with_sight=-1");
	Assert.ClientReceived(kaiser, RunnerMessage_Any,
	                      PREFIX ... "Camera 0 at 100 200 300 angles 10 90 fov 70 point=1 welcome=1");
}

public void Test_StatusFromTheServerConsole() {
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_director status");
	Assert.StrContains(output, "SourceTV is not active.", "the console may see the status");
}

public void Test_StatusAsEtf2lSubcommand() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "SourceTV is not active.");
}

public void Test_Etf2lHelpListsDirectorOnlyToAdmins() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l --help");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "director"), "not listed to a player");
	int admin = ConnectAdmin("admin", ADMFLAG_GENERIC);
	Runner.ClientCommand(admin, "sm_etf2l --help");
	Assert.ClientReceived(admin, RunnerMessage_Console, "director");
}

public void Test_HelpListsTheCommands() {
	char output[2048];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_director --help");
	Assert.StrContains(output, "status", "status");
	Assert.StrContains(output, "rigdebug", "rigdebug");
	Assert.StrContains(output, "replay", "replay");
}

public void Test_UnknownCommandIsAnError() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director bogus");
	Assert.ClientReceived(kaiser, RunnerMessage_Any,
	                      "ERROR: unknown command 'bogus', expected one of: replay, rigdebug, status");
	Assert.Equal(g_ReplayCount, 0, "nothing run");
}

public void Test_RigDebugNeedsRoot() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director rigdebug 1 2 3 400");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Only root admins may do that.");
}

public void Test_RigDebugAsksTheDirector() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director rigdebug 1 2 3.5 400");
	Assert.FloatEqual(g_RigDebugLook[0], 1.0, FLOAT_TOLERANCE, "x");
	Assert.FloatEqual(g_RigDebugLook[1], 2.0, FLOAT_TOLERANCE, "y");
	Assert.FloatEqual(g_RigDebugLook[2], 3.5, FLOAT_TOLERANCE, "z");
	Assert.FloatEqual(g_RigDebugDistance, 400.0, FLOAT_TOLERANCE, "the distance");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "5 clear spots, first 2, look outside world 0");
}

public void Test_RigDebugTakesNegativeCoordinatesAfterTwoDashes() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director rigdebug -- -1200 -340.5 128 400");
	Assert.FloatEqual(g_RigDebugLook[0], -1200.0, FLOAT_TOLERANCE, "x");
	Assert.FloatEqual(g_RigDebugLook[1], -340.5, FLOAT_TOLERANCE, "y");
	Assert.FloatEqual(g_RigDebugLook[2], 128.0, FLOAT_TOLERANCE, "z");
}

public void Test_RigDebugHelpShowsTheTwoDashes() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director rigdebug --help");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "rigdebug -- -1200 -340.5 128 400");
}

public void Test_RigDebugWithoutItsArgsIsAnError() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director rigdebug 1 2");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "ERROR: missing required argument <z>");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "# sm_etf2l_director rigdebug x y z distance");
	Assert.FloatEqual(g_RigDebugDistance, 0.0, 0.0, "the director was not asked");
}

public void Test_RigDebugWithANegativeDistanceIsAnError() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director rigdebug -- 1 2 3 -400");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "is smaller than the minimum of 0");
	Assert.FloatEqual(g_RigDebugDistance, 0.0, 0.0, "the director was not asked");
}

public void Test_ReplayNeedsRoot() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/match.timeline.jsonl");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Only root admins may do that.");
	Assert.Equal(g_ReplayCount, 0, "no replay");
}

public void Test_ReplayWritesNextToTheTimeline() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/match.timeline.jsonl");
	Assert.Equal(g_ReplayCount, 1, "replayed");
	Assert.StrEqual(g_ReplayTimeline, "demos/match.timeline.jsonl", "the timeline");
	Assert.StrEqual(g_ReplayOutput, "demos/match.timeline.jsonl.replay.jsonl", "the output next to it");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      PREFIX ...
	                      "Replayed ticks 100-200 (3 facts, 4 samples, 5 objective samples): " ...
	                      "6 cuts written to demos/match.timeline.jsonl.replay.jsonl");
}

public void Test_ReplayTakesThePlannedRigsFromTheCvar() {
	Assert.FloatEqual(g_Settings[6], 0.0, FLOAT_TOLERANCE, "the live rigs are causal without stvcameras");
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/match.timeline.jsonl");
	Assert.FloatEqual(g_ReplayPlannedRigs, 1.0, FLOAT_TOLERANCE, "the replay plans the rigs");
	Assert.FloatEqual(g_Settings[6], 0.0, FLOAT_TOLERANCE, "the live director's settings are back");
}

public void Test_ReplayTypedInChatPointsToTheConsole() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	ReplySource previous = SetCmdReplySource(SM_REPLY_TO_CHAT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/match.timeline.jsonl");
	SetCmdReplySource(previous);
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "The replay's output is in your console.");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "Replayed ticks 100-200");
}

public void Test_ReplayIsRefusedWhileRecording() {
	g_SourceTVActive = true;
	g_SourceTVRecording = true;
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/match.timeline.jsonl");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "No replay while SourceTV is recording");
	Assert.Equal(g_ReplayCount, 0, "no replay");
}

public void Test_ReplayThatCannotReadIsTold() {
	g_ReplayResult = DirectorReplay_CannotRead;
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/missing.timeline.jsonl");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Cannot read demos/missing.timeline.jsonl.");
}

public void Test_ReplayShowsTheCodesOfThePathAsText() {
	g_ReplayResult = DirectorReplay_CannotRead;
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay \"demos/{red}:star:.jsonl\"");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Cannot read demos/{red}:star:.jsonl.");
}

public void Test_ReplayOfMoreThanADayIsTold() {
	g_ReplayResult = DirectorReplay_TooLong;
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/match.timeline.jsonl");
	Assert.ClientReceived(kaiser, RunnerMessage_Any,
	                      PREFIX ... "Not replayed: the ticks of demos/match.timeline.jsonl span more than a day.");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Any, "Replayed ticks"), "no result");
}

public void Test_ReplayThatCannotWriteIsTold() {
	g_ReplayResult = DirectorReplay_CannotWrite;
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/match.timeline.jsonl");
	Assert.ClientReceived(kaiser, RunnerMessage_Any,
	                      PREFIX ... "Cannot write demos/match.timeline.jsonl.replay.jsonl.");
}

public void Test_ReplayOfAnotherMapSaysSoAndReplays() {
	strcopy(g_ReplayMap, sizeof(g_ReplayMap), "cp_process_f12");
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/match.timeline.jsonl");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      PREFIX ...
	                      "The log was recorded on cp_process_f12; " ...
	                      "map cameras, points and rigs come from cp_badlands.");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "Replayed ticks 100-200");
}

public void Test_ReplayShowsTheCodesOfTheLoggedMapAsText() {
	strcopy(g_ReplayMap, sizeof(g_ReplayMap), "cp_{red}:star:");
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l_director replay demos/match.timeline.jsonl");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "The log was recorded on cp_{red}:star:;");
}

public void Test_ReplayAsEtf2lSubcommand() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l director replay demos/match.timeline.jsonl");
	Assert.Equal(g_ReplayCount, 1, "replayed");
}
