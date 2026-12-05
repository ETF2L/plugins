/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the menu and the map panel as admins and players see them, the
 * console listing through the etf2l plugin, and the map change.
 */

// ------------------------------------------------------------------ menu

public void Test_PlayerSeesEveryMapGreyedOutWithMissingOnesMarked() {
	WaitForPools();
	int player = ConnectPlayer();
	OpenGroup(player, "6v6");
	Assert.ClientMenu(player, "\n1. cp_granary_pro_rc17a3 (not on the server)\n2. cp_gullywash_f9 (not on the server)\n"
	                  ... "3. cp_metalworks_f7 (not on the server)\n4. cp_process_f12\n"
	                  ... "5. cp_subbase_b3a (not on the server)\n6. cp_sunshine (current map)\n");
	Assert.Equal(Runner.ClientMenuKeys(player), (1 << 8) | (1 << 9), "only Next and Back");
}

public void Test_AdminSeesDownloadAllAndStartDownloadMarks() {
	WaitForPools();
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Assert.ClientMenu(admin, "\n->1. Download all missing maps (6)\n->2. cp_granary_pro_rc17a3 (start download...)\n"
	                  ... "->3. cp_gullywash_f9 (start download...)\n->4. cp_metalworks_f7 (start download...)\n"
	                  ... "->5. cp_process_f12\n->6. cp_subbase_b3a (start download...)\n7. cp_sunshine (current map)\n"
	                  ... "->8. koth_bagel_rc12 (start download...)\n");
}

public void Test_DownloadAllIsOfferedOnlyForMoreThanOneMissingMap() {
	WaitForPools();
	int admin = ConnectAdmin();
	OpenGroup(admin, "Other modes");
	Assert.ClientMenu(admin, "\n1. cp_sunshine (current map)\n->2. koth_product_final\n"
	                  ... "->3. ultiduo_baloo_v2 (start download...)\n");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Menu, "Download all"));
}

public void Test_BackFromTheMapsShowsTheGroups() {
	WaitForPools();
	int player = ConnectPlayer();
	OpenGroup(player, "9v9");
	Runner.SelectMenu(player, 10);
	Assert.ClientMenu(player, "ETF2L maps\n->1. 6v6 (9 maps)");
}

public void Test_MapFoundOnlyAsAWorkshopMapNotFetchedCountsAsMissing() {
	WaitForPools();
	g_findMapAnswers.SetValue(AVAILABLE_MAP, FindMap_PossiblyAvailable);
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Assert.ClientMenu(admin, "cp_process_f12 (start download...)");
	Assert.ClientMenu(admin, "Download all missing maps (7)");
}

public void Test_MapPanelOfAPackedMapGreysOutDownloadAgain() {
	WaitForPools();
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, AVAILABLE_MAP);
	Assert.ClientMenu(admin, "cp_process_f12\nOn the server in a workshop, VPK or custom/ file; it cannot be "
	                  ... "downloaded again.\n");
	Assert.ClientMenu(admin, "->1. Change to this map\n2. Download again\n");
}

public void Test_MapPanelOfALooseFileOffersDownloadAgain() {
	WaitForPools();
	WriteTextFile("maps/" ... MISSING_MAP ... ".bsp", "VBSPold");
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, MISSING_MAP);
	Assert.ClientMenu(admin, "cp_gullywash_f9\nOn the server: maps/cp_gullywash_f9.bsp\n");
	Assert.ClientMenu(admin, "->1. Change to this map\n->2. Download again\n");
}

public void Test_BackFromTheMapPanelShowsTheMaps() {
	WaitForPools();
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, AVAILABLE_MAP);
	Runner.SelectMenu(admin, 10);
	Assert.ClientMenu(admin, "ETF2L maps: 6v6\n");
}

public void Test_Etf2lMenuEntryOpensTheGroupsWithBackToIt() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l");
	Runner.SelectMenuItem(player, "Maps");
	Assert.ClientMenu(player, "ETF2L maps\n->1. 6v6 (9 maps)");
	Assert.ClientMenu(player, "->0. Back");
	Runner.SelectMenu(player, 10);
	Assert.ClientMenu(player, "ETF2L\n->1. Team\n->2. Maps\n", "the ETF2L menu again");
}

