/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The whitelist check.
 */

public void Test_WhitelistTheGameHasNotLoadedFails() {
	g_SourceTV = Runner.ConnectBot("SourceTV");
	AssertChecklistContains("Item whitelist: the game has not loaded cfg/etf2l_whitelist_6v6.txt yet");
}

public void Test_WhitelistChangedSinceTheLastLoadFails() {
	PrepareServer();
	AssertCheckPasses("Item whitelist");
	WriteTextFile("cfg/etf2l_whitelist_9v9.txt", "\"item_whitelist\"\n{\n}\n");
	Runner.Command("mp_tournament_whitelist cfg/etf2l_whitelist_9v9.txt");
	AssertChecklistContains("Item whitelist: the game has not loaded cfg/etf2l_whitelist_9v9.txt yet");
	ReloadWhitelist();
	AssertCheckPasses("Item whitelist");
}

public void Test_WhitelistTheGameDidNotFindFails() {
	PrepareServer();
	Runner.Command("mp_tournament_whitelist cfg/missing.txt");
	ReloadWhitelist();
	AssertChecklistContains("Item whitelist: the game did not find cfg/missing.txt and allows every item");
}

public void Test_WhitelistReadOutsideTournamentModeFails() {
	PrepareServer();
	Runner.Command("mp_tournament 0");
	ReloadWhitelist();
	Runner.Command("mp_tournament 1");
	AssertChecklistContains("Item whitelist: the game did not read cfg/etf2l_whitelist_6v6.txt outside tournament "
	                        ... "mode and allows every item (mp_tournament_restart loads it)");
}

public void Test_NoWhitelistNamedFails() {
	PrepareServer();
	Runner.Command("mp_tournament_whitelist \"\"");
	ReloadWhitelist();
	AssertChecklistContains("Item whitelist: mp_tournament_whitelist names no file");
}

public void Test_WhitelistReadIsLoggedEscaped() {
	PrepareServer();
	Runner.Command("sm_etf2l_log_level debug");
	Runner.Command("mp_tournament_whitelist \"cfg/{admin}whitelist.txt\"");
	ReloadWhitelist();
	Assert.True(SharedLogContains("The game read its item whitelist \"cfg/{admin}whitelist.txt\": not found"),
	            "the file's name is logged as it is");
}
