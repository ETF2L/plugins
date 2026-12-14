/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm_etf2l_connect_direct_show: the direct address in !connect, !stv, the
 * status summary and the refusal message for players, admins and the server
 * console, its info line and the warning on a server without SDR that never
 * shows it.
 */

#define NOTHING_PUBLIC_WARNING "sm_etf2l_connect_direct_show is 0 on a server launched without -enablefakeip"

public void Test_DirectShowNeverHidesDirectFromPlayers() {
	Runner.Command("sm_etf2l_connect_direct_show 0");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Through SDR: connect " ... FAKE_ADDRESS), "the SDR command");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, DIRECT), "no direct command or link");
}

public void Test_DirectShowNeverStillShowsAdmins() {
	Runner.Command("sm_etf2l_connect_direct_show 0");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_connect");
	Assert.True(ConsoleLineIs(admin, "Direct: connect " ... DIRECT), "the direct command");
	Assert.True(ConsoleLineIs(admin, "steam://connect/" ... DIRECT), "the direct link");
}

public void Test_DirectShowNeverStillShowsServerConsole() {
	Runner.Command("sm_etf2l_connect_direct_show 0");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_connect");
	Assert.StrContains(output, "Direct: connect " ... DIRECT ... "\n");
}

public void Test_DirectShowNeverHidesStvDirectFromPlayers() {
	Runner.Command("tv_enable 1");
	Runner.Command("sm_etf2l_connect_direct_show 0");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.True(ConsoleLineIs(player, "SourceTV through SDR: connect " ... SOURCETV_FAKE_ADDRESS), "through SDR");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, DIRECT), "no direct command");
}

public void Test_DirectShowOnlyOffSdrHidesDirectOnSdrServer() {
	Runner.Command("sm_etf2l_connect_direct_show 2");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Through SDR: connect " ... FAKE_ADDRESS), "the SDR command");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, DIRECT), "no direct command or link");
}

public void Test_DirectShowOnlyOffSdrShowsDirectWithoutSdr() {
	Runner.Command("sm_etf2l_connect_direct_show 2");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT), "the direct command");
}

public void Test_DirectShowNeverHidesDirectFromStatusSummary() {
	Runner.Command("sm_etf2l_connect_direct_show 0");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "status");
	Assert.ClientReceived(player, RunnerMessage_Console, "# SDR clients: none (fake address " ... FAKE_ADDRESS);
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, DIRECT), "no direct address");
}

public void Test_DirectShowNeverKeepsDirectInStatusSummaryForAdmins() {
	Runner.Command("sm_etf2l_connect_direct_show 0");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "status");
	Assert.ClientReceived(admin, RunnerMessage_Console, "# SDR clients: none (direct " ... DIRECT ... ", fake address");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "status");
	Assert.StrContains(output, "# SDR clients: none (direct " ... DIRECT ... ", fake address");
}

public void Test_DirectShowNeverPutsFallbackInRefusalMessage() {
	Runner.Command("sm_etf2l_connect_direct_show 0");
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Runner.Command("sm_etf2l_connect_sdr_block_message \"No SDR, use {direct}\"");
	Assert.Equal(ConnectSdrClient(), 0, "refused");
	char reason[256];
	Runner.GetRejectReason(reason, sizeof(reason));
	Assert.StrEqual(reason, "No SDR, use the server's address");
}

public void Test_DirectShowNeverSaysUnknownWithoutSdr() {
	Runner.Command("tv_enable 1");
	Runner.Command("sm_etf2l_connect_direct_show 0");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Runner.ClientCommand(player, "sm_stv");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "The server's address is unknown.");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "The server's SourceTV address is unknown.");
}

public void Test_DirectShowNeverWarnsOnceWithoutSdr() {
	Runner.Command("sm_etf2l_connect_direct_show 0");
	Assert.ConsoleContains(NOTHING_PUBLIC_WARNING);
	Runner.ClearConsole();
	Runner.Command("sm_etf2l_connect_direct_show 1");
	Runner.Command("sm_etf2l_connect_direct_show 0");
	Assert.ConsoleNotContains(NOTHING_PUBLIC_WARNING, "only once per plugin load");
}

public void Test_DirectShowNeverWarnsAgainAfterReloadWithoutSdr() {
	Runner.Command("sm_etf2l_connect_direct_show 0");
	// The reload runs the plugin's config again.
	File file = OpenFile("cfg/sourcemod/etf2l-connect.cfg", "a");
	file.WriteLine("sm_etf2l_connect_direct_show 0");
	delete file;
	Runner.ClearConsole();
	Runner.Command("sm plugins reload " ... PLUGIN_FILE);
	Runner.Frames(LATE_LOAD_FRAMES);
	Assert.ConsoleContains(NOTHING_PUBLIC_WARNING);
}

public void Test_DirectShowNeverDoesNotWarnOnSdrServer() {
	Runner.Command("sm_etf2l_connect_direct_show 0");
	Assert.ConsoleNotContains(NOTHING_PUBLIC_WARNING);
}

public void Test_InfoShowsWhetherDirectIsPublic() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect info");
	Assert.StrContains(output, PREFIX ... "Direct address public: yes");
	Runner.Command("sm_etf2l_connect_direct_show 0");
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect info");
	Assert.StrContains(output, PREFIX ... "Direct address public: no");
	Runner.Command("sm_etf2l_connect_direct_show 2");
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect info");
	Assert.StrContains(output, PREFIX ... "Direct address public: only without SDR (now: no)");
}

public void Test_InfoShowsDirectPublicOnlyOffSdrWithoutSdr() {
	Runner.Command("sm_etf2l_connect_direct_show 2");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect info");
	Assert.StrContains(output, PREFIX ... "Direct address public: only without SDR (now: yes)");
}
