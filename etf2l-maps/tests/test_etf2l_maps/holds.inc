/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the held sm_map and changelevel: which are held, the command
 * given again, joining a running download, a map change, a left admin and
 * a map the server still does not find.
 */

// ------------------------------------------- sm_map and changelevel held

public void Test_SmMapToAMissingMapIsHeldAndDownloaded() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map " ... MISSING_MAP);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 is not on the server; it is downloaded first.");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 is queued for download.");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Any, "Changing map"), "held");
	Assert.ClientMenu(admin, "Map download 1 of 1");
}

public void Test_SmMapIsGivenAgainAfterTheDownload() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 has been downloaded.");
	Assert.ClientReceived(admin, RunnerMessage_Any, "Changing map to cp_gullywash_f9");
	Assert.Equal(CountReceived(admin, "it is downloaded first"), 1, "not held again");
}

public void Test_SmMapToAMapOnTheServerIsNotHeld() {
	WaitForPools();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map " ... AVAILABLE_MAP);
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Any, "downloaded first"));
	Assert.ClientReceived(admin, RunnerMessage_Any, "Changing map to cp_process_f12");
}

public void Test_SmMapToAFuzzyMatchIsNotHeld() {
	WaitForPools();
	g_findMapAnswers.SetValue("cp_gully", FindMap_FuzzyMatch);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map cp_gully");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Any, "downloaded first"));
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_SmMapToAWorkshopPathIsNotHeld() {
	WaitForPools();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map workshop/454139147");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Any, "downloaded first"));
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_SmMapToANameLongerThanAMapNameMayBeIsNotHeld() {
	WaitForPools();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map cp_" ... LONG_NAME_TAIL);
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Any, "downloaded first"));
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_SmMapIsNotHeldWhenDownloadsOff() {
	WaitForPools();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map " ... MISSING_MAP);
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Any, "downloaded first"));
	Assert.ClientReceived(admin, RunnerMessage_Any, "Map cp_gullywash_f9 was not found.");
}

public void Test_SmMapOfAPlayerWithoutAccessIsNotHeld() {
	WaitForPools();
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_map " ... MISSING_MAP);
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, "downloaded first"));
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_ChangelevelFromTheConsoleIsHeldAndGivenAgain() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	Runner.Command("changelevel " ... MISSING_MAP);
	Assert.ConsoleContains("cp_gullywash_f9 is not on the server; it is downloaded first.");
	Assert.ConsoleNotContains("changelevel failed");
	ClearChangelevels();
	WaitForDownloads();
	Assert.Equal(g_changelevels.Length, 1, "given again once");
	char map[64];
	g_changelevels.GetString(0, map, sizeof(map));
	Assert.StrEqual(map, MISSING_MAP);
}

public void Test_ChangelevelOfAClientIsNotHeld() {
	WaitForPools();
	int admin = ConnectAdmin();
	ClearChangelevels();
	Runner.ClientCommand(admin, "changelevel " ... MISSING_MAP);
	Assert.Equal(g_changelevels.Length, 1, "the command listeners saw it");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Any, "downloaded first"));
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_FollowUpJoinsTheRunningDownload() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map " ... MISSING_MAP);
	Assert.ClientReceived(admin, RunnerMessage_Chat,
	                      "cp_gullywash_f9 is being downloaded already; the map changes to it once it is there.");
	WaitForDownloads();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 has been downloaded.");
	Assert.ClientReceived(admin, RunnerMessage_Any, "Changing map to cp_gullywash_f9");
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.", "the console asked first");
}

public void Test_SmMapFromTheConsoleJoinsTheRunningDownload() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	Runner.Command("sm_map " ... MISSING_MAP);
	Assert.ConsoleContains("cp_gullywash_f9 is being downloaded already; the map changes to it once it is there.");
	Assert.ConsoleNotContains("Changing map to cp_gullywash_f9", "held");
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
	Assert.ConsoleContains("Changing map to cp_gullywash_f9");
	Assert.Equal(CountMapRequests(MISSING_MAP, true), 1, "downloaded once");
}

public void Test_FollowUpIsNotGivenAfterTheMapChanged() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	Runner.Command("changelevel " ... MISSING_MAP);
	Runner.ChangeMap("cp_badlands");
	ClearChangelevels();
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
	Assert.Equal(g_changelevels.Length, 0);
}

public void Test_FollowUpIsDroppedWhenTheAdminLeft() {
	WaitForPools();
	Runner.HookNative("FakeClientCommand", Pre_Count);
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map " ... MISSING_MAP);
	Runner.Disconnect(admin);
	WaitForDownloads();
	Assert.True(IsDownloaded(MISSING_MAP), "downloaded all the same");
	Assert.Equal(Runner.NativeCalls("FakeClientCommand"), 0);
}

public void Test_FollowUpThatStillFindsNoMapIsGivenOnce() {
	WaitForPools();
	g_findsDownloads = false;
	Runner.HookNative("FakeClientCommand", Pre_Count);
	RouteMap(MISSING_MAP, "small.bsp");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_map " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 was downloaded, but the server does not find "
	                      ... "it; the command is given once without holding it again.");
	Assert.Equal(Runner.NativeCalls("FakeClientCommand"), 1);
	Assert.Equal(CountReceived(admin, "it is downloaded first"), 1, "not held again");
}

public void Test_FollowUpOfTheConsoleThatStillFindsNoMapIsLoggedAndGivenOnce() {
	WaitForPools();
	g_findsDownloads = false;
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_map " ... MISSING_MAP);
	WaitForDownloads();
	Assert.True(SharedLogContains("cp_gullywash_f9 was downloaded, but the server does not find it"), "logged");
	char console[CONSOLE_LENGTH];
	Runner.GetConsole(console, sizeof(console));
	Assert.Equal(CountInText(console, "it is downloaded first"), 1, "not held again");
	Assert.Equal(CountMapRequests(MISSING_MAP, true), 1, "downloaded once");
	Assert.ConsoleContains("Map cp_gullywash_f9 was not found.", "given once as it is");
}
