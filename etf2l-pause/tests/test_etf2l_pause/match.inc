/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The match: when it is live, spectators and referees.
 */

public void Test_SpectatorCannotPauseALiveMatch() {
	StartMatch();
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.ClientCommand(tobi, "pause");
	Assert.False(g_Paused, "not paused");
	Received(tobi, "Only the players of the two teams and admins pause and unpause this match.");
}

public void Test_SpectatorPausesOutsideAMatch() {
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.ClientCommand(tobi, "pause");
	Assert.True(g_Paused);
}

public void Test_NoLiveMatchWhileAwaitingReady() {
	StartMatch();
	g_AwaitingReady = true;
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.ClientCommand(tobi, "pause");
	Assert.True(g_Paused, "the rules do not apply yet");
}

public void Test_NoLiveMatchWhileWaitingForPlayers() {
	StartMatch();
	g_WaitingForPlayers = true;
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.ClientCommand(tobi, "pause");
	Assert.True(g_Paused, "the rules do not apply yet");
}

public void Test_NoLiveMatchAfterGameOver() {
	StartMatch();
	g_RoundState = ROUND_GAME_OVER;
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.ClientCommand(tobi, "pause");
	Assert.True(g_Paused, "the rules no longer apply");
}

public void Test_RefereePausesOutsideTheLimits() {
	Runner.Command("sm_etf2l_pause_manual_limit 0; sm_etf2l_pause_length 10");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int referee = Admin("referee", TEAM_SPECTATOR);
	PauseBy(referee);
	Assert.True(g_Paused, "paused");
	Received(kaiser, "referee paused the game.");
	NotReceived(kaiser, "at the latest");
	Assert.ClientMenu(kaiser, "Paused for 00:00 - referee");
	Runner.Seconds(15.0);
	Assert.True(g_Paused, "without a time limit");
}

public void Test_AdminOnATeamIsAPlayer() {
	Runner.Command("sm_etf2l_pause_manual_limit 0");
	StartMatch();
	int zed = Admin("zed", TEAM_RED);
	Runner.ClientCommand(zed, "pause");
	Assert.False(g_Paused);
	Received(zed, "Your team has no pause left on this map.");
}

public void Test_RefereeOverrideReplacesTheGenericFlag() {
	Runner.Command("sm_etf2l_pause_manual_limit 0");
	AddCommandOverride("sm_etf2l_pause_referee", Override_Command, ADMFLAG_CUSTOM1);
	StartMatch();
	int referee = Admin("referee", TEAM_SPECTATOR);
	Runner.ClientCommand(referee, "pause");
	Assert.False(g_Paused, "the generic flag is not enough");
	Received(referee, "Only the players of the two teams and admins pause and unpause this match.");
}
