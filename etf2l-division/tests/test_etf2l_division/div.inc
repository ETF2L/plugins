/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of sm_div: the lines, the targets, the states and the help.
 */

// ------------------------------------------------------------------ sm_div

public void Test_DivListsEveryHumanPlayer() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	ConnectPlayer("stranger", STRANGER_ID);
	Runner.ConnectBot("Bot01");
	Runner.ClearClientMessages(kaiser);
	Runner.ClientCommand(kaiser, "sm_div");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... KAISER_LINE);
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... STRANGER_LINE);
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Any, "Bot01"), "bots are left out");
}

public void Test_DivAppendsTheTitle() {
	int mirai = ConnectPlayer("mirai", MIRAI_ID);
	Runner.ClientCommand(mirai, "sm_div");
	Assert.ClientReceived(mirai, RunnerMessage_Console, MIRAI_LINE ... " - ETF2L Donator");
}

public void Test_DivShowsTitleWithPercentSignsVerbatim() {
	int hostile = ConnectPlayer("hostile", HOSTILE_ID);
	Runner.ClientCommand(hostile, "sm_div");
	Assert.ClientReceived(hostile, RunnerMessage_Console, HOSTILE_LINE ... " - %N %t %%");
}

public void Test_DivShowsCodesOfEtf2lAndTheGameAsText() {
	RunnerHttp.RouteFile(k_EHTTPMethodGET, PLAYER_URL ... HOSTILE_ID, "fixtures/variants/codes.json");
	int hostile = ConnectPlayer(CODES_NAME, HOSTILE_ID);
	Runner.ClientCommand(hostile, "sm_div");
	Assert.ClientReceived(hostile, RunnerMessage_Console,
	                      PREFIX ... CODES_NAME ... " (" ... CODES_NAME ... "), {red}Quiet :star: Thunder, Season 24 "
	                      ... "Prem {blu}:sun: [T0] - :heart: {#FF0000}y");
}

// Team targets such as @red come from the game, which smrunner does not have.
public void Test_PlayerWithoutAdminRightsTargetsAnotherPlayer() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	ConnectPlayer("stranger", STRANGER_ID);
	Runner.ClearClientMessages(kaiser);
	Runner.ClientCommand(kaiser, "sm_div stranger");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, STRANGER_LINE);
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Any, "cannot target"));
}

public void Test_DivWithTargetShowsOnlyTheTarget() {
	ConnectPlayer("kaiser", KAISER_ID);
	ConnectPlayer("stranger", STRANGER_ID);
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), "sm_div stranger");
	Assert.StrContains(output, STRANGER_LINE);
	Assert.Equal(StrContains(output, "(kaiser)"), -1, "only the target");
}

public void Test_DivWithUserIdTargetShowsThatPlayer() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	ConnectPlayer("stranger", STRANGER_ID);
	char command[32];
	FormatEx(command, sizeof(command), "sm_div #%d", GetClientUserId(kaiser));
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), command);
	Assert.StrContains(output, KAISER_LINE);
	Assert.Equal(StrContains(output, STRANGER_LINE), -1, "only the target");
}

public void Test_DivWithQuotedNameFindsTheName() {
	ConnectPlayer("big boss", KAISER_ID);
	AssertDivOutput("sm_div \"big boss\"", "big boss (kaiser), Lumber Yard");
}

public void Test_DivWithoutMatchingTargetSaysSo() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_div nobody");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "No matching client was found.");
}

public void Test_DivDoesNotTargetBots() {
	ConnectPlayer("kaiser", KAISER_ID);
	Runner.ConnectBot("Bot01");
	AssertDivOutput("sm_div Bot01", PREFIX ... "Unable to perform this command on a bot.");
}

public void Test_DivOfPendingPlayerSaysPending() {
	RunnerHttp.RouteFile(k_EHTTPMethodGET, KAISER_URL, KAISER_FIXTURE, k_EHTTPStatusCode200OK, 100);
	int kaiser = Runner.ConnectClient("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_div");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "kaiser, pending");
}

public void Test_DivFromServerConsolePrintsPlainLines() {
	ConnectPlayer("kaiser", KAISER_ID);
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), "sm_div");
	Assert.StrContains(output, PREFIX ... KAISER_LINE ... " - Player");
	Assert.Equal(StrContains(output, "\x07"), -1, "without colors");
}

// One line per player in slot order and nothing else, whatever state each
// lookup settled in.
public void Test_DivListsOneLinePerPlayerInSlotOrder() {
	Runner.MockNative("GetClientAuthId", Mock_GetClientAuthId);
	ConnectPlayer("lan", "");
	Runner.UnhookNative("GetClientAuthId");
	ConnectPlayer("kaiser", KAISER_ID);
	ConnectPlayer("hostile", HOSTILE_ID);
	ConnectPlayer("stranger", STRANGER_ID);
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), "sm_div");
	Assert.StrEqual(output, PREFIX ... "lan, unknown\n" ... PREFIX ... KAISER_LINE ... " - Player\n" ... PREFIX
	                ... HOSTILE_LINE ... " - %N %t %%\n" ... PREFIX ... STRANGER_LINE ... "\n");
}

public void Test_DivHelpDescribesTheCommand() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_div --help");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "The ETF2L team and division of everyone or of a target");
}

public void Test_DisabledDivAnswersThatLookupsAreDisabled() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_div");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... DISABLED);
}
