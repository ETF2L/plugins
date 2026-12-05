/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the map pools: the groups and their merged pools, the archive
 * fallback of 6v6, the load (waiting players, failures, stored answers) and
 * the home team's group.
 */

// ------------------------------------------------------- groups and pools

public void Test_GroupsShowEveryGroupWithItsMapCount() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps");
	Assert.ClientMenu(player, "ETF2L maps\n->1. 6v6 (9 maps)\n->2. 9v9 (11 maps)\n->3. Other modes (3 maps)\n");
}

public void Test_SixVsSixFallsBackToTheNewestArchivedSeason() {
	WaitForPools();
	int player = ConnectPlayer();
	OpenGroup(player, "6v6");
	Assert.ClientMenu(player, "ETF2L maps: 6v6\nfrom the archived 6v6 Season 52 (Summer 2026)\n");
}

public void Test_ArchiveFallbackStopsAtAnOlderSeason() {
	WaitForPools();
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/competition/1019"), 1, "the season's first competition");
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/competition/1007"), 0, "season 51 is not asked for");
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/competition/1045"), 0, "a cup is no season");
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/competition/list?archived=1&limit=100&page=2"), 0,
	             "the first archived page holds the whole season");
}

public void Test_ArchivedSeasonMergesAllItsCompetitions() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps");
	Assert.ConsoleContains("[ETF2L|Maps] 6v6, 9 maps:");
	Assert.ConsoleContains("  from the archived 6v6 Season 52 (Summer 2026): Fresh 3rd Place\n");
	Assert.ConsoleContains("  from the archived 6v6 Season 52 (Summer 2026): Top Division\n");
	Assert.ConsoleContains("  from the archived 6v6 Season 52 (Summer 2026)\n");
}

public void Test_SixVsSixListsTheWholePoolOfTheArchivedSeason() {
	WaitForPools();
	char listing[CONSOLE_LENGTH];
	GetGroupListing("6v6", listing, sizeof(listing));
	Assert.StrContains(listing, "9 maps:\n");
	Assert.StrContains(listing, "\n  cp_granary_pro_rc17a3 (not on the server)\n  cp_gullywash_f9 (not on the server)\n"
	                   ... "  cp_metalworks_f7 (not on the server)\n  cp_process_f12\n"
	                   ... "  cp_subbase_b3a (not on the server)\n  cp_sunshine (current map)\n"
	                   ... "  koth_bagel_rc12 (not on the server)\n  koth_govan_rc2 (not on the server)\n"
	                   ... "  koth_product_final\n");
}

public void Test_ArchivedSeasonListsEveryCompetitionOfItsSeasonAndNoOther() {
	WaitForPools();
	char listing[CONSOLE_LENGTH];
	GetGroupListing("6v6", listing, sizeof(listing));
	Assert.Equal(CountInText(listing, "\n  from the archived 6v6 Season 52 (Summer 2026)"), 16,
	             "the season's competitions");
	Assert.Equal(CountInText(listing, "\n  from "), 16, "no other competition");
}

public void Test_RunningSixVsSixNeedsNoArchive() {
	WaitForPools();
	int player = ConnectPlayer();
	OpenGroup(player, "6v6");
	Assert.ClientMenu(player, "ETF2L maps: 6v6\n");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Menu, "archived"), "no archived season");
	Assert.ClientMenu(player, "cp_reckoner_rc6");
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/competition/list?archived=1*"), 0,
	             "the archive is not asked for");
}

public void Test_CompetitionListedTwiceIsLoadedOnce() {
	WaitForPools();
	char listing[CONSOLE_LENGTH];
	GetGroupListing("6v6", listing, sizeof(listing));
	Assert.Equal(CountInText(listing, "from 6v6 Season 53 (Autumn 2026): Premiership"), 1, "listed once");
	Assert.StrContains(listing, "cp_reckoner_rc6");
}

public void Test_NineVsNineMergesTheRunningCompetitionsSorted() {
	WaitForPools();
	Runner.ClearConsole();
	Runner.Command("sm_etf2l_maps");
	char console[CONSOLE_LENGTH];
	Runner.GetConsole(console, sizeof(console));
	Assert.StrContains(console, "[ETF2L|Maps] 9v9, 11 maps:\n");
	Assert.StrContains(console, "  from Crit or Treat! Highlander One-Night-Cup\n");
	Assert.StrContains(console, "  from Highlander Season 36 (Autumn 2026): High\n");
	Assert.StrContains(console,
	                   "  cp_steel_f12 (not on the server)\n  koth_ashville_final2 (not on the server)\n"
	                   ... "  koth_product_final\n  koth_proot_b5b (not on the server)\n"
	                   ... "  koth_slasher (not on the server)\n  koth_trainsawlaser (not on the server)\n"
	                   ... "  pl_bloodwater (not on the server)\n  pl_hasslecastle (not on the server)\n"
	                   ... "  pl_swiftwater_final1 (not on the server)\n  pl_upward_f12 (not on the server)\n"
	                   ... "  pl_vigil_rc10 (not on the server)\n");
}

