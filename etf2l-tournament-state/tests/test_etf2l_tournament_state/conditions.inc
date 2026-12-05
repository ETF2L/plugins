/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The time limit, the win conditions and the about-to-end forward.
 */

public void Test_RoundWinMeetingWinLimitIsAboutToEnd() {
	StartCountdown();
	StartFirstRound();
	Runner.Command("mp_winlimit 1");
	g_Score[TEAM_RED] = 1;
	g_EventFields.SetValue("full_round", true);
	FireGameEvent("teamplay_round_win");
	Assert.Equal(g_AboutToEndCount, 1, "about to end");
	Assert.True(ETF2LTournament.IsBonusRoundTime(), "bonus round time");
	Assert.Equal(ETF2LTournament.GetRoundsPlayed(), 1, "a full round played");
	Assert.True(ETF2LTournament.IsWinConditionMet(false), "the win limit is met");
	AssertEtf2lLogContains("Match about to end after 1 rounds");
}

public void Test_TimeLeftIsAboutToEnd() {
	AdoptRound(100.0);
	Runner.Command("mp_timelimit 30");
	MockTimeLeft(4);
	Assert.Equal(ETF2LTournament.GetTimeLeft(), 4, "seconds left");
	Assert.FloatEqual(ETF2LTournament.GetEndTime(), GetEngineTime() + 4.0, FLOAT_TOLERANCE, "ends then");
	Runner.Seconds(3.0);
	Assert.Equal(g_AboutToEndCount, 1, "about to end, once");
}

public void Test_TimeLimitOffMeansNoTimeLeft() {
	AdoptRound(100.0);
	Runner.Command("mp_timelimit 0");
	MockTimeLeft(4);
	Assert.Equal(ETF2LTournament.GetTimeLeft(), -1, "no time limit");
	Runner.Seconds(2.0);
	Assert.Equal(g_AboutToEndCount, 0, "not about to end");
}

public void Test_WinConditionIshCountsTenSeconds() {
	AdoptRound(100.0);
	Runner.Command("mp_timelimit 30");
	MockTimeLeft(8);
	Assert.True(ETF2LTournament.IsWinConditionMet(), "met with ish");
	Assert.False(ETF2LTournament.IsWinConditionMet(false), "not met strictly");
}

public void Test_WinLimitIsWinCondition() {
	AdoptRound(100.0);
	Runner.Command("mp_winlimit 3");
	g_Score[TEAM_RED] = 2;
	Assert.False(ETF2LTournament.IsWinConditionMet(false), "not met at 2");
	g_Score[TEAM_RED] = 3;
	Assert.True(ETF2LTournament.IsWinConditionMet(false), "met at 3");
}

public void Test_WinDifferenceIsWinCondition() {
	AdoptRound(100.0);
	Runner.Command("mp_windifference 2");
	g_Score[TEAM_BLUE] = 3;
	g_Score[TEAM_RED] = 2;
	Assert.False(ETF2LTournament.IsWinConditionMet(false), "not met at 1");
	g_Score[TEAM_RED] = 1;
	Assert.True(ETF2LTournament.IsWinConditionMet(false), "met at 2");
}

public void Test_WinDifferenceWaitsForItsMinimum() {
	AdoptRound(100.0);
	Runner.Command("mp_windifference 2");
	Runner.Command("mp_windifference_min 4");
	g_Score[TEAM_BLUE] = 3;
	g_Score[TEAM_RED] = 1;
	Assert.False(ETF2LTournament.IsWinConditionMet(false), "not met below the minimum");
	g_Score[TEAM_BLUE] = 4;
	g_Score[TEAM_RED] = 2;
	Assert.True(ETF2LTournament.IsWinConditionMet(false), "met at the minimum");
}

public void Test_NoWinConditionWithoutMatch() {
	Runner.Command("mp_winlimit 3");
	g_Score[TEAM_RED] = 3;
	Assert.False(ETF2LTournament.IsWinConditionMet(false), "no win condition without a match");
}

public void Test_MaxRoundsIsWinCondition() {
	AdoptRound(100.0, 3);
	Runner.Command("mp_maxrounds 3");
	Assert.True(ETF2LTournament.IsWinConditionMet(false), "met after 3 rounds");
}
