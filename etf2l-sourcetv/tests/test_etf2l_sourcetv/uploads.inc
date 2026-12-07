/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the uploads to demos.tf with their form, retry and failures, the
 * upload state file, the compression and decompression with smarchive (and
 * without it) and the wait for demoadddata's rewrite.
 */

// ---------------------------------------------------------------- uploads

public void Test_UploadIsAMultipartFormWithNameTeamsKeyAndDemo() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("mp_tournament_redteamname", "Eight Bit Heroes");
	SetCvar("mp_tournament_blueteamname", "Pocket Rockets");
	RecordAndUploadMatch();
	int index = RunnerHttp.FindRequest(UPLOAD_URL, k_EHTTPMethodPOST);
	Assert.NotEqual(index, -1, "the demo is posted");
	RunnerHttpRequest sent = RunnerHttp.GetRequest(index);
	char contentType[128];
	Assert.True(sent.GetHeader("Content-Type", contentType, sizeof(contentType)));
	Assert.StrContains(contentType, "multipart/form-data; boundary=etf2l-sourcetv-");
	char body[BODY_LENGTH];
	sent.GetBody(body, sizeof(body));
	Assert.StrContains(body, "name=\"name\"\r\n\r\nmatch-cp_badlands.dem\r\n");
	Assert.StrContains(body, "name=\"red\"\r\n\r\nEight Bit Heroes\r\n");
	Assert.StrContains(body, "name=\"blu\"\r\n\r\nPocket Rockets\r\n");
	Assert.StrContains(body, "name=\"key\"\r\n\r\ntestkey\r\n");
	Assert.StrContains(body, "name=\"demo\"; filename=\"match-cp_badlands.dem\"");
	Assert.StrContains(body, "HL2DEMO of " ... MATCH_DEMO);
}

public void Test_UploadFormEscapesAQuoteInTheFileName() {
	RouteUploadSuccess();
	WriteDemo("demos/say \"hi\".dem");
	char path[PLATFORM_MAX_PATH];
	Assert.Equal(ETF2LSourceTV_Upload("1", path, sizeof(path)), ETF2LSourceTVResult_Done);
	Runner.Seconds(0.5);
	int index = RunnerHttp.FindRequest(UPLOAD_URL, k_EHTTPMethodPOST);
	Assert.NotEqual(index, -1, "the demo is posted");
	char body[BODY_LENGTH];
	RunnerHttp.GetRequest(index).GetBody(body, sizeof(body));
	Assert.StrContains(body, "name=\"demo\"; filename=\"say %22hi%22.dem\"\r\n");
}

public void Test_UploadWaitsForTheUploadDelay() {
	ConnectSourceTV();
	RouteUploadSuccess();
	StartMatchRecording();
	g_RoundsPlayed = 1;
	FireMatchEnd(true);
	Runner.Seconds(2.9);
	Assert.Equal(UploadRequests(), 0, "not within the upload delay");
	Runner.Seconds(0.6);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_UploadIsKeptInTheUploadStateFile() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_compress", "0");
	RecordAndUploadMatch();
	char content[1024];
	ReadTextFile(UPLOADS_FILE, content, sizeof(content));
	Assert.StrContains(content, "match-cp_badlands.dem");
	Assert.StrContains(content, "\"url\"\t\t\"" ... DEMO_URL ... "\"");
	Assert.StrContains(content, "\"id\"\t\t\"1234567\"");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState(MATCH_DEMO, url, sizeof(url)), ETF2LSourceTVDemo_Uploaded);
	Assert.StrEqual(url, DEMO_URL);
}

public void Test_DeletingTheUploadStateFileMakesDemosUploadableAgain() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_compress", "0");
	RecordAndUploadMatch();
	DeleteFile(UPLOADS_FILE);
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState(MATCH_DEMO, url, sizeof(url)), ETF2LSourceTVDemo_None);
}

// The upload state file moved aside as unreadable.
static bool FindUnreadableUploadsFile(char[] path, int maxlength) {
	DirectoryListing listing = OpenDirectory("addons/sourcemod/data");
	char entry[PLATFORM_MAX_PATH];
	bool isFound = false;
	while (!isFound && listing.GetNext(entry, sizeof(entry))) {
		isFound = StrContains(entry, "etf2l-sourcetv-uploads.txt.unreadable-") == 0;
	}
	delete listing;
	FormatEx(path, maxlength, "addons/sourcemod/data/%s", entry);
	return isFound;
}

