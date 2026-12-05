/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the answers of sm_etf2l_configs status, changelog and check.
 */

// ----------------------------------------------------------------- status

public void Test_StatusSaysTheConfigsAreCurrent() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      PREFIX ... "The ETF2L configs are current: changes up to 20 Sep, all 10 files match "
	                      ... "(last checked for updates 0 min ago).");
}

public void Test_StatusAnsweredWhilePlayerIsNotInGameCanBeAskedAgain() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l_configs status");
	LeaveGameUntilSettled(kaiser);
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "The ETF2L configs are current"),
	             "no answer while not in game");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The ETF2L configs are current");
}

public void Test_StatusNamesTheFilesThatDiffer() {
	Settle();
	ChangeDeployed("etf2l_6v6.cfg", "sv_cheats 1\n");
	DeleteFile(DEST_DIR ... "/etf2l_9v9.cfg");
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      PREFIX ... "The ETF2L configs are NOT current: 2 of 10 files differ from the repository: "
	                      ... "etf2l_6v6.cfg, etf2l_9v9.cfg.");
	Assert.True(DeployedHas("etf2l_6v6.cfg", "sv_cheats 1\n"), "the status replaces nothing");
}

public void Test_StatusTellsWhenTheGameDoesNotFindTheConfigs() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "The server must be restarted once before the game finds the ETF2L configs.");
	Assert.True(LogHas("Restart the server once."), "the missing directory is logged");
}

public void Test_StatusTellsWhenTheRepositoryCannotBeRead() {
	Settle();
	g_LogFails = true;
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "The ETF2L configs could not be compared with the repository, see the server's error log.");
	Assert.True(LogHas("Cannot compare the ETF2L configs with the repository"), "logged");
}

public void Test_StatusWithoutRepository() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The repository of the ETF2L configs is not available yet.");
}

public void Test_StatusBeforeTheFirstDeploymentInAMatchAtTheStart() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The ETF2L configs have not been fetched yet.");
}

public void Test_ServerConsoleGetsTheStatusWithoutACommand() {
	Settle();
	Runner.Command("sm_etf2l_configs");
	Settle();
	Assert.ConsoleContains("The ETF2L configs are current: changes up to 20 Sep, all 10 files match");
}

// -------------------------------------------------------------- changelog

public void Test_ChangelogTellsWhenTheHistoryCannotBeRead() {
	Settle();
	g_LogFails = true;
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs changelog");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "The changes of the ETF2L configs could not be read, see the server's error log.");
	Assert.True(LogHas("Cannot read the history of the ETF2L configs"), "logged");
}

public void Test_ChangelogOfAHistoryWithoutChangesSaysSo() {
	Settle();
	g_LogEmpty = true;
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs changelog");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The ETF2L configs on this server have no changes.");
}

public void Test_ChangelogListsTheChangesOfTheDeployedRevision() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs changelog");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      PREFIX ... "Changes of the ETF2L configs on this server, newest first:");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "  20 Sep 2026: 6v6 season 54 configs");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "whitelists"), "not the newer commits");
}

public void Test_ChangelogListsTheNewestCountFirst() {
	Settle();
	ReleaseUpdate();
	SyncNow();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs changelog -n 2");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "30 Oct 2026: fixed issue with bumper cart spells");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "4 Oct 2026: koth: tournament mode timer");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "whitelists"), "two only");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "readme"), "never a commit outside configs/");
}

/** Deploys a release with eight changes of configs/: the four of the history and four more on 30 Oct. */
void DeployEightChanges() {
	Settle();
	AddFileCommit("6v6 golden cap", TIME_OCT_30 + 3600, "etf2l_6v6.cfg", "// 2\n");
	AddFileCommit("9v9 golden cap", TIME_OCT_30 + 7200, "etf2l_9v9.cfg", "// 2\n");
	AddFileCommit("ultiduo golden cap", TIME_OCT_30 + 10800, "etf2l_ultiduo.cfg", "// 2\n");
	AddFileCommit("stopwatch golden cap", TIME_OCT_30 + 14400, "etf2l_6v6_stopwatch.cfg", "// 2\n");
	ReleaseUpdate();
	SyncNow();
}

