/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The takeover of a running match on a late load.
 */

public void Test_LateLoadInCountdownAdoptsMatch() {
	AdoptCountdown();
	Assert.True(ETF2LTournament.IsInMatch(), "in a match");
	Assert.True(ETF2LTournament.IsCountdownRunning(), "in the countdown");
	Assert.False(ETF2LTournament.HasFirstRoundStarted(), "before the first round");
	Assert.FloatEqual(ETF2LTournament.GetStartTime(), GetEngineTime(), FLOAT_TOLERANCE, "started now");
	Assert.Equal(g_StartCount, 0, "no start forward for an adopted match");
}

public void Test_LateLoadInRoundAdoptsMatch() {
	AdoptRound(100.0, 2);
	Assert.True(ETF2LTournament.IsInMatch(), "in a match");
	Assert.False(ETF2LTournament.IsCountdownRunning(), "not in the countdown");
	Assert.True(ETF2LTournament.HasFirstRoundStarted(), "first round started");
	Assert.False(ETF2LTournament.IsBonusRoundTime(), "no bonus round");
	Assert.Equal(ETF2LTournament.GetRoundsPlayed(), 2, "the game's rounds played");
	Assert.FloatEqual(ETF2LTournament.GetStartTime(), GetEngineTime() - 100.0, FLOAT_TOLERANCE,
	                  "started with the first round");
	Assert.FloatEqual(ETF2LTournament.GetLastRoundStart(), -1.0, 0.0, "last round start unknown");
	Assert.Equal(g_FirstRoundStartCount, 0, "no first round forward for an adopted match");
	Assert.Equal(g_StartCount, 0, "no start forward for an adopted match");
	AssertEtf2lLogContains("Adopted a running match: first round 100 seconds ago, 2 rounds played");
}

public void Test_LateLoadAfterRoundWinIsBonusRoundTime() {
	Runner.Command("mp_tournament 1");
	g_RestartRoundIn = -1.0;
	g_RoundState = ROUND_STATE_TEAM_WIN;
	ReloadPlugin();
	Assert.True(ETF2LTournament.IsBonusRoundTime(), "bonus round time");
}

public void Test_LateLoadBeforeReadyUpAdoptsNothing() {
	Runner.Command("mp_tournament 1");
	g_InWaitingForPlayers = true;
	g_RestartRoundIn = -1.0;
	g_RoundState = ROUND_STATE_RUNNING;
	ReloadPlugin();
	Assert.False(ETF2LTournament.IsInMatch(), "no match while the game waits for the teams");
}

public void Test_LateLoadInRestartOfRunningMatchAdoptsRound() {
	g_RestartRoundIn = 3.0;
	AdoptRound(100.0);
	Assert.True(ETF2LTournament.IsInMatch(), "in a match");
	Assert.False(ETF2LTournament.IsCountdownRunning(), "a restart within the match is no ready-up countdown");
}

public void Test_LateLoadOutsideTournamentAdoptsNothing() {
	g_RoundState = ROUND_STATE_RUNNING;
	ReloadPlugin();
	Assert.False(ETF2LTournament.IsInMatch(), "no match without mp_tournament");
}
