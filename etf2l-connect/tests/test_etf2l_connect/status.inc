/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The SDR lines after the status output.
 */

public void Test_StatusFromServerConsoleListsSdrClientsWithAddresses() {
	int sdr = ConnectSdrClient();
	ConnectDirectClient();
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "status");
	Assert.StrContains(output, "# SDR clients: 1 (direct " ... DIRECT ... ", fake address " ... FAKE_ADDRESS
	                   ... ", SourceTV " ... SOURCETV_FAKE_ADDRESS ... ")");
	Assert.StrContains(output, "# userid name                uniqueid            connected  rtt  avg loss choke adr\n");
	char steamId[32];
	GetClientAuthId(sdr, AuthId_Steam3, steamId, sizeof(steamId));
	char connected[8];
	FormatEx(connected, sizeof(connected), "00:%02d", RoundToFloor(GetClientTime(sdr)));
	char line[256];
	FormatEx(line, sizeof(line), "# %6d %-19s %-19s %9s %4d %4d %4.1f %5.1f %s\n", GetClientUserId(sdr), "\"kaiser\"",
	         steamId, connected, 0, 0, 0.0, 0.0, SDR_IP);
	Assert.StrContains(output, line);
	Assert.False(StrContains(output, "mirai") != -1, "no direct client");
}

public void Test_StatusForClientsLeavesOutAddresses() {
	ConnectSdrClient();
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "status");
	Assert.ClientReceived(player, RunnerMessage_Console, "# SDR clients: 1 (");
	Assert.True(ConsoleLineIs(player,
	                          "# userid name                uniqueid            connected  rtt  avg loss choke"),
	            "the header without adr");
	Assert.ClientReceived(player, RunnerMessage_Console, "\"kaiser\"");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Console, "169.254.1.2"), "no client address");
}

public void Test_StatusConnectedTimeHasHours() {
	int sdr = ConnectSdrClient();
	Runner.Seconds(3725.0);
	Assert.True(IsClientConnected(sdr), "still connected");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "status");
	Assert.StrContains(output, " 1:02:0");
}

public void Test_StatusLinesForServerOnlyWithCvarOne() {
	Runner.Command("sm_etf2l_connect_sdr_status 1");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "status");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Console, "SDR clients"), "nothing for clients");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "status");
	Assert.StrContains(output, "# SDR clients: none");
}

public void Test_StatusLinesOffWithCvarZero() {
	Runner.Command("sm_etf2l_connect_sdr_status 0");
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "status");
	Assert.False(StrContains(output, "SDR clients") != -1, "no SDR lines");
}

public void Test_StatusWithoutSdrPrintsNoLines() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "status");
	Assert.StrContains(output, "hostname: test");
	Assert.False(StrContains(output, "SDR clients") != -1, "no SDR lines");
}

public void Test_StatusWithoutSourceTvPortLeavesSourceTvOut() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "status");
	Assert.StrContains(output,
	                   "# SDR clients: none (direct " ... DIRECT ... ", fake address " ... FAKE_ADDRESS ... ")");
}

public void Test_StatusWithoutGamedataHasNoSdrLines() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "status");
	Assert.False(StrContains(output, "SDR clients") != -1, "no SDR lines");
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect info");
	Assert.StrContains(output, PREFIX ... "SDR lines: unavailable, the gamedata did not resolve");
}

public void Test_StatusEndsWithTheSummaryAfterLateLoad() {
	Runner.Command("sm plugins reload " ... PLUGIN_FILE);
	Runner.Frames(LATE_LOAD_FRAMES);
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "status");
	Assert.StrContains(output, "# SDR clients: none (direct " ... DIRECT ... ", fake address " ... FAKE_ADDRESS);
}
