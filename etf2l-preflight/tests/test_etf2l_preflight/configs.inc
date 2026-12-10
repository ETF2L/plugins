/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The configs check.
 */

public void Test_ConfigsCheckFailsWithoutThePlugin() {
	PrepareServer();
	strcopy(g_MissingLibrary, sizeof(g_MissingLibrary), "etf2l-configs");
	AssertChecklistContains("ETF2L configs: the plugin etf2l-configs is not running on this server");
}

public void Test_ConfigsCheckFailsBeforeTheFirstSync() {
	PrepareServer();
	g_HasSynced = false;
	AssertChecklistContains("ETF2L configs: the configs have not been compared with ETF2L's repository yet");
}

public void Test_ConfigsCheckFailsWhenTheLastSyncDidNotDeploy() {
	PrepareServer();
	g_SyncResult = ETF2LConfigsSync_Failed;
	AssertChecklistContains("ETF2L configs: the configs are not those of ETF2L's repository");
}

public void Test_ConfigsCheckFailsWhenNoEtf2lConfigRan() {
	PrepareServer();
	g_LastConfig[0] = '\0';
	AssertChecklistContains("ETF2L configs: no ETF2L config was executed on this map");
}

public void Test_ConfigsCheckFailsWhenValuesDiffer() {
	PrepareServer();
	g_ConfigDifferences = 2;
	AssertChecklistContains("ETF2L configs: 2 values of etf2l_6v6_5cp.cfg differ on the server");
}

public void Test_ConfigsCheckFailsWhenTheConfigIsGone() {
	PrepareServer();
	g_ConfigFound = false;
	AssertChecklistContains("ETF2L configs: the server has no config etf2l_6v6_5cp.cfg");
}

public void Test_ConfigsCheckEscapesTheConfigName() {
	PrepareServer();
	strcopy(g_LastConfig, sizeof(g_LastConfig), "{admin}etf2l_6v6_5cp.cfg");
	g_ConfigFound = false;
	AssertChecklistContains("ETF2L configs: the server has no config {admin}etf2l_6v6_5cp.cfg\n");
}
