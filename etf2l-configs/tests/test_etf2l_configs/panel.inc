/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the configs panel and its subpanels.
 */

// ------------------------------------------------------------------ panel

public void Test_PanelShowsTheActionsToEveryone() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_config");
	Assert.ClientMenu(kaiser, "ETF2L - Configs");
	Assert.ClientMenu(kaiser, "Last check: 0 min ago");
	Assert.ClientMenu(kaiser, "Last update: 20 September 2026");
	Assert.ClientMenu(kaiser, "->1. Check for updates");
	Assert.ClientMenu(kaiser, "->2. Show changelog");
	Assert.ClientMenu(kaiser, "->3. Verify");
	Assert.ClientMenu(kaiser, "0. Exit");
	Assert.False(HasMenu(kaiser, "Load"), "no load section");
}

public void Test_PanelShowsTheLoadSectionToThoseWhoMayLoad() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Runner.ClientCommand(admin, "sm_etf2l_configs");
	Assert.ClientMenu(admin, "Current map: cp_badlands");
	Assert.ClientMenu(admin, "->4. Load: 6v6 - 5cp");
	Assert.ClientMenu(admin, "->5. Load: 9v9 - 5cp");
	Assert.ClientMenu(admin, "->6. Load custom");
}

public void Test_PanelLeavesOutLoadKeysOfConfigsThatAreNotDeployed() {
	Settle();
	Runner.ChangeMap("koth_product_final");
	int admin = ConnectConfigAdmin("tobi");
	Runner.ClientCommand(admin, "sm_config");
	Assert.ClientMenu(admin, "->4. Load: 6v6 - King of the hill");
	Assert.False(HasMenu(admin, "5."), "there is no 9v9 koth config");
}

public void Test_PanelHasTheOneConfigOfUltiduoOnKeyFour() {
	Settle();
	Runner.ChangeMap("ultiduo_baloo");
	int admin = ConnectConfigAdmin("tobi");
	Runner.ClientCommand(admin, "sm_config");
	Assert.ClientMenu(admin, "->4. Load: Ultiduo");
	Assert.False(HasMenu(admin, "5."), "no key 5");
}

public void Test_PanelLoadKeyLoadsTheConfig() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Runner.ClientCommand(admin, "sm_config");
	Runner.SelectMenu(admin, 4);
	Settle();
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 1, "executed");
	Assert.ClientMenu(admin, "ETF2L - Configs", "the panel is shown again");
}

public void Test_PanelLoadCustomListsTheLoadableConfigsByGroup() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Runner.ClientCommand(admin, "sm_config");
	Runner.SelectMenu(admin, 6);
	Assert.ClientMenu(admin, "ETF2L - Load custom config");
	Runner.SelectMenuItem(admin, "6v6");
	Assert.ClientMenu(admin, "ETF2L - Load 6v6 config");
	Assert.ClientMenu(admin, "1. 5cp");
	Assert.ClientMenu(admin, "2. King of the hill");
	Assert.ClientMenu(admin, "3. Stopwatch");
	Assert.False(HasMenu(admin, "4."), "no base config");
	Runner.SelectMenuItem(admin, "Stopwatch");
	Settle();
	Assert.Equal(ExecCount("etf2l_6v6_stopwatch"), 1, "executed");
}

public void Test_PanelLoadCustomOtherModesListsUltiduo() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Runner.ClientCommand(admin, "sm_config");
	Runner.SelectMenu(admin, 6);
	Runner.SelectMenuItem(admin, "Other modes");
	Assert.ClientMenu(admin, "1. old", "a config without a phrase is named by its name, sorted by it");
	Assert.ClientMenu(admin, "2. Ultiduo");
	Assert.False(HasMenu(admin, ". custom"), "never the custom config");
}

public void Test_PanelCheckForUpdatesTellsPlayersTheStatus() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_config");
	Runner.SelectMenu(kaiser, 1);
	Settle();
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "The ETF2L configs are current");
	Assert.Equal(g_FetchCount, 1, "nothing fetched");
}

public void Test_PanelCheckForUpdatesSyncsForThoseWhoMayUpdate() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Runner.ClientCommand(admin, "sm_config");
	Runner.SelectMenu(admin, 1);
	Settle();
	Assert.Equal(g_FetchCount, 2, "fetched");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "The ETF2L configs are current, nothing changed.");
}

public void Test_PanelChangelogAnswersInChat() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_config");
	Runner.SelectMenu(kaiser, 2);
	Settle();
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "20 Sep 2026: 6v6 season 54 configs");
}

public void Test_PanelVerifyTellsTheStatusThenTheSettingsCheck() {
	Settle();
	WriteCheckConfigs();
	Runner.Command("exec etf2l_testcheck");
	Runner.Command("mp_timelimit 20; mp_winlimit 3; etf2ltest_secret_key hunter2");
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_config");
	Runner.SelectMenu(kaiser, 3);
	Settle();
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "The ETF2L configs are current");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "etf2l_testcheck.cfg: 2 of the 5 values it sets differ");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "mp_winlimit is \"3\", the config sets \"5\"");
}

public void Test_PanelOpensOnlyInTheGame() {
	Runner.Command("sm_config");
	Assert.ConsoleContains("The configs panel opens only in the game.");
}
