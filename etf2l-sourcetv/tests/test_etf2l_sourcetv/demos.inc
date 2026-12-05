/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the demo list, uploading and setting demos as uploaded or not by
 * command, and of the menus.
 */

// ------------------------------------------------- list, upload, set state

public void Test_ConsoleListShowsTheDemosNewestFirst() {
	WriteDemo("demos/older.dem");
	LetRealSecondPass();
	WriteDemo("demos/newer.dem");
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record list");
	int newer = StrContains(output, " 1. demos/newer.dem (");
	int older = StrContains(output, " 2. demos/older.dem (");
	Assert.NotEqual(newer, -1, "the newest is first: %s", output);
	Assert.True(older > newer, "the older second: %s", output);
}

public void Test_ConsoleListShowsTheUploadState() {
	WriteDemo("demos/old.dem");
	Runner.Command("sm_record setuploaded old");
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record list");
	Assert.StrContains(output, "demos/old.dem (");
	Assert.StrContains(output, ") [uploaded]");
}

public void Test_ListMaxLimitsTheList() {
	WriteDemo("demos/older.dem");
	LetRealSecondPass();
	WriteDemo("demos/newer.dem");
	SetCvar("sm_etf2l_sourcetv_list_max", "1");
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record list");
	Assert.StrContains(output, "demos/newer.dem");
	Assert.False(StrContains(output, "demos/older.dem") != -1, "the older is beyond the list");
}

public void Test_EmptyListSaysSo() {
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record list");
	Assert.StrContains(output, "No demos found");
}

public void Test_ListIsForAdmins() {
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_record list");
	Assert.ClientReceived(player, RunnerMessage_Any, "You need to be admin to list demos");
}

public void Test_UploadByNumber() {
	WriteDemo("demos/older.dem");
	LetRealSecondPass();
	WriteDemo("demos/newer.dem");
	RouteUploadSuccess();
	Runner.Command("sm_record upload 2");
	Runner.Seconds(0.5);
	int index = RunnerHttp.FindRequest(UPLOAD_URL, k_EHTTPMethodPOST);
	Assert.NotEqual(index, -1, "the demo is posted");
	char body[BODY_LENGTH];
	RunnerHttp.GetRequest(index).GetBody(body, sizeof(body));
	Assert.StrContains(body, "filename=\"older.dem\"");
}

public void Test_UploadByNameWithItsDirectoryAndExtension() {
	WriteDemo("demos/old.dem");
	RouteUploadSuccess();
	Runner.Command("sm_record upload demos/old.dem");
	Runner.Seconds(0.5);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_UploadOfAnUnknownDemoSaysSo() {
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record upload nope");
	Assert.StrContains(output, "No demo nope in the list");
}

public void Test_UploadOfAnUnknownDemoShowsTheNameAsWritten() {
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record upload \"{admin}x:smile:\"");
	Assert.StrContains(output, "No demo {admin}x:smile: in the list");
}

public void Test_UploadOfAnUploadedDemoIsRefused() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_compress", "0");
	RecordAndUploadMatch();
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record upload match-cp_badlands");
	Assert.StrContains(output, MATCH_DEMO ... " is already uploaded: " ... DEMO_URL);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_UploadOfADemoBeingUploadedIsRefused() {
	WriteDemo("demos/old.dem");
	Runner.Command("sm_record upload old");
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record upload old");
	Assert.StrContains(output, "demos/old.dem is being uploaded");
}

public void Test_UploadOfTheDemoBeingRecordedIsRefused() {
	ConnectSourceTV();
	StartMatchRecording();
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record upload 1");
	Assert.StrContains(output, MATCH_DEMO ... " is still being recorded");
}

public void Test_UploadIsForAdmins() {
	WriteDemo("demos/old.dem");
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_record upload old");
	Runner.Frames(4);
	Assert.ClientReceived(player, RunnerMessage_Any, "You need to be admin to upload demos");
	Assert.Equal(UploadRequests(), 0);
}

public void Test_SetUploadedMarksTheDemoWithoutUploading() {
	WriteDemo("demos/old.dem");
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record setuploaded old");
	Assert.StrContains(output, "demos/old.dem is now uploaded");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/old.dem", url, sizeof(url)), ETF2LSourceTVDemo_Uploaded);
	Assert.StrEqual(url, "");
	Assert.Equal(RunnerHttp.RequestCount(), 0);
}

