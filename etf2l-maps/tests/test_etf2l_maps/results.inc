/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of every result of a download: a missing file, no map, server and
 * connection errors, a range that cannot be written, the size limit, forced
 * downloads and the temp files.
 */

// --------------------------------------------------- download: results

public void Test_MapTheDownloadServerDoesNotHaveIsTold() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("The download server has no cp_gullywash_f9.");
	Assert.Equal(CountMapRequests(MISSING_MAP, false), 1, "after the .bz2, the .bsp");
}

public void Test_FileWithoutTheBspHeaderIsDeleted() {
	WaitForPools();
	RouteMap(MISSING_MAP, "notamap.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("The download of cp_gullywash_f9 is no map file and was deleted.");
	Assert.False(IsDownloaded(MISSING_MAP));
}

public void Test_ServerErrorFailsTheDownload() {
	WaitForPools();
	char url[256];
	MapUrl(MISSING_MAP, true, url, sizeof(url));
	RunnerHttp.Route(k_EHTTPMethodGET, url, k_EHTTPStatusCode500InternalServerError, "x");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("The download of cp_gullywash_f9 failed; the error log tells why.");
	Assert.Equal(CountMapRequests(MISSING_MAP, false), 0, "an error is no missing .bz2");
}

public void Test_BrokenConnectionFailsTheDownload() {
	WaitForPools();
	char url[256];
	MapUrl(MISSING_MAP, true, url, sizeof(url));
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, url, RunnerHttpFailure_Io);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("The download of cp_gullywash_f9 failed; the error log tells why.");
}

public void Test_DownloadWithoutADownloadUrlFails() {
	WaitForPools();
	int requests = RunnerHttp.RequestCount();
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("The download of cp_gullywash_f9 failed; the error log tells why.");
	Assert.ConsoleContains("No download URL for the download of cp_gullywash_f9");
	Assert.Equal(RunnerHttp.RequestCount(), requests, "nothing was asked for");
}

public void Test_TooLongDownloadUrlFailsTheDownload() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("is longer than 439 characters; maps cannot be downloaded");
	Assert.ConsoleContains("The download of cp_gullywash_f9 failed; the error log tells why.");
}

public void Test_QueueGoesOnAfterAFailedDownload() {
	WaitForPools();
	RouteMap(OTHER_MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("The download server has no cp_gullywash_f9.");
	Assert.ConsoleContains("cp_metalworks_f7 has been downloaded.");
}

bool HasProbedTheMissingMap() {
	return CountMapRequests(MISSING_MAP, false) > 0;
}

// The probe passes; download/maps/ turns read-only before the first range
// arrives. The second download replaces a loose file in maps/, which stays
// writable.
public void Test_DownloadWhoseRangeCannotBeWrittenFailsAndTheQueueGoesOn() {
	WaitForPools();
	WriteTextFile("maps/" ... OTHER_MISSING_MAP ... ".bsp", "VBSPold");
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	RouteMap(OTHER_MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP ... " --force");
	Assert.True(Runner.WaitUntil(HasProbedTheMissingMap, 20.0), "the probe was sent");
	SetFilePermissions("download/maps", 0o555);
	bool hasEnded = Runner.WaitUntil(HasGoneIdle, 20.0);
	SetFilePermissions("download/maps", 0o755);
	Assert.True(hasEnded, "the downloads ended within 20 seconds");
	Assert.ConsoleContains("The download of cp_gullywash_f9 failed; the error log tells why.");
	Assert.True(SharedLogContains("for " ... FASTDL_URL ... "/cp_gullywash_f9.bsp; check the directory's permissions"),
	            "the reason is logged");
	Assert.ConsoleContains("cp_metalworks_f7 has been downloaded.");
	Assert.Equal(FileSize("maps/" ... OTHER_MISSING_MAP ... ".bsp"), SMALL_MAP_BYTES, "the next one is installed");
}

public void Test_QueuedMapThatArrivedMeanwhileIsNotDownloaded() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp", false, SLOW_FRAMES);
	RouteMap(OTHER_MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP ... " " ... OTHER_MISSING_MAP);
	WriteTextFile("maps/" ... OTHER_MISSING_MAP ... ".bsp", "VBSPmine");
	WaitForDownloads();
	Assert.ConsoleContains("cp_metalworks_f7 is on the server already.");
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/" ... OTHER_MISSING_MAP ... "*"), 0);
	Assert.Equal(FileSize("maps/" ... OTHER_MISSING_MAP ... ".bsp"), 8, "the owner's file stays");
}

public void Test_MapAboveTheSizeLimitIsRefused() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 is larger than 16 MB and was not downloaded.");
	Assert.Equal(CountMapRequests(MISSING_MAP, false), 1, "only the probe");
}

public void Test_MapAboveTheSizeLimitSentWholeIsRefused() {
	WaitForPools();
	Runner.HookNative("SteamWorksHTTPRequest.SetHeaderValue", Pre_SetHeaderValueWithoutRange);
	RouteMap(MISSING_MAP, "large.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 is larger than 16 MB and was not downloaded.");
	Assert.False(IsDownloaded(MISSING_MAP));
}

public void Test_Bz2ThatUnpacksAboveTheSizeLimitIsRefused() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp.bz2", true);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 is larger than 16 MB and was not downloaded.");
	Assert.False(IsDownloaded(MISSING_MAP));
	Assert.False(HasDownloadTempFiles(), "no temp file is left");
}

public void Test_SizeLimitRaisedDuringADownloadIsNotTheOneTold() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp.bz2", true);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	Runner.Command("sm_etf2l_maps_download_maxsize 512");
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 is larger than 16 MB and was not downloaded.", "the limit it ran with");
}

public void Test_ForcedDownloadReplacesTheLooseFileInMaps() {
	WaitForPools();
	WriteTextFile("maps/" ... MISSING_MAP ... ".bsp", "VBSPold");
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP ... " --force");
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
	Assert.Equal(FileSize("maps/" ... MISSING_MAP ... ".bsp"), SMALL_MAP_BYTES);
}

public void Test_ForcedDownloadOfAPackedMapIsRefused() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download " ... AVAILABLE_MAP ... " -f");
	WaitForDownloads();
	Assert.ConsoleContains("cp_process_f12 is on the server in a workshop, VPK or custom/ file, "
	                       ... "which is not replaced.");
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_ForcedDownloadOfTheCurrentMapIsRefused() {
	WaitForPools();
	Runner.Command("sm_etf2l_maps download " ... CURRENT_MAP ... " --force");
	WaitForDownloads();
	char console[CONSOLE_LENGTH];
	Runner.GetConsole(console, sizeof(console));
	int queued = StrContains(console, "cp_sunshine is queued for download.");
	int refused = StrContains(console, "cp_sunshine is the current map; its file is not replaced while it runs.");
	Assert.NotEqual(refused, -1, "the refusal is told");
	Assert.True(queued != -1 && queued < refused, "the queue is told before the refusal");
	Assert.Equal(RunnerHttp.CountRequests(FASTDL_URL ... "/*"), 0);
}

public void Test_LeftoverDownloadTempFilesOfThisServerAreDeletedAtTheStart() {
	WaitForPools();
	Assert.False(FileExists("download/maps/cp_old.bsp.etf2l-maps-27015-3.part"), "this server's");
	Assert.False(FileExists("maps/cp_old.bsp.etf2l-maps-27015-4.chunk"), "this server's");
	Assert.True(FileExists("download/maps/cp_old.bsp.etf2l-maps-27016-3.part"), "another server's, a fresh one");
}