public void Test_GroupsShownAgainFromTheMapsStillLeadBackToTheEtf2lMenu() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l");
	Runner.SelectMenuItem(player, "Maps");
	Runner.SelectMenuItem(player, "6v6 (9 maps)");
	Runner.SelectMenu(player, 10);
	Assert.ClientMenu(player, "ETF2L maps\n->1. 6v6 (9 maps)");
	Runner.SelectMenu(player, 10);
	Assert.ClientMenu(player, "ETF2L\n->1. Team\n->2. Maps\n", "the ETF2L menu again");
}

public void Test_Etf2lSubcommandListsTheMapsInTheConsole() {
	WaitForPools();
	Runner.ClearConsole();
	Runner.Command("sm_etf2l maps");
	Assert.ConsoleContains("[ETF2L|Maps] 6v6, 9 maps:");
	Assert.ConsoleContains("[ETF2L|Maps] 9v9, 11 maps:");
}

// ------------------------------------------------------------ map change

public void Test_AdminChangesTheMapFromTheMapPanel() {
	WaitForPools();
	int admin = ConnectAdmin();
	int player = ConnectPlayer();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, AVAILABLE_MAP);
	Runner.SelectMenuItem(admin, "Change to this map");
	Assert.ClientReceived(player, RunnerMessage_Chat, "Changing the map to cp_process_f12.");
	Runner.Seconds(3.1);
	Runner.Frames(1);
	char map[64];
	GetCurrentMap(map, sizeof(map));
	Assert.StrEqual(map, AVAILABLE_MAP);
}

public void Test_MapChangeWaitsThreeSeconds() {
	WaitForPools();
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, AVAILABLE_MAP);
	Runner.SelectMenuItem(admin, "Change to this map");
	Runner.Seconds(2.8);
	char map[64];
	GetCurrentMap(map, sizeof(map));
	Assert.StrEqual(map, CURRENT_MAP);
	Assert.Equal(g_changelevels.Length, 0);
}

public void Test_MapChangeGoesThroughTheChangelevelCommand() {
	WaitForPools();
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, AVAILABLE_MAP);
	Runner.SelectMenuItem(admin, "Change to this map");
	Runner.Seconds(3.1);
	Assert.Equal(g_changelevels.Length, 1);
	char map[64];
	g_changelevels.GetString(0, map, sizeof(map));
	Assert.StrEqual(map, AVAILABLE_MAP);
}

public void Test_SecondSelectionReplacesTheFirst() {
	WaitForPools();
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, AVAILABLE_MAP);
	Runner.SelectMenuItem(admin, "Change to this map");
	Runner.Seconds(1.0);
	OpenGroup(admin, "9v9");
	Runner.SelectMenuItem(admin, OTHER_AVAILABLE_MAP);
	Runner.SelectMenuItem(admin, "Change to this map");
	Runner.Seconds(3.1);
	Runner.Frames(1);
	Assert.Equal(g_changelevels.Length, 1, "one map change");
	char map[64];
	GetCurrentMap(map, sizeof(map));
	Assert.StrEqual(map, OTHER_AVAILABLE_MAP);
}

public void Test_AdminWhoMayNotDownloadChangesWithoutThePanelWhenDownloadsOff() {
	WaitForPools();
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Assert.ClientMenu(admin, "\n1. cp_granary_pro_rc17a3 (not on the server)\n", "no downloads, no Download all");
	Runner.SelectMenuItem(admin, AVAILABLE_MAP);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Changing the map to cp_process_f12.");
}

public void Test_ChangeOverrideLetsOtherAdminsChange() {
	WaitForPools();
	AddCommandOverride("sm_etf2l_maps_change", Override_Command, ADMFLAG_GENERIC);
	int admin = Runner.ConnectClient("tobi");
	SetUserFlagBits(admin, ADMFLAG_GENERIC);
	OpenGroup(admin, "6v6");
	Assert.ClientMenu(admin, "->4. cp_process_f12\n");
	Runner.SelectMenuItem(admin, AVAILABLE_MAP);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Changing the map to cp_process_f12.");
}