public void Test_UnreadableUploadStateFileIsMovedAsideBeforeAWrite() {
	WriteDemo("demos/old.dem");
	WriteTextFile(UPLOADS_FILE, "\"Broken\"\n{\n\t\"demos\\\\kept.dem\"\n\t{\n\t}\n}\n");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/old.dem", url, sizeof(url)), ETF2LSourceTVDemo_None);
	Runner.Command("sm_record setuploaded old");
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/old.dem", url, sizeof(url)), ETF2LSourceTVDemo_Uploaded);

	char aside[PLATFORM_MAX_PATH];
	Assert.True(FindUnreadableUploadsFile(aside, sizeof(aside)), "the unreadable file is moved aside");
	char content[256];
	ReadTextFile(aside, content, sizeof(content));
	Assert.StrContains(content, "kept.dem", "with its entries");
}

public void Test_FailedAttemptIsTriedOnceMoreAfter30Seconds() {
	ConnectSourceTV();
	RunnerHttpRoute route = RunnerHttp.Route(k_EHTTPMethodPOST, UPLOAD_URL, k_EHTTPStatusCode200OK, "Invalid key\n");
	RecordAndUploadMatch();
	Assert.Equal(route.Hits, 1);
	Runner.Seconds(RETRY_SECONDS - 1.0);
	Assert.Equal(route.Hits, 1, "not before 30 seconds");
	Runner.Seconds(1.5);
	Assert.Equal(route.Hits, 2);
}

public void Test_SecondAttemptWaitsForARunningMatch() {
	ConnectSourceTV();
	RunnerHttpRoute route = RunnerHttp.Route(k_EHTTPMethodPOST, UPLOAD_URL, k_EHTTPStatusCode200OK, "Invalid key\n");
	RecordAndUploadMatch();
	FireMatchStart();
	FireFirstRoundStart();
	Runner.Seconds(RETRY_SECONDS + 1.0);
	Assert.Equal(route.Hits, 1, "not during the match");
	FireMatchReset();
	Runner.Seconds(1.0);
	Assert.Equal(route.Hits, 2, "once the match is over");
}

public void Test_AdminUploadDuringAMatchStartsAtOnce() {
	ConnectSourceTV();
	RouteUploadSuccess();
	WriteDemo("demos/old.dem");
	StartMatchRecording();
	Runner.Command("sm_record upload old");
	Runner.Seconds(0.5);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_SecondAttemptSucceeds() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	RunnerHttpRoute failure = RunnerHttp.Route(k_EHTTPMethodPOST, UPLOAD_URL, k_EHTTPStatusCode500InternalServerError);
	RecordAndUploadMatch();
	failure.Remove();
	RouteUploadSuccess();
	Runner.Seconds(RETRY_SECONDS + 1.0);
	Assert.ClientReceived(player, RunnerMessage_Chat, "Demo uploaded: " ... DEMO_URL);
}

public void Test_TwoFailedAttemptsAreToldToTheAdmins() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	RunnerHttp.Route(k_EHTTPMethodPOST, UPLOAD_URL, k_EHTTPStatusCode200OK, "Invalid key\n");
	RecordAndUploadMatch();
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "Unable to upload demo"), "not after the first");
	Runner.Seconds(RETRY_SECONDS + 1.0);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Unable to upload demo, see console for details");
	Assert.ClientReceived(admin, RunnerMessage_Console,
	                      "Upload of " ... MATCH_DEMO ... " failed: demos.tf answered (HTTP 200): Invalid key");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState(MATCH_DEMO, url, sizeof(url)), ETF2LSourceTVDemo_None);
}

public void Test_DemosTfAnswerShowsAsWritten() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	RunnerHttp.Route(k_EHTTPMethodPOST, UPLOAD_URL, k_EHTTPStatusCode200OK, "Invalid {admin}x:smile:\n");
	RecordAndUploadMatch();
	Runner.Seconds(RETRY_SECONDS + 1.0);
	Assert.ClientReceived(admin, RunnerMessage_Console, "demos.tf answered (HTTP 200): Invalid {admin}x:smile:");
}

