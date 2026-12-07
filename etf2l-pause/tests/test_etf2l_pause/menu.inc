/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The entry of the ETF2L menu.
 */

public void Test_MenuEntryOpensThePanelWithBack() {
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.ClientCommand(tobi, "sm_etf2l");
	Runner.SelectMenuItem(tobi, "Pause");
	Assert.ClientMenu(tobi, "->6. Pause now");
	Assert.ClientMenu(tobi, "->0. Back");
	Runner.SelectMenu(tobi, KEY_ZERO);
	Assert.ClientMenu(tobi, "ETF2L\n");
}

public void Test_MenuEntryShowsThePause() {
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.Command("pause");
	Runner.Seconds(2.0);
	Runner.ClientCommand(tobi, "sm_etf2l");
	Assert.ClientMenu(tobi, "->1. Pause (paused 00:02)");
}

public void Test_MenuEntryShowsTheCountdown() {
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.Command("pause");
	Runner.Command("unpause");
	Runner.ClientCommand(tobi, "sm_etf2l");
	Assert.ClientMenu(tobi, "->1. Pause (unpausing)");
}

public void Test_MenuEntryShowsTheRequest() {
	Runner.Command("sm_etf2l_pause_manual_limit 0; sm_etf2l_pause_agree 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	Runner.ClientCommand(kaiser, "pause");
	Runner.ClientCommand(zed, "sm_etf2l");
	Assert.ClientMenu(zed, "->1. Pause (Red asks)");
}
