/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The stopwatch pair: halves, captures and capture seconds.
 */

public void Test_StopwatchHalvesAlternate() {
	SetAttackers(TEAM_BLUE);
	StartCountdown();
	Assert.True(ETF2LTournament.IsStopwatch(), "a stopwatch match");
	Assert.Equal(ETF2LTournament.GetStopwatchHalf(), 0, "no half before the first round");
	StartFirstRound();
	Assert.Equal(ETF2LTournament.GetStopwatchHalf(), 1, "the first half");
	WinRound(TEAM_BLUE, false);
	StartNextRound();
	Assert.Equal(ETF2LTournament.GetStopwatchHalf(), 1, "a stage stays in its half");
	WinRound(TEAM_BLUE);
	StartStopwatchHalf();
	Assert.Equal(ETF2LTournament.GetStopwatchHalf(), 2, "the second half");
	WinRound(TEAM_BLUE);
	StartStopwatchHalf();
	Assert.Equal(ETF2LTournament.GetStopwatchHalf(), 1, "the next pair's first half");
}

public void Test_LateLoadStopwatchHalfUnknownUntilNextPair() {
	SetAttackers(TEAM_BLUE);
	g_StopWatch = true;
	AdoptRound(100.0);
	Assert.True(ETF2LTournament.IsStopwatch(), "a stopwatch match");
	Assert.Equal(ETF2LTournament.GetStopwatchHalf(), 0, "the half is unknown");
	WinRound(TEAM_BLUE);
	StartStopwatchHalf();
	Assert.Equal(ETF2LTournament.GetStopwatchHalf(), 0, "still unknown after a first half");
	g_StopWatch = false;
	WinRound(TEAM_BLUE);
	g_StopWatch = true;
	StartStopwatchHalf();
	Assert.Equal(ETF2LTournament.GetStopwatchHalf(), 1, "the next pair's first half");
}

public void Test_StopwatchCapturesAndSeconds() {
	StartStopwatchMatch();
	CapturePoint(TEAM_BLUE);
	CapturePoint(TEAM_BLUE);
	g_TimerTotalTime = 123.7;
	WinRound(TEAM_BLUE);
	Assert.Equal(ETF2LTournament.GetStopwatchCaptures(ETF2LTeam_B), 2, "Team B's captures");
	Assert.FloatEqual(ETF2LTournament.GetStopwatchCaptureSeconds(ETF2LTeam_B), 123.7, 0.001,
	                  "the timer's total time");
	Assert.Equal(ETF2LTournament.GetStopwatchCaptures(ETF2LTeam_A), -1, "Team A has not attacked yet");
	Assert.FloatEqual(ETF2LTournament.GetStopwatchCaptureSeconds(ETF2LTeam_A), -1.0, 0.0, "no seconds yet");

	StartStopwatchHalf();
	g_TimerEndTime = GetGameTime() + 23.0;
	CapturePoint(TEAM_BLUE);
	WinRound(TEAM_RED, true, WINREASON_DEFEND_UNTIL_TIME_LIMIT);
	Assert.Equal(ETF2LTournament.GetStopwatchCaptures(ETF2LTeam_A), 1, "Team A's captures");
	Assert.FloatEqual(ETF2LTournament.GetStopwatchCaptureSeconds(ETF2LTeam_A), 100.0, 0.001,
	                  "the first half's whole seconds minus the time remaining");
}

public void Test_StopwatchSecondsWithoutFirstHalfCaptures() {
	StartStopwatchMatch();
	WinRound(TEAM_RED, true, WINREASON_DEFEND_UNTIL_TIME_LIMIT);
	Assert.Equal(ETF2LTournament.GetStopwatchCaptures(ETF2LTeam_B), 0, "Team B captured nothing");
	Assert.FloatEqual(ETF2LTournament.GetStopwatchCaptureSeconds(ETF2LTeam_B), -1.0, 0.0, "no seconds");

	StartStopwatchHalf();
	Runner.Seconds(40.0);
	WinByCapture(TEAM_BLUE);
	Assert.FloatEqual(ETF2LTournament.GetStopwatchCaptureSeconds(ETF2LTeam_A), 40.0, FLOAT_TOLERANCE,
	                  "the game time since setup's end");
}

public void Test_StopwatchWinningCaptureTakesItsSeconds() {
	StartStopwatchMatch();
	CapturePoint(TEAM_BLUE);
	CapturePoint(TEAM_BLUE);
	g_TimerTotalTime = 123.7;
	WinRound(TEAM_BLUE);

	StartStopwatchHalf();
	g_TimerEndTime = GetGameTime() + 50.0;
	CapturePoint(TEAM_BLUE);
	g_TimerRemaining = 20.0;
	WinByCapture(TEAM_BLUE);
	Assert.Equal(ETF2LTournament.GetStopwatchCaptures(ETF2LTeam_A), 2, "Team A's captures");
	Assert.FloatEqual(ETF2LTournament.GetStopwatchCaptureSeconds(ETF2LTeam_A), 103.0, 0.001,
	                  "the winning capture's seconds, not the capture before it");
}

public void Test_StopwatchCapturesCountFromScoreKeptAfterOvertime() {
	StartStopwatchMatch();
	PlayPairHeldInOvertime();
	Assert.Equal(ETF2LTournament.GetStopwatchHalf(), 1, "the next pair's first half");
	CapturePoint(TEAM_BLUE);
	WinRound(TEAM_RED, true, WINREASON_DEFEND_UNTIL_TIME_LIMIT);
	Assert.Equal(ETF2LTournament.GetStopwatchCaptures(ETF2LTeam_B), 1, "Team B's captures in the pair");

	StartStopwatchHalf();
	CapturePoint(TEAM_BLUE);
	WinByCapture(TEAM_BLUE);
	Assert.Equal(ETF2LTournament.GetStopwatchCaptures(ETF2LTeam_A), 2, "Team A's captures in the pair");
}