public void Test_SetUploadedAllMarksEveryDemo() {
	WriteDemo("demos/one.dem");
	WriteDemo("demos/two.dem");
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record setuploaded --all");
	Assert.StrContains(output, "2 demos are now uploaded");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/two.dem", url, sizeof(url)), ETF2LSourceTVDemo_Uploaded);
}

public void Test_SetUploadedAllLeavesTheDemoBeingRecorded() {
	ConnectSourceTV();
	WriteDemo("demos/one.dem");
	StartMatchRecording();
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record setuploaded -a");
	Assert.StrContains(output, "1 demos are now uploaded");
}

// A foreign tv_record with a path the list would write differently.
static void StartForeignRecording() {
	Runner.Command("tv_record \"./demos//foreign\"");
	Runner.Seconds(RECORD_CHECK_SECONDS);
}

public void Test_ForeignRecordingsDemoIsListedAsBeingRecorded() {
	StartForeignRecording();
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/foreign.dem", url, sizeof(url)), ETF2LSourceTVDemo_Recording);
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record list");
	Assert.StrContains(output, "[recording]");
}

public void Test_UploadOfAForeignRecordingsDemoIsRefused() {
	StartForeignRecording();
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record upload foreign");
	Assert.StrContains(output, "demos/foreign.dem is still being recorded");
	Assert.Equal(UploadRequests(), 0);
}

public void Test_SetUploadedOfAForeignRecordingsDemoIsRefused() {
	StartForeignRecording();
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record setuploaded foreign");
	Assert.StrContains(output, "demos/foreign.dem is still being recorded");
}

public void Test_SetUploadedAllLeavesAForeignRecordingsDemo() {
	WriteDemo("demos/one.dem");
	StartForeignRecording();
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record setuploaded -a");
	Assert.StrContains(output, "1 demos are now uploaded");
}

public void Test_SetUploadedNeedsADemo() {
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record setuploaded");
	Assert.StrContains(output, "Name a demo or use --all");
}

public void Test_SetUploadedRefusesADemoWithAll() {
	WriteDemo("demos/one.dem");
	WriteDemo("demos/two.dem");
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record setuploaded one --all");
	Assert.StrContains(output, "Name a demo or use --all, not both");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/two.dem", url, sizeof(url)), ETF2LSourceTVDemo_None);
}

public void Test_SetNotUploadedForgetsTheUpload() {
	WriteDemo("demos/old.dem");
	Runner.Command("sm_record setuploaded old");
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record setnotuploaded old");
	Assert.StrContains(output, "demos/old.dem is no longer uploaded");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/old.dem", url, sizeof(url)), ETF2LSourceTVDemo_None);
}

public void Test_SetNotUploadedOfADemoNotUploadedSaysSo() {
	WriteDemo("demos/old.dem");
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_record setnotuploaded old");
	Assert.StrContains(output, "demos/old.dem is not uploaded");
}

public void Test_SetUploadedIsForAdmins() {
	WriteDemo("demos/old.dem");
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_record setuploaded old");
	Assert.ClientReceived(player, RunnerMessage_Any, "You need to be admin to set demos as uploaded");
}

public void Test_SetNotUploadedIsForAdmins() {
	WriteDemo("demos/old.dem");
	Runner.Command("sm_record setuploaded old");
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_record setnotuploaded old");
	Assert.ClientReceived(player, RunnerMessage_Any, "You need to be admin to set demos as not uploaded");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/old.dem", url, sizeof(url)), ETF2LSourceTVDemo_Uploaded);
}

public void Test_LongCommandNameWorksLikeTheShortOne() {
	WriteDemo("demos/old.dem");
	char output[512];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_sourcetv setuploaded old");
	Assert.StrContains(output, "demos/old.dem is now uploaded");
}

// ------------------------------------------------------------------ menus

public void Test_SourceTVMenuShowsTheStatusAndTheAdminItems() {
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record");
	Assert.ClientMenu(admin, "SourceTV");
	Assert.ClientMenu(admin, "Not recording");
	Assert.ClientMenu(admin, "->1. Start a manual recording");
	Assert.ClientMenu(admin, "->2. Demos");
	Assert.ClientMenu(admin, "->3. Upload a demo to demos.tf");
	Assert.ClientMenu(admin, "->4. Refresh");
	Assert.ClientMenu(admin, "0. Exit");
}

public void Test_SourceTVMenuOfAPlayerHasOnlyRefresh() {
	int player = ConnectPlayer();
	Runner.ClientCommand(player, "sm_record");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(player, menu, sizeof(menu)), "a menu is open");
	Assert.StrContains(menu, "->1. Refresh");
	Assert.False(StrContains(menu, "Start a manual recording") != -1, "no admin items: %s", menu);
}

