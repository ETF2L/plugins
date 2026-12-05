/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of configs/etf2l/branding.cfg, which the plugin reads when it
 * loads, before OnTestBoot: a test writes the file and reloads the plugin
 * (LoadBranding). Its names,
 * prefix and commands next to sm_etf2l, and the mistakes it logs; sm_taken
 * is the test plugin's, registered before the etf2l plugin starts.
 */
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - tests the message stocks with literal text

#define BRANDING_OZ "\"Branding\"\n{\n\t\"short\"\t\"ozf\"\n\t\"long\"\t\"ozfortress\"\n\t\"commands\"\t\"oz  OZF\"\n}\n"

public void Test_WithoutBrandingTheNamesAreETF2L() {
	char name[ETF2L_LEAGUE_NAME_LENGTH];
	ETF2L_GetShortName(name, sizeof(name));
	Assert.StrEqual(name, "ETF2L");
	ETF2L_GetLongName(name, sizeof(name));
	Assert.StrEqual(name, "ETF2L");
}

public void Test_BrandingCommandsRunLikeSmEtf2l() {
	LoadBranding(BRANDING_OZ);
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_oz");
	Assert.ClientMenu(kaiser, "ozfortress\n->1. Beta\n");
	Runner.ClientCommand(kaiser, "sm_ozf hello there");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "[ozf|Test] hello args=1 first=[there] all=[there]");
	Runner.ClientCommand(kaiser, "sm_etf2l hello again");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "[ozf|Test] hello args=1 first=[again] all=[again]");
}

public void Test_BrandingNamesTheMenuAndThePrefix() {
	LoadBranding(BRANDING_OZ);
	char name[ETF2L_LEAGUE_NAME_LENGTH];
	ETF2L_GetShortName(name, sizeof(name));
	Assert.StrEqual(name, "ozf");
	ETF2L_GetLongName(name, sizeof(name));
	Assert.StrEqual(name, "ozfortress");
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_PrintToChat(kaiser, "hi");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "[ozf|Test] hi");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "ozfortress\n");
}

public void Test_BrandingNamesTheHelp() {
	LoadBranding(BRANDING_OZ);
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_oz");
	Assert.True(StrContains(output, "# sm_etf2l <command>") == 0, "the help keeps sm_etf2l:\n%s", output);
	Assert.StrContains(output, "# The ozfortress menu, or a subcommand of one of its plugins");
}

public void Test_NoSubcommandsNamesTheCommandAsTyped() {
	LoadBranding(BRANDING_OZ);
	RemoveEverySubcommand();
	UnloadPlugin(OTHER_PLUGIN);
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_oz");
	Assert.StrEqual(output, "[ozf] sm_oz has no subcommands for you.\n");
	LoadPlugin(OTHER_PLUGIN);
}

public void Test_BrandingPrefixChangesThePrefix() {
	LoadBranding("\"Branding\"\n{\n\t\"short\"\t\"ozf\"\n\t\"prefix\"\t\"<E{tag}>\"\n}\n");
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_PrintToChat(kaiser, "hi");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "<E|Test> hi");
}

public void Test_BrandingPrefixWithoutTagHasNoTag() {
	LoadBranding("\"Branding\"\n{\n\t\"prefix\"\t\"{highlight}>>{default}\"\n}\n");
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_PrintToChat(kaiser, "hi");
	char chat[256];
	GetLastChat(kaiser, chat, sizeof(chat));
	Assert.StrEqual(chat, "\x01\x0799CCFF>>\x01 hi");
}

public void Test_BrandingMistakesAreLoggedAndLeftOut() {
	LoadBranding("\"Branding\"\n{\n\t\"short\"\t\"\"\n\t\"comands\"\t\"x\"\n"
	             ... "\t\"commands\"\t\"o-z etf2l taken oz oz ok\"\n}\n");
	char name[ETF2L_LEAGUE_NAME_LENGTH];
	ETF2L_GetShortName(name, sizeof(name));
	Assert.StrEqual(name, "ETF2L", "an empty name keeps the built-in one");
	Assert.True(CommandExists("sm_ok"), "the usable command is registered");
	Assert.True(CommandExists("sm_oz"), "the command listed twice is registered once");
	Assert.False(CommandExists("sm_o-z"), "no command for an unusable name");
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	Assert.StrContains(log, "configs/etf2l/branding.cfg: \"short\" is empty; ETF2L holds");
	Assert.StrContains(log, "configs/etf2l/branding.cfg: there is no key \"comands\"");
	Assert.StrContains(log,
	                   "configs/etf2l/branding.cfg: \"o-z\" is no command name (a to z, 0 to 9 and _, at most 28 of them)");
	Assert.StrContains(log, "configs/etf2l/branding.cfg: \"etf2l\" is the built-in command");
	Assert.StrContains(log, "configs/etf2l/branding.cfg: \"oz\" is listed twice");
	Assert.StrContains(log, "configs/etf2l/branding.cfg: sm_taken exists already, it is not registered");
}

public void Test_WithoutThePluginTheNamesAreETF2L() {
	LoadBranding(BRANDING_OZ);
	UnloadPlugin("etf2l");
	char name[ETF2L_LEAGUE_NAME_LENGTH];
	ETF2L_GetShortName(name, sizeof(name));
	Assert.StrEqual(name, "ETF2L");
	ETF2L_GetLongName(name, sizeof(name));
	Assert.StrEqual(name, "ETF2L");
	LoadPlugin("etf2l");
}
