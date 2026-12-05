/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the registrations: the rules of names and ids, owners, replacing
 * and removing them, and their end with their plugin or a reload.
 */
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - tests the message stocks with literal text

// -------------------------------------------------------- registrations

public void Test_TooLongNameIsRefused() {
	Runner.ExpectError("is no subcommand name (a lower case letter");
	Runner.Command("test_register long");
	AssertNoEvent("unreached long");
}

public void Test_NameOf31CharactersIsAccepted() {
	Runner.Command("test_register longest");
	AssertEvent("unreached longest");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --help");
	Assert.StrContains(output, "abcdefghijklmnopqrstuvwxyz01234");
}

public void Test_TooLongNameRemovesNothing() {
	Runner.Command("test_register longest");
	Assert.False(ETF2L_UnregisterCommand("abcdefghijklmnopqrstuvwxyz012345"), "a name one character longer");
	ETF2L_AddMenuEntry("abcdefghijklmnopqrstuvwxyz01234", "Longest", Menu_OnSelect);
	Assert.False(ETF2L_RemoveMenuEntry("abcdefghijklmnopqrstuvwxyz012345"), "an id one character longer");
	Assert.True(ETF2L_UnregisterCommand("abcdefghijklmnopqrstuvwxyz01234"), "the subcommand stayed");
	Assert.True(ETF2L_RemoveMenuEntry("abcdefghijklmnopqrstuvwxyz01234"), "the entry stayed");
}

public void Test_UpperCaseNameIsRefused() {
	Runner.ExpectError("\"Hello\" is no subcommand name");
	Runner.Command("test_register upper");
	AssertNoEvent("unreached upper");
}

public void Test_NameWithDigitsDashAndUnderscoreIsAccepted() {
	Runner.Command("test_register symbols");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l a-b_c9 x");
	Assert.StrContains(output, "hello args=1 first=[x]");
}

public void Test_NameStartingWithMenuIsRefused() {
	Runner.ExpectError("\"menu_maps\" is no subcommand name (names starting with \"menu_\"");
	Runner.Command("test_register reserved");
	AssertNoEvent("unreached reserved");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --help");
	Assert.True(StrContains(output, "menu_maps") == -1, "not registered:\n%s", output);
}

public void Test_SubcommandWithoutCallbackIsRefused() {
	Runner.ExpectError("The subcommand \"nocallback\" needs a callback");
	Runner.Command("test_register nocallback");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --help");
	Assert.True(StrContains(output, "nocallback") == -1, "not registered:\n%s", output);
}

public void Test_TooLongMenuEntryIdIsRefused() {
	Runner.ExpectError("is no menu entry id");
	Runner.Command("test_register longid");
	AssertNoEvent("unreached longid");
}

public void Test_MenuEntryIdStartingWithADigitIsRefused() {
	Runner.ExpectError("\"9lives\" is no menu entry id");
	Runner.Command("test_register badid");
	AssertNoEvent("unreached badid");
}

public void Test_MenuEntryWithoutSelectCallbackIsRefused() {
	Runner.ExpectError("The menu entry \"noselect\" needs a select callback");
	Runner.Command("test_register noselect");
	AssertNoEvent("unreached noselect");
}

public void Test_RegisteringOwnNameAgainReplacesIt() {
	Runner.Command("test_register replace");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --help");
	Assert.StrContains(output, "Replaced hello");
	Assert.True(StrContains(output, "Says hello with its arguments") == -1, "the old one is gone:\n%s", output);
}

public void Test_AnotherPluginCannotTakeASubcommand() {
	Runner.ExpectError("The subcommand \"hello\" is already registered by test_etf2l.smx");
	Runner.Command("other_take command");
	Assert.ConsoleNotContains("etf2l-test-other: took it");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l hello");
	Assert.StrContains(output, PREFIX ... "hello args=0", "it stays its owner's");
}

public void Test_AnotherPluginCannotTakeAMenuEntry() {
	Runner.ExpectError("The menu entry \"alpha\" was already added by test_etf2l.smx");
	Runner.Command("other_take menu");
	Assert.ConsoleNotContains("etf2l-test-other: took it");
}

