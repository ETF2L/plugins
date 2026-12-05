/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The natives and forwards of include/etf2l-connect.inc.
 */

public void Test_NativesTellTheAddresses() {
	Assert.True(ETF2LConnect_IsServerSdr(), "an SDR server");
	char address[64];
	Assert.True(ETF2LConnect_GetFakeAddress(address, sizeof(address)), "the fake address");
	Assert.StrEqual(address, FAKE_ADDRESS);
	Assert.True(ETF2LConnect_GetFakeAddress(address, sizeof(address), true), "SourceTV's fake address");
	Assert.StrEqual(address, SOURCETV_FAKE_ADDRESS);
	Assert.True(ETF2LConnect_GetDirectAddress(address, sizeof(address)), "the direct address");
	Assert.StrEqual(address, DIRECT);
}

public void Test_NativesWithoutSdrHaveNoFakeAddress() {
	Assert.False(ETF2LConnect_IsServerSdr(), "no SDR server");
	char address[64] = "x";
	Assert.False(ETF2LConnect_GetFakeAddress(address, sizeof(address)), "no fake address");
	Assert.StrEqual(address, "", "the buffer is emptied");
}

public void Test_NativesWhilePendingHaveNoFakeAddress() {
	Assert.True(ETF2LConnect_IsServerSdr(), "an SDR server");
	char address[64];
	Assert.False(ETF2LConnect_GetFakeAddress(address, sizeof(address)), "pending");
}

public void Test_NativeSourceTvFakeAddressWithoutSourceTvPortFails() {
	char address[64];
	Assert.True(ETF2LConnect_GetFakeAddress(address, sizeof(address)), "the game's fake address");
	Assert.False(ETF2LConnect_GetFakeAddress(address, sizeof(address), true), "no SourceTV port");
	Assert.StrEqual(address, "");
}

public void Test_NativeDirectAddressUnknown() {
	Runner.Command("sm_etf2l_connect_direct_address \"\"");
	RunnerSteam.SetPublicIP("");
	char address[64];
	Assert.False(ETF2LConnect_GetDirectAddress(address, sizeof(address)), "unknown");
	Assert.StrEqual(address, "");
}

public void Test_NativeTellsSdrClients() {
	int sdr = ConnectSdrClient();
	int direct = ConnectDirectClient();
	Assert.True(ETF2LConnect_IsClientSdr(sdr), "an SDR client");
	Assert.False(ETF2LConnect_IsClientSdr(direct), "a direct client");
}

public void Test_BotIsNeverAnSdrClient() {
	int bot = Runner.ConnectBot("Bot01");
	Assert.False(ETF2LConnect_IsClientSdr(bot), "a bot");
}

public void Test_NativeIsClientSdrErrorsForUnconnectedClient() {
	Runner.ExpectError("Client 5 is not connected");
	ETF2LConnect_IsClientSdr(5);
}

public void Test_SdrClientsAreKnownAfterLateLoad() {
	int sdr = ConnectSdrClient();
	Runner.Command("sm plugins reload " ... PLUGIN_FILE);
	Runner.Frames(LATE_LOAD_FRAMES);
	Assert.True(ETF2LConnect_IsClientSdr(sdr), "still an SDR client");
	Assert.Equal(g_ClientSdrCount, 1, "no forward again for the late load");
}

public void Test_NativeOfferShowsDialogForTheGivenTime() {
	int player = ConnectSdrClient();
	Assert.True(ETF2LConnect_OfferSdrConnect(player, 20.0), "offered");
	Assert.Equal(g_DialogCount, 1, "the dialog, without the checks of !sdr_me");
	Assert.FloatEqual(g_DialogTime, 20.0);
	Assert.ClientReceived(player, RunnerMessage_Chat, "Press F3 to reconnect through SDR");
}

public void Test_NativeOfferWhilePendingFails() {
	int player = ConnectDirectClient();
	Assert.False(ETF2LConnect_OfferSdrConnect(player), "nothing to offer");
	Assert.Equal(g_DialogCount, 0, "no dialog");
}

public void Test_NativeOfferErrorsForClientNotInGame() {
	Runner.ExpectError("Client 5 is not in game");
	ETF2LConnect_OfferSdrConnect(5);
}

public void Test_NativeOfferErrorsForTimeNotPositive() {
	int player = ConnectDirectClient();
	Runner.ExpectError("The dialog's time 0.0 is not positive");
	ETF2LConnect_OfferSdrConnect(player, 0.0);
}

public void Test_ClientSdrForwardFiresForSdrClientsOnly() {
	ConnectDirectClient();
	int sdr = ConnectSdrClient();
	Assert.Equal(g_ClientSdrCount, 1, "once");
	Assert.Equal(g_LastClientSdr, sdr, "for the SDR client");
}
