/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Round starts, round wins and stalemates.
 */

public void Test_RoundStartsShareTheFullRound() {
	StartCountdown();
	StartFirstRound();
	Assert.Equal(g_RoundStartCount, 1, "the first round started");
	Assert.Equal(g_LastRound, 1, "round 1");
	Assert.Equal(g_FirstRoundStartCount, 1, "the first round start is first");
	WinRound(TEAM_RED, false);
	StartNextRound();
	Assert.Equal(g_LastRound, 1, "a stage keeps its full round");
	Assert.Equal(g_FirstRoundStartCount, 1, "a stage is not first");
	WinRound(TEAM_RED);
	StartNextRound();
	Assert.Equal(g_LastRound, 2, "round 2 after a full round");
	Assert.Equal(g_RoundStartCount, 3, "every round start");
}

public void Test_RoundWonUpdatesStateBeforeForwards() {
	StartCountdown();
	StartFirstRound();
	Runner.Command("mp_winlimit 1");
	g_Score[TEAM_RED] = 1;
	WinRound(TEAM_RED, true, WINREASON_ALL_POINTS_CAPTURED, 312.0);
	Assert.Equal(g_RoundWonCount, 1, "round won");
	Assert.Equal(g_LastWinner, ETF2LTeam_A, "won by Team A");
	Assert.True(g_LastFullRound, "a full round");
	Assert.Equal(g_LastReason, ETF2LWinReason_AllPointsCaptured, "the win reason");
	Assert.FloatEqual(g_LastDuration, 312.0, 0.0, "the round's duration");
	Assert.Equal(g_RoundsPlayedDuringWin, 1, "the round is counted before the forward");
	Assert.Equal(g_ScoreADuringWin, 1, "the score is counted before the forward");
	Assert.StrEqual(g_ForwardOrder, "SWE", "round start, round won, then about to end");
	AssertEtf2lLogContains("Round 1 won by team A (RED) after 312 seconds");
}

public void Test_StalemateCallsStalemateForward() {
	StartCountdown();
	StartFirstRound();
	WinRound(0, true, WINREASON_STALEMATE, 600.0);
	Assert.Equal(g_StalemateCount, 1, "stalemate");
	Assert.Equal(g_RoundWonCount, 0, "no round won");
	Assert.Equal(g_LastReason, ETF2LWinReason_Stalemate, "the win reason");
	Assert.FloatEqual(g_LastDuration, 600.0, 0.0, "the round's duration");
	Assert.Equal(ETF2LTournament.GetWinner(), ETF2LTeam_None, "no winner");
	AssertEtf2lLogContains("Round 1 ended in a stalemate after 600 seconds");
}
