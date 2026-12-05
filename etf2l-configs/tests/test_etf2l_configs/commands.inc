/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of sm_etf2l_configs update and load, getopt's help and errors, and
 * the cvars.
 */

// ----------------------------------------------------------------- update

public void Test_UpdateNeedsTheConfigFlag() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs update");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "You do not have access to this command");
	Assert.Equal(g_FetchCount, 1, "nothing fetched");
}

public void Test_UpdateNeedsTheConfigFlagAlsoFromAnAdmin() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "You do not have access to this command");
	Assert.Equal(g_FetchCount, 1, "nothing fetched");
}

public void Test_UpdateWithoutChangesSaysSo() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "The ETF2L configs are current, nothing changed.");
}

public void Test_UpdateWhileFetchingIsBusy() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Runner.ClientCommand(admin, "sm_etf2l_configs update");
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console, "The ETF2L configs are being fetched already.");
	Assert.Equal(g_FetchCount, 2, "one fetch for both");
}

public void Test_UpdateWithoutRepository() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console, "The repository of the ETF2L configs is not available yet.");
}

public void Test_UpdateAnsweredWhileTheAdminIsNotInGameCanRunAgain() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	ReleaseUpdate();
	Runner.ClientCommand(admin, "sm_etf2l_configs update");
	LeaveGameUntilSettled(admin);
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "The ETF2L configs are current, nothing changed.");
	Assert.Equal(g_FetchCount, 3, "fetched for both updates");
}

// ------------------------------------------------------------------- load

public void Test_LoadExecutesTheConfigAndShowsTheActivity() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	int kaiser = Runner.ConnectClient("kaiser");
	Command(admin, "sm_etf2l_configs load etf2l_6v6_5cp");
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 1, "executed");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "loaded the ETF2L config 6v6 - 5cp.");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "loaded the ETF2L config 6v6 - 5cp.");
}

public void Test_LoadActivityNamesTheModeInEachReadersLanguage() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	int jonas = Runner.ConnectClient("jonas");
	int german = GetLanguageByCode("de");
	Assert.True(german != -1, "the server knows German");
	SetClientLanguage(jonas, german);
	Command(admin, "sm_etf2l_configs load etf2l_6v6_koth");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "loaded the ETF2L config 6v6 - King of the hill.");
	Assert.ClientReceived(jonas, RunnerMessage_Chat, "hat die ETF2L-Config 6v6 - King of the Hill geladen.");
}

public void Test_LoadIsRefusedWhileTheGameDoesNotFindTheConfigs() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs load etf2l_6v6_5cp");
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 0, "not executed");
	Assert.ClientReceived(admin, RunnerMessage_Console,
	                      "The server must be restarted once before the game finds the ETF2L configs.");
}

public void Test_LoadTakesTheNameWithCfgInAnyCase() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs load ETF2L_9V9_5CP.cfg");
	Assert.Equal(ExecCount("etf2l_9v9_5cp"), 1, "executed");
}

public void Test_LoadOfAFormatTakesTheMapsModeConfig() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs load 6v6");
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 1, "cp_badlands is a 5cp map");
}

public void Test_LoadNeedsTheConfigFlag() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs load etf2l_6v6_5cp");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "You do not have access to this command");
	Assert.Equal(Etf2lExecCount(), 0, "nothing executed");
}

public void Test_LoadIsRefusedDuringAMatch() {
	Settle();
	g_InMatch = true;
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs load etf2l_6v6_5cp");
	Assert.ClientReceived(admin, RunnerMessage_Console, "A match is running: no ETF2L config is loaded now.");
	Assert.Equal(Etf2lExecCount(), 0, "nothing executed");
}

public void Test_LoadRefusesBaseConfigs() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs load etf2l_6v6");
	Assert.ClientReceived(admin, RunnerMessage_Console, "\"etf2l_6v6\" is no ETF2L config that can be loaded.");
	Assert.Equal(Etf2lExecCount(), 0, "nothing executed");
}

public void Test_LoadRefusesTheCustomConfig() {
	Settle();
	ChangeDeployed("etf2l_custom.cfg", "// the owner's\n");
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs load etf2l_custom");
	Assert.ClientReceived(admin, RunnerMessage_Console, "\"etf2l_custom\" is no ETF2L config that can be loaded.");
}

public void Test_LoadRefusesConfigsThatAreNotDeployed() {
	WriteGameConfig("etf2l_6v6_5cp.cfg", "echo a copy in tf/cfg\n");
	Settle();
	DeleteFile(DEST_DIR ... "/etf2l_6v6_5cp.cfg");
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs load etf2l_6v6_5cp");
	Assert.ClientReceived(admin, RunnerMessage_Console, "is no ETF2L config that can be loaded.");
}

public void Test_LoadNeedsAConfig() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs load");
	Assert.Equal(Etf2lExecCount(), 0, "nothing executed");
	Assert.ClientReceived(admin, RunnerMessage_Console, "ERROR: missing required argument <config>");
}

// ----------------------------------------------------------------- getopt

public void Test_HelpOfASubcommand() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l_configs check --help");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "# sm_etf2l_configs check [config]");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "# Compares the values an ETF2L config sets with the server's");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "##   sm_etf2l_configs check etf2l_6v6_5cp");
}

public void Test_WrongCommandLineIsAnsweredWithTheHelp() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l_configs frobnicate");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "ERROR: unknown command 'frobnicate', expected one of: changelog, check, load, status, "
	                      ... "update");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "# sm_etf2l_configs <command>");
}

// ------------------------------------------------------------------- cvars

public void Test_CvarsHaveTheirDefaults() {
	char value[256];
	FindConVar("sm_etf2l_configs_url").GetString(value, sizeof(value));
	Assert.StrEqual(value, DEFAULT_URL);
	Assert.Equal(FindConVar("sm_etf2l_configs_release_only").IntValue, 1);
	Assert.Equal(FindConVar("sm_etf2l_configs_maps").IntValue, 0);
	Assert.Equal(FindConVar("sm_etf2l_configs_interval").IntValue, 3600);
	FindConVar("sm_etf2l_configs_autoload").GetString(value, sizeof(value));
	Assert.StrEqual(value, "");
	FindConVar("sm_etf2l_configs_version").GetString(value, sizeof(value));
	Assert.StrEqual(value, ETF2L_VERSION);
}

public void Test_IntervalIsAtLeastAMinute() {
	ConVar interval = FindConVar("sm_etf2l_configs_interval");
	interval.SetInt(10);
	Assert.Equal(interval.IntValue, 60);
}

public void Test_ConfigFileIsWrittenOnTheFirstStart() {
	Assert.True(FileExists("cfg/sourcemod/etf2l-configs.cfg"), "the config file");
}
