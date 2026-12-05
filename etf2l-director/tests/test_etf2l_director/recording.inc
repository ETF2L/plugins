/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of a recording: the timeline log, the shots in the demo and the
 * recording's tail.
 */

// -------------------------------------------------------------- recording

public void Test_RecordingOpensTheTimelineLogForItsDemo() {
	StartRecording("demos/match-cp_badlands.dem");
	Assert.Equal(g_OpenLogCount, 1, "opened");
	Assert.StrEqual(g_OpenLogDemo, "demos/match-cp_badlands.dem", "for the demo");
	Assert.Equal(g_OpenLogTick, GetGameTickCount(), "at the server tick");
	Assert.FloatEqual(g_OpenLogDelay, g_SourceTVDelay, FLOAT_TOLERANCE, "with tv_delay");
	Assert.FloatEqual(g_OpenLogTickInterval, GetTickInterval(), FLOAT_TOLERANCE, "with the tick interval");
	Assert.StrEqual(g_OpenLogMap, "cp_badlands", "on the map");
}

public void Test_TimelineLogThatCannotOpenIsAnError() {
	g_OpenLogSucceeds = false;
	StartRecording("demos/match.dem");
	Assert.True(SharedLogContains("[ERROR] [ETF2L|Director] Cannot open the timeline log of demos/match.dem"),
	            "the error");
}

public void Test_RecordingStopClosesTheTimelineLog() {
	StartRecording("demos/match.dem");
	int closed = g_CloseLogCount;
	StopRecording();
	Assert.Equal(g_CloseLogCount, closed + 1, "closed");
	Assert.False(g_IsLogOpen, "no log open");
}

public void Test_TimelineLogNotWrittenWholeIsAnError() {
	StartRecording("demos/{red}:star:.dem");
	g_CloseLogSucceeds = false;
	StopRecording();
	Assert.True(SharedLogContains("[ERROR] [ETF2L|Director] The timeline log of demos/{red}:star:.dem " ...
	                              "was not written whole"),
	            "the error, with the demo's codes as text");
}

public void Test_RecordingStopWithDemoEventsKeepsTheLogOpenForTheTail() {
	StartDemoRecording();
	int closed = g_CloseLogCount;
	StopRecording();
	Assert.Equal(g_CloseLogCount, closed, "open after SourceTV Manager's stop");
	CallForward("OnDemoRecordingStopped");
	Assert.Equal(g_CloseLogCount, closed + 1, "closed after demoadddata's stop");
}

public void Test_StatusShowsTheDemoEventsWhileRecording() {
	StartSourceTV();
	StartDemoRecording();
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "demo_events=1");
}

// ---------------------------------------------------------------- the demo

public void Test_ShotGoesIntoTheDemoAtItsDemoTick() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	int startTick = GetGameTickCount();
	StartDemoRecording();
	Runner.Seconds(1.5);
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.3);

	char expected[128];
	FormatEx(expected, sizeof(expected), "%d hltv_chase target1=%d target2=0 distance=96 phi=20 theta=30 ineye=0",
	         g_CutDecidedTick - startTick, kaiser);
	Assert.True(DemoEventsContain(expected), "the event at the demo tick of its broadcast tick");
}

public void Test_FixedShotGoesIntoTheDemoAsHltvFixed() {
	StartSourceTV();
	StartDemoRecording();
	Runner.Seconds(1.5);
	float position[3] = {100.7, -200.7, 300.2};
	float angles[3] = {20.9, 135.5, 0.0};
	Shot shot;
	MakeFixedShot(shot, position, angles, 75.0, 0);
	QueueCut(shot);
	Runner.Seconds(0.3);
	Assert.True(DemoEventsContain("hltv_fixed posx=100 posy=-200 posz=300 theta=20 phi=135 target=0 fov=75.0"),
	            "whole numbers cut toward zero");
}

public void Test_ShotOnAirAtTheRecordingStartGoesInAtDemoTickZero() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.6);
	StartDemoRecording();
	Runner.Seconds(1.0);
	StopDemoRecording();

	char expected[64];
	FormatEx(expected, sizeof(expected), "0 hltv_chase target1=%d", kaiser);
	Assert.True(DemoEventsContain(expected), "the opening shot at demo tick 0");
}

public void Test_NoDemoEventsWithoutARecording() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	Runner.Seconds(0.6);
	Assert.Equal(g_DemoEvents.Length, 0, "no demo events");
}