public void Test_UploadWithoutApiKeyFailsAtOnce() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_demostf_apikey", "");
	RecordAndUploadMatch();
	Assert.Equal(UploadRequests(), 0);
	Assert.ClientReceived(admin, RunnerMessage_Console, "sm_etf2l_sourcetv_demostf_apikey is not set");
	Assert.False(ETF2LSourceTV_IsUploading(), "no second attempt waits");
}

public void Test_UploadWithoutAnswerFails() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	RunnerHttp.RouteFailure(k_EHTTPMethodPOST, UPLOAD_URL, RunnerHttpFailure_Io);
	RecordAndUploadMatch();
	Runner.Seconds(RETRY_SECONDS + 1.0);
	Assert.ClientReceived(admin, RunnerMessage_Console, "failed: no answer from demos.tf");
}

public void Test_UploadThatTimesOutFails() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	RunnerHttp.RouteFailure(k_EHTTPMethodPOST, UPLOAD_URL, RunnerHttpFailure_Timeout);
	RecordAndUploadMatch();
	Runner.Seconds(RETRY_SECONDS + 1.0);
	Assert.ClientReceived(admin, RunnerMessage_Console, "failed: no answer from demos.tf in time");
}

public void Test_UploadFormIsDeletedOnceSent() {
	ConnectSourceTV();
	RouteUploadSuccess();
	RecordAndUploadMatch();
	DirectoryListing listing = OpenDirectory(TEMP_DIRECTORY);
	Assert.True(listing != null, "the work directory exists");
	char entry[PLATFORM_MAX_PATH];
	FileType type;
	int files = 0;
	while (listing.GetNext(entry, sizeof(entry), type)) {
		if (type == FileType_File) {
			files++;
		}
	}
	delete listing;
	Assert.Equal(files, 0, "neither form nor answer is left");
}

public void Test_TemporaryFilesAreRemovedAtTheStart() {
	char leftOver[PLATFORM_MAX_PATH];
	TempPath("7.dem", leftOver, sizeof(leftOver));
	Assert.False(FileExists(leftOver));
}

// ------------------------------------------------------------ compression

public void Test_UploadedDemoIsCompressedWithBzip2() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	RouteUploadSuccess();
	RecordAndUploadMatch();
	strcopy(g_WaitPath, sizeof(g_WaitPath), MATCH_DEMO);
	Assert.True(Runner.WaitUntil(WaitPathIsGone, SMARCHIVE_TIMEOUT), "the .dem is deleted once compressed");
	Assert.True(FileExists(MATCH_DEMO ... ".bz2"));
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Compressed the demo to " ... MATCH_DEMO ... ".bz2");
}

public void Test_CompressedDemoTakesOverTheUploadState() {
	ConnectSourceTV();
	RouteUploadSuccess();
	RecordAndUploadMatch();
	strcopy(g_WaitPath, sizeof(g_WaitPath), MATCH_DEMO);
	Assert.True(Runner.WaitUntil(WaitPathIsGone, SMARCHIVE_TIMEOUT), "compressed");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState(MATCH_DEMO ... ".bz2", url, sizeof(url)), ETF2LSourceTVDemo_Uploaded);
	Assert.StrEqual(url, DEMO_URL);
	char last[PLATFORM_MAX_PATH];
	ETF2LSourceTV_GetLastDemo(last, sizeof(last));
	Assert.StrEqual(last, MATCH_DEMO ... ".bz2", "the last demo is the compressed one");
	char content[1024];
	ReadTextFile(UPLOADS_FILE, content, sizeof(content));
	Assert.StrContains(content, "match-cp_badlands.dem.bz2\"");
	Assert.False(StrContains(content, "match-cp_badlands.dem\"") != -1, "the .dem's state is gone: %s", content);
}

public void Test_CompressFormatCvarPicksTheFormat() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_compress_format", "zstd");
	RecordAndUploadMatch();
	strcopy(g_WaitPath, sizeof(g_WaitPath), MATCH_DEMO);
	Assert.True(Runner.WaitUntil(WaitPathIsGone, SMARCHIVE_TIMEOUT), "compressed");
	Assert.True(FileExists(MATCH_DEMO ... ".zst"));
	Assert.False(FileExists(MATCH_DEMO ... ".bz2"));
}