public void Test_ChangelogListsFiveChangesWithoutACount() {
	DeployEightChanges();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs changelog");
	Assert.Equal(CountReceived(kaiser, RunnerMessage_Console, " 2026: "), 5, "five changes");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "30 Oct 2026: fixed issue with bumper cart spells");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "koth: tournament mode timer"), "not the sixth");
}

public void Test_ChangelogInChatListsFiveChangesAndAllInTheConsole() {
	DeployEightChanges();
	int kaiser = Runner.ConnectClient("kaiser");
	ChatCommand(kaiser, "sm_etf2l_configs changelog -n 8");
	Assert.Equal(CountReceived(kaiser, RunnerMessage_Chat, " 2026: "), 5, "five changes in chat");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "... and 3 more, see your console.");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "Changes of the ETF2L configs on this server, newest first:");
	Assert.Equal(CountReceived(kaiser, RunnerMessage_Console, " 2026: "), 8, "all eight in the console");
}

public void Test_ChangelogCountIsAtMostFifty() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs changelog --count 51");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "newest first"), "no changelog");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "ERROR: option '--count': 51 is larger than the maximum of 50");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "# sm_etf2l_configs changelog [options]");
}

public void Test_ChangelogTellsAnUpdateThatWaitsForTheMatch() {
	Settle();
	ReleaseUpdate();
	g_InMatch = true;
	SyncNow();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs changelog");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "An update of the ETF2L configs waits for the end of the match.");
}

// ------------------------------------------------------------------ check

public void Test_CheckComparesTheSettingsOfAConfigAndTheConfigsItExecutes() {
	WriteCheckConfigs();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check etf2l_testcheck");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      PREFIX ... "etf2l_testcheck.cfg: 2 of the 5 values it sets differ on the server:");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "  mp_winlimit is \"3\", the config sets \"5\"");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "mp_timelimit"),
	             "the value set last counts, and server_extra.cfg is not read");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "mp_maxrounds"), "10.0 is 10");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "etf2ltest_bounded"),
	             "15 is clamped to the bound 10");
}

public void Test_CheckTakesTheNameInAnyCaseAsLoadDoes() {
	WriteCheckConfigs();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check ETF2L_TestCheck.CFG");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      PREFIX ... "etf2l_testcheck.cfg: 2 of the 5 values it sets differ on the server:");
}

public void Test_CheckShowsTheCodesOfTheValuesAsText() {
	WriteGameConfig("etf2l_testcodes.cfg", "etf2ltest_chat_1 \"{red}:star:\"\n");
	Runner.Command("etf2ltest_chat_1 \":smile:\"");
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check etf2l_testcodes");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "  etf2ltest_chat_1 is \":smile:\", the config sets \"{red}:star:\"");
}

public void Test_CheckNeverShowsTheValuesOfSecretCvars() {
	WriteCheckConfigs();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check etf2l_testcheck");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "etf2ltest_secret_key differs (a protected or secret cvar, its values are not shown)");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Any, "hunter2"), "not the server's value");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Any, "letmein"), "not the config's value");
}

public void Test_CheckNeverShowsTheValuesOfProtectedCvars() {
	WriteGameConfig("etf2l_testprotected.cfg", "etf2ltest_protected \"config-value\"\n");
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check etf2l_testprotected");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "etf2ltest_protected differs (a protected or secret cvar, its values are not shown)");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Any, "server-value"), "not the server's value");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Any, "config-value"), "not the config's value");
}

public void Test_CheckInChatListsFiveDifferencesAndAllInTheConsole() {
	char content[CONTENT_LENGTH];
	for (int i = 1; i <= CHAT_CHECK_CVARS; i++) {
		Format(content, sizeof(content), "%setf2ltest_chat_%d 1\n", content, i);
	}
	WriteGameConfig("etf2l_testchat.cfg", content);
	int kaiser = Runner.ConnectClient("kaiser");
	ChatCommand(kaiser, "sm_etf2l config check etf2l_testchat");
	Assert.Equal(CountReceived(kaiser, RunnerMessage_Chat, "the config sets"), 5, "five differences in chat");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "... and 2 more, see your console.");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "etf2l_testchat.cfg: 7 of the 7 values it sets differ");
	Assert.Equal(CountReceived(kaiser, RunnerMessage_Console, "the config sets"), 7, "all seven in the console");
}

