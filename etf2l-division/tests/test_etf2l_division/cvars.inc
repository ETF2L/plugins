/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the config file and the cvars.
 */

// ------------------------------------------------------------------- cvars

public void Test_ConfigIsWrittenOnFirstStart() {
	Assert.True(FileExists("cfg/sourcemod/etf2l-division.cfg"));
}

public void Test_MaxAgeIsLimitedToThirtyOneDays() {
	Runner.Command("sm_etf2l_division_maxage 90");
	Assert.Equal(FindConVar("sm_etf2l_division_maxage").IntValue, 31);
}

// The cvar outlives the plugin, so a reloaded plugin of another version
// must set it again.
public void Test_VersionCvarIsThePluginsVersionAfterAReload() {
	FindConVar("sm_etf2l_division_version").SetString("0.0.0");
	Runner.Command("sm plugins reload etf2l-division");
	Runner.Frames(1);
	char expected[16];
	GetPluginInfo(FindPluginByFile("etf2l-division.smx"), PlInfo_Version, expected, sizeof(expected));
	char version[16];
	FindConVar("sm_etf2l_division_version").GetString(version, sizeof(version));
	Assert.StrEqual(version, expected);
}