public void Test_AnotherPluginCannotRemoveASubcommand() {
	Runner.Command("other_remove command");
	Assert.ConsoleContains("etf2l-test-other: removed=0");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l hello");
	Assert.StrContains(output, "hello args=0");
}

public void Test_AnotherPluginCannotRemoveAMenuEntry() {
	Runner.Command("other_remove menu");
	Assert.ConsoleContains("etf2l-test-other: removed=0");
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "Alpha for kaiser");
}

public void Test_OwnerUnregistersItsSubcommand() {
	Assert.True(ETF2L_UnregisterCommand("hello"), "removed");
	Assert.False(ETF2L_UnregisterCommand("hello"), "gone already");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l hello");
	Assert.StrContains(output, "ERROR: unknown command 'hello'");
}

public void Test_OwnerRemovesItsMenuEntry() {
	Assert.True(ETF2L_RemoveMenuEntry("beta"), "removed");
	Assert.False(ETF2L_RemoveMenuEntry("beta"), "gone already");
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "ETF2L\n->1. Other\n");
}

public void Test_SubcommandCanUnregisterItselfWhileItRuns() {
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l leave");
	Assert.StrContains(output, "leave removed=1");
	Runner.Frames(1);
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l leave");
	Assert.StrContains(output, "ERROR: unknown command 'leave'");
}

public void Test_RegistrationsEndWithTheirPlugin() {
	UnloadPlugin(OTHER_PLUGIN);
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --help");
	Assert.True(StrContains(output, "other") == -1, "the subcommand is gone:\n%s", output);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "ETF2L\n->1. Beta\n->2. Alpha for kaiser\n", "the entry is gone");
	LoadPlugin(OTHER_PLUGIN);
}

public void Test_RegistrationsOfAFailedPluginAreNeitherListedNorRun() {
	Runner.ExpectError("failed on purpose");
	Runner.Command("other_fail");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --help");
	Assert.True(StrContains(output, "other") == -1, "the subcommand is not listed:\n%s", output);
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l other");
	Assert.True(StrContains(output, "other ran") == -1, "the subcommand does not run:\n%s", output);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "ETF2L\n->1. Beta\n->2. Alpha for kaiser\n", "the entry is not listed");
}

public void Test_PluginLoadedAgainRegistersAgain() {
	UnloadPlugin(OTHER_PLUGIN);
	LoadPlugin(OTHER_PLUGIN);
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l other");
	Assert.StrContains(output, "etf2l-test-other: other ran");
}

public void Test_PluginThatRequiresEtf2lStopsWhileItIsUnloaded() {
	LoadPlugin(REQUIRED_PLUGIN);
	UnloadPlugin("etf2l");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm plugins list");
	Assert.StrContains(output, "etf2l-test-required.smx (ETF2L test, required plugin): Depends on plugin: etf2l.smx");
	LoadPlugin("etf2l");
}

public void Test_PluginThatRequiresEtf2lRegistersAgainWhenItIsBack() {
	LoadPlugin(REQUIRED_PLUGIN);
	UnloadPlugin("etf2l");
	LoadPlugin("etf2l");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l required");
	Assert.StrContains(output, "etf2l-test-required: required ran");
}

public void Test_ReloadForgetsRegistrationsAndPluginsRegisterAgain() {
	ETF2L_RegisterCommand("extra", Subcommand_Hello, "Registered only once");
	Runner.Command("sm plugins reload etf2l");
	Runner.Frames(1);
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l --help");
	Assert.True(StrContains(output, "Registered only once") == -1, "forgotten:\n%s", output);
	Assert.StrContains(output, "Says hello with its arguments", "this plugin registered again");
	Assert.StrContains(output, "From the other plugin", "the other plugin registered again");
}

public void Test_RegistrationsSurviveAMapChange() {
	Runner.ChangeMap("cp_process_final");
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l hello");
	Assert.StrContains(output, "hello args=0");
}