public void Test_UnknownCompressFormatIsPutBack() {
	SetCvar("sm_etf2l_sourcetv_compress_format", "gzip");
	SetCvar("sm_etf2l_sourcetv_compress_format", "rar");
	char value[16];
	FindConVar("sm_etf2l_sourcetv_compress_format").GetString(value, sizeof(value));
	Assert.StrEqual(value, "gzip");
}

public void Test_UnknownCompressFormatFromBeforeTheStartIsRestored() {
	char value[16];
	FindConVar("sm_etf2l_sourcetv_compress_format").GetString(value, sizeof(value));
	Assert.StrEqual(value, "bzip2");
}

public void Test_CompressKeepKeepsTheDemoNextToIt() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_compress_keep", "1");
	RecordAndUploadMatch();
	strcopy(g_WaitPath, sizeof(g_WaitPath), MATCH_DEMO ... ".bz2");
	Assert.True(Runner.WaitUntil(WaitPathExists, SMARCHIVE_TIMEOUT), "compressed");
	Runner.Frames(2);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Compressed the demo to");
	Assert.True(FileExists(MATCH_DEMO), "the .dem is kept");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState(MATCH_DEMO, url, sizeof(url)), ETF2LSourceTVDemo_Uploaded,
	             "the .dem stays uploaded");
	Assert.Equal(ETF2LSourceTV_GetDemoState(MATCH_DEMO ... ".bz2", url, sizeof(url)), ETF2LSourceTVDemo_Uploaded);
}

public void Test_CompressOffLeavesTheDemo() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_compress", "0");
	RecordAndUploadMatch();
	LetRealSecondPass();
	Assert.True(FileExists(MATCH_DEMO));
	Assert.False(FileExists(MATCH_DEMO ... ".bz2"));
}

public void Test_CompressedDemoIsDecompressedForItsUpload() {
	WriteCompressedDemo("demos/old.dem", "bz2", new Bzip2Options());
	RouteUploadSuccess();
	Runner.Command("sm_record upload old.dem.bz2");
	Assert.True(Runner.WaitUntil(NoUploadRuns, SMARCHIVE_TIMEOUT), "the upload ends");
	int index = RunnerHttp.FindRequest(UPLOAD_URL, k_EHTTPMethodPOST);
	Assert.NotEqual(index, -1, "the demo is posted");
	char body[BODY_LENGTH];
	RunnerHttp.GetRequest(index).GetBody(body, sizeof(body));
	Assert.StrContains(body, "filename=\"old.dem\"");
	Assert.StrContains(body, "HL2DEMO of demos/old.dem");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/old.dem.bz2", url, sizeof(url)), ETF2LSourceTVDemo_Uploaded);
	char copy[PLATFORM_MAX_PATH];
	TempPath("1.dem", copy, sizeof(copy));
	Assert.False(FileExists(copy), "the decompressed copy is deleted");
}

public void Test_ZstdDemoIsDecompressedForItsUpload() {
	WriteCompressedDemo("demos/old.dem", "zst", new ZstdOptions());
	RouteUploadSuccess();
	Runner.Command("sm_record upload old.dem.zst");
	Assert.True(Runner.WaitUntil(NoUploadRuns, SMARCHIVE_TIMEOUT), "the upload ends");
	int index = RunnerHttp.FindRequest(UPLOAD_URL, k_EHTTPMethodPOST);
	Assert.NotEqual(index, -1, "the demo is posted");
	char body[BODY_LENGTH];
	RunnerHttp.GetRequest(index).GetBody(body, sizeof(body));
	Assert.StrContains(body, "filename=\"old.dem\"");
	Assert.StrContains(body, "HL2DEMO of demos/old.dem");
}

public void Test_UploadedCompressedDemoIsNotCompressedAgain() {
	WriteCompressedDemo("demos/old.dem", "bz2", new Bzip2Options());
	RouteUploadSuccess();
	Runner.Command("sm_record upload old.dem.bz2");
	Assert.True(Runner.WaitUntil(NoUploadRuns, SMARCHIVE_TIMEOUT), "the upload ends");
	LetRealSecondPass();
	Assert.True(FileExists("demos/old.dem.bz2"));
	Assert.False(FileExists("demos/old.dem.bz2.bz2"));
}