public void Test_MenuStartsAManualRecording() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record");
	Runner.SelectMenuItem(admin, "Start a manual recording");
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_Manual);
	Assert.ClientMenu(admin, "->1. Stop the manual recording");
}

public void Test_MenuStopsTheManualRecording() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.ClientCommand(admin, "sm_record");
	Runner.SelectMenuItem(admin, "Stop the manual recording");
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_None);
	Assert.ClientMenu(admin, "->1. Start a manual recording");
}

public void Test_MenuGreysOutTheMatchRecording() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	StartMatchRecording();
	Runner.ClientCommand(admin, "sm_record");
	Assert.ClientMenu(admin, "Recording match demo " ... MATCH_DEMO);
	char menu[MENU_LENGTH];
	Runner.GetClientMenu(admin, menu, sizeof(menu));
	Assert.StrContains(menu, "1. Recording the match (stops with it)");
	Assert.False(StrContains(menu, "->1. Recording the match") != -1, "greyed out: %s", menu);
}

public void Test_DemoListMenuTagsTheUploadedDemos() {
	WriteDemo("demos/old.dem");
	LetRealSecondPass();
	WriteDemo("demos/new.dem");
	Runner.Command("sm_record setuploaded old");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record list");
	Assert.ClientMenu(admin, "Demos");
	Assert.ClientMenu(admin, "->1. new.dem (0.0 MB)");
	Assert.ClientMenu(admin, "->2. [up] old.dem (0.0 MB)");
	Assert.ClientMenu(admin, "0. Back");
}

public void Test_WithoutSmarchiveDemoListMenuTagsCompressedDemos() {
	WriteDemo("demos/old.dem.bz2");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record list");
	Assert.ClientMenu(admin, "->1. [bz2] old.dem.bz2 (0.0 MB)");
}

public void Test_UploadMenuListsOnlyDemosLeftToUpload() {
	WriteDemo("demos/old.dem");
	WriteDemo("demos/new.dem");
	Runner.Command("sm_record setuploaded old");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record upload");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(admin, menu, sizeof(menu)), "a menu is open");
	Assert.StrContains(menu, "Upload a demo to demos.tf");
	Assert.StrContains(menu, "->1. new.dem (0.0 MB)");
	Assert.False(StrContains(menu, "old.dem") != -1, "the uploaded demo is left out: %s", menu);
}

public void Test_EmptyUploadMenuSaysSoAndShowsTheSourceTVMenu() {
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record");
	Runner.SelectMenuItem(admin, "Upload a demo to demos.tf");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "No demos left to upload");
	Assert.ClientMenu(admin, "->1. Start a manual recording");
}

public void Test_DemoMenuUploadsTheDemo() {
	WriteDemo("demos/old.dem");
	RouteUploadSuccess();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record upload");
	Runner.SelectMenuItem(admin, "old.dem");
	Assert.ClientMenu(admin, "demos/old.dem");
	Assert.ClientMenu(admin, "->1. Upload");
	Assert.ClientMenu(admin, "->2. Set as uploaded");
	Runner.SelectMenuItem(admin, "Upload");
	Runner.Seconds(0.5);
	Assert.Equal(UploadRequests(), 1);
}

public void Test_DemoMenuOfAnUploadedDemoOffersSetAsNotUploaded() {
	WriteDemo("demos/old.dem");
	Runner.Command("sm_record setuploaded old");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record list");
	Runner.SelectMenuItem(admin, "old.dem");
	char menu[MENU_LENGTH];
	Runner.GetClientMenu(admin, menu, sizeof(menu));
	Assert.StrContains(menu, "[uploaded]");
	Assert.StrContains(menu, "1. Upload");
	Assert.False(StrContains(menu, "->1. Upload") != -1, "Upload is greyed out: %s", menu);
	Assert.StrContains(menu, "->2. Set as not uploaded");
	Runner.SelectMenuItem(admin, "Set as not uploaded");
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/old.dem", url, sizeof(url)), ETF2LSourceTVDemo_None);
}

public void Test_DemoMenuSaysTheUrlOfAnUploadedDemoInChat() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_compress", "0");
	RecordAndUploadMatch();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record list");
	Runner.SelectMenuItem(admin, "match-cp_badlands.dem");
	Assert.ClientReceived(admin, RunnerMessage_Chat, MATCH_DEMO ... " is already uploaded: " ... DEMO_URL);
}