public void Test_CheckOfTheExecutedLastEtf2lConfigMatches() {
	WriteGameConfig("etf2l_testexec.cfg",
	                "// comments, quotes, several commands on a line, sm_cvar, a float, a bound and a nested config\n"
	                ... "mp_timelimit 25 // a comment after a value\n"
	                ... "mp_winlimit \"4\"; mp_maxrounds 7.50\n"
	                ... "sm_cvar etf2ltest_bounded 15\n"
	                ... "echo a command, not a setting\n"
	                ... "exec etf2l_testexecinner\n");
	WriteGameConfig("etf2l_testexecinner.cfg", "mp_timelimit 35\n");
	Runner.Command("exec etf2l_testexec");
	Runner.Frames(2);
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "etf2l_testexec.cfg: all 4 values it sets are those of the server.");
}

public void Test_CheckReportsUnknownCvarsMissingAndSkippedConfigs() {
	WriteCheckConfigs();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check etf2l_testcheck.cfg");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "Cvars it sets that the server does not have, maybe of a missing plugin (1): "
	                      ... "sm_improvedtimers_chat");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "Configs it executes that the server does not have: etf2l_missing.cfg");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "Configs it executes that are not ETF2L's and not compared: server_extra.cfg");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "etf2l_custom"),
	             "the custom config is never named");
}

public void Test_CheckMatchesWhenAllValuesAreTheServers() {
	WriteGameConfig("etf2l_testsame.cfg", "mp_maxrounds 10.0\nsm_cvar mp_winlimit 3\n");
	Runner.Command("mp_maxrounds 10; mp_winlimit 3");
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check etf2l_testsame");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      PREFIX ... "etf2l_testsame.cfg: all 2 values it sets are those of the server.");
}

public void Test_CheckWithoutConfigComparesTheLastEtf2lConfig() {
	Settle();
	WriteCheckConfigs();
	Runner.Command("exec etf2l_testcheck");
	Runner.Command("mp_timelimit 20; mp_winlimit 3; etf2ltest_secret_key hunter2");
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "etf2l_testcheck.cfg: 2 of the 5 values it sets differ");
}

public void Test_CheckWithoutConfigNeedsAnEtf2lConfigOnTheMap() {
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "No ETF2L config ran on this map yet. Name the config to compare, such as etf2l_6v6_5cp.");
}

public void Test_CheckRefusesConfigsThatAreNotEtf2ls() {
	WriteCheckConfigs();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check server_extra");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "\"server_extra\" is no ETF2L config: only etf2l.cfg and the etf2l_* configs can be "
	                      ... "compared.");
	Command(kaiser, "sm_etf2l_configs check etf2l_custom");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "\"etf2l_custom\" is no ETF2L config");
}

public void Test_CheckShowsTheCodesOfTheArgumentAsText() {
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check \"{red}:star:\"");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "\"{red}:star:\" is no ETF2L config");
}

public void Test_CheckOfAConfigTheServerDoesNotHave() {
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check etf2l_nope");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The server has no config etf2l_nope.cfg.");
}

public void Test_CheckReadsAnExecLoopOnce() {
	WriteGameConfig("etf2l_loopa.cfg", "mp_winlimit 1\nexec etf2l_loopb\n");
	WriteGameConfig("etf2l_loopb.cfg", "mp_maxrounds 2\nexec etf2l_loopa\n");
	Runner.Command("mp_winlimit 1; mp_maxrounds 2");
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check etf2l_loopa");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "etf2l_loopa.cfg: all 2 values it sets are those of the server.");
}

public void Test_CheckCutsAChainOfConfigsMoreThan8Deep() {
	for (int level = 0; level < 10; level++) {
		char name[NAME_LENGTH];
		FormatEx(name, sizeof(name), "etf2l_deep%d.cfg", level);
		char content[NAME_LENGTH * 2];
		FormatEx(content, sizeof(content), "mp_winlimit %d\nexec etf2l_deep%d\n", level, level + 1);
		WriteGameConfig(name, content);
	}
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check etf2l_deep0");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "Configs executed more than 8 deep are not compared.");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "mp_winlimit is \"0\", the config sets \"8\"");
}
