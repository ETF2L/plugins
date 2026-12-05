/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The match without tournament mode, its start with the countdown and its
 * first round, game over (on ctf maps only after a round win's bonus time) and the
 * tournament restart when the last player leaves.
 */

public void Test_NoMatchWithoutTournament() {
	Assert.False(ETF2LTournament.IsInMatch(), "no match");
	Assert.False(ETF2LTournament.HasFirstRoundStarted(), "no first round");
	Assert.Equal(ETF2LTournament.GetTimeLeft(), -1, "no time left");
	Assert.FloatEqual(ETF2LTournament.GetStartTime(), -1.0, 0.0, "no start time");
	Assert.FloatEqual(ETF2LTournament.GetEndTime(), -1.0, 0.0, "no end time");
	Assert.FloatEqual(ETF2LTournament.GetLastRoundStart(), -1.0, 0.0, "no round start");
	Assert.False(ETF2LTournament.IsScoreKnown(), "no score before any match");
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_A), -1, "no score for Team A");
	Assert.Equal(ETF2LTournament.GetWinner(), ETF2LTeam_None, "no winner");
}

public void Test_VersionCvarExists() {
	Assert.True(FindConVar("sm_etf2l_tournament_state_version") != null, "the version cvar");
}

public void Test_CountdownStartStartsMatch() {
	StartCountdown();
	Assert.Equal(g_StartCount, 1, "started");
	Assert.True(ETF2LTournament.IsInMatch(), "in a match");
	Assert.True(ETF2LTournament.IsCountdownRunning(), "in the countdown");
	Assert.False(ETF2LTournament.HasFirstRoundStarted(), "before the first round");
	AssertEtf2lLogContains("Match started: the ready-up countdown started");
}

public void Test_FirstRoundStartsAfterCountdown() {
	StartCountdown();
	StartFirstRound();
	Assert.Equal(g_StartCount, 1, "the round restart starts no second match");
	Assert.Equal(g_FirstRoundStartCount, 1, "first round started");
	Assert.False(ETF2LTournament.IsCountdownRunning(), "the countdown is over");
	Assert.True(ETF2LTournament.HasFirstRoundStarted(), "first round started");
	AssertEtf2lLogContains("First round started");
}

public void Test_AdoptedCountdownHasFirstRoundForward() {
	AdoptCountdown();
	StartFirstRound();
	Assert.Equal(g_StartCount, 0, "no start forward for an adopted match");
	Assert.Equal(g_FirstRoundStartCount, 1, "first round started");
	Assert.False(ETF2LTournament.IsCountdownRunning(), "the countdown is over");
}

public void Test_GameOverEndsMatch() {
	StartCountdown();
	StartFirstRound();
	FireGameEvent("tf_game_over");
	Assert.Equal(g_EndCount, 0, "the end waits for the next frame");
	Runner.Frames(1);
	Assert.Equal(g_EndCount, 1, "ended");
	Assert.False(g_LastEndedMidgame, "at game over");
	Assert.True(g_InMatchDuringEnd, "the forward sees the match running");
	Assert.False(ETF2LTournament.IsInMatch(), "no match after the end");
	AssertEtf2lLogContains("Match ended at game over after 0 seconds and 0 rounds");
}

public void Test_CtfGameOverEndsMatchOnlyAfterRoundWin() {
	g_GameType = TF_GAMETYPE_CTF;
	StartCountdown();
	StartFirstRound();
	WinRound(TEAM_RED);
	Runner.Seconds(20.0);
	FireGameEvent("teamplay_game_over");
	Runner.Frames(1);
	Assert.Equal(g_EndCount, 0, "a game over long after the bonus time keeps the match");
	WinRound(TEAM_RED);
	Runner.Seconds(16.0);
	FireGameEvent("teamplay_game_over");
	Runner.Frames(1);
	Assert.Equal(g_EndCount, 1, "a game over at the end of the bonus time ends it");
	Assert.False(g_LastEndedMidgame, "at game over");
}

public void Test_LastPlayerLeavingRestartsTournament() {
	int kaiser = Runner.ConnectClient("kaiser");
	StartCountdown();
	StartFirstRound();
	g_EventFields.SetValue("userid", GetClientUserId(kaiser));
	FireGameEvent("player_disconnect");
	Runner.Frames(1);
	Assert.Equal(g_ResetCount, 1, "the tournament restart resets the match");
	Assert.False(ETF2LTournament.IsInMatch(), "no match");
	AssertEtf2lLogContains("The last player left the server: restarting the tournament");
}

public void Test_LastPlayerLeavingOutsideTournamentRestartsNothing() {
	int kaiser = Runner.ConnectClient("kaiser");
	g_EventFields.SetValue("userid", GetClientUserId(kaiser));
	FireGameEvent("player_disconnect");
	Runner.Frames(1);
	AssertEtf2lLogLacks("The last player left the server");
}
