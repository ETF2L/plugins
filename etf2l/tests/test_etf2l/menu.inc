/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the menu of sm_etf2l: its entries, their order, labels and
 * access, selecting them, and Back to SourceMod's admin menu.
 */
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - tests the message stocks with literal text

// ------------------------------------------------------------------ menu

public void Test_PlayerGetsTheMenuSortedByOrder() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, PLAYER_MENU);
	Assert.ClientMenu(kaiser, "->0. Exit");
}

public void Test_EqualOrdersAreSortedById() {
	ETF2L_AddMenuEntry("aaa", "First by id", Menu_OnSelect, 10);
	ETF2L_AddMenuEntry("zzz", "Last by id", Menu_OnSelect, 10);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "->1. First by id\n->2. Beta\n->3. Last by id\n->4. Other\n");
}

public void Test_DisplayCallbackMakesTheLabelForEachPlayer() {
	int kaiser = Runner.ConnectClient("kaiser");
	int mirai = Runner.ConnectClient("mirai");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.ClientCommand(mirai, "sm_etf2l");
	Assert.ClientMenu(kaiser, "->3. Alpha for kaiser\n");
	Assert.ClientMenu(mirai, "->3. Alpha for mirai\n");
}

public void Test_AdminWithTheFlagSeesTheEntryForAdmins() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_CONFIG);
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "ETF2L\n->1. Admin only\n->2. Beta\n");
}

public void Test_RootAdminSeesTheEntryForAdmins() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_ROOT);
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "->1. Admin only\n");
}

public void Test_MenuOverrideShowsAnEntryToEveryone() {
	AddCommandOverride("sm_etf2l_menu_admin", Override_Command, 0);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "ETF2L\n->1. Admin only\n->2. Beta\n");
}

public void Test_MenuOverrideHidesAnEntry() {
	AddCommandOverride("sm_etf2l_menu_beta", Override_Command, ADMFLAG_ROOT);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "ETF2L\n->1. Other\n");
}

public void Test_SubcommandOverrideDoesNotChangeTheMenu() {
	AddCommandOverride("sm_etf2l_beta", Override_Command, ADMFLAG_ROOT);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "->1. Beta\n");
}

public void Test_SelectingAnEntryCallsItsPlugin() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Beta");
	AssertEvent("selected beta by kaiser came-from-menu=1");
	Assert.False(HasMenu(kaiser), "the menu closed");
}

public void Test_SelectingAnEntryOfAnotherPluginCallsThatPlugin() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Other");
	Assert.ConsoleContains("etf2l-test-other: selected other came-from-menu=1");
}

public void Test_CameFromMenuIsFalseOutsideTheSelectCallback() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Beta");
	Assert.False(ETF2L_CameFromMenu(kaiser));
}

public void Test_CameFromMenuIsFalseForThePluginsOfOtherEntries() {
	ETF2L_AddMenuEntry("probe", "Probe", Menu_OnSelect, 1);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Other");
	Assert.ConsoleContains("came-from-menu=1");
	Assert.False(ETF2L_CameFromMenu(kaiser), "this plugin's entry was not selected");
}

public void Test_EntryRemovedAfterTheMenuWasShownIsToldGone() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	ETF2L_RemoveMenuEntry("beta");
	Runner.SelectMenuItem(kaiser, "Beta");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "[ETF2L] This menu entry is no longer available.");
	AssertNoEvent("selected beta");
}

public void Test_EntryOfAnUnloadedPluginIsToldGone() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	UnloadPlugin(OTHER_PLUGIN);
	Runner.SelectMenuItem(kaiser, "Other");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "This menu entry is no longer available.");
	LoadPlugin(OTHER_PLUGIN);
}

public void Test_EntryWhoseAccessWasTakenIsToldGone() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_CONFIG);
	Runner.ClientCommand(kaiser, "sm_etf2l");
	SetUserFlagBits(kaiser, 0);
	Runner.SelectMenuItem(kaiser, "Admin only");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "This menu entry is no longer available.");
	AssertNoEvent("selected admin");
}

public void Test_DisplayCallbackMayChangeTheEntriesWhileTheMenuIsBuilt() {
	ETF2L_AddMenuEntry("shifty", "Shifty", Menu_OnSelect, 35, 0, Menu_OnDisplayShifty);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	AssertEvent("shifty removed=1");
	char menu[MENU_LENGTH];
	GetMenu(kaiser, menu, sizeof(menu));
	Assert.True(StrContains(menu, "Beta") != -1 && StrContains(menu, "Late") == -1,
	            "built from the entries before:\n%s", menu);
	Runner.ClientCommand(kaiser, "sm_etf2l");
	GetMenu(kaiser, menu, sizeof(menu));
	Assert.True(StrContains(menu, "Beta") == -1 && StrContains(menu, "Late") != -1,
	            "the next menu has the entries as they are now:\n%s", menu);
}

public void Test_EntryCanShowTheMenuAgain() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Again");
	AssertEvent("again shown=1");
	Assert.ClientMenu(kaiser, PLAYER_MENU);
}

public void Test_ExitClosesTheMenu() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenu(kaiser, 10);
	Assert.False(HasMenu(kaiser), "the menu closed");
}

