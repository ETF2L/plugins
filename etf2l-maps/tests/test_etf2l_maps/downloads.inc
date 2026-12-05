/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of downloads from the menu, of the transfer (bz2 first, the plain
 * .bsp, ranges, a server without ranges) and of the progress panel with
 * cancel and the queue.
 */

// ------------------------------------------------------ download: menu

public void Test_SelectingAMissingMapDownloadsIt() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, "cp_gullywash_f9 (start download...)");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 is queued for download.");
	WaitForDownloads();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 has been downloaded.");
	Assert.Equal(DownloadedSize(MISSING_MAP), SMALL_MAP_BYTES);
	Assert.True(StartsWithBspHeader("download/maps/" ... MISSING_MAP ... ".bsp"));
}

public void Test_DownloadedMapIsOnTheServerInTheMenuAfterwards() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, "cp_gullywash_f9 (start download...)");
	WaitForDownloads();
	Assert.ClientMenu(admin, "ETF2L maps: 6v6\n", "the panel returned to the maps");
	Assert.ClientMenu(admin, "->3. cp_gullywash_f9\n");
}

public void Test_DownloadAllQueuesEveryMissingMap() {
	WaitForPools();
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, "Download all missing maps");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "6 maps are queued for download.");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "is queued for download."), "one line for all");
	Assert.ClientMenu(admin, "Map download 1 of 6");
}

public void Test_DownloadAllNamesTheOnlyMapItQueued() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	int other = ConnectAdmin("mirai");
	Runner.ClientCommand(other, "sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP
	                     ... " cp_granary_pro_rc17a3 cp_subbase_b3a koth_bagel_rc12");
	Runner.SelectMenuItem(admin, "Download all missing maps");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "koth_govan_rc2 is queued for download.");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "maps are queued"), "no count for one map");
}

public void Test_DownloadAllWithNothingLeftToQueueSaysSo() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	int other = ConnectAdmin("mirai");
	Runner.ClientCommand(other, "sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP
	                     ... " cp_granary_pro_rc17a3 cp_subbase_b3a koth_bagel_rc12 koth_govan_rc2");
	Runner.SelectMenuItem(admin, "Download all missing maps");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "The missing maps are being downloaded already.");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "queued for download"), "nothing was queued");
}

public void Test_MenuMarksQueuedMaps() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP);
	OpenGroup(admin, "6v6");
	Assert.ClientMenu(admin, "->3. cp_gullywash_f9 (downloading 0%)\n"
	                  ... "->4. cp_metalworks_f7 (queued for download)\n");
	Assert.ClientMenu(admin, "->1. Download all missing maps (4)", "queued maps are not missing");
}

public void Test_MenuShowsThePercentOfTheRunningDownload() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP);
	Runner.Frames(280);
	OpenGroup(admin, "6v6");
	Assert.ClientMenu(admin, "cp_gullywash_f9 (downloading 47%)");
}

public void Test_SelectingARunningDownloadOpensTheProgressPanel() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP);
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, "cp_gullywash_f9 (downloading 0%)");
	Assert.ClientMenu(admin, "Map download 1 of 1\n");
}

public void Test_DownloadAgainFromTheMapPanelReplacesTheFile() {
	WaitForPools();
	WriteTextFile("maps/" ... MISSING_MAP ... ".bsp", "VBSPold");
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, MISSING_MAP);
	Runner.SelectMenuItem(admin, "Download again");
	WaitForDownloads();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 has been downloaded.");
	Assert.Equal(FileSize("maps/" ... MISSING_MAP ... ".bsp"), SMALL_MAP_BYTES, "the file in maps/ was replaced");
	Assert.False(IsDownloaded(MISSING_MAP), "nothing in download/maps/");
}

// -------------------------------------------------- download: transfer

public void Test_Bz2IsAskedForFirstWithSmarchive() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.Equal(CountMapRequests(MISSING_MAP, false), 0, "the plain .bsp is not asked for");
	Assert.Equal(CountMapRequests(MISSING_MAP, true), 2, "probe and range of the .bz2");
	Assert.Equal(DownloadedSize(MISSING_MAP), SMALL_MAP_BYTES, "decompressed");
}

