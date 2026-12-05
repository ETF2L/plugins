/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the local fast download: the .bz2 or the plain .bsp, kept and
 * replaced files, a missing or relative directory, temp files and a cancel.
 */

// --------------------------------------------------- local fast download

public void Test_FastdlGetsTheBz2TheServerSent() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded and put on the fast download.");
	Assert.True(FastdlFileExists(MISSING_MAP ... ".bsp.bz2"));
	Assert.False(FastdlFileExists(MISSING_MAP ... ".bsp"));
	char url[PLATFORM_MAX_PATH];
	FastdlUrl(MISSING_MAP ... ".bsp.bz2", url, sizeof(url));
	int mode;
	Assert.True(GetFilePermissions(url, mode));
	Assert.Equal(mode & 0o777, 0o664, "mode 0664");
}

public void Test_FastdlGetsAPlainDownloadCompressed() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded and put on the fast download.");
	Assert.True(FastdlFileExists(MISSING_MAP ... ".bsp.bz2"));
	Assert.False(FastdlFileExists(MISSING_MAP ... ".bsp"));
}

public void Test_FastdlWithoutSmarchiveGetsThePlainBsp() {
	WaitForPools();
	Runner.HookNative("GetFeatureStatus", Pre_GetFeatureStatusWithoutSmarchive);
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded and put on the fast download.");
	Assert.Equal(FastdlFileSize(MISSING_MAP ... ".bsp"), SMALL_MAP_BYTES);
}

public void Test_FastdlKeepsAFileItHasAlready() {
	WaitForPools();
	WriteFastdlFile(MISSING_MAP ... ".bsp.bz2", "BZhmine");
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded (the fast download has it already).");
	Assert.Equal(FastdlFileSize(MISSING_MAP ... ".bsp.bz2"), 7);
}

public void Test_ForcedDownloadReplacesTheFastdlFile() {
	WaitForPools();
	WriteFastdlFile(MISSING_MAP ... ".bsp.bz2", "BZhmine");
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP ... " --force");
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded and put on the fast download.");
	Assert.NotEqual(FastdlFileSize(MISSING_MAP ... ".bsp.bz2"), 7);
}

public void Test_FastdlDeletesThePlainBspNextToANewBz2() {
	WaitForPools();
	WriteFastdlFile(MISSING_MAP ... ".bsp", "VBSPold");
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.True(FastdlFileExists(MISSING_MAP ... ".bsp.bz2"));
	Assert.False(FastdlFileExists(MISSING_MAP ... ".bsp"));
}

public void Test_MissingFastdlDirectoryFailsOnlyTheCopy() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp.bz2", true);
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
	Assert.ConsoleContains("Putting cp_gullywash_f9 on the fast download failed; the error log tells why.");
	Assert.Equal(DownloadedSize(MISSING_MAP), SMALL_MAP_BYTES, "the map is installed");
}

public void Test_RelativeFastdlPathPutsNothingOnAFastDownload() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("The fast download path \"fastdl/maps\" is not absolute");
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
	Assert.ConsoleNotContains("and put on the fast download");
	Assert.ConsoleNotContains("Putting cp_gullywash_f9 on the fast download");
}

public void Test_TooLongFastdlPathPutsNothingOnAFastDownload() {
	WaitForPools();
	RouteMap(MISSING_MAP, "small.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	WaitForDownloads();
	Assert.ConsoleContains("is longer than 144 characters; maps are not put on the fast download");
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded.");
	Assert.ConsoleNotContains("Putting cp_gullywash_f9 on the fast download");
}

public void Test_LeftoverFastdlTempFilesOfThisServerAreDeleted() {
	WaitForPools();
	Assert.False(FastdlFileExists("cp_old.bsp.bz2.etf2l-maps-27015-3.new"), "this server's");
	Assert.True(FastdlFileExists("cp_old.bsp.bz2.etf2l-maps-27016-3.new"), "another server's, a fresh one");
}

bool IsCopyingToFastdl() {
	// DownloadStage_Fastdl
	return Runner.GetPluginValue(FindPluginByFile("etf2l-maps.smx"), "s_stage") == 2;
}

public void Test_CancelLetsTheFastdlCopyFinish() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	// The copy onto the fast download takes a frame per megabyte.
	Assert.True(Runner.WaitUntil(IsCopyingToFastdl, 20.0), "the copy onto the fast download started");
	Runner.Command("sm_etf2l_maps cancel");
	Assert.ConsoleContains("cp_gullywash_f9 is installed already; its copy onto the local fast download finishes.");
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded and put on the fast download.");
}

public void Test_TurningTheDownloadCvarOffLetsTheFastdlCopyFinish() {
	WaitForPools();
	RouteMap(MISSING_MAP, "large.bsp");
	Runner.Command("sm_etf2l_maps download " ... MISSING_MAP);
	Assert.True(Runner.WaitUntil(IsCopyingToFastdl, 20.0), "the copy onto the fast download started");
	FindConVar("sm_etf2l_maps_download").SetBool(false);
	Assert.ConsoleContains("cancelled 0 queued map downloads, the running one finishes its fast download copy");
	WaitForDownloads();
	Assert.ConsoleContains("cp_gullywash_f9 has been downloaded and put on the fast download.");
}
