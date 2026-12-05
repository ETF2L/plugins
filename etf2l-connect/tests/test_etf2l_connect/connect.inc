/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * !connect and !sdr: the connect commands, the passwords in them, the direct
 * address and the VAC state.
 */

public void Test_ConnectTellsDirectAndSdrCommandsInChat() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "Direct: connect " ... DIRECT);
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "Through SDR: connect " ... FAKE_ADDRESS);
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "VAC: secured");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "The commands are in your console to copy.");
}

public void Test_ConnectPutsBareCommandsInConsole() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT), "the direct command without prefix");
	Assert.True(ConsoleLineIs(player, "Through SDR: connect " ... FAKE_ADDRESS), "the SDR command without prefix");
	Assert.True(ConsoleLineIs(player, PREFIX ... "VAC: secured"), "the VAC line keeps its prefix");
}

public void Test_ConnectGivesSteamLinksInConsole() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "steam://connect/" ... DIRECT), "the direct link");
	Assert.True(ConsoleLineIs(player, "steam://connect/" ... FAKE_ADDRESS), "the SDR link");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Chat, "steam://"), "no links in chat");
}

public void Test_SdrCommandIsTheSameAsConnect() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT), "the direct command");
	Assert.True(ConsoleLineIs(player, "Through SDR: connect " ... FAKE_ADDRESS), "the SDR command");
}

public void Test_ConnectFromServerConsolePrintsCommandsWithoutChatHint() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_connect");
	Assert.StrContains(output, "Direct: connect " ... DIRECT ... "\n");
	Assert.StrContains(output, "Through SDR: connect " ... FAKE_ADDRESS ... "\n");
	Assert.StrContains(output, "steam://connect/" ... FAKE_ADDRESS);
	Assert.False(StrContains(output, "copy") != -1, "no hint to copy from the console");
}

public void Test_PasswordIsInCommandsAndLinks() {
	SetPassword("sv_password", "scrim");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT ... "; password \"scrim\""), "direct");
	Assert.True(ConsoleLineIs(player, "Through SDR: connect " ... FAKE_ADDRESS ... "; password \"scrim\""), "SDR");
	Assert.True(ConsoleLineIs(player, "steam://connect/" ... DIRECT ... "/scrim"), "direct link");
	Assert.True(ConsoleLineIs(player, "steam://connect/" ... FAKE_ADDRESS ... "/scrim"), "SDR link");
}

public void Test_SteamLinkPercentEncodesPassword() {
	SetPassword("sv_password", "a b/c%d~e");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "steam://connect/" ... DIRECT ... "/a%20b%2Fc%25d~e"), "encoded in the link");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT ... "; password \"a b/c%d~e\""),
	            "as it is in the command");
}

public void Test_PasswordCvarOffLeavesPasswordOut() {
	SetPassword("sv_password", "scrim");
	Runner.Command("sm_etf2l_connect_password 0");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT), "no password in the command");
	Assert.True(ConsoleLineIs(player, "steam://connect/" ... DIRECT), "no password in the link");
}

public void Test_PasswordWithQuoteIsLeftOut() {
	SetPassword("sv_password", "scr\"im");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT), "no password in the command");
	Assert.True(ConsoleLineIs(player, "steam://connect/" ... DIRECT), "no password in the link");
	Assert.ConsoleContains("sv_password holds a quote, the connect commands leave it out");
}

public void Test_PasswordTooLongForCommandIsNotCut() {
	char password[160];
	RepeatChar(password, 150, 'x');
	SetPassword("sv_password", password);
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.ClientReceived(player, RunnerMessage_Chat, "Direct: " ... COMMAND_TOO_LONG);
	Assert.True(ConsoleLineIs(player, "Direct: " ... COMMAND_TOO_LONG), "told as too long in the console");
	Assert.ConsoleContains("is longer than 157 characters and is not told");
	char link[256];
	FormatEx(link, sizeof(link), "steam://connect/" ... DIRECT ... "/%s", password);
	Assert.True(ConsoleLineIs(player, link), "the link still fits");
}

public void Test_PasswordTooLongForLinkIsNotCut() {
	char password[300];
	RepeatChar(password, 280, 'x');
	SetPassword("sv_password", password);
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.ClientReceived(player, RunnerMessage_Chat, "Direct: " ... COMMAND_TOO_LONG);
	Assert.ClientReceived(player, RunnerMessage_Console, "The password is too long for a steam link.");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Console, "steam://"), "no link");
	Assert.ConsoleContains("sv_password is longer than 254 characters");
}