public void Test_MoreThanEightEntriesArePaged() {
	for (int i = 1; i <= 5; i++) {
		char id[8];
		FormatEx(id, sizeof(id), "more%d", i);
		char label[16];
		FormatEx(label, sizeof(label), "More %d", i);
		ETF2L_AddMenuEntry(id, label, Menu_OnSelect, 60 + i);
	}
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "->8. More 3\n \n->9. Next\n->0. Exit");
	Runner.SelectMenuItem(kaiser, "Next");
	Assert.ClientMenu(kaiser, "ETF2L\n->1. More 4\n->2. More 5\n \n->0. Previous");
}

public void Test_ShowMenuIsFalseForABot() {
	int bot = Runner.ConnectBot("Bot01");
	Assert.False(ETF2L_ShowMenu(bot));
}

public void Test_ShowMenuIsFalseWithoutAnEntryForThePlayer() {
	RemoveEveryEntry();
	int kaiser = Runner.ConnectClient("kaiser");
	Assert.False(ETF2L_ShowMenu(kaiser));
	Assert.False(HasMenu(kaiser), "nothing is shown");
	LoadPlugin(OTHER_PLUGIN);
}

public void Test_ShowMenuRefusesAnInvalidClient() {
	g_ErrorClient = 0;
	Runner.ExpectError("Invalid client index 0");
	Runner.Command("test_error showmenu");
}

public void Test_ShowMenuRefusesAClientNotInGame() {
	g_ErrorClient = 5;
	Runner.ExpectError("Client 5 is not in game");
	Runner.Command("test_error showmenu");
}

public void Test_CameFromMenuRefusesAnInvalidClient() {
	g_ErrorClient = MaxClients + 1;
	Runner.ExpectError("Invalid client index");
	Runner.Command("test_error camefrommenu");
}

public void Test_PlayerWithoutAnEntryGetsTheHelp() {
	RemoveEveryEntry();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.False(HasMenu(kaiser), "no empty menu");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "## Commands");
	LoadPlugin(OTHER_PLUGIN);
}

public void Test_PlayerWithNothingIsToldSo() {
	RemoveEveryEntry();
	RemoveEverySubcommand();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.False(HasMenu(kaiser), "no empty menu");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "[ETF2L] sm_etf2l has no subcommands for you.");
	LoadPlugin(OTHER_PLUGIN);
}

public void Test_ServerConsoleWithoutSubcommandsIsToldSo() {
	RemoveEverySubcommand();
	UnloadPlugin(OTHER_PLUGIN);
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l");
	Assert.StrEqual(output, "[ETF2L] sm_etf2l has no subcommands for you.\n");
	LoadPlugin(OTHER_PLUGIN);
}

public void Test_MenuOfAClientIsForgottenWhenTheyLeave() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_admin");
	Runner.SelectMenuItem(kaiser, "Server Commands");
	Runner.SelectMenuItem(kaiser, "ETF2L");
	Runner.Disconnect(kaiser);
	int mirai = Runner.ConnectClient("mirai");
	Assert.Equal(mirai, kaiser, "the same slot");
	Assert.True(ETF2L_ShowMenu(mirai), "shown");
	Assert.ClientMenu(mirai, "->0. Exit", "no Back to the admin menu of the client before");
}

// ------------------------------------------------------------ admin menu

public void Test_AdminMenuHasTheEtf2lItem() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_admin");
	Runner.SelectMenuItem(kaiser, "Server Commands");
	Runner.SelectMenuItem(kaiser, "ETF2L");
	Assert.ClientMenu(kaiser, PLAYER_MENU);
	Assert.ClientMenu(kaiser, "->0. Back");
}

public void Test_BackLeadsToTheAdminMenu() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_admin");
	Runner.SelectMenuItem(kaiser, "Server Commands");
	Runner.SelectMenuItem(kaiser, "ETF2L");
	Runner.SelectMenu(kaiser, 10);
	Assert.ClientMenu(kaiser, "Server Commands");
}

public void Test_AdminMenuHidesTheItemWithoutAnEntry() {
	RemoveEveryEntry();
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_admin");
	Runner.SelectMenuItem(kaiser, "Server Commands");
	char menu[MENU_LENGTH];
	GetMenu(kaiser, menu, sizeof(menu));
	Assert.True(StrContains(menu, "ETF2L") == -1, "no ETF2L item:\n%s", menu);
	LoadPlugin(OTHER_PLUGIN);
}

public void Test_MenuShownAgainFromAnEntryKeepsBackToTheAdminMenu() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_admin");
	Runner.SelectMenuItem(kaiser, "Server Commands");
	Runner.SelectMenuItem(kaiser, "ETF2L");
	Runner.SelectMenuItem(kaiser, "Gamma");
	Runner.SelectMenu(kaiser, 10);
	Assert.ClientMenu(kaiser, PLAYER_MENU);
	Assert.ClientMenu(kaiser, "->0. Back");
	Runner.SelectMenu(kaiser, 10);
	Assert.ClientMenu(kaiser, "Server Commands");
}

public void Test_MenuOpenedByCommandHasNoBackToTheAdminMenu() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_admin");
	Runner.SelectMenuItem(kaiser, "Server Commands");
	Runner.SelectMenuItem(kaiser, "ETF2L");
	Runner.SelectMenu(kaiser, 10);
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "->0. Exit");
}
