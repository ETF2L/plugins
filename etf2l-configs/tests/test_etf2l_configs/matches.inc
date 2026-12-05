/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of matches and of applying a deployment: nothing written during a
 * match, the waiting sync, and the last ETF2L config executed again or the
 * map reloaded.
 */

// ---------------------------------------------------------------- matches

public void Test_NoFilesAreWrittenInAMatchAtTheStart() {
	Settle();
	Assert.Equal(g_FetchCount, 1, "fetched");
	Assert.Equal(g_WriteCount, 0, "nothing written");
	Assert.False(DeployedHas("etf2l.cfg"));
}

public void Test_WaitingSyncDeploysWhenTheMatchEndsOnAnEmptyServerInAMatchAtTheStart() {
	Settle();
	EndMatch();
	Assert.True(DeployedHas("etf2l.cfg"), "deployed after the match");
}

public void Test_WaitingSyncDeploysAfterAResetInAMatchAtTheStart() {
	Settle();
	g_InMatch = false;
	Call_StartForward(g_OnReset);
	Call_Finish();
	Runner.Seconds(1.1);
	Settle();
	Assert.True(DeployedHas("etf2l.cfg"), "deployed after the reset");
}

public void Test_WaitingSyncWaitsForTheLastPlayerInAMatchAtTheStart() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	EndMatch();
	Assert.False(DeployedHas("etf2l.cfg"), "not while a player is on the server");
	Runner.Disconnect(kaiser);
	Settle();
	Assert.True(DeployedHas("etf2l.cfg"), "deployed once the last player left");
}

public void Test_WaitingSyncDeploysAtTheNextRegularSyncInAMatchAtTheStart() {
	Settle();
	Runner.ConnectClient("kaiser");
	EndMatch();
	SyncNow();
	Assert.True(DeployedHas("etf2l.cfg"), "deployed at the next sync");
}

public void Test_WaitingSyncDeploysAtTheNextMapStartInAMatchAtTheStart() {
	Settle();
	g_InMatch = false;
	Runner.ChangeMap("cp_process_f12");
	Settle();
	Assert.True(DeployedHas("etf2l.cfg"), "deployed at the map start");
}

public void Test_UpdateIsRefusedDuringAMatch() {
	Settle();
	g_InMatch = true;
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console,
	                      PREFIX ... "A match is running: the ETF2L configs are not updated now.");
	Assert.Equal(g_FetchCount, 1, "nothing fetched");
}

public void Test_MatchStartingDuringADeploymentStopsItBeforeTheNextFile() {
	Settle();
	Assert.Equal(g_WriteCount, 3, "no file after the one the match started at");
	Assert.True(DeployedHas("etf2l_6v6_5cp.cfg"), "the files before are written");
	Assert.False(DeployedHas("etf2l_6v6_koth.cfg"), "the next file is not");

	g_MatchStartsAfterWrites = 0;
	EndMatch();
	Assert.True(DeployedHas("etf2l_whitelist_6v6.txt"), "finished after the match");
	Assert.True(LogHas("10 of 10 files written"), "naming the files written before the match too");
}

public void Test_UpdateStoppedByAMatchIsFinishedAppliedAndLoggedAfterIt() {
	Settle();
	Runner.Command("exec etf2l_6v6_5cp");
	ReleaseUpdate();
	g_MatchStartsAfterWrites = g_WriteCount + 1;
	SyncNow();
	int writesInTheMatch = g_WriteCount;
	SyncNow();
	Assert.Equal(g_WriteCount, writesInTheMatch, "nothing more is written during the match");
	Assert.False(LogHas("updated from"), "the update is not logged as deployed");
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 1, "nothing is executed again");
	Assert.Equal(g_ReloadCount, 0, "the map is not reloaded");

	g_MatchStartsAfterWrites = 0;
	EndMatch();
	Assert.True(LogHas("3 files written, 1 deleted"), "logged after the match with the file written before it");
	Assert.Equal(g_ReloadCount, 1, "applied with a map reload on the empty server");
}

public void Test_FilesOfAnUnfinishedUpdateThatTheNextTargetDropsAreDeleted() {
	Settle();
	int unfinished = AddFileCommit("new config", TIME_OCT_30, "etf2l_new.cfg", "// etf2l_new.cfg, version 6\n");
	Tag("1.0.11", unfinished);
	// The update writes etf2l_new.cfg as its 8th file, and the match stops it.
	g_MatchStartsAfterWrites = g_WriteCount + 8;
	SyncNow();
	Assert.True(DeployedHas("etf2l_new.cfg"), "written before the match");

	StringMap files = CloneFiles(unfinished);
	files.Remove("etf2l_new.cfg");
	Tag("1.0.12", AddCommit("drop the new config", TIME_OCT_30, files, true));
	g_MatchStartsAfterWrites = 0;
	EndMatch();
	Assert.False(DeployedHas("etf2l_new.cfg"), "the next target does not have it");
	Assert.True(LogHas("  deleted: etf2l_new.cfg"), "logged as deleted");
	Assert.True(LogHas("ETF2L configs updated from"), "the update is finished");
}

