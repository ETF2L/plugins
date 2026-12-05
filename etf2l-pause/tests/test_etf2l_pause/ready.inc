/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The ready vote before the unpause.
 */

public void Test_ReadyVoteWaitsForEveryPlayer() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Received(kaiser, "[ETF2L|Pause] kaiser is ready to unpause. Everyone else: say !ready when you are.");
	Runner.Seconds(6.0);
	Assert.True(g_Paused, "zed is not ready");
	Runner.ClientCommand(zed, "sm_ready");
	Received(kaiser, "zed is ready (2 of 2).");
	Runner.Frames(1);
	Received(kaiser, "Everyone is ready.");
	Received(kaiser, "Unpausing in 5...");
	Runner.Seconds(5.5);
	Assert.False(g_Paused);
}

public void Test_PauseInPausedGameSaysReady() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "pause");
	Received(kaiser, "kaiser is ready to unpause.");
	NotReceived(kaiser, "Unpausing in");
}

public void Test_ReadyWithoutAPauseSaysSo() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_ready");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "There is nothing to be ready for.");
}

public void Test_SpectatorIsNotAskedToBeReady() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int tobi = Player("tobi", TEAM_SPECTATOR);
	PauseBy(kaiser);
	Runner.ClientCommand(tobi, "sm_ready");
	Assert.ClientReceived(tobi, RunnerMessage_Any,
	                      "Only the players of the two teams and admins pause and unpause this match.");
	Runner.ClientCommand(kaiser, "sm_ready");
	Runner.Frames(1);
	Received(kaiser, "Everyone is ready.");
}

public void Test_BotsAreNotWaitedFor() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int bot = Runner.ConnectBot("Bot01");
	Runner.SetClientTeam(bot, TEAM_BLU);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Runner.Frames(1);
	Received(kaiser, "Everyone is ready.");
}

public void Test_PlayersTimingOutAreNotWaitedFor() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	PauseBy(kaiser);
	Runner.MockNative("IsClientTimingOut", Mock_IsClientTimingOut);
	g_TimingOut[zed] = true;
	Runner.ClientCommand(kaiser, "unpause");
	Runner.Frames(1);
	Received(kaiser, "Everyone is ready.");
}

public void Test_RefereeUnpauseSkipsTheReadyVote() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	int referee = Admin("referee", TEAM_SPECTATOR);
	PauseBy(kaiser);
	Runner.ClientCommand(referee, "unpause");
	Received(kaiser, "referee is unpausing the game.");
	Runner.Seconds(5.5);
	Assert.False(g_Paused);
}

public void Test_CancelledCountdownNeedsEveryoneReadyAgain() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "sm_ready");
	Runner.ClientCommand(zed, "sm_ready");
	Runner.Frames(1);
	Runner.ClientCommand(zed, "pause");
	Received(kaiser, "zed cancelled the unpause.");
	Runner.ClearClientMessages(kaiser);
	Runner.ClientCommand(kaiser, "sm_ready");
	Received(kaiser, "kaiser is ready to unpause. Everyone else");
	Runner.Frames(1);
	NotReceived(kaiser, "Everyone is ready.");
}

public void Test_ReadyVoteOutsideAMatchIsOff() {
	Runner.Command("sm_etf2l_pause_ready 1");
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Received(kaiser, "kaiser is unpausing the game.");
}

public void Test_PausableZeroBlocksTheReady() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Command("sv_pausable 0");
	Runner.ClientCommand(kaiser, "sm_ready");
	Runner.Frames(1);
	NotReceived(kaiser, "kaiser is ready to unpause.");
	Received(kaiser, "Pausing is turned off on this server (sv_pausable 0).");
	Assert.True(g_Paused, "still paused");
}

public void Test_ReadyVoteWaitsWhileNobodyCanAnswer() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	Runner.MockNative("IsClientTimingOut", Mock_IsClientTimingOut);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "sm_ready");
	g_TimingOut[kaiser] = true;
	g_TimingOut[zed] = true;
	Runner.Frames(2);
	Assert.True(g_Paused, "nobody is ready who could play");
	NotReceived(kaiser, "Everyone is ready.");
}

public void Test_ReadyVoteEndsWhenTurnedOff() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	Runner.MockNative("IsClientTimingOut", Mock_IsClientTimingOut);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "sm_ready");
	Runner.Command("sm_etf2l_pause_ready 0");
	g_TimingOut[zed] = true;
	Runner.Frames(2);
	Assert.True(g_Paused, "the old vote starts no countdown");
	NotReceived(kaiser, "Everyone is ready.");
}
