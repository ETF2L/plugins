/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The natives for other plugins: how the last sync ended, and the settings
 * comparison of the ETF2L config executed last on the map.
 */

public void Test_GetLastSyncKnowsNoneBeforeTheFirstSyncEnds() {
	ETF2LConfigsSync result;
	char revision[SHA_LENGTH];
	Assert.False(ETF2LConfigs_GetLastSync(result, revision, sizeof(revision)), "no sync ended yet");
}

public void Test_GetLastSyncTellsWhatSyncDoneTold() {
	Settle();
	char sha[SHA_LENGTH];
	GetSha(1, sha, sizeof(sha));
	ETF2LConfigsSync result = ETF2LConfigsSync_Failed;
	char revision[SHA_LENGTH];
	Assert.True(ETF2LConfigs_GetLastSync(result, revision, sizeof(revision)), "a sync ended");
	Assert.Equal(view_as<int>(result), view_as<int>(ETF2LConfigsSync_Synced), "it synced");
	Assert.StrEqual(revision, sha, "with the release it deployed");
}

public void Test_CompareLastConfigCountsTheValuesThatDiffer() {
	Settle();
	WriteCheckConfigs();
	Runner.Command("exec etf2l_testcheck");
	Runner.Command("mp_timelimit 20; mp_winlimit 3; etf2ltest_secret_key hunter2");
	char config[NAME_LENGTH];
	int differences = -1;
	Assert.True(ETF2LConfigs_CompareLastConfig(config, sizeof(config), differences), "compared");
	Assert.StrEqual(config, "etf2l_testcheck.cfg", "the config executed last");
	Assert.Equal(differences, 2, "as sm_etf2l_configs check counts them");
}

public void Test_CompareLastConfigNeedsAnEtf2lConfigOnTheMap() {
	char config[NAME_LENGTH] = "untouched";
	int differences = -1;
	Assert.False(ETF2LConfigs_CompareLastConfig(config, sizeof(config), differences), "nothing to compare");
	Assert.StrEqual(config, "", "no config");
	Assert.Equal(differences, -1, "differences untouched");
}
