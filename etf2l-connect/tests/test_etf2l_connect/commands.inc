/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm_etf2l_connect and the subcommand "connect" of sm_etf2l: the help, the
 * actions and the info.
 */

public void Test_HelpListsTheActions() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect --help");
	Assert.StrContains(output, "# sm_etf2l_connect <command>");
	Assert.StrContains(output, "address     The connect commands, direct and through SDR, as !connect");
	Assert.StrContains(output, "info        Steam logon and VAC");
	Assert.StrContains(output, "sdr         Offers to reconnect through SDR, as !sdr_me");
	Assert.StrContains(output, "stv         The SourceTV connect commands through SDR and direct, as !stv");
}

public void Test_UnknownCommandIsAnsweredWithHelp() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect bogus");
	Assert.StrContains(output, "ERROR: unknown command 'bogus', expected one of: address, info, sdr, stv");
	Assert.StrContains(output, "# sm_etf2l_connect <command>");
}

public void Test_AddressActionIsWhatConnectDoes() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l_connect address");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT), "the direct command");
	Assert.True(ConsoleLineIs(player, "Through SDR: connect " ... FAKE_ADDRESS), "the SDR command");
}

public void Test_AddressFromServerConsoleTellsVacAndNothingOfSourceTv() {
	Runner.Command("tv_enable 1");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect address");
	Assert.StrContains(output, "Through SDR: connect " ... FAKE_ADDRESS ... "\n");
	Assert.StrContains(output, "steam://connect/" ... FAKE_ADDRESS);
	Assert.StrContains(output, "VAC: secured");
	Assert.False(StrContains(output, "SourceTV") != -1, "nothing of SourceTV");
}

public void Test_SdrActionIsWhatSdrMeDoes() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l_connect sdr");
	Assert.Equal(g_DialogCount, 1, "the connect dialog");
}

public void Test_StvActionIsWhatStvDoes() {
	Runner.Command("tv_enable 1");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l_connect stv");
	Assert.True(ConsoleLineIs(player, "SourceTV direct: connect " ... DIRECT ... ":27020"), "direct");
}

public void Test_InfoForAdminsInConsole() {
	int admin = ConnectAdmin();
	int player = ConnectSdrClient();
	Runner.ClientCommand(admin, "sm_etf2l_connect info");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "Steam: logged on");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "VAC: secured");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "Steam's public IP: 127.0.0.1");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "SDR server: yes, launched with -enablefakeip");
	Assert.ClientReceived(admin, RunnerMessage_Console,
	                      PREFIX ... "Fake address: " ... FAKE_ADDRESS ... ", SourceTV " ... SOURCETV_FAKE_ADDRESS);
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "Direct address: " ... DIRECT);
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "Blocking SDR connections: no");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "SDR lines: available");
	Assert.ClientReceived(admin, RunnerMessage_Console, "# SDR clients: 1 (direct " ... DIRECT);
	char line[128];
	FormatEx(line, sizeof(line), "#%7d \"kaiser\"", GetClientUserId(player));
	Assert.ClientReceived(admin, RunnerMessage_Console, line);
	Assert.ClientReceived(admin, RunnerMessage_Console, SDR_IP);
}

public void Test_InfoShowsTheCodesOfTheDirectAddressAsText() {
	Runner.Command("sm_etf2l_connect_direct_address \"{red}x:star:\"");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_connect info");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "Direct address: {red}x:star:");
}

public void Test_InfoRefusedWithoutAccess() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l_connect info");
	Assert.ClientReceived(player, RunnerMessage_Console, "You have no access to the connect info.");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Console, "Steam: logged on"), "no info");
}

public void Test_InfoOverrideReplacesTheFlag() {
	AddCommandOverride("sm_etf2l_connect_admin", Override_Command, ADMFLAG_KICK);
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_connect info");
	Assert.ClientReceived(admin, RunnerMessage_Console, "You have no access to the connect info.");
	SetUserFlagBits(admin, ADMFLAG_KICK);
	Runner.ClientCommand(admin, "sm_etf2l_connect info");
	Assert.ClientReceived(admin, RunnerMessage_Console, "Steam: logged on");
}

public void Test_ServerConsoleWithoutCommandGetsInfo() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect");
	Assert.StrContains(output, PREFIX ... "Steam: logged on");
	Assert.StrContains(output, "# SDR clients: none (direct " ... DIRECT ... ", fake address " ... FAKE_ADDRESS
	                   ... ", SourceTV " ... SOURCETV_FAKE_ADDRESS ... ")");
}

public void Test_InfoNotLoggedOnWithoutSdr() {
	RunnerSteam.SetConnected(false);
	RunnerSteam.SetPublicIP("");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect info");
	Assert.StrContains(output, PREFIX ... "Steam: not logged on");
	Assert.StrContains(output, PREFIX ... "VAC: unknown");
	Assert.StrContains(output, PREFIX ... "Steam's public IP: unknown");
	Assert.StrContains(output, PREFIX ... "SDR server: no, launched without -enablefakeip");
	Assert.StrContains(output, PREFIX ... "Fake address: none");
}

public void Test_InfoShowsPendingAndBlocking() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect info");
	Assert.StrContains(output, PREFIX ... "Fake address: pending");
	Assert.StrContains(output, PREFIX ... "Blocking SDR connections: yes");
	Assert.StrContains(output, "# SDR clients: none (direct " ... DIRECT ... ", fake address pending)");
}

public void Test_InfoSaysWhenSdrLinesDetourFails() {
	Assert.ConsoleContains("Cannot detour etf2l-connect::status: status shows no SDR lines");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect info");
	Assert.StrContains(output, PREFIX ... "SDR lines: unavailable, the gamedata did not resolve");
}

public void Test_Etf2lSubcommandRunsTheActions() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l connect address");
	Assert.True(ConsoleLineIs(player, "Through SDR: connect " ... FAKE_ADDRESS), "the SDR command");
}

public void Test_Etf2lSubcommandIsRegisteredAgainWhenEtf2lIsBack() {
	Runner.Command("sm plugins unload etf2l");
	Runner.Frames(1);
	Runner.Command("sm plugins load etf2l");
	Runner.Frames(1);
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l connect address");
	Assert.StrContains(output, "Through SDR: connect " ... FAKE_ADDRESS);
}

public void Test_Etf2lSubcommandWithoutCommandOpensConnectMenu() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l connect");
	Assert.ClientMenu(player, "Connect\n");
	Assert.ClientMenu(player, "->1. Connect commands");
}

public void Test_VersionCvarExists() {
	Assert.True(FindConVar("sm_etf2l_connect_version") != null, "the version cvar");
}

public void Test_WithoutEtf2lPluginPrefixIsConnect() {
	Runner.Command("sm plugins unload etf2l");
	Runner.Frames(1);
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.ClientReceived(player, RunnerMessage_Chat, "[Connect] Direct: connect " ... DIRECT);
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, "[ETF2L|Connect]"), "not the ETF2L prefix");
}