public void Test_InvalidMapNamesAreLeftOut() {
	WaitForPools();
	Runner.ClearConsole();
	Runner.Command("sm_etf2l_maps");
	char console[CONSOLE_LENGTH];
	Runner.GetConsole(console, sizeof(console));
	Assert.StrContains(console, "[ETF2L|Maps] Other modes, 3 maps:\n  from Ultiduo Test Cup\n"
	                   ... "  cp_sunshine (current map)\n  koth_product_final\n"
	                   ... "  ultiduo_baloo_v2 (not on the server)\n");
	Assert.True(StrContains(console, "e2e_evil") == -1, "a path is no map");
	Assert.True(StrContains(console, "ultiduo_xxx") == -1, "a name of 64 characters is no map");
}

public void Test_InvalidMapNamesAreLogged() {
	WaitForPools();
	Assert.True(SharedLogContains("lists \"../../cfg/e2e_evil\", which is no valid map name"), "the path");
	Assert.True(SharedLogContains("lists \"ultiduo_xxxxxxxxxxxxxxxx"), "the name of 64 characters");
	Assert.True(SharedLogContains("which is no valid map name; it is left out"));
}

public void Test_InvalidMapNameIsLoggedAsWritten() {
	WaitForPools();
	Assert.True(SharedLogContains("lists \"{admin}x:smile:\", which is no valid map name"));
}

public void Test_GroupWithoutMapsIsNotShownWithoutOtherModes() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps");
	Assert.ClientMenu(player, "->1. 6v6 (9 maps)\n->2. 9v9 (11 maps)\n");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Menu, "Other modes"));
}

public void Test_MenuSaysSoWhenThereAreNoCompetitions() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps");
	Assert.ClientReceived(player, RunnerMessage_Chat, "ETF2L lists no maps right now.");
	char menu[256];
	Assert.False(Runner.GetClientMenu(player, menu, sizeof(menu)), "no menu");
}

public void Test_ConsoleIsToldWhenThereAreNoCompetitions() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps");
	Assert.ConsoleContains("ETF2L lists no maps right now.");
}

// ------------------------------------------------------------------ load

public void Test_PlayerWhoAsksDuringTheLoadGetsTheMenuWhenItIsThere() {
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps");
	Assert.ClientReceived(player, RunnerMessage_Chat,
	                      "The maps are being loaded from ETF2L; the menu opens when they are there.");
	char menu[256];
	Assert.False(Runner.GetClientMenu(player, menu, sizeof(menu)), "no menu yet");
	Runner.Frames(200 + LOAD_FRAMES);
	Assert.ClientMenu(player, "->1. 6v6 (9 maps)");
}

public void Test_ConsoleIsToldTheMapsAreLoadingDuringTheLoad() {
	Runner.Command("sm_etf2l_maps");
	Assert.ConsoleContains("The maps are being loaded from ETF2L");
}

public void Test_FailedLoadIsToldToTheWaitingPlayer() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps");
	Assert.ClientReceived(player, RunnerMessage_Chat, "The maps are being loaded from ETF2L");
	Runner.Frames(LOAD_FRAMES);
	Assert.ClientReceived(player, RunnerMessage_Chat, "The maps could not be loaded from ETF2L. Try again later.");
}

public void Test_MenuKeepsItsMapsWhenTheLoadOfTheNextMapFails() {
	WaitForPools();
	ForgetStoredAnswers();
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, API_URL ... "/competition/list*", RunnerHttpFailure_Io);
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(LOAD_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(RUNNING_LIST_URL), 2, "the second map asked again");
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps");
	Assert.ClientMenu(player, "->1. 6v6 (9 maps)");
}

public void Test_NextMapUsesTheStoredAnswers() {
	WaitForPools();
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(LOAD_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(RUNNING_LIST_URL), 1, "asked once, on the first map");
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/competition/1050"), 1);
}

// ------------------------------------------------------------- home team

public void Test_SixVsSixHomeTeamOpensTheMenuWithItsMaps() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps");
	Assert.ClientMenu(player, "ETF2L maps: 6v6\nfrom the archived 6v6 Season 52 (Summer 2026)\n");
	Assert.ClientMenu(player, "->0. Exit", "nothing to go back to");
}

public void Test_HighlanderHomeTeamListsOnlyNineVsNine() {
	WaitForPools();
	Runner.ClearConsole();
	Runner.Command("sm_etf2l_maps");
	Assert.ConsoleContains("[ETF2L|Maps] 9v9, 11 maps:");
	Assert.ConsoleNotContains("6v6, 9 maps");
	Assert.ConsoleNotContains("Other modes, 3 maps");
}

public void Test_OtherHomeTeamShowsEveryGroup() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps");
	Assert.ClientMenu(player, "->1. 6v6 (9 maps)\n->2. 9v9 (11 maps)\n->3. Other modes (3 maps)\n");
}