public void Test_DefaultPortIsLeftOutOfDirectAddress() {
	Runner.Command("sm_etf2l_connect_direct_address " ... DIRECT ... ":27015");
	char address[64];
	Assert.True(ETF2LConnect_GetDirectAddress(address, sizeof(address)), "known");
	Assert.StrEqual(address, DIRECT);
}

public void Test_OtherPortStaysInDirectAddress() {
	Runner.Command("sm_etf2l_connect_direct_address " ... DIRECT ... ":27016");
	char address[64];
	Assert.True(ETF2LConnect_GetDirectAddress(address, sizeof(address)), "known");
	Assert.StrEqual(address, DIRECT ... ":27016");
}

public void Test_RoutableIpCvarIsDirectAddressWithHostport() {
	Runner.Command("sm_etf2l_connect_direct_address \"\"");
	Runner.Command("ip 198.51.100.4");
	Runner.Command("hostport 27016");
	char address[64];
	Assert.True(ETF2LConnect_GetDirectAddress(address, sizeof(address)), "known");
	Assert.StrEqual(address, "198.51.100.4:27016");
}

public void Test_RoutableIpCvarWithDefaultHostportIsCommandWithoutPort() {
	Runner.Command("sm_etf2l_connect_direct_address \"\"");
	Runner.Command("ip 203.0.113.7");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect address");
	Assert.StrContains(output, "Direct: connect 203.0.113.7\n");
}

public void Test_UnroutableIpCvarFallsBackToSteamPublicIp() {
	Runner.Command("sm_etf2l_connect_direct_address \"\"");
	RunnerSteam.SetPublicIP("203.0.113.7");
	static const char unroutable[][] = {"0.0.0.0", "127.0.0.1", "10.1.2.3", "192.168.1.5", "172.16.0.1",
	                                    "172.31.255.1", "100.64.0.1", "100.127.0.1", "169.254.9.9"};
	for (int i = 0; i < sizeof(unroutable); i++) {
		FindConVar("ip").SetString(unroutable[i]);
		char address[64];
		Assert.True(ETF2LConnect_GetDirectAddress(address, sizeof(address)), "known with ip %s", unroutable[i]);
		Assert.StrEqual(address, "203.0.113.7", "Steam's IP instead of %s", unroutable[i]);
	}
}

public void Test_RoutableNeighboursOfPrivateRangesAreDirectAddress() {
	Runner.Command("sm_etf2l_connect_direct_address \"\"");
	RunnerSteam.SetPublicIP("203.0.113.7");
	static const char routable[][] = {"172.15.0.1", "172.32.0.1", "100.63.0.1", "100.128.0.1"};
	for (int i = 0; i < sizeof(routable); i++) {
		FindConVar("ip").SetString(routable[i]);
		char address[64];
		Assert.True(ETF2LConnect_GetDirectAddress(address, sizeof(address)), "known with ip %s", routable[i]);
		Assert.StrEqual(address, routable[i]);
	}
}

public void Test_UnknownAddressIsSaidWithoutSdr() {
	Runner.Command("sm_etf2l_connect_direct_address \"\"");
	RunnerSteam.SetPublicIP("");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "The server's address is unknown.");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Chat, "VAC"), "nothing else");
}

public void Test_ConnectWithoutSdrGivesDirectOnly() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT), "the direct command");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, "SDR"), "nothing about SDR");
	Assert.ClientReceived(player, RunnerMessage_Chat, "VAC: secured");
}

public void Test_ConnectWhilePendingSaysSoAfterDirect() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT), "the direct command");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... PENDING);
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, "Through SDR"), "no SDR command");
}

public void Test_ConnectWhilePendingWithoutDirectSaysPendingOnce() {
	Runner.Command("sm_etf2l_connect_direct_address \"\"");
	RunnerSteam.SetPublicIP("");
	int player = ConnectDirectClient();
	Runner.ClearClientMessages(player);
	Runner.ClientCommand(player, "sm_connect");
	Assert.Equal(Runner.ClientMessageCount(player, RunnerMessage_Chat), 1, "only the pending line");
	Assert.ClientReceived(player, RunnerMessage_Chat, PENDING);
}

public void Test_VacInsecureIsSaid() {
	RunnerSteam.SetVACEnabled(false);
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "VAC: not secured");
}

public void Test_VacUnknownWhenNotLoggedOn() {
	RunnerSteam.SetConnected(false);
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "VAC: unknown, the server is not logged on to Steam");
}
