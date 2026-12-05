/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests with and without the etf2l plugin: its subcommand, its help and
 * its menu.
 */

// ------------------------------------------------------------ etf2l plugin

public void Test_Etf2lSubcommandRunsTheCommand() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l config status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "The ETF2L configs are current");
}

public void Test_Etf2lHelpListsTheConfigSubcommand() {
	Runner.Command("sm_etf2l");
	Assert.ConsoleContains("## Commands");
	Assert.ConsoleContains("  config ");
}

public void Test_Etf2lConfigHelpIsNamedAfterTheSubcommand() {
	Runner.Command("sm_etf2l config --help");
	Assert.ConsoleContains("# sm_etf2l config <command>");
	Assert.ConsoleContains("## Commands");
	static const char actions[][] = {"changelog", "check", "load", "status", "update"};
	for (int i = 0; i < sizeof(actions); i++) {
		char line[32];
		FormatEx(line, sizeof(line), "   %s ", actions[i]);
		Assert.ConsoleContains(line, "lists the action %s", actions[i]);
	}
}

public void Test_Etf2lSubcommandIsRegisteredAgainWhenTheEtf2lPluginIsBack() {
	Settle();
	Runner.Command("sm plugins unload etf2l");
	Runner.Frames(1);
	Assert.True(FindPluginByFile("etf2l.smx") == null, "the etf2l plugin is gone");
	Runner.Command("sm plugins load etf2l");
	Runner.Frames(2);
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l config status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "The ETF2L configs are current");
}

public void Test_Etf2lMenuEntryOpensThePanelWhoseZeroGoesBack() {
	Settle();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Configs");
	Assert.ClientMenu(kaiser, "ETF2L - Configs");
	Assert.ClientMenu(kaiser, "0. Back");
	Runner.SelectMenu(kaiser, 10);
	Assert.ClientMenu(kaiser, "Configs", "the ETF2L menu again");
	Assert.False(HasMenu(kaiser, "Check for updates"), "not the configs panel");
}

public void Test_WithoutTheEtf2lPluginMessagesStartWithConfigs() {
	Settle();
	Runner.Command("sm plugins unload etf2l");
	int kaiser = Runner.ConnectClient("kaiser");
	Command(kaiser, "sm_etf2l_configs status");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "[Configs] The ETF2L configs are current");
}
