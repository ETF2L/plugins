/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The freeze: user commands and the simulation of players while paused.
 */

public void Test_UserCommandsAreSkippedWhilePaused() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Assert.Equal(ProcessUsercmds(kaiser, true), MRES_Supercede, "skipped when the engine says paused");
	Assert.Equal(ProcessUsercmds(kaiser, false), MRES_Ignored, "run otherwise");
}

public void Test_FreezeOffRunsUserCommands() {
	Runner.Command("sm_etf2l_pause_freeze 0");
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Assert.Equal(ProcessUsercmds(kaiser, true), MRES_Ignored);
	Assert.Equal(CallDetour(DETOUR_SIMULATE, Hook_Pre, kaiser, false), MRES_Ignored);
}

public void Test_PlayersAreNotSimulatedWhilePaused() {
	int kaiser = Player("kaiser", TEAM_RED);
	Assert.Equal(CallDetour(DETOUR_SIMULATE, Hook_Pre, kaiser, false), MRES_Ignored, "simulated while running");
	PauseBy(kaiser);
	Assert.Equal(CallDetour(DETOUR_SIMULATE, Hook_Pre, kaiser, false), MRES_Supercede, "not while paused");
	UnpauseNow();
	Assert.Equal(CallDetour(DETOUR_SIMULATE, Hook_Pre, kaiser, false), MRES_Ignored, "again after the unpause");
}
