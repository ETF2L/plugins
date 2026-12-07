/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The pause commands pause, setpause and unpause with sv_pausable 0 and 1,
 * the countdown and its cancel, and a pause or unpause by the game.
 */

public void Test_PauseCommandPausesTheGame() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Assert.True(g_Paused, "paused");
	Assert.Equal(g_SetPausedCalls, 1, "paused through SetPausedForced");
	Received(kaiser, "[ETF2L|Pause] kaiser paused the game.");
}

public void Test_SetpauseCommandPausesTheGame() {
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "setpause");
	Assert.True(g_Paused, "paused");
	Received(kaiser, "kaiser paused the game.");
}

public void Test_ServerConsolePausesAsConsole() {
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Command("pause");
	Assert.True(g_Paused, "paused");
	Received(kaiser, "Console paused the game.");
}

public void Test_PlayerNameShowsAsWritten() {
	int faker = Player("{admin}x:smile:", TEAM_RED);
	PauseBy(faker);
	Received(faker, "[ETF2L|Pause] {admin}x:smile: paused the game.");
}

public void Test_UnpauseWhileRunningDoesNothing() {
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "unpause");
	Runner.Seconds(6.0);
	Assert.Equal(g_SetPausedCalls, 0, "the engine is not called");
	Assert.Equal(Runner.ClientMessageCount(kaiser, RunnerMessage_Chat), 0, "nothing is said");
}

public void Test_PausableZeroBlocksEveryPauseCommand() {
	Runner.Command("sv_pausable 0");
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "pause");
	Runner.ClientCommand(kaiser, "setpause");
	Runner.Command("pause");
	Assert.False(g_Paused, "not paused");
	Assert.Equal(g_SetPausedCalls, 0, "the engine is not called");
	Received(kaiser, "Pausing is turned off on this server (sv_pausable 0).");
}

public void Test_PausableZeroBlocksTheUnpause() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Command("sv_pausable 0");
	Runner.ClientCommand(kaiser, "unpause");
	Runner.Seconds(6.0);
	Assert.True(g_Paused, "still paused");
	NotReceived(kaiser, "is unpausing the game.");
}

public void Test_UnpauseCountsDownAndUnpauses() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Received(kaiser, "[ETF2L|Pause] kaiser is unpausing the game.");
	Received(kaiser, "Unpausing in 5...");
	Runner.Seconds(4.5);
	Received(kaiser, "Unpausing in 1...");
	Assert.True(g_Paused, "still paused before the countdown ends");
	NotReceived(kaiser, "Game unpaused.");
	Runner.Seconds(1.0);
	Assert.False(g_Paused, "unpaused after 5 seconds");
	Received(kaiser, "Game unpaused.");
}

public void Test_PauseInPausedGameStartsTheCountdown() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "pause");
	Received(kaiser, "kaiser is unpausing the game.");
	Runner.Seconds(5.5);
	Assert.False(g_Paused, "unpaused");
}

public void Test_SetpauseInPausedGameDoesNothing() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "setpause");
	Runner.Seconds(6.0);
	Assert.True(g_Paused, "still paused");
	NotReceived(kaiser, "Unpausing in");
}

public void Test_PauseCancelsTheCountdown() {
	int kaiser = Player("kaiser", TEAM_RED);
	int mirai = Player("mirai", TEAM_BLU);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Runner.Seconds(2.0);
	Runner.ClientCommand(mirai, "pause");
	Received(kaiser, "[ETF2L|Pause] mirai cancelled the unpause. The game stays paused.");
	Runner.Seconds(6.0);
	Assert.True(g_Paused, "still paused");
	NotReceived(kaiser, "Game unpaused.");
}

public void Test_SetpauseCancelsTheCountdown() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Runner.ClientCommand(kaiser, "setpause");
	Received(kaiser, "kaiser cancelled the unpause.");
	Runner.Seconds(6.0);
	Assert.True(g_Paused, "still paused");
}

public void Test_UnpauseAfterTheCancelCountsDownAgain() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Runner.Seconds(1.5);
	Runner.ClientCommand(kaiser, "pause");
	Runner.Seconds(6.0);
	Runner.ClearClientMessages(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Received(kaiser, "kaiser is unpausing the game.");
	Received(kaiser, "Unpausing in 5...");
	Runner.Seconds(4.5);
	Assert.True(g_Paused, "still paused before the new countdown ends");
	Runner.Seconds(1.0);
	Assert.False(g_Paused, "unpaused by the new countdown");
}

public void Test_UnpauseDuringCountdownDoesNothing() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Runner.Seconds(2.0);
	Runner.ClientCommand(kaiser, "unpause");
	NotReceived(kaiser, "cancelled the unpause");
	Runner.Seconds(3.5);
	Assert.False(g_Paused, "unpaused by the first countdown");
}

public void Test_CountdownTakesItsSecondsFromTheCvar() {
	Runner.Command("sm_etf2l_pause_countdown 3");
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Received(kaiser, "Unpausing in 3...");
	NotReceived(kaiser, "Unpausing in 4...");
	Runner.Seconds(3.5);
	Assert.False(g_Paused, "unpaused after 3 seconds");
}

public void Test_CountdownZeroUnpausesAtOnce() {
	Runner.Command("sm_etf2l_pause_countdown 0");
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Assert.False(g_Paused, "unpaused");
	NotReceived(kaiser, "Unpausing in");
	Received(kaiser, "Game unpaused.");
}

public void Test_PauseByTheGameIsNoticed() {
	int kaiser = Player("kaiser", TEAM_RED);
	g_Paused = true;
	Runner.Frames(1);
	Assert.FloatEqual(FindConVar("sm_flood_time").FloatValue, 0.0, 0.0001, "the pause chat is on");
	Assert.ClientMenu(kaiser, "Paused for 00:00");
}

public void Test_UnpauseByTheGameEndsTheCountdownSilently() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	g_Paused = false;
	Runner.Frames(1);
	Runner.Seconds(6.0);
	Assert.Equal(g_SetPausedCalls, 1, "the plugin does not unpause again");
	NotReceived(kaiser, "Game unpaused.");
	NotReceived(kaiser, "Unpausing in 4...");
}

public void Test_PauseRightAfterAnUnpauseByTheGameIsANewPause() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(3.0);
	g_Paused = false;
	Runner.ClientCommand(kaiser, "pause");
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Paused for 00:00");
}

public void Test_MapChangeDuringTheCountdownEndsThePause() {
	Runner.Command("sm_flood_time 0.75");
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Runner.ChangeMap("cp_badlands");
	// The engine is unpaused by the new map.
	g_Paused = false;
	Runner.Seconds(6.0);
	Assert.Equal(g_SetPausedCalls, 1, "the countdown does not unpause the new map");
	Assert.FloatEqual(FindConVar("sm_flood_time").FloatValue, 0.75, 0.0001, "sm_flood_time back");
	PauseBy(Player("mirai", TEAM_RED));
	Assert.True(g_Paused, "a new pause on the new map");
}
