/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The gate: which ready-ups are blocked, and who is told.
 */

public void Test_ReadyUpGoesThroughWhenEveryCheckPasses() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	Assert.True(ReadyUp(kaiser), "not blocked");
	Assert.Equal(Runner.ClientMessageCount(kaiser, RunnerMessage_Chat), 0, "nothing is said");
}

public void Test_FailedCheckBlocksTheTeamAndTellsIt() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int mike = ConnectRecordingPlayer("mike", TEAM_RED);
	int numlocked = ConnectRecordingPlayer("numlocked", TEAM_BLU);
	g_Afk[mike] = true;

	Assert.False(ReadyUp(kaiser), "blocked");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat,
	                      "[ETF2L|Preflight] Ready-up blocked. These preflight checks failed:");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "AFK players: AFK: mike");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "!preflight shows every check.");
	Assert.ClientReceived(mike, RunnerMessage_Chat, "AFK players: AFK: mike");
	Assert.Equal(Runner.ClientMessageCount(numlocked, RunnerMessage_Chat), 0, "the other team is not told");
}

public void Test_OtherTeamsPlayersDoNotBlock() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int numlocked = ConnectRecordingPlayer("numlocked", TEAM_BLU);
	g_Afk[numlocked] = true;
	Assert.True(ReadyUp(kaiser), "RED is not blocked by BLU's AFK player");
	Assert.False(ReadyUp(numlocked), "BLU is");
}

public void Test_PlayerReadyUpLooksAtThatPlayerOnly() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int mike = ConnectRecordingPlayer("mike", TEAM_RED);
	g_Afk[mike] = true;

	Assert.True(ReadyUp(kaiser, true), "kaiser may ready up");
	Assert.False(ReadyUp(mike, true), "mike may not");
	Assert.ClientReceived(mike, RunnerMessage_Chat, "AFK players: AFK: mike");
	Assert.Equal(Runner.ClientMessageCount(kaiser, RunnerMessage_Chat), 0, "only mike is told");
}

public void Test_ServerCheckBlocksEveryTeam() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int numlocked = ConnectRecordingPlayer("numlocked", TEAM_BLU);
	g_ConfigDifferences = 2;
	Assert.False(ReadyUp(kaiser), "RED");
	Assert.False(ReadyUp(numlocked), "BLU");
}

public void Test_WarnOnlyLetsTheReadyUpThroughAndTellsEveryone() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int numlocked = ConnectRecordingPlayer("numlocked", TEAM_BLU);
	g_Afk[kaiser] = true;
	Runner.Command("sm_etf2l_preflight_enforce 0");

	Assert.True(ReadyUp(kaiser), "not blocked");
	Assert.ClientReceived(numlocked, RunnerMessage_Chat,
	                      "These preflight checks failed (the ready-up is not blocked):");
	Assert.ClientReceived(numlocked, RunnerMessage_Chat, "AFK players: AFK: kaiser");
}

public void Test_CheckTurnedOffDoesNotBlock() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	g_Afk[kaiser] = true;
	Runner.Command("sm_etf2l_preflight_check_afk 0");
	Assert.True(ReadyUp(kaiser), "not blocked");
	AssertChecklistContains("- AFK players: turned off");
}

public void Test_RepeatedReadyUpTellsOnlyWhoPressed() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int mike = ConnectRecordingPlayer("mike", TEAM_RED);
	g_Afk[mike] = true;
	ReadyUp(kaiser);
	Runner.ClearClientMessages(kaiser);
	Runner.ClearClientMessages(mike);

	Assert.False(ReadyUp(kaiser), "still blocked");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "AFK players: AFK: mike");
	Assert.Equal(Runner.ClientMessageCount(mike, RunnerMessage_Chat), 0, "the team is not told again at once");
}

public void Test_WarnOnlyRepeatByTheOtherTeamTellsOnlyWhoPressed() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int numlocked = ConnectRecordingPlayer("numlocked", TEAM_BLU);
	g_ConfigDifferences = 2;
	Runner.Command("sm_etf2l_preflight_enforce 0");
	ReadyUp(kaiser);
	Runner.ClearClientMessages(kaiser);
	Runner.ClearClientMessages(numlocked);

	Assert.True(ReadyUp(numlocked), "not blocked");
	Assert.ClientReceived(numlocked, RunnerMessage_Chat, "ETF2L configs: 2 values of etf2l_6v6_5cp.cfg differ");
	Assert.Equal(Runner.ClientMessageCount(kaiser, RunnerMessage_Chat), 0, "everyone is not told again at once");
}

public void Test_BlockedReadyUpIsLogged() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	g_Afk[kaiser] = true;
	g_ConfigDifferences = 2;
	ReadyUp(kaiser);
	Assert.True(SharedLogContains("[ETF2L|Preflight] Ready-up of kaiser (RED) blocked, failed checks: configs, afk"),
	            "the ETF2L log has the blocked ready-up");
}
