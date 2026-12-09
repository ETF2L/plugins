/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of syncs and deployments: the target revision, the managed files,
 * updates, repairs, failures to open, fetch and write, and the state file.
 */

// ------------------------------------------------------- sync and deploy

public void Test_FirstRunDeploysTheNewestRelease() {
	Settle();
	Assert.True(DeployedHas("etf2l_6v6_5cp.cfg", "// etf2l_6v6_5cp.cfg, version 1\n"), "a config is written");
	Assert.True(DeployedHas("etf2l_whitelist_6v6.txt", "// etf2l_whitelist_6v6.txt, version 1\n"),
	            "the release's whitelist, not the newer one of the default branch");
	Assert.True(DeployedHas("etf2l_old.cfg"), "the release still has etf2l_old.cfg");
	Assert.True(LogHas("First deployment of the ETF2L configs"), "the first deployment is logged");
}

public void Test_SyncDoneIsToldWithTheDeployedRevision() {
	Settle();
	char sha[SHA_LENGTH];
	GetSha(1, sha, sizeof(sha));
	Assert.Equal(g_SyncDoneCount, 1, "one sync ended");
	Assert.Equal(view_as<int>(g_SyncDoneResult), view_as<int>(ETF2LConfigsSync_Synced), "it synced");
	Assert.StrEqual(g_SyncDoneRevision, sha, "with the release it deployed");
}

public void Test_SyncDoneIsToldWaitingInAMatchAtTheStart() {
	Settle();
	char sha[SHA_LENGTH];
	GetSha(1, sha, sizeof(sha));
	Assert.Equal(view_as<int>(g_SyncDoneResult), view_as<int>(ETF2LConfigsSync_Waiting), "it waits for the match");
	Assert.StrEqual(g_SyncDoneRevision, sha, "with the release it is to deploy");
}

public void Test_SyncDoneIsToldFailedAfterAFailedFetch() {
	Settle();
	Assert.Equal(view_as<int>(g_SyncDoneResult), view_as<int>(ETF2LConfigsSync_Failed), "it failed");
	Assert.StrEqual(g_SyncDoneRevision, "", "before it picked a revision");
}

public void Test_FirstRunWritesOnlyEtf2lsOwnFiles() {
	Settle();
	DirectoryListing listing = OpenDirectory(DEST_DIR);
	int files = 0;
	char name[NAME_LENGTH];
	FileType type;
	while (listing.GetNext(name, sizeof(name), type)) {
		files += type == FileType_File ? 1 : 0;
	}
	delete listing;
	Assert.Equal(files, MANAGED_FILES, "the managed files and nothing else, of the 14 in configs/");
	char sha[SHA_LENGTH];
	GetSha(1, sha, sizeof(sha));
	char line[256];
	FormatEx(line, sizeof(line), "First deployment of the ETF2L configs at %s to %s: 10 of 10 files written", sha,
	         DEST_DIR);
	Assert.True(LogHas(line), "the first deployment is logged with its revision, destination and files");
}

public void Test_NewestReleaseHasTheHighestNumbers() {
	Settle();
	Assert.True(DeployedHas("etf2l_whitelist_6v6.txt", "// etf2l_whitelist_6v6.txt, version 2\n"),
	            "1.0.10 is newer than 1.0.9 and 1.0.2");
	Assert.True(DeployedHas("etf2l_6v6_koth.cfg", "// etf2l_6v6_koth.cfg, version 1\n"), "not 1.0.2's");
	Assert.True(DeployedHas("etf2l.cfg", "// etf2l.cfg, version 1\n"), "v1.0.30 is no release");
}

public void Test_RepositoryWithoutAReleaseDeploysNothing() {
	Settle();
	Assert.False(DeployedHas("etf2l.cfg"), "nothing is written");
	Assert.True(LogHas("has no release tag"), "the missing release is logged");
}

public void Test_UpdateCommandTellsARepositoryWithoutARelease() {
	Settle();
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console,
	                      PREFIX ... "The ETF2L configs could not be updated: the repository has no release tag.");
}

public void Test_DefaultBranchIsFollowedWithReleaseOnlyOff() {
	Settle();
	Assert.True(DeployedHas("etf2l.cfg", "// etf2l.cfg, version 5\n"), "the tip of the default branch");
	Assert.False(DeployedHas("etf2l_old.cfg"), "which no longer has etf2l_old.cfg");
}

