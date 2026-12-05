/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the etf2l plugin's subcommand and menu entry and of the natives.
 */

// ------------------------------------------------------------ etf2l plugin

public void Test_Etf2lSubcommandRunsTheCommands() {
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l sourcetv status");
	Assert.StrContains(output, "Not recording");
}

public void Test_Etf2lMenuEntryOpensTheSourceTVMenuWithBack() {
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l");
	Runner.SelectMenuItem(admin, "SourceTV");
	Assert.ClientMenu(admin, "->1. Start a manual recording");
	Assert.ClientMenu(admin, "0. Back");
}

public void Test_RefreshedSourceTVMenuStillLeadsBackToTheEtf2lMenu() {
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l");
	Runner.SelectMenuItem(admin, "SourceTV");
	Runner.SelectMenuItem(admin, "Refresh");
	Runner.SelectMenu(admin, 10);
	Assert.ClientMenu(admin, "ETF2L\n", "the ETF2L menu again");
	Assert.ClientMenu(admin, "SourceTV");
}

public void Test_Etf2lListsTheSubcommand() {
	char output[4096];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l");
	Assert.StrContains(output, "sourcetv");
}

public void Test_Etf2lMenuEntryStartsAManualRecordingAndShowsIt() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l");
	Runner.SelectMenuItem(admin, "SourceTV");
	Runner.SelectMenuItem(admin, "Start a manual recording");
	Assert.Equal(RecordingKind(), ETF2LSourceTVKind_Manual);
	Assert.ClientMenu(admin, "Recording manual demo " ... MANUAL_DEMO);
	Assert.ClientMenu(admin, "->1. Stop the manual recording");
}

public void Test_WithoutTheEtf2lPluginTheCommandsKeepWorking() {
	Runner.Command("sm plugins unload etf2l");
	// SourceMod unloads it on the next frame.
	Runner.Frames(1);
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record status");
	// Every plugin under test has to run when the test ends.
	Runner.Command("sm plugins load etf2l");
	Assert.StrContains(output, "[SourceTV] Not recording");
}

public void Test_SubcommandIsRegisteredAgainWhenEtf2lIsBack() {
	Runner.Command("sm plugins unload etf2l");
	// SourceMod unloads it on the next frame.
	Runner.Frames(1);
	Runner.Command("sm plugins load etf2l");
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l sourcetv status");
	Assert.StrContains(output, "[ETF2L|SourceTV] Not recording");
}

// ---------------------------------------------------------------- natives

public void Test_GetRecordingTellsTheMatchRecording() {
	ConnectSourceTV();
	StartMatchRecording();
	g_RoundsPlayed = 4;
	Runner.Seconds(10.0);
	char path[PLATFORM_MAX_PATH];
	float seconds;
	int rounds;
	bool stopping;
	Assert.Equal(ETF2LSourceTV_GetRecording(path, sizeof(path), seconds, rounds, stopping), ETF2LSourceTVKind_Match);
	Assert.StrEqual(path, MATCH_DEMO);
	Assert.FloatEqual(seconds, 11.1, 0.1);
	Assert.Equal(rounds, 4);
	Assert.False(stopping);
}

public void Test_StartAndStopRecordingNativesReturnWhatTheyDid() {
	Assert.Equal(ETF2LSourceTV_StartRecording(), ETF2LSourceTVResult_SourceTVInactive);
	ConnectSourceTV();
	Assert.Equal(ETF2LSourceTV_StopRecording(), ETF2LSourceTVResult_NotRecording);
	Assert.Equal(ETF2LSourceTV_StartRecording(), ETF2LSourceTVResult_Done);
	Assert.Equal(ETF2LSourceTV_StartRecording(), ETF2LSourceTVResult_AlreadyRecording);
	Assert.Equal(ETF2LSourceTV_StopRecording(), ETF2LSourceTVResult_Done);
	StartMatchRecording();
	Assert.Equal(ETF2LSourceTV_StartRecording(), ETF2LSourceTVResult_MatchRecording);
	Assert.Equal(ETF2LSourceTV_StopRecording(), ETF2LSourceTVResult_MatchRecording);
}

public void Test_UploadNativeTellsTheDemoItFound() {
	WriteDemo("demos/old.dem");
	RouteUploadSuccess();
	char path[PLATFORM_MAX_PATH];
	Assert.Equal(ETF2LSourceTV_Upload("old", path, sizeof(path)), ETF2LSourceTVResult_Done);
	Assert.StrEqual(path, "demos/old.dem");
	Assert.True(ETF2LSourceTV_IsUploading(), "the upload runs");
	Assert.Equal(ETF2LSourceTV_Upload("old", path, sizeof(path)), ETF2LSourceTVResult_UploadBusy);
	Assert.Equal(ETF2LSourceTV_Upload("nope", path, sizeof(path)), ETF2LSourceTVResult_UnknownDemo);
	Assert.StrEqual(path, "");
}

public void Test_ListDemosNativeListsTheDemosNewestFirst() {
	WriteDemo("demos/older.dem");
	LetRealSecondPass();
	WriteDemo("demos/sub/newer.dem.gz");
	WriteDemo("demos/notes.txt");
	ArrayList demos = ETF2LSourceTV_ListDemos();
	Assert.Equal(demos.Length, 2, "only demos, also below subdirectories");
	ETF2LSourceTVDemo demo;
	demos.GetArray(0, demo);
	Assert.StrEqual(demo.path, "demos/sub/newer.dem.gz");
	demos.GetArray(1, demo);
	Assert.StrEqual(demo.path, "demos/older.dem");
	Assert.Equal(demo.size, strlen("HL2DEMO of demos/older.dem"));
	delete demos;
}

public void Test_GetMapChangeTellsTheWait() {
	ConnectSourceTV();
	StartMatchRecording();
	char map[64];
	int seconds;
	Assert.False(ETF2LSourceTV_GetMapChange(map, sizeof(map), seconds), "none yet");
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Seconds(3.1);
	Assert.True(ETF2LSourceTV_GetMapChange(map, sizeof(map), seconds));
	Assert.StrEqual(map, OTHER_MAP);
	Assert.Equal(seconds, 7);
}

public void Test_EndMapChangeWaitNativeWithoutAWait() {
	Assert.Equal(ETF2LSourceTV_EndMapChangeWait(true), ETF2LSourceTVResult_NoMapChange);
}