public void Test_PlainBspIsAskedForWhenTheServerHasNoBz2() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	int bz2 = IndexOfMapRequest(MISSING_MAP, true);
	int plain = IndexOfMapRequest(MISSING_MAP, false);
	Assert.NotEqual(bz2, -1, "the .bz2 was asked for");
	Assert.True(plain > bz2, "the .bsp after the .bz2");
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
	Assert.Equal(DownloadedSize(MISSING_MAP), SMALL_MAP_BYTES);
}

public void Test_WithoutSmarchiveOnlyThePlainBspIsAskedFor() {
	WaitForPools();
	Runner.HookNative("GetFeatureStatus", Pre_GetFeatureStatusWithoutSmarchive);
	RouteMap(MISSING_MAP, "small.bsp");
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.Equal(CountMapRequests(MISSING_MAP, true), 0);
	Assert.Equal(DownloadedSize(MISSING_MAP), SMALL_MAP_BYTES);
}

public void Test_ProbeAsksForTheFirstByte() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	AssertRange(IndexOfMapRequest(MISSING_MAP, false), "bytes=0-0");
}

public void Test_LargeMapComesInRangesOf8MB() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	int probe = IndexOfMapRequest(MISSING_MAP, false);
	AssertRange(probe, "bytes=0-0");
	int first = IndexOfMapRequest(MISSING_MAP, false, probe + 1);
	AssertRange(first, "bytes=0-8388607");
	int second = IndexOfMapRequest(MISSING_MAP, false, first + 1);
	AssertRange(second, "bytes=8388608-16777215");
	AssertRange(IndexOfMapRequest(MISSING_MAP, false, second + 1), "bytes=16777216-17825791");
	Assert.Equal(CountMapRequests(MISSING_MAP, false), 4);
}

public void Test_LargeMapIsInstalledWhole() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.Equal(DownloadedSize(MISSING_MAP), LARGE_MAP_BYTES);
	Assert.True(StartsWithBspHeader("download/maps/" ... MISSING_MAP ... ".bsp"));
}

public void Test_ServerWithoutRangesSendsTheMapInOneAnswer() {
	WaitForPools();
	Runner.HookNative("SteamWorksHTTPRequest.SetHeaderValue", Pre_SetHeaderValueWithoutRange);
	RouteMap(MISSING_MAP, "large.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.Equal(CountMapRequests(MISSING_MAP, false), 1, "only the probe");
	Assert.Equal(DownloadedSize(MISSING_MAP), LARGE_MAP_BYTES);
}

public void Test_TrailingSlashOfTheDownloadUrlIsDropped() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.NotEqual(IndexOfMapRequest(MISSING_MAP, false), -1);
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "//*"), 0);
}

// ------------------------------------------------- download: progress

public void Test_ProgressPanelShowsTheProbe() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP);
	Assert.ClientMenu(admin, "Map download 1 of 1\ncp_gullywash_f9.bsp.bz2\n"
	                  ... "Connecting...\n[....................] 0%\n");
	Assert.ClientMenu(admin, "->1. Cancel the download\n");
	Assert.ClientMenu(admin, "->0. Exit", "opened by a command");
}

public void Test_ProgressPanelShowsTheTransferredRanges() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP);
	// The probe and the first range arrive by frame 203, the second at 304;
	// the panel is redrawn every second.
	Runner.Frames(280);
	Assert.ClientMenu(admin, "cp_gullywash_f9.bsp\n8.0 of 17.0 MB at ");
	Assert.ClientMenu(admin, "[|||||||||...........] 47%");
}

public void Test_ProgressPanelOpenedAgainIsStillRedrawn() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP);
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... OTHER_MISSING_MAP);
	Runner.Frames(280);
	Assert.ClientMenu(admin, "cp_gullywash_f9.bsp\n8.0 of 17.0 MB at ");
}

public void Test_ProgressPanelShowsThePercentOfAMapSentInOnePiece() {
	WaitForPools();
	Runner.HookNative("SteamWorksHTTPRequest.SetHeaderValue", Pre_SetHeaderValueWithoutRange);
	Runner.MockNative("SteamWorksHTTPRequest.GetDownloadProgressPct", Mock_GetDownloadProgressPctHalfWay);
	RouteMap(MISSING_MAP, "large.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP);
	// The whole map is the probe's answer, at frame 102; the panel is redrawn
	// every second.
	Runner.Frames(90);
	Assert.ClientMenu(admin, "cp_gullywash_f9.bsp\nIn one piece: 50%\n[||||||||||..........] 50%\n");
}

public void Test_ProgressPanelCountsTheQueue() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP);
	Assert.ClientMenu(admin, "Map download 1 of 2\n");
	Assert.ClientMenu(admin, "->1. Cancel all 2 downloads\n");
}