public void Test_DemoMenuOfAnUploadedDemoShowsItsUrl() {
	ConnectSourceTV();
	RouteUploadSuccess();
	SetCvar("sm_etf2l_sourcetv_compress", "0");
	RecordAndUploadMatch();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record list");
	Runner.SelectMenuItem(admin, "match-cp_badlands.dem");
	Assert.ClientMenu(admin, "[uploaded " ... DEMO_URL ... "]");
}

public void Test_DemoMenuUploadsACompressedDemo() {
	WriteCompressedDemo("demos/old.dem", "bz2", new Bzip2Options());
	RouteUploadSuccess();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record upload");
	Runner.SelectMenuItem(admin, "old.dem.bz2");
	Runner.SelectMenuItem(admin, "Upload");
	Assert.True(Runner.WaitUntil(NoUploadRuns, SMARCHIVE_TIMEOUT), "the upload ends");
	Assert.Equal(UploadRequests(), 1);
	char url[256];
	Assert.Equal(ETF2LSourceTV_GetDemoState("demos/old.dem.bz2", url, sizeof(url)), ETF2LSourceTVDemo_Uploaded);
}

public void Test_DemoMenuSetsADemoAsUploadedAndBack() {
	WriteDemo("demos/old.dem");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record list");
	Runner.SelectMenuItem(admin, "old.dem");
	Runner.SelectMenuItem(admin, "Set as uploaded");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "demos/old.dem is now uploaded");
	Runner.SelectMenuItem(admin, "old.dem");
	Runner.SelectMenuItem(admin, "Set as not uploaded");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "demos/old.dem is no longer uploaded");
}

// A name of count times the character.
static void RepeatChar(int character, int count, char[] buffer, int maxlength) {
	int length = count < maxlength - 1 ? count : maxlength - 1;
	for (int i = 0; i < length; i++) {
		buffer[i] = character;
	}
	buffer[length] = '\0';
}

static void AssertMenuFitsInARadioMenu(int client, const char[] tail, const char[] which) {
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(client, menu, sizeof(menu)), "the %s menu is open", which);
	Assert.True(strlen(menu) < RADIO_MENU_BYTES, "the %s menu has %d bytes: %s", which, strlen(menu), menu);
	Assert.StrContains(menu, tail, "the %s menu ends with it", which);
}

public void Test_SourceTVMenuWithLongDemoNamesFitsInARadioMenu() {
	ConnectSourceTV();
	char ys[201];
	RepeatChar('y', 200, ys, sizeof(ys));
	char manual[256];
	FormatEx(manual, sizeof(manual), "long-%s", ys);
	SetCvar("sm_etf2l_sourcetv_manual_filename", manual);
	Runner.Command("sm_record start");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	Runner.Command("sm_record stop");
	Runner.Seconds(RECORD_CHECK_SECONDS);
	char xs[201];
	RepeatChar('x', 200, xs, sizeof(xs));
	Runner.Command("tv_record foreign-%s", xs);
	Runner.Seconds(RECORD_CHECK_SECONDS);

	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record");
	AssertMenuFitsInARadioMenu(admin, "0. Exit", "SourceTV");
	Assert.ClientMenu(admin, "foreign-xxx");
	Assert.ClientMenu(admin, "Refresh");
}

public void Test_DemoMenusWithLongDemoNamesFitInARadioMenu() {
	char zs[121];
	RepeatChar('z', 120, zs, sizeof(zs));
	for (int i = 1; i <= 9; i++) {
		char demo[PLATFORM_MAX_PATH];
		FormatEx(demo, sizeof(demo), "demos/%s-%d.dem", zs, i);
		WriteDemo(demo);
	}
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record list");
	AssertMenuFitsInARadioMenu(admin, "0. Back", "list");
	Runner.SelectMenu(admin, 1);
	AssertMenuFitsInARadioMenu(admin, "0. Back", "demo");
	Runner.ClientCommand(admin, "sm_record upload");
	AssertMenuFitsInARadioMenu(admin, "0. Back", "upload");
}

public void Test_DemoMenuBackLeadsToTheList() {
	WriteDemo("demos/old.dem");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record list");
	Runner.SelectMenuItem(admin, "old.dem");
	Runner.SelectMenu(admin, 10);
	Assert.ClientMenu(admin, "Demos");
	Assert.ClientMenu(admin, "->1. old.dem");
}
