/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the commands of sm_etf2l_maps with their access and help, and
 * of the cvars.
 */

// -------------------------------------------------------------- commands

public void Test_DownloadCommandQueuesEveryMapFromTheConsole() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp");
	RouteMap(OTHER_MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP);
	Assert.ConsoleContains("cp_gullywash_f9 is queued for download.");
	Assert.ConsoleContains("cp_metalworks_f7 is queued for download.");
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
	Assert.ConsoleContains("cp_metalworks_f7 has been downloaded.");
}

public void Test_DownloadCommandRefusesAMapOnTheServerWithoutForce() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download " ... AVAILABLE_MAP);
	Assert.ConsoleContains("cp_process_f12 is on the server already; download it again with --force.");
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_DownloadCommandRefusesAnInvalidMapName() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download cp_x..y");
	Assert.ConsoleContains("cp_x..y is no map name that can be downloaded.");
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_DownloadCommandShowsAnInvalidMapNameAsWritten() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download \"{admin}x:smile:\"");
	Assert.ConsoleContains("{admin}x:smile: is no map name that can be downloaded.");
}

public void Test_DownloadCommandRefusesAMapNameLongerThanAMapNameMayBe() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download cp_" ... LONG_NAME_TAIL);
	Assert.ConsoleContains("is no map name that can be downloaded.");
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_DownloadCommandDoesNotQueueAMapTwice() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	Assert.ConsoleContains("cp_gullywash_f9 is being downloaded already.");
}

public void Test_DownloadCommandNeedsAMap() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download");
	Assert.ConsoleContains("ERROR: missing required argument <map>");
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_DownloadHelpTellsTheForceOption() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download --help");
	Assert.ConsoleContains("--force, -f");
}

public void Test_HelpListsDownloadAndCancel() {
	WaitForPools();
	Runner.ClearConsole();
	Runner.Command("sm_etf2l_maps --help");
	Assert.ConsoleContains("download");
	Assert.ConsoleContains("cancel");
}

public void Test_PlayerWithoutTheFlagMayNotDownload() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps download " ... MISSING_MAP);
	Assert.ClientReceived(player, RunnerMessage_Chat, "You may not download maps.");
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_PlayerWithoutTheFlagMayNotCancel() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_etf2l_maps cancel");
	Assert.ClientReceived(player, RunnerMessage_Chat, "You may not download maps.");
}

public void Test_DownloadOverrideDecidesWhoMayDownload() {
	WaitForPools();
	AddCommandOverride("sm_etf2l_maps_download", Override_Command, ADMFLAG_ROOT);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "You may not download maps.");
	OpenGroup(admin, "6v6");
	Assert.ClientMenu(admin, "\n2. cp_gullywash_f9 (not on the server)\n", "no download for the admin");
}

public void Test_DownloadCommandWithDownloadsOffIsRefused() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	Assert.ConsoleContains("Map downloads are turned off.");
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_CancelWithNothingRunningSaysSo() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps cancel");
	Assert.ConsoleContains("No map download is running.");
}

public void Test_CancelCommandCancelsEveryDownload() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP);
	Runner.Command("sm_etf2l_maps cancel");
	Assert.ConsoleContains("Map downloads cancelled: 2.");
	Assert.True(HasGoneIdle());
}

public void Test_DownloadCommandOfAPlayerOpensTheProgressPanel() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 is queued for download.");
	Assert.ClientMenu(admin, "Map download 1 of 1");
}

public void Test_Etf2lSubcommandDownloads() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
}

// ------------------------------------------------------------------ cvars

public void Test_TurningTheDownloadCvarOffCancelsTheRunningDownload() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	FindConVar("sm_etf2l_maps_download").SetBool(false);
	Assert.ConsoleContains("Downloads were turned off; cancelled 1 map downloads");
	Runner.Frames(3 * SLOW_FRAMES);
	Assert.ConsoleNotContains("has been downloaded");
	Assert.False(IsDownloaded(MISSING_MAP));
}

public void Test_DownloadUrlIsLockedAfterTheFirstConfig() {
	WaitForPools();
	ConVar url = FindConVar("sm_etf2l_maps_download_url");
	url.SetString("http://evil.test/maps");
	char value[128];
	url.GetString(value, sizeof(value));
	Assert.StrEqual(value, FASTDL_URL);
	Assert.ConsoleContains("sm_etf2l_maps_download_url is locked to \"" ... FASTDL_URL ... "\"");
}

public void Test_RefusedCvarValueIsLoggedAsWritten() {
	WaitForPools();
	FindConVar("sm_etf2l_maps_download_url").SetString("http://evil.test/{admin}x:smile:");
	Assert.True(SharedLogContains("to \"http://evil.test/{admin}x:smile:\": it is locked"));
}

public void Test_FastdlPathIsLockedAfterTheFirstConfig() {
	WaitForPools();
	ConVar path = FindConVar("sm_etf2l_maps_fastdl_path");
	path.SetString("/tmp/elsewhere");
	char value[PLATFORM_MAX_PATH];
	path.GetString(value, sizeof(value));
	Assert.StrEqual(value, g_fastdlDir);
	Assert.ConsoleContains("sm_etf2l_maps_fastdl_path is locked to");
}

public void Test_SizeLimitCvarLetsSmallerMapsThrough() {
	WaitForPools();
	Assert.Equal(FindConVar("sm_etf2l_maps_download_maxsize").IntValue, 16);
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
}

public void Test_ConfigFileIsWrittenWithEveryCvar() {
	WaitForPools();
	DeleteFile("cfg/sourcemod/etf2l-maps.cfg");
	Runner.Command("sm plugins reload etf2l-maps");
	Runner.Frames(2);
	File file = OpenFile("cfg/sourcemod/etf2l-maps.cfg", "r");
	Assert.True(file != null, "AutoExecConfig wrote the file");
	char content[4096];
	char line[512];
	while (file.ReadLine(line, sizeof(line))) {
		StrCat(content, sizeof(content), line);
	}
	delete file;
	Assert.StrContains(content, "sm_etf2l_maps_maxage \"6\"");
	Assert.StrContains(content, "sm_etf2l_maps_download \"1\"");
	Assert.StrContains(content, "sm_etf2l_maps_download_url \"https://fastdl.serveme.tf/maps\"");
	Assert.StrContains(content, "sm_etf2l_maps_download_maxsize \"512\"");
	Assert.StrContains(content, "sm_etf2l_maps_fastdl_path \"\"");
}