public void Test_ProgressPanelShowsTheNextDownloadAtOnce() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp");
	RouteMap(OTHER_MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP);
	Assert.True(Runner.WaitUntil(HasTheFirstDownloadEnded, 20.0, admin), "the first download ended");
	Assert.ClientMenu(admin, "Map download 2 of 2\ncp_metalworks_f7.bsp", "without waiting for the next redraw");
}

bool HasTheFirstDownloadEnded(int client) {
	return Runner.ClientReceived(client, RunnerMessage_Chat, "cp_gullywash_f9 has been downloaded.");
}

public void Test_ProgressPanelBackReturnsToTheMapsWhileTheDownloadGoesOn() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	OpenGroup(admin, "6v6");
	Runner.SelectMenuItem(admin, "cp_gullywash_f9 (start download...)");
	Assert.ClientMenu(admin, "->0. Back");
	Runner.SelectMenu(admin, 10);
	Assert.ClientMenu(admin, "ETF2L maps: 6v6\n");
	WaitForDownloads();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "cp_gullywash_f9 has been downloaded.");
}

public void Test_CancelStopsTheRunningAndTheQueuedDownloads() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp", false, SLOW_FRAMES);
	int admin = ConnectAdmin();
	int player = ConnectPlayer();
	Runner.ClientCommand(admin, "sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP);
	Runner.Frames(250);
	Runner.SelectMenuItem(admin, "Cancel all 2 downloads");
	Assert.ClientReceived(player, RunnerMessage_Chat, "Map downloads cancelled: 2.");
	Assert.True(HasGoneIdle(), "nothing runs");
	int requests = RunnerHttp.RequestCount();
	Runner.Frames(300);
	Assert.Equal(RunnerHttp.RequestCount(), requests, "no request after the cancel");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "has been downloaded"));
	Assert.False(IsDownloaded(MISSING_MAP));
	Assert.False(FileExists("download/maps/" ... MISSING_MAP ... ".bsp.etf2l-maps-27015-1.part"),
	             "the part file is gone");
	Assert.False(HasDownloadTempFiles(), "no temp file is left");
}

// Cancels the downloads as the decompression's callback is about to run.
void Break_CancelOnDecompressed(Breakpoint frame) {
	Runner.Command("sm_etf2l_maps cancel");
}

bool HasReachedTheDecompressionsCallback(int breakpoint) {
	return Runner.BreakpointHits(breakpoint) > 0;
}

public void Test_CancelDuringTheDecompressionDeletesItsFiles() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	int breakpoint = Runner.BreakAtFunction("OnDecompressed", Break_CancelOnDecompressed, _, "etf2l-maps.smx");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	// The end of the queue comes within the breakpoint, which no breakpoint
	// counts.
	Assert.True(Runner.WaitUntil(HasReachedTheDecompressionsCallback, 20.0, breakpoint), "the decompression ended");
	Runner.Frames(2);
	Assert.ConsoleContains("Map downloads cancelled: 1.");
	Assert.ConsoleNotContains("has been downloaded");
	Assert.False(IsDownloaded(MISSING_MAP));
	Assert.False(HasDownloadTempFiles(), "no temp file is left");
}

public void Test_DownloadsRunOneAfterTheOther() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	RouteMap(OTHER_MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP);
	Runner.Frames(SLOW_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/" ... OTHER_MISSING_MAP ... "*"), 0,
	             "the second waits for the first");
	WaitForDownloads();
	int lastOfFirst = -1;
	for (int index = IndexOfMapRequest(MISSING_MAP, false); index != -1;
	     index = IndexOfMapRequest(MISSING_MAP, false, index + 1)) {
		lastOfFirst = index;
	}
	Assert.True(IndexOfMapRequest(OTHER_MISSING_MAP, true) > lastOfFirst, "the second after the first");
	Assert.Equal(DownloadedSize(OTHER_MISSING_MAP), SMALL_MAP_BYTES);
}
