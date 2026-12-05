/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the director's steps: when it decides, the pre-roll, the shots
 * sent to SourceTV Manager and the cuts in the log.
 */

// ------------------------------------------------------------ the director

public void Test_NoDecisionsWhileSourceTVIsInactive() {
	Runner.Seconds(2.0);
	Assert.Equal(g_DecidedTicks.Length, 0, "nothing decided");
}

public void Test_NoDecisionsWhileTheDirectorIsDisabled() {
	Runner.Command("sm_etf2l_director_enabled 0");
	int stepped = g_StepRigsCount;
	StartSourceTV();
	Assert.Equal(g_DecidedTicks.Length, 0, "nothing decided");
	Assert.Equal(g_StepRigsCount, stepped, "no rigs stepped");
}

public void Test_DisablingDropsTheQueuedBroadcasts() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	Runner.Command("sm_etf2l_director_preroll 1.0");
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.3);
	Assert.Equal(g_StartShotCount, 1, "decided and put on air");
	int forgotten = g_ForgetCount;
	Runner.Command("sm_etf2l_director_enabled 0");
	Runner.Seconds(1.5);

	Assert.Equal(g_SentShots.Length, 0, "nothing sent once disabled");
	Assert.Equal(g_ForgetCount, forgotten + 1, "the shot on air forgotten");
}

public void Test_HistoryIsPrunedBehindTheBroadcast() {
	StartSourceTV();
	Runner.Seconds(0.5);
	Assert.True(g_PrunedTick > 0, "pruned");
	Assert.True(g_PrunedTick <= SourceTV_GetBroadcastTick(), "at the broadcast tick, not ahead of it");
}

public void Test_HistoryIsPrunedWhileTheDirectorIsDisabled() {
	Runner.Command("sm_etf2l_director_enabled 0");
	StartSourceTV();
	Runner.Seconds(0.5);
	Assert.True(g_PrunedTick > 0, "pruned without directing");
}

public void Test_HistoryIsPrunedTvDelayBehindWithoutSourceTV() {
	Runner.Seconds(g_SourceTVDelay + 1.0);
	int expected = GetGameTickCount() - RoundToCeil(g_SourceTVDelay / GetTickInterval());
	Assert.True(g_PrunedTick > 0 && g_PrunedTick <= expected && g_PrunedTick > expected - 40,
	            "tv_delay behind the server tick, not at %d", g_PrunedTick);
}

public void Test_RigsStepEveryServerTick() {
	int stepped = g_StepRigsCount;
	Runner.Frames(10);
	Assert.Equal(g_StepRigsCount, stepped + 10, "one step a frame");
}

public void Test_DirectorDecidesFourTimesASecond() {
	StartSourceTV();
	int decided = g_DecidedTicks.Length;
	Runner.Seconds(1.0);
	Assert.Equal(g_DecidedTicks.Length - decided, 4, "four steps");
	Assert.Equal(g_FinishStepCount, g_DecidedTicks.Length, "each step finished");
}

public void Test_DirectorDecidesAPrerollAheadOfTheBroadcast() {
	StartSourceTV();
	int decidedTick = g_DecidedTicks.Get(g_DecidedTicks.Length - 1);
	Assert.Equal(decidedTick - g_LastDecideBroadcastTick, PREROLL_TICKS, "the pre-roll");
	Assert.FloatEqual(g_BroadcastDelay, g_SourceTVDelay - float(PREROLL_TICKS) * GetTickInterval(), FLOAT_TOLERANCE,
	                  "the director sees tv_delay less the pre-roll ahead");
}

public void Test_LongerPrerollDecidesFurtherAhead() {
	Runner.Command("sm_etf2l_director_preroll 0.5");
	StartSourceTV();
	int decidedTick = g_DecidedTicks.Get(g_DecidedTicks.Length - 1);
	Assert.Equal(decidedTick - g_LastDecideBroadcastTick, RoundToCeil(0.5 / GetTickInterval()), "the pre-roll");
}

public void Test_ChaseShotGoesToSourceTVWhenTheBroadcastReachesIt() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.6);

	SentShot sent;
	GetLastSent(sent);
	Assert.False(sent.isFixed, "a chase shot");
	Assert.Equal(sent.target1, kaiser, "on the target");
	Assert.Equal(sent.distance, 96, "the broadcast's distance");
	Assert.Equal(sent.phi, 20, "the broadcast's phi");
	Assert.Equal(sent.theta, 30, "the broadcast's theta");
	Assert.False(sent.inEye, "not in the eye");
	Assert.Equal(sent.broadcastTick, g_CutDecidedTick, "sent at the tick it was decided for");
	Assert.FloatEqual(sent.holdSeconds, 7.0, FLOAT_TOLERANCE, "held for its length and the hold margin");
	Assert.Equal(g_StartShotCount, 1, "put on air");
}

