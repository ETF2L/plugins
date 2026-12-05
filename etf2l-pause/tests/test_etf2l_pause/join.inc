/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Joining a paused game: the one snapshot for the joining player.
 */

public void Test_JoiningPlayerIsSentOneSnapshotAlone() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	int mirai = Runner.ConnectClient("mirai");
	Assert.True(g_ForceSendCalls > 0, "snapshots are sent in the paused frames");

	g_ReturnValue = true;
	Assert.Equal(CallDetour(DETOUR_SEND, Hook_Pre, kaiser, true), MRES_Supercede, "kaiser is sent nothing");
	Assert.False(g_ReturnValue, "kaiser is sent nothing");
	g_ReturnValue = true;
	Assert.Equal(CallDetour(DETOUR_SEND, Hook_Pre, mirai, true), MRES_Ignored, "mirai is sent the snapshot");
	CallDetour(DETOUR_SEND, Hook_Post, mirai, true);

	Runner.Frames(1);
	Assert.Equal(g_SetPausedCalls, 2, "the clients are told the pause again");
	Assert.True(g_Paused, "still paused");
	int sent = g_ForceSendCalls;
	Runner.Frames(5);
	Assert.Equal(g_ForceSendCalls, sent, "no more snapshots");
}

public void Test_SendAskedForStaysFilteredWhenTheJoinerIsGone() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	int mirai = Runner.ConnectClient("mirai");
	Runner.Frames(1);
	Runner.Disconnect(mirai);
	Runner.Frames(1);
	g_ReturnValue = true;
	Assert.Equal(CallDetour(DETOUR_SEND, Hook_Pre, kaiser, true), MRES_Supercede,
	             "the send asked for while mirai waited goes to nobody else");
	Runner.Frames(1);
	g_ReturnValue = true;
	Assert.Equal(CallDetour(DETOUR_SEND, Hook_Pre, kaiser, true), MRES_Ignored, "the next send is the engine's own");
}

public void Test_JoinOffSendsNoSnapshot() {
	Runner.Command("sm_etf2l_pause_join 0");
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ConnectClient("mirai");
	Assert.Equal(g_ForceSendCalls, 0);
}

public void Test_JoiningPlayerIsWaitedForThreeSeconds() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ConnectClient("mirai");
	Runner.Seconds(3.0);
	int sent = g_ForceSendCalls;
	Runner.Frames(5);
	Assert.Equal(g_ForceSendCalls, sent, "no more snapshots after three seconds");
}

public void Test_JoinDuringAPauseByTheGameSendsNoSnapshot() {
	g_Paused = true;
	Runner.Frames(1);
	Runner.ConnectClient("mirai");
	Runner.Frames(1);
	Assert.Equal(g_ForceSendCalls, 0);
	Assert.Equal(g_SetPausedCalls, 0, "the pause keeps its end");
}

public void Test_JoinWhileRunningSendsNoSnapshot() {
	Runner.ConnectClient("mirai");
	Assert.Equal(g_ForceSendCalls, 0);
	g_ReturnValue = true;
	Assert.Equal(CallDetour(DETOUR_SEND, Hook_Pre, 1, true), MRES_Ignored);
}