public void Test_CustomConfigOfTheRepositoryIsNeverWritten() {
	Settle();
	Assert.False(DeployedHas("etf2l_custom.cfg"), "etf2l_custom.cfg is not written");
}

public void Test_OwnersCustomConfigIsNeverTouched() {
	Settle();
	ReleaseUpdate();
	SyncNow();
	Assert.True(DeployedHas("etf2l_custom.cfg", "// the owner's\n"), "the owner's etf2l_custom.cfg is kept");
}

public void Test_MapConfigsAreNotManagedByDefault() {
	Settle();
	Assert.False(DeployedHas("cp_badlands.cfg"), "no map config");
}

public void Test_MapConfigsOnAreWritten() {
	Settle();
	Assert.True(DeployedHas("cp_badlands.cfg", "// cp_badlands.cfg, version 1\n"), "the map config is written");
}

public void Test_MapConfigsOnLeaveOutTheGamesConfigsAndOtherFiles() {
	Settle();
	Assert.True(DeployedHas("cp_badlands.cfg"), "the map config is written");
	Assert.False(DeployedHas("server.cfg"), "no server.cfg");
	Assert.False(DeployedHas("config_default.cfg"), "no config_default.cfg");
	Assert.False(DeployedHas("cp_badlands_notes.txt"), "no file that is no config");
}

public void Test_MapConfigsOnTurnedOffAreDeleted() {
	Settle();
	FindConVar("sm_etf2l_configs_maps").SetInt(0);
	SyncNow();
	Assert.False(DeployedHas("cp_badlands.cfg"), "the map config is deleted");
	Assert.True(DeployedHas("etf2l.cfg"), "the ETF2L configs stay");
	Assert.True(LogHas("ETF2L map configs turned off"), "the maps switch is logged");
}

public void Test_MapConfigsTurnedOnLaterAreLoggedAsSuch() {
	Settle();
	FindConVar("sm_etf2l_configs_maps").SetInt(1);
	SyncNow();
	Assert.True(DeployedHas("cp_badlands.cfg"), "the map config is written");
	Assert.True(LogHas("ETF2L map configs turned on: 1 files written, 0 deleted"), "the maps switch is logged");
	Assert.False(LogHas("updated from"), "not as an update");
}

public void Test_FileWithABackslashIsNeverWritten() {
	Settle();
	SyncNow();
	Assert.Equal(LogCount("not written: configs/etf2l_bad\\name.cfg"), 1, "named in a warning once per revision");
	Assert.False(DeployedHas("etf2l_bad\\name.cfg"), "it is not written");
	Assert.True(DeployedHas("etf2l.cfg"), "the others are");
}

public void Test_FileWithALongNameIsNeverWrittenAndTheOthersAre() {
	Settle();
	Assert.True(LogHas("not written: configs/" ... LONG_NAME), "named in a warning");
	Assert.True(LogHas("First deployment of the ETF2L configs"), "the deployment is finished");
}

public void Test_DirectoriesOfConfigsAreNotManaged() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "all 10 files match");
}

public void Test_UpdateWritesOnlyTheFilesThatChanged() {
	Settle();
	Tag("1.0.10", 2);
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "Fetching the ETF2L configs...");
	Assert.ClientReceived(admin, RunnerMessage_Console,
	                      PREFIX ... "The ETF2L configs were updated: 1 files written, 0 deleted.");
}

public void Test_UpdateDeletesTheFilesTheRepositoryDropped() {
	Settle();
	ReleaseUpdate();
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console, "The ETF2L configs were updated: 3 files written, 1 deleted.");
	Assert.False(DeployedHas("etf2l_old.cfg"), "etf2l_old.cfg is deleted");
	Assert.True(DeployedHas("etf2l.cfg", "// etf2l.cfg, version 5\n"), "etf2l.cfg is the new one");
	Assert.True(LogHas("ETF2L configs updated from"), "the update is logged");
	Assert.True(LogHas("  deleted: etf2l_old.cfg"), "with the deleted file");
}

public void Test_UpdateIsLoggedWithItsCommitsNewestFirst() {
	Settle();
	ReleaseUpdate();
	SyncNow();
	int newest = LogLineOf("  change of 2026-10-30: fixed issue with bumper cart spells");
	int middle = LogLineOf("  change of 2026-10-04: koth: tournament mode timer");
	int oldest = LogLineOf("  change of 2026-09-27: whitelists");
	Assert.True(newest != -1 && middle != -1 && oldest != -1, "every commit of the update is logged");
	Assert.True(newest < middle && middle < oldest, "newest first");
	Assert.False(LogHas("readme"), "a commit outside configs/ is left out");
	Assert.False(LogHas("season 54"), "the commit deployed before is left out");
}