public void Test_FirstPersonShotIsSentInTheEye() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 5.0, "kill");
	shot.kind = ShotKind_FirstPerson;
	QueueCut(shot);
	Runner.Seconds(0.6);

	SentShot sent;
	GetLastSent(sent);
	Assert.True(sent.inEye, "in the eye");
}

public void Test_HoldMarginLengthensTheHold() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	Runner.Command("sm_etf2l_director_hold_margin 2.5");
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.6);

	SentShot sent;
	GetLastSent(sent);
	Assert.FloatEqual(sent.holdSeconds, 8.5, FLOAT_TOLERANCE, "the shot's length and the margin");
}

public void Test_FixedShotGoesToSourceTVAsAFixedShot() {
	StartSourceTV();
	float position[3] = {100.0, -200.0, 300.0};
	float angles[3] = {20.0, 135.0, 0.0};
	Shot shot;
	MakeFixedShot(shot, position, angles, 75.0, 0);
	QueueCut(shot);
	Runner.Seconds(0.6);

	SentShot sent;
	GetLastSent(sent);
	Assert.True(sent.isFixed, "a fixed shot");
	Assert.FloatEqual(sent.position[1], -200.0, FLOAT_TOLERANCE, "at the position");
	Assert.FloatEqual(sent.angles[1], 135.0, FLOAT_TOLERANCE, "with the angles");
	Assert.FloatEqual(sent.fov, 75.0, FLOAT_TOLERANCE, "with the field of view");
	Assert.Equal(sent.target, 0, "untargeted");
}

public void Test_FixedShotAfterAFixedShotResetsTheModeOnTheFirstPlayer() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	Shot shot;
	float position[3];
	float angles[3];
	MakeFixedShot(shot, position, angles, 90.0, 0);
	QueueCut(shot);
	Runner.Seconds(0.6);
	QueueCut(shot);
	Runner.Seconds(0.6);

	Assert.True(g_LastAfterFixedShot, "after a fixed shot");
	Assert.Equal(g_LastModeResetTarget, kaiser, "the first player resets the mode");
	Assert.Equal(g_SentShots.Length, 3, "one shot, then a chase and a fixed shot");
	SentShot sent;
	g_SentShots.GetArray(1, sent);
	Assert.False(sent.isFixed, "the mode reset");
	Assert.Equal(sent.target1, kaiser, "on the first player");
	g_SentShots.GetArray(2, sent);
	Assert.True(sent.isFixed, "then the fixed shot");
}

public void Test_KeptShotSendsNothing() {
	StartSourceTV();
	Runner.Seconds(2.0);
	Assert.Equal(g_SentShots.Length, 0, "nothing sent");
	Assert.Equal(g_StartShotCount, 0, "nothing put on air");
}

public void Test_RefusedShotIsAWarning() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	g_SourceTVAcceptsShots = false;
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.6);

	char line[128];
	FormatEx(line, sizeof(line), "[WARNING] [ETF2L|Director] SourceTV Manager refused a shot for broadcast tick %d",
	         g_CutDecidedTick);
	Assert.True(SharedLogContains(line), "the warning");
}

public void Test_CutIsLoggedAtDebugLevel() {
	EnableDebugLog();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.6);
	Assert.True(SharedLogContains("[DEBUG] [ETF2L|Director] Cut: chase on kaiser for 6.0s (fight, score 42)"),
	            "the cut's line");
}

public void Test_CutIsLoggedWithTheCodesOfTheName() {
	EnableDebugLog();
	int faker = ConnectPlayer("{admin}x:smile:", TEAM_RED);
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, faker, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.6);
	Assert.True(SharedLogContains("Cut: chase on {admin}x:smile: for 6.0s"));
}

public void Test_CutOnAPlayerWhoLeftIsLoggedWithTheIndex() {
	EnableDebugLog();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	Runner.Disconnect(kaiser);
	QueueCut(shot);
	Runner.Seconds(0.6);

	char line[64];
	FormatEx(line, sizeof(line), "Cut: chase on #%d for 6.0s (fight, score 42)", kaiser);
	Assert.True(SharedLogContains(line), "the cut's line");
	Assert.Equal(g_FinishStepCount, g_DecidedTicks.Length, "each step finished");
}

public void Test_FixedCutIsLoggedWithItsCamera() {
	EnableDebugLog();
	StartSourceTV();
	float position[3] = {100.0, -200.0, 300.0};
	float angles[3];
	Shot shot;
	MakeFixedShot(shot, position, angles, 90.0, 0);
	QueueCut(shot);
	Runner.Seconds(0.6);
	Assert.True(SharedLogContains("Cut: fixed camera -1 at 100 -200 300 target=0 for 5.0s (captured, score 42)"),
	            "the cut's line");
}

public void Test_CutIsNotLoggedAtInfoLevel() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.6);
	Assert.False(SharedLogContains("Cut: "), "no cut lines");
}