public void Test_RecordingStopDecidesTheTail() {
	EnableDebugLog();
	StartSourceTV();
	StartDemoRecording();
	Runner.Seconds(1.0);
	int lastLiveTick = g_DecidedTicks.Get(g_DecidedTicks.Length - 1);
	int stopTick = GetGameTickCount();
	int decided = g_DecidedTicks.Length;
	StopDemoRecording();

	Assert.True(g_DecidedTicks.Length > decided, "decided at the stop");
	Assert.Equal(g_DecidedTicks.Get(decided), lastLiveTick + PREROLL_TICKS, "from the step after the last live one");
	int lastTailTick = g_DecidedTicks.Get(g_DecidedTicks.Length - 1);
	Assert.True(lastTailTick <= stopTick && lastTailTick > stopTick - PREROLL_TICKS, "up to the server tick");
	Assert.True(SharedLogContains("[DEBUG] [ETF2L|Director] Decided the recording's last"), "the tail's line");
}

public void Test_SecondTailStartsAfterTheFirst() {
	StartSourceTV();
	StartDemoRecording();
	Runner.Seconds(1.0);
	StopDemoRecording();
	int firstTailEnd = g_DecidedTicks.Get(g_DecidedTicks.Length - 1);
	StartDemoRecording();
	Runner.Seconds(0.3);
	int decided = g_DecidedTicks.Length;
	StopDemoRecording();

	Assert.True(g_DecidedTicks.Length > decided, "decided at the second stop");
	Assert.True(g_DecidedTicks.Get(decided) > firstTailEnd, "after the first tail's last tick, not again from %d",
	            g_DecidedTicks.Get(decided));
}

public void Test_NoLiveDecisionsWhileTheTailIsOnAir() {
	StartSourceTV();
	StartDemoRecording();
	Runner.Seconds(1.0);
	StopDemoRecording();
	int decided = g_DecidedTicks.Length;
	Runner.Seconds(0.5);
	Assert.Equal(g_DecidedTicks.Length, decided, "nothing decided before the broadcast passes the tail");
	Runner.Seconds(1.0);
	Assert.True(g_DecidedTicks.Length > decided, "live decisions again afterwards");
}

public void Test_TailShotGoesLiveWhenTheBroadcastReachesIt() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	StartSourceTV();
	StartDemoRecording();
	Runner.Seconds(1.0);
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	StopDemoRecording();
	Assert.Equal(g_SentShots.Length, 0, "held back");
	Runner.Seconds(1.5);

	SentShot sent;
	GetLastSent(sent);
	Assert.Equal(sent.target1, kaiser, "the tail's shot");
	Assert.Equal(sent.broadcastTick, g_CutDecidedTick, "when the broadcast reached it");
}

public void Test_TailLineTellsItsLengthAndBroadcasts() {
	EnableDebugLog();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	g_SourceTVDelay = 5.0;
	StartSourceTV();
	Runner.Seconds(g_SourceTVDelay);
	StartDemoRecording();
	Runner.Seconds(1.0);
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	int decided = g_DecidedTicks.Length;
	int stopTick = GetGameTickCount();
	StopDemoRecording();

	float seconds = float(stopTick - g_DecidedTicks.Get(decided)) * GetTickInterval();
	Assert.True(FloatAbs(seconds - g_SourceTVDelay) < 1.0, "about tv_delay seconds, not %.2f", seconds);
	char expected[128];
	FormatEx(expected, sizeof(expected), "Decided the recording's last %.1fs: 1 broadcasts until broadcast tick %d",
	         seconds, stopTick);
	Assert.True(SharedLogContains(expected), "the tail's line with its one broadcast");
}

public void Test_TailQueueIsEmptyOnceTheBroadcastPassesIt() {
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	StartSourceTV();
	StartDemoRecording();
	Runner.Seconds(1.0);
	Shot shot;
	MakeChaseShot(shot, kaiser, 6.0, "fight");
	QueueCut(shot);
	int stopTick = GetGameTickCount();
	StopDemoRecording();
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	char expected[64];
	FormatEx(expected, sizeof(expected), "queued_broadcasts=1 tail_until=%d", stopTick);
	Assert.ClientReceived(kaiser, RunnerMessage_Any, expected, "the tail queued");

	Runner.Seconds(g_SourceTVDelay + 0.5);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "queued_broadcasts=0 tail_until=0", "the tail sent");
}