public void Test_WithoutSmarchiveCompressedDemoCannotBeUploaded() {
	WriteDemo("demos/old.dem.bz2");
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record upload old.dem.bz2");
	Assert.StrContains(output, "demos/old.dem.bz2 is compressed, and the smarchive extension");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/old.dem.bz2", url, sizeof(url)), ETF2LSourceTVDemo_Compressed);
}

public void Test_WithoutSmarchiveConsoleListTagsCompressedDemos() {
	WriteDemo("demos/old.dem.bz2");
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record list");
	Assert.StrContains(output, "demos/old.dem.bz2 (");
	Assert.StrContains(output, ") [compressed, smarchive not loaded]");
}

public void Test_WithoutSmarchiveNameWithoutSuffixFindsTheCompressedDemo() {
	WriteDemo("demos/old.dem.bz2");
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record upload old");
	Assert.StrContains(output, "demos/old.dem.bz2 is compressed");
	Runner.CommandOutput(output, sizeof(output), "sm_record upload old.dem");
	Assert.StrContains(output, "demos/old.dem.bz2 is compressed");
}

public void Test_WithoutSmarchiveNameFindsTheDemBeforeTheCompressedDemo() {
	WriteDemo("demos/old.dem.bz2");
	WriteDemo("demos/old.dem");
	RouteUploadSuccess();
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record upload old");
	Assert.Equal(StrContains(output, "is compressed"), -1, "the .dem, not the compressed demo");
	Runner.Seconds(0.5);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_WithoutSmarchiveTheConsoleSaysDemosStayUncompressed() {
	Assert.ConsoleContains("The smarchive extension is not loaded, demos are not compressed after their upload");
}

public void Test_WithoutSmarchiveUploadedDemoIsNotCompressed() {
	ConnectSourceTV();
	RouteUploadSuccess();
	RecordAndUploadMatch();
	LetRealSecondPass();
	Assert.True(FileExists(MATCH_DEMO));
	Assert.False(FileExists(MATCH_DEMO ... ".bz2"));
}

public void Test_WithSmarchiveTheConsoleSaysNothingAboutCompression() {
	Assert.ConsoleNotContains("The smarchive extension is not loaded");
}

// ---------------------------------------------------------- rewrite wait

public void Test_UploadWaitsForTheRewrite() {
	ConnectSourceTV();
	RouteUploadSuccess();
	strcopy(g_RewritePendingDemo, sizeof(g_RewritePendingDemo), MATCH_DEMO);
	RecordAndUploadMatch();
	Assert.Equal(UploadRequests(), 0, "waits for the rewrite");
	FireRewritten(MATCH_DEMO);
	Runner.Frames(3);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_UploadGoesOnAfterTheRewriteTimeout() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_rewrite_timeout", "20");
	strcopy(g_RewritePendingDemo, sizeof(g_RewritePendingDemo), MATCH_DEMO);
	RecordAndUploadMatch();
	Runner.Seconds(19.0);
	Assert.Equal(UploadRequests(), 0, "waits within the timeout");
	Runner.Seconds(1.5);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_RewriteTimeoutZeroDoesNotWait() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_rewrite_timeout", "0");
	strcopy(g_RewritePendingDemo, sizeof(g_RewritePendingDemo), MATCH_DEMO);
	RecordAndUploadMatch();
	Assert.Equal(UploadRequests(), 1);
}

public void Test_RewriteOfAnotherDemoDoesNotEndTheWait() {
	ConnectSourceTV();
	RouteUploadSuccess();
	strcopy(g_RewritePendingDemo, sizeof(g_RewritePendingDemo), MATCH_DEMO);
	RecordAndUploadMatch();
	FireRewritten("demos/other.dem");
	Runner.Frames(3);
	Assert.Equal(UploadRequests(), 0);
}

public void Test_DeletionOfADiscardedDemoWaitsForTheRewrite() {
	ConnectSourceTV();
	strcopy(g_RewritePendingDemo, sizeof(g_RewritePendingDemo), MATCH_DEMO);
	StartMatchRecording();
	FireMatchReset();
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Assert.True(FileExists(MATCH_DEMO), "kept until its rewrite");
	FireRewritten(MATCH_DEMO);
	Assert.False(FileExists(MATCH_DEMO), "deleted once rewritten");
}