public void Test_MergeCommitIsNeitherLoggedNorTold() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	AddFileCommit("whitelist update", TIME_OCT_30 + 3600, "etf2l_whitelist_6v6.txt", "// 3\n");
	AddMergeCommit("Merge pull request #1 from etf2l/side", TIME_OCT_30 + 7200);
	ReleaseUpdate();
	SyncNow();
	Assert.True(LogHas("  change of 2026-10-30: whitelist update"), "the branch's commit is logged");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "30 Oct: whitelist update");
	Assert.False(LogHas("Merge pull request"), "the merge commit is not logged");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "Merge pull request"), "nor told");
}

public void Test_FileChangedOnTheServerIsReplacedAtTheNextSync() {
	Settle();
	ChangeDeployed("etf2l_6v6.cfg", "sv_cheats 1\n");
	SyncNow();
	Assert.True(DeployedHas("etf2l_6v6.cfg", "// etf2l_6v6.cfg, version 1\n"), "ETF2L's version is back");
	Assert.True(LogHas("ETF2L configs repaired: 1 files differed"), "the repair is logged");
}

public void Test_DeletedManagedFileIsWrittenAgain() {
	Settle();
	DeleteFile(DEST_DIR ... "/etf2l_6v6_koth.cfg");
	SyncNow();
	Assert.True(DeployedHas("etf2l_6v6_koth.cfg", "// etf2l_6v6_koth.cfg, version 1\n"), "the file is back");
}

public void Test_SyncWithoutChangesLogsNothing() {
	Settle();
	SyncNow();
	Assert.Equal(g_FetchCount, 2, "fetched again");
	Assert.Equal(LogCount("First deployment"), 1, "only the first deployment is logged");
	Assert.False(LogHas("updated from"), "no update");
	Assert.False(LogHas("repaired"), "no repair");
}

public void Test_SyncRunsEveryInterval() {
	Settle();
	Assert.Equal(g_FetchCount, 1, "fetched at the start");
	Runner.Seconds(SYNC_INTERVAL - 10.0);
	Assert.Equal(g_FetchCount, 1, "not before the interval");
	Runner.Seconds(20.0);
	Assert.Equal(g_FetchCount, 2, "after the interval");
}

public void Test_ChangedIntervalRestartsTheTimer() {
	Settle();
	FindConVar("sm_etf2l_configs_interval").SetInt(120);
	Runner.Seconds(121.0);
	Assert.Equal(g_FetchCount, 2, "fetched after the new interval");
}

public void Test_UrlCvarNamesTheRepository() {
	Settle();
	Assert.StrEqual(g_OpenedUrl, "https://git.example.org/etf2l/configs");
}

public void Test_DefaultUrlIsEtf2lsRepository() {
	Settle();
	Assert.StrEqual(g_OpenedUrl, DEFAULT_URL);
}

public void Test_UrlIsLockedAfterTheFirstConfigExecution() {
	Settle();
	Runner.Command("sm_etf2l_configs_url \"https://git.example.org/other\"");
	char url[256];
	FindConVar("sm_etf2l_configs_url").GetString(url, sizeof(url));
	Assert.StrEqual(url, DEFAULT_URL, "the change is reverted");
	Assert.True(LogHas("Refused to change sm_etf2l_configs_url to \"https://git.example.org/other\""), "logged");
}

public void Test_WrittenFileIsLoggedWithTheCodesOfItsName() {
	AddFileCommit("codes", TIME_OCT_30, "etf2l_6v6_{red}:star:.cfg", "// codes\n");
	ReleaseUpdate();
	Settle();
	Assert.True(LogHas("  written: etf2l_6v6_{red}:star:.cfg"));
}

public void Test_RefusedUrlIsLoggedWithItsCodes() {
	Settle();
	Runner.Command("sm_etf2l_configs_url \"{red}:star:\"");
	Assert.True(LogHas("Refused to change sm_etf2l_configs_url to \"{red}:star:\""));
}

