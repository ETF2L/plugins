/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The summary of sm_etf2l_tournament_state, sm_tournament and sm_etf2l
 * tournament.
 */

public void Test_SummaryWithoutMatch() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_tournament");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "No match is running.");
}

public void Test_SummaryInCountdown() {
	AdoptCountdown();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l_tournament_state");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "The match is in its ready-up countdown.");
	Assert.Equal(Runner.ClientMessageCount(kaiser, RunnerMessage_Chat), 1, "one line");
}

public void Test_SummaryWithTimeLeft() {
	AdoptRound(754.0);
	Runner.Command("mp_timelimit 30");
	int kaiser = Runner.ConnectClient("kaiser");
	MockTimeLeft(1046);
	Runner.ClientCommand(kaiser, "sm_tournament");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "Match running for 12:34, 2 rounds played.");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "17:26 left on the time limit.");
}

public void Test_SummaryWithoutTimeLimit() {
	AdoptRound(754.0, 1);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_tournament");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "Match running for 12:34, 1 round played.");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "No time limit.");
}

public void Test_SummaryInBonusRoundWithWinConditionMet() {
	Runner.Command("mp_tournament 1");
	g_RestartRoundIn = -1.0;
	g_RoundState = ROUND_STATE_TEAM_WIN;
	g_RoundsPlayed = 4;
	g_FirstRoundAgo = 1798.0;
	ReloadPlugin();
	Runner.Command("mp_winlimit 3");
	g_Score[TEAM_BLUE] = 3;
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_tournament");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat,
	                      PREFIX ... "Match running for 29:58, round over, 4 rounds played.");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat,
	                      PREFIX ... "A win condition is met: the match ends after this round.");
}

public void Test_SummaryAfterStalemateSaysRoundOver() {
	StartCountdown();
	StartFirstRound();
	WinRound(0, true, WINREASON_STALEMATE);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_tournament");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "round over, 1 round played.");
}

public void Test_SummaryFromServerConsole() {
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_tournament_state");
	Assert.StrContains(output, "No match is running.", "the summary in the server console");
}

public void Test_SummaryOfRunningMatchFromServerConsole() {
	AdoptRound(754.0);
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_tournament_state");
	Assert.StrContains(output, "Match running for 12:34, 2 rounds played.", "the match in the server console");
	Assert.StrContains(output, "No time limit.", "the clock in the server console");
}

public void Test_SummaryAsEtf2lSubcommand() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l tournament");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "No match is running.");
}
