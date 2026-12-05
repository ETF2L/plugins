/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of sm_divdetail: the profile in the MOTD window or the console, and
 * why a player has none.
 */

// ------------------------------------------------------------ sm_divdetail

public void Test_DivdetailOpensTheProfileInTheMotd() {
	RecordMotd();
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(watcher, "sm_divdetail kaiser");
	Assert.Equal(g_MotdCount, 1);
	Assert.StrEqual(g_MotdUrl, PROFILE_URL_OF_KAISER);
	Assert.StrEqual(g_MotdTitle, "ETF2L profile");
	Assert.StrEqual(g_MotdType, "2", "a URL");
}

public void Test_DivdetailFromServerConsolePrintsTheUrl() {
	ConnectPlayer("kaiser", KAISER_ID);
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), "sm_divdetail kaiser");
	Assert.StrEqual(output, PROFILE_URL_OF_KAISER ... "\n");
}

public void Test_DivdetailOfUnregisteredPlayerSaysThereIsNoAccount() {
	int stranger = ConnectPlayer("stranger", STRANGER_ID);
	Runner.ClientCommand(stranger, "sm_divdetail stranger");
	Assert.ClientReceived(stranger, RunnerMessage_Console, "ETF2L knows no account for stranger.");
}

public void Test_DivdetailShowsTheCodesOfTheTargetsNameAsText() {
	int stranger = ConnectPlayer(CODES_NAME, STRANGER_ID);
	Runner.ClientCommand(stranger, "sm_divdetail #%d", GetClientUserId(stranger));
	Assert.ClientReceived(stranger, RunnerMessage_Console, "ETF2L knows no account for " ... CODES_NAME ... ".");
}

public void Test_DivdetailOfPendingPlayerSaysTheLookupIsRunning() {
	RunnerHttp.RouteFile(k_EHTTPMethodGET, KAISER_URL, KAISER_FIXTURE, k_EHTTPStatusCode200OK, 100);
	int kaiser = Runner.ConnectClient("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_divdetail kaiser");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The ETF2L lookup of kaiser is still running.");
}

public void Test_DivdetailOfUnknownPlayerSaysTheDataCouldNotBeFetched() {
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, KAISER_URL, RunnerHttpFailure_Io);
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_divdetail kaiser");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The ETF2L data of kaiser could not be fetched.");
}

public void Test_DivdetailOfPlayerWithoutSteamIdSaysTheDataCouldNotBeFetched() {
	Runner.MockNative("GetClientAuthId", Mock_GetClientAuthId);
	ConnectPlayer("lan", "");
	AssertDivOutput("sm_divdetail lan", PREFIX ... "The ETF2L data of lan could not be fetched.");
}

public void Test_DivdetailWithoutTargetAnswersWithTheHelp() {
	RecordMotd();
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_divdetail");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "ERROR: missing required argument <target>");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "# sm_divdetail target");
	Assert.Equal(g_MotdCount, 0);
}

public void Test_DivdetailHelpDescribesTheCommand() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_divdetail --help");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "Opens a player's ETF2L profile");
}

public void Test_DivdetailWithoutMatchingTargetSaysSo() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_divdetail nobody");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "No matching client was found.");
}

public void Test_DivdetailOfSeveralMatchesSaysSo() {
	RecordMotd();
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	ConnectPlayer("kaiserin", MIRAI_ID);
	Runner.ClientCommand(kaiser, "sm_divdetail kais");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "More than one client matched");
	Assert.Equal(g_MotdCount, 0);
}

public void Test_DisabledDivdetailAnswersThatLookupsAreDisabled() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_divdetail kaiser");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, DISABLED);
}
