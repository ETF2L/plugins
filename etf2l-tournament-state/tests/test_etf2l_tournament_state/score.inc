/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The score: what it counts, banking across stopwatch pairs, the map change
 * and a late load.
 */

public void Test_ScoreCountsGameScoreByDefault() {
	StartCountdown();
	StartFirstRound();
	g_Score[TEAM_RED] = 3;
	g_Score[TEAM_BLUE] = 1;
	Assert.True(ETF2LTournament.IsScoreKnown(), "the score is known");
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_A), 3, "Team A's game score");
	Assert.Equal(ETF2LTournament.GetWinner(), ETF2LTeam_A, "Team A leads");
	Runner.Command("mp_tournament_restart");
	g_Score[TEAM_RED] = 0;
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_A), 3, "frozen at the match's end");
}

public void Test_ScoreCountsRoundsWithCvar() {
	g_GameType = TF_GAMETYPE_CTF;
	Runner.Command("sm_etf2l_tournament_state_score_ctf rounds");
	StartCountdown();
	StartFirstRound();
	g_Score[TEAM_BLUE] = 5;
	WinRound(TEAM_RED);
	StartNextRound();
	WinRound(TEAM_RED);
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_A), 2, "Team A's won rounds");
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_B), 0, "Team B's won rounds, not its flag captures");
}

public void Test_InvalidScoreCountKeepsOldValue() {
	Runner.Command("sm_etf2l_tournament_state_score_other rounds");
	Runner.Command("sm_etf2l_tournament_state_score_other wins");
	char value[16];
	FindConVar("sm_etf2l_tournament_state_score_other").GetString(value, sizeof(value));
	Assert.StrEqual(value, "rounds", "the old value is back");
	AssertEtf2lLogContains(
		"sm_etf2l_tournament_state_score_other must be game or rounds, not \"wins\": keeping rounds");
}

public void Test_InvalidScoreCountIsLoggedAsWritten() {
	Runner.Command("sm_etf2l_tournament_state_score_other \"{admin}x:smile:\"");
	AssertEtf2lLogContains(
		"sm_etf2l_tournament_state_score_other must be game or rounds, not \"{admin}x:smile:\": keeping game");
}

public void Test_StopwatchRoundsCountPairWinners() {
	StartStopwatchMatch();
	WinRound(TEAM_BLUE);
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_B), 0, "the first half wins no pair");
	StartStopwatchHalf();
	WinRound(TEAM_BLUE);
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_A), 1, "Team A won the pair in the second half");
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_B), 0, "Team B won no pair");
}

public void Test_StopwatchGameScoreAddsUpPairs() {
	Runner.Command("sm_etf2l_tournament_state_score_stopwatch game");
	StartStopwatchMatch();
	CapturePoint(TEAM_BLUE);
	CapturePoint(TEAM_BLUE);
	WinRound(TEAM_BLUE);
	StartStopwatchHalf();
	CapturePoint(TEAM_BLUE);
	WinByCapture(TEAM_BLUE);
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_A), 2, "Team A's captures in the pair");
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_B), 2, "Team B's captures in the pair");
	g_Score[TEAM_RED] = 0;
	g_Score[TEAM_BLUE] = 0;
	StartStopwatchHalf();
	CapturePoint(TEAM_BLUE);
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_B), 3, "the next pair adds to Team B's score");
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_A), 2, "Team A's score stays");
}

public void Test_ScoreSurvivesMapChange() {
	StartCountdown();
	StartFirstRound();
	g_Score[TEAM_BLUE] = 2;
	FireGameEvent("tf_game_over");
	Runner.Frames(1);
	g_Score[TEAM_BLUE] = 0;
	Runner.ChangeMap("cp_badlands");
	Assert.True(ETF2LTournament.IsScoreKnown(), "the score is known after the map change");
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_B), 2, "Team B's score");
	Assert.Equal(ETF2LTournament.GetWinner(), ETF2LTeam_B, "Team B won");
}

public void Test_LateLoadScoreIsUnknown() {
	g_Score[TEAM_RED] = 2;
	AdoptRound(100.0);
	Assert.False(ETF2LTournament.IsScoreKnown(), "the score is unknown");
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_A), -1, "Team A's score is unknown");
	Assert.Equal(ETF2LTournament.GetWinner(), ETF2LTeam_None, "no winner");
}

public void Test_StopwatchGameScoreCountsFromScoreKeptAfterOvertime() {
	Runner.Command("sm_etf2l_tournament_state_score_stopwatch game");
	StartStopwatchMatch();
	PlayPairHeldInOvertime();
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_A), 1, "Team A's captures, the kept score not added again");
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_B), 2, "Team B's captures, the kept score not added again");
	CapturePoint(TEAM_BLUE);
	Assert.Equal(ETF2LTournament.GetScore(ETF2LTeam_B), 3, "the next pair adds to Team B's score");
}