public void Test_RepositoryThatCannotBeOpenedIsTriedAgainLessOften() {
	Settle();
	Assert.Equal(g_OpenCount, 1, "opened at the start");
	Runner.Seconds(59.0);
	Assert.Equal(g_OpenCount, 1, "not again within a minute");
	Runner.Seconds(2.0);
	Settle();
	Assert.Equal(g_OpenCount, 2, "again after a minute");
	Runner.Seconds(118.0);
	Assert.Equal(g_OpenCount, 2, "not again within two minutes");
	Runner.Seconds(3.0);
	Settle();
	Assert.Equal(g_OpenCount, 3, "again after two minutes");
	Assert.Equal(LogCount("Cannot open the repository of the ETF2L configs, trying again in 60 seconds"), 1,
	             "logged once, with the retry");

	g_OpenFails = false;
	Runner.Seconds(241.0);
	Settle();
	Assert.True(DeployedHas("etf2l.cfg"), "deployed once it opens");
	Assert.True(LogHas("The repository of the ETF2L configs is open now"), "the recovery is logged");
}

public void Test_RepositoryThatCannotBeOpenedIsTriedAgainAtTheMapChange() {
	Settle();
	Runner.ChangeMap("cp_process_f12");
	Settle();
	Assert.Equal(g_OpenCount, 2, "opened again at the map change");
}

public void Test_FailedFetchIsLoggedOnceAndDeploysNothing() {
	Settle();
	SyncNow();
	Assert.Equal(g_FetchCount, 2, "two fetches");
	Assert.Equal(LogCount("Cannot fetch the ETF2L configs"), 1, "logged once");
	Assert.False(DeployedHas("etf2l.cfg"), "nothing is deployed");

	g_FetchFails = false;
	SyncNow();
	Assert.True(DeployedHas("etf2l.cfg"), "deployed when fetching works");
	Assert.True(LogHas("Fetching the ETF2L configs works again"), "the recovery is logged");
}

public void Test_FileThatCannotBeWrittenDoesNotStopTheOthers() {
	Settle();
	Assert.True(DeployedHas("etf2l_6v6_5cp.cfg"), "the next file is written");
	Assert.False(DeployedHas("etf2l_6v6.cfg"), "the failing file is not");
	Assert.True(LogHas("Cannot write 1 of the ETF2L configs"), "the failure is logged");
	Assert.True(LogHas("not written: etf2l_6v6.cfg: fake: permission denied"), "with the file");
}

public void Test_FileThatCannotBeWrittenLeavesTheDeploymentUnrecorded() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The ETF2L configs have not been fetched yet.");
}

public void Test_FileThatCannotBeWrittenIsLoggedOncePerRevision() {
	Settle();
	SyncNow();
	Assert.Equal(LogCount("Cannot write 1 of the ETF2L configs"), 1, "logged once");
}

public void Test_FileThatCannotBeWrittenIsWrittenAtTheNextSync() {
	Settle();
	g_FailingWrites.Clear();
	SyncNow();
	Assert.True(DeployedHas("etf2l_6v6.cfg"), "the file is written now");
	Assert.True(LogHas("Writing the ETF2L configs works again"), "the recovery is logged");
	Assert.True(LogHas("10 of 10 files written"), "the first deployment names every file it wrote");
}

public void Test_UpdateCommandTellsAFileThatCannotBeWritten() {
	Settle();
	ReleaseUpdate();
	g_FailingWrites.SetValue("etf2l.cfg", true);
	int admin = ConnectConfigAdmin("tobi");
	Command(admin, "sm_etf2l_configs update");
	Assert.ClientReceived(admin, RunnerMessage_Console,
	                      "The ETF2L configs could not be updated: etf2l.cfg: fake: permission denied");
}

public void Test_DeployedRevisionIsRecordedInTheStateFile() {
	Settle();
	KeyValues state = new KeyValues("etf2l-configs");
	Assert.True(state.ImportFromFile(STATE_FILE), "the state file is written");
	char deployed[SHA_LENGTH];
	state.GetString("deployed", deployed, sizeof(deployed));
	delete state;
	char sha[SHA_LENGTH];
	GetSha(1, sha, sizeof(sha));
	Assert.StrEqual(deployed, sha);
}

public void Test_DeletedStateFileMakesTheNextSyncAFirstRun() {
	Settle();
	DeleteFile(STATE_FILE);
	Runner.Command("sm plugins reload etf2l-configs");
	Runner.Frames(2);
	Settle();
	Assert.Equal(LogCount("First deployment"), 2, "a first deployment again");
}
