/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * !stv: the SourceTV connect commands.
 */

public void Test_StvTellsSdrAndDirectCommands() {
	Runner.Command("tv_enable 1");
	SetPassword("tv_password", "tvpass");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.True(ConsoleLineIs(player,
	                          "SourceTV through SDR: connect " ... SOURCETV_FAKE_ADDRESS ... "; password \"tvpass\""),
	            "through SDR");
	Assert.True(ConsoleLineIs(player, "SourceTV direct: connect " ... DIRECT ... ":27020; password \"tvpass\""),
	            "direct, with tv_port");
	Assert.ClientReceived(player, RunnerMessage_Chat,
	                      PREFIX ... "SourceTV through SDR: connect " ... SOURCETV_FAKE_ADDRESS);
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "SourceTV direct: connect " ... DIRECT ... ":27020");
	Assert.ClientReceived(player, RunnerMessage_Chat, "The commands are in your console to copy.");
}

public void Test_StvUsesSourceTvPasswordNotServerPassword() {
	Runner.Command("tv_enable 1");
	SetPassword("sv_password", "scrim");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.True(ConsoleLineIs(player, "SourceTV direct: connect " ... DIRECT ... ":27020"), "no password");
}

public void Test_StvDirectPortIsAlwaysWrittenOut() {
	Runner.Command("tv_enable 1");
	Runner.Command("tv_port 27015");
	Runner.Command("sm_etf2l_connect_direct_address " ... DIRECT ... ":27016");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.True(ConsoleLineIs(player, "SourceTV direct: connect " ... DIRECT ... ":27015"), "the host with tv_port");
}

public void Test_StvWithoutSourceTvPortGivesDirectOnly() {
	Runner.Command("tv_enable 1");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.True(ConsoleLineIs(player, "SourceTV direct: connect " ... DIRECT ... ":27020"), "direct");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, "through SDR"), "no SDR command");
}

public void Test_StvWithoutSdrGivesDirectOnly() {
	Runner.Command("tv_enable 1");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.True(ConsoleLineIs(player, "SourceTV direct: connect " ... DIRECT ... ":27020"), "direct");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, "through SDR"), "no SDR command");
}

public void Test_StvWhilePendingSaysSoBeforeDirect() {
	Runner.Command("tv_enable 1");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.ClientReceived(player, RunnerMessage_Chat, PENDING);
	Assert.True(ConsoleLineIs(player, "SourceTV direct: connect " ... DIRECT ... ":27020"), "direct");
}

public void Test_StvUnknownWithoutAnyAddressWithoutSdr() {
	Runner.Command("tv_enable 1");
	Runner.Command("sm_etf2l_connect_direct_address \"\"");
	RunnerSteam.SetPublicIP("");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "The server's SourceTV address is unknown.");
}

public void Test_StvOffIsSaidInChatAndConsole() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "SourceTV is not running on this server.");
	Assert.ClientReceived(player, RunnerMessage_Console, PREFIX ... "SourceTV is not running on this server.");
}

public void Test_StvDisabledByCvar() {
	Runner.Command("tv_enable 1");
	Runner.Command("sm_etf2l_connect_stv 0");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.ClientReceived(player, RunnerMessage_Console, "The SourceTV connect commands are disabled on this server.");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, "connect " ... DIRECT), "no command");
}
