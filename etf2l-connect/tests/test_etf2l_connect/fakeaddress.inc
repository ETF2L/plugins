/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The fake address: its polling, the forward, the read-only cvar, the
 * globals found by their displacements and the unresolved gamedata.
 */

public void Test_PendingAddressIsPolledUntilAllocated() {
	Assert.Equal(g_AllocatedCount, 0, "nothing allocated yet");
	g_FakeIp = FAKE_IP;
	Runner.Seconds(1.5);
	Assert.Equal(g_AllocatedCount, 1, "allocated once");
	Assert.StrEqual(g_AllocatedAddress, FAKE_ADDRESS);
	Assert.StrEqual(g_AllocatedSourceTvAddress, SOURCETV_FAKE_ADDRESS);
	char address[64];
	FindConVar("sm_etf2l_connect_sdr_address").GetString(address, sizeof(address));
	Assert.StrEqual(address, FAKE_ADDRESS, "published in the cvar");
	Assert.ConsoleContains("Fake address " ... FAKE_ADDRESS ... ", SourceTV " ... SOURCETV_FAKE_ADDRESS);
}

public void Test_FakeAddressForwardFiresAtStart() {
	Assert.Equal(g_AllocatedCount, 1, "once");
	Assert.StrEqual(g_AllocatedAddress, FAKE_ADDRESS);
	Assert.StrEqual(g_AllocatedSourceTvAddress, SOURCETV_FAKE_ADDRESS);
}

public void Test_FakeAddressByDisplacementIsRead() {
	Assert.Equal(g_AllocatedCount, 1, "once");
	Assert.StrEqual(g_AllocatedAddress, FAKE_ADDRESS);
	Assert.StrEqual(g_AllocatedSourceTvAddress, SOURCETV_FAKE_ADDRESS);
}

public void Test_FakeAddressForwardWithoutSourceTvPortHasEmptySourceTv() {
	Assert.StrEqual(g_AllocatedAddress, FAKE_ADDRESS);
	Assert.StrEqual(g_AllocatedSourceTvAddress, "");
	Assert.ConsoleContains("Fake address " ... FAKE_ADDRESS ... ", SourceTV none");
}

public void Test_FakeAddressForwardFiresAgainOnLateLoad() {
	Runner.Command("sm plugins reload " ... PLUGIN_FILE);
	Runner.Frames(LATE_LOAD_FRAMES);
	Assert.Equal(g_AllocatedCount, 2, "again for the late load");
}

public void Test_FakeAddressChangeIsReadAtMapStart() {
	g_FakeIp = (169 << 24) | (254 << 16) | (7 << 8) | 8;
	Runner.ChangeMap("cp_process_final");
	Assert.Equal(g_AllocatedCount, 2, "the changed address is forwarded");
	Assert.StrEqual(g_AllocatedAddress, "169.254.7.8:41888");
}

public void Test_SameFakeAddressIsNotForwardedAgain() {
	Runner.ChangeMap("cp_process_final");
	Assert.Equal(g_AllocatedCount, 1, "not again");
}

public void Test_SdrAddressCvarIsReadOnly() {
	Runner.Command("sm_etf2l_connect_sdr_address 1.2.3.4:5");
	char address[64];
	FindConVar("sm_etf2l_connect_sdr_address").GetString(address, sizeof(address));
	Assert.StrEqual(address, FAKE_ADDRESS, "put back");
}

public void Test_WithoutGamedataPluginRunsWithoutFakeAddress() {
	Assert.ConsoleContains("Cannot find etf2l-connect::g_nFakeIP or etf2l-connect::g_arFakePorts");
	Assert.ConsoleContains("Cannot find etf2l-connect::status in the server's binaries");
	Assert.True(ETF2LConnect_IsServerSdr(), "still an SDR server");
	char address[64];
	Assert.False(ETF2LConnect_GetFakeAddress(address, sizeof(address)), "no fake address");
	Assert.Equal(g_AllocatedCount, 0, "nothing forwarded");
}

public void Test_WithoutFakePortsSymbolTheFakeAddressIsUnavailable() {
	Assert.ConsoleContains("Cannot find etf2l-connect::g_nFakeIP or etf2l-connect::g_arFakePorts");
	char address[64];
	Assert.False(ETF2LConnect_GetFakeAddress(address, sizeof(address)), "no fake address");
	Assert.Equal(g_AllocatedCount, 0, "nothing forwarded");
	Runner.ChangeMap("cp_process_final");
	Assert.Equal(g_AllocatedCount, 0, "the fake IP alone is not read at map start either");
}

public void Test_ConnectWithoutGamedataSaysTheAddressCannotBeRead() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_connect");
	Assert.True(ConsoleLineIs(player, "Direct: connect " ... DIRECT), "the direct command");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... UNAVAILABLE);
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Any, "not allocated"), "never pending");
}

public void Test_StvWithoutGamedataSaysTheAddressCannotBeRead() {
	Runner.Command("tv_enable 1");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_stv");
	Assert.ClientReceived(player, RunnerMessage_Chat, UNAVAILABLE);
	Assert.True(ConsoleLineIs(player, "SourceTV direct: connect " ... DIRECT ... ":27020"), "direct");
}

public void Test_SdrMeWithoutGamedataSaysTheAddressCannotBeRead() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	Assert.ClientReceived(player, RunnerMessage_Console, UNAVAILABLE);
	Assert.Equal(g_DialogCount, 0, "no dialog");
}

public void Test_InfoWithoutGamedataShowsTheFakeAddressUnavailable() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_connect info");
	Assert.StrContains(output, PREFIX ... "Fake address: unavailable (gamedata)");
}
