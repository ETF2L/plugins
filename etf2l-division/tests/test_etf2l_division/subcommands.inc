/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the subcommands of sm_etf2l and of the plugin without the etf2l
 * plugin.
 */

// ---------------------------------------------------- subcommands of sm_etf2l

public void Test_Etf2lDivListsPlayers() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_etf2l div");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... KAISER_LINE);
}

public void Test_Etf2lDivTakesATarget() {
	ConnectPlayer("kaiser", KAISER_ID);
	ConnectPlayer("stranger", STRANGER_ID);
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), "sm_etf2l div stranger");
	Assert.StrContains(output, STRANGER_LINE);
	Assert.Equal(StrContains(output, "(kaiser)"), -1, "only the target");
}

public void Test_Etf2lDivdetailOpensTheProfile() {
	RecordMotd();
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_etf2l divdetail kaiser");
	Assert.StrEqual(g_MotdUrl, PROFILE_URL_OF_KAISER);
}

public void Test_Etf2lDivdetailWithoutTargetAnswersWithTheHelp() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_etf2l divdetail");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "ERROR: missing required argument <target>");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "# sm_etf2l divdetail target");
}

public void Test_Etf2lHelpListsTheSubcommands() {
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), "sm_etf2l --help");
	Assert.StrContains(output, "div           The ETF2L team and division of everyone or of a target");
	Assert.StrContains(output, "divdetail     Opens a player's ETF2L profile");
}

public void Test_SubcommandsComeBackAfterEtf2lIsReloaded() {
	Runner.Command("sm plugins reload etf2l");
	Runner.Frames(1);
	ConnectPlayer("kaiser", KAISER_ID);
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), "sm_etf2l div kaiser");
	Assert.StrContains(output, KAISER_LINE);
}

public void Test_WithoutEtf2lMessagesStartWithTheTag() {
	UnloadPlugin("etf2l");
	ConnectPlayer("kaiser", KAISER_ID);
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), "sm_div");
	Runner.Command("sm plugins load etf2l");
	Assert.StrContains(output, "[Division] " ... KAISER_LINE);
	Assert.Equal(StrContains(output, "[ETF2L"), -1);
}
