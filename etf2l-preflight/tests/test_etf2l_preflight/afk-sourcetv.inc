/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The AFK check and the SourceTV check.
 */

public void Test_AfkCheckFailsWithoutThePlugin() {
	PrepareServer();
	strcopy(g_MissingLibrary, sizeof(g_MissingLibrary), "afk");
	AssertChecklistContains("AFK players: the plugin afk is not running on this server");
}

public void Test_AfkCheckNamesThePlayers() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int numlocked = ConnectRecordingPlayer("numlocked", TEAM_BLU);
	g_Afk[kaiser] = true;
	g_Afk[numlocked] = true;
	AssertChecklistContains("AFK players: AFK: kaiser, numlocked");
}

public void Test_SourceTVCheckFailsWithoutThePlugin() {
	PrepareServer();
	strcopy(g_MissingLibrary, sizeof(g_MissingLibrary), "etf2l-sourcetv");
	AssertChecklistContains("SourceTV: the plugin etf2l-sourcetv is not running on this server");
}

public void Test_SourceTVCheckFailsWithoutSourceTV() {
	PrepareServer();
	g_SourceTV = 0;
	AssertChecklistContains("SourceTV: SourceTV is not on the server");
}