public void Test_UpdateCommandTellsThatAMatchStartedDuringIt() {
	Settle();
	ReleaseUpdate();
	g_MatchStartsAfterWrites = g_WriteCount + 1;
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console,
	                      "A match started: the update of the ETF2L configs waits for its end.");
}

public void Test_StatusTellsAnUpdateThatWaitsForTheMatch() {
	Settle();
	ReleaseUpdate();
	g_InMatch = true;
	SyncNow();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The ETF2L configs are current");
	Assert.ClientReceived(kaiser, RunnerMessage_Console,
	                      "An update of the ETF2L configs waits for the end of the match.");
}

// ------------------------------------------------------------------ apply

public void Test_UpdateExecutesTheLastEtf2lConfigAgainWithPlayersOn() {
	Settle();
	WriteGameConfig("etf2l_6v6_5cp.cfg", "echo 5cp\n");
	Runner.Command("exec etf2l_6v6_5cp");
	Runner.ConnectClient("kaiser");
	ReleaseUpdate();
	SyncNow();
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 2, "executed again");
	Assert.Equal(g_ReloadCount, 0, "the map is not reloaded");
}

public void Test_UpdateReloadsTheMapOnAnEmptyServer() {
	Settle();
	Runner.Command("exec etf2l_6v6_5cp");
	ReleaseUpdate();
	SyncNow();
	Assert.Equal(g_ReloadCount, 1, "the map is reloaded");
	Assert.StrEqual(g_ReloadedMap, "cp_badlands");
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 1, "not executed again");
}

public void Test_UpdateAppliesNothingWithoutAnEtf2lConfigOnTheMap() {
	Settle();
	Runner.Command("exec server_extra");
	Runner.ConnectClient("kaiser");
	ReleaseUpdate();
	SyncNow();
	Assert.Equal(g_ReloadCount, 0, "no reload");
	Assert.Equal(Etf2lExecCount(), 0, "nothing executed");
}

public void Test_UpdateAppliesNothingWhileTheGameDoesNotFindTheConfigs() {
	Settle();
	WriteGameConfig("etf2l_6v6_5cp.cfg", "echo 5cp\n");
	Runner.Command("exec etf2l_6v6_5cp");
	Runner.ConnectClient("kaiser");
	ReleaseUpdate();
	SyncNow();
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 1, "not executed again");
	Assert.Equal(g_ReloadCount, 0, "no reload");
}

public void Test_RepairExecutesTheLastEtf2lConfigAgainWithPlayersOn() {
	Settle();
	Runner.Command("exec etf2l_6v6_5cp");
	Runner.ConnectClient("kaiser");
	ChangeDeployed("etf2l_6v6.cfg", "sv_cheats 1\n");
	SyncNow();
	Assert.True(LogHas("ETF2L configs repaired"), "repaired");
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 2, "executed again");
	Assert.Equal(g_ReloadCount, 0, "the map is not reloaded");
}

public void Test_RepairOnAnEmptyServerWithoutAnEtf2lConfigAppliesNothing() {
	Settle();
	ChangeDeployed("etf2l.cfg", "sv_cheats 1\n");
	SyncNow();
	Assert.True(LogHas("ETF2L configs repaired"), "repaired");
	Assert.Equal(g_ReloadCount, 0, "no reload");
	Assert.Equal(Etf2lExecCount(), 0, "nothing executed");
}

public void Test_SyncWithoutChangesAppliesNothing() {
	Settle();
	Runner.Command("exec etf2l_6v6_5cp");
	SyncNow();
	Assert.Equal(g_ReloadCount, 0, "no reload");
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 1, "not executed again");
}

public void Test_UpdateCommandExecutesAgainAndNeverReloads() {
	Settle();
	Runner.Command("exec etf2l_6v6_5cp");
	ReleaseUpdate();
	Runner.Command("sm_etf2l_configs update");
	Settle();
	Assert.ConsoleContains("The ETF2L configs were updated: 3 files written, 1 deleted.");
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 2, "executed again on the empty server");
	Assert.Equal(g_ReloadCount, 0, "the map is not reloaded");
}

public void Test_LastEtf2lConfigIsTheOutermostOfAChain() {
	WriteGameConfig("etf2l_6v6_5cp.cfg", "exec etf2l_6v6\n");
	WriteGameConfig("etf2l_6v6.cfg", "exec etf2l\n");
	WriteGameConfig("etf2l.cfg", "echo base\n");
	Runner.Command("exec etf2l_6v6_5cp");
	Runner.Frames(1);
	Runner.Command("exec server_extra");
	char last[NAME_LENGTH];
	Runner.GetPluginString(FindPluginByFile(PLUGIN_FILE), "g_lastExec", last, sizeof(last));
	Assert.StrEqual(last, "etf2l_6v6_5cp");
	Assert.Equal(ExecCount("etf2l"), 1, "the chain ran");
}

public void Test_MapChangeForgetsTheLastEtf2lConfig() {
	Runner.Command("exec etf2l_6v6_5cp");
	Runner.ChangeMap("cp_process_f12");
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs check");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "No ETF2L config ran on this map yet.");
}
