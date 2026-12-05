/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of sm_etf2l: its help, --help and --version, the subcommands of
 * other plugins with their arguments, access and replies, and subcommands
 * that read their arguments with getopt.
 */
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - tests the message stocks with literal text

// ------------------------------------------------------- sm_etf2l, help

public void Test_ServerConsoleGetsTheHelpWithEverySubcommand() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l");
	Assert.True(StrContains(output, "# sm_etf2l <command>") == 0, "the help:\n%s", output);
	Assert.StrContains(output, "# The ETF2L menu, or a subcommand of one of its plugins");
	Assert.StrContains(output, "## Commands");
	Assert.StrContains(output, "Says hello with its arguments");
	Assert.StrContains(output, "Only for admins with the config flag", "the console may run every subcommand");
	Assert.StrContains(output, "From the other plugin");
}

public void Test_HelpOptionPrintsTheSameHelp() {
	char bare[OUTPUT_LENGTH];
	Runner.CommandOutput(bare, sizeof(bare), "sm_etf2l");
	char help[OUTPUT_LENGTH];
	Runner.CommandOutput(help, sizeof(help), "sm_etf2l --help");
	Assert.StrEqual(help, bare);
}

public void Test_HelpListsSubcommandsSortedByName() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --help");
	static const char names[][] = {"   greet ", "   hello ", "   leave ", "   other ", "   secret "};
	for (int i = 1; i < sizeof(names); i++) {
		int before = StrContains(output, names[i - 1]);
		int after = StrContains(output, names[i]);
		Assert.True(before != -1 && before < after, "%s before %s:\n%s", names[i - 1], names[i], output);
	}
}

public void Test_VersionOptionPrintsThePluginsVersion() {
	char output[64];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --version");
	Assert.StrEqual(output, "sm_etf2l " ... ETF2L_VERSION ... "\n");
}

public void Test_VersionCvarHasThePluginsVersion() {
	char version[32];
	FindConVar("sm_etf2l_version").GetString(version, sizeof(version));
	Assert.StrEqual(version, ETF2L_VERSION);
}

public void Test_NativesAnswerPluginsStartedBeforeIt() {
	AssertEvent("early level=1 color=9EC34F prefix={etf2l}[ETF2L|Test]{default} next=Next unregistered=0");
}

public void Test_UnknownSubcommandIsToldWithTheHelp() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l nothing");
	Assert.StrContains(output, "ERROR: unknown command 'nothing', expected one of: greet, hello, leave, other, secret");
	Assert.StrContains(output, "## Commands");
}

public void Test_UnknownOptionIsToldWithTheHelp() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --bogus");
	Assert.StrContains(output, "ERROR: Unknown option: bogus");
	Assert.StrContains(output, "## Commands");
}

// ---------------------------------------------------------- subcommands

public void Test_SubcommandGetsItsArguments() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l hello one \"two words\" three");
	Assert.StrEqual(output, PREFIX ... "hello args=3 first=[one] all=[one \"two words\" three]\n");
}

public void Test_SubcommandWithoutArgumentsGetsNone() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l hello");
	Assert.StrEqual(output, PREFIX ... "hello args=0 first=[] all=[]\n");
}

public void Test_SubcommandNameIsCaseInsensitive() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l HeLLo x");
	Assert.StrContains(output, "hello args=1 first=[x] all=[x]");
}

public void Test_FirstWordSplitAtAColonNamesNoSubcommand() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l hello:x");
	Assert.StrContains(output, "ERROR: ");
	Assert.StrContains(output, "## Commands");
	Assert.True(StrContains(output, "hello args=") == -1, "hello did not run:\n%s", output);
}

public void Test_SubcommandOfAnotherPluginRuns() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l other");
	Assert.StrContains(output, "etf2l-test-other: other ran");
}

public void Test_ServerConsoleMayRunEverySubcommand() {
	Runner.Command("sm_etf2l secret");
	AssertEvent("secret client=0");
}

public void Test_PlayerRunsSubcommandInTheConsole() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l hello a b");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "hello args=2 first=[a] all=[a b]");
	Assert.Equal(Runner.ClientMessageCount(kaiser, RunnerMessage_Chat), 0, "nothing in chat");
}

public void Test_SubcommandTypedInChatAnswersInChat() {
	int kaiser = Runner.ConnectClient("kaiser");
	ChatCommand(kaiser, "sm_etf2l hello from chat");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "hello args=2 first=[from] all=[from chat]");
}

public void Test_ErrorTypedInChatGoesToChatAndTheHelpToTheConsole() {
	int kaiser = Runner.ConnectClient("kaiser");
	ChatCommand(kaiser, "sm_etf2l nothing");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "ERROR: unknown command 'nothing'");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "## Commands");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Chat, "## Commands"), "no help in chat");
}

public void Test_PlayerWithoutAccessIsRefusedTheSubcommand() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l secret");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "[ETF2L] You do not have access to this subcommand.");
	AssertNoEvent("secret client=");
}

public void Test_AdminWithTheFlagRunsTheSubcommand() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_CONFIG);
	Runner.ClientCommand(kaiser, "sm_etf2l secret");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "the secret subcommand ran");
}

public void Test_HelpOfAPlayerLeavesOutSubcommandsWithoutAccess() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l --help");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "Says hello with its arguments");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "Only for admins"), "secret is not listed");
}

public void Test_HelpOfAnAdminListsTheirSubcommands() {
	int kaiser = Runner.ConnectClient("kaiser");
	SetUserFlagBits(kaiser, ADMFLAG_CONFIG);
	Runner.ClientCommand(kaiser, "sm_etf2l nothing");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "Only for admins with the config flag");
}

public void Test_SubcommandOverrideOpensItToEveryone() {
	AddCommandOverride("sm_etf2l_secret", Override_Command, 0);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l secret");
	AssertEvent("secret client=1");
}

public void Test_SubcommandOverrideRestrictsIt() {
	AddCommandOverride("sm_etf2l_hello", Override_Command, ADMFLAG_ROOT);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l hello");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "You do not have access to this subcommand.");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Any, "hello args="), "hello did not run");
}

// --------------------------------------------------------------- getopt

public void Test_GetoptSubcommandParsesItsOwnSpec() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l GREET -l --times 2 ann bob");
	Assert.StrContains(output, "greet times=2 names=[ANN,BOB]");
}

public void Test_GetoptSubcommandHasTheDefaultsOfItsSpec() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l greet carol");
	Assert.StrContains(output, "greet times=1 names=[carol]");
}

public void Test_GetoptSubcommandHelpIsNamedAfterIt() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l greet --help");
	Assert.True(StrContains(output, "# sm_etf2l greet [options] names...") == 0, "the help:\n%s", output);
	Assert.StrContains(output, "--times, -t <>");
	Assert.True(StrContains(output, "greet times=") == -1, "greet did not run:\n%s", output);
}

public void Test_GetoptSubcommandErrorsAreNamedAfterIt() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l greet -t 9 zed");
	Assert.StrContains(output, "ERROR: option '--times': 9 is larger than the maximum of 3");
	Assert.StrContains(output, "# sm_etf2l greet [options] names...");
	Assert.True(StrContains(output, "greet times=") == -1, "greet did not run:\n%s", output);
}

public void Test_GetoptSubcommandTellsAMissingArgument() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l greet");
	Assert.StrContains(output, "ERROR: missing required argument <names>");
}
