/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Refusing SDR clients: at connect, after the admin check, the immunity and
 * the forward.
 */

public void Test_SdrClientRefusedAtConnectWhileBlocking() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Assert.Equal(ConnectSdrClient(), 0, "refused");
	char reason[256];
	Runner.GetRejectReason(reason, sizeof(reason));
	Assert.StrEqual(reason, "This server does not accept connections through Steam Datagram Relay. Connect directly to "
	                ... DIRECT);
	Assert.ConsoleContains("Refused SDR client kaiser (169.254.1.2)");
}

public void Test_RefusedClientIsLoggedWithTheCodesOfTheName() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Assert.Equal(ConnectSdrClient(CODES_NAME), 0, "refused");
	Assert.ConsoleContains("Refused SDR client " ... CODES_NAME ... " (169.254.1.2)");
}

public void Test_BlockMessageWithoutDirectAddressSaysServersAddress() {
	Runner.Command("sm_etf2l_connect_direct_address \"\"");
	RunnerSteam.SetPublicIP("");
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Assert.Equal(ConnectSdrClient(), 0, "refused");
	char reason[256];
	Runner.GetRejectReason(reason, sizeof(reason));
	Assert.StrContains(reason, "Connect directly to the server's address");
}

public void Test_BlockMessageIsTheCvar() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Runner.Command("sm_etf2l_connect_sdr_block_message \"No SDR, use {direct}\"");
	Assert.Equal(ConnectSdrClient(), 0, "refused");
	char reason[256];
	Runner.GetRejectReason(reason, sizeof(reason));
	Assert.StrEqual(reason, "No SDR, use " ... DIRECT);
}

public void Test_DirectClientIsNotRefusedWhileBlocking() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Assert.NotEqual(ConnectDirectClient(), 0, "connected");
	Assert.Equal(g_BlockAskedCount, 0, "not asked");
}

public void Test_SdrClientIsNotRefusedWithoutBlocking() {
	int player = ConnectSdrClient();
	Assert.NotEqual(player, 0, "connected");
	Runner.Frames(1);
	Assert.True(IsClientConnected(player), "stays");
}

public void Test_ImmuneAdminMayConnectThroughSdr() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Runner.Command("sm_etf2l_connect_sdr_block_immunity b");
	CreateSdrAdmin(Admin_Generic);
	int player = ConnectSdrClient("kaiser");
	Runner.Frames(1);
	Assert.True(player != 0 && IsClientConnected(player), "stays");
	Assert.Equal(g_ClientSdrCount, 1, "an SDR client");
}

public void Test_RootAdminIsImmune() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Runner.Command("sm_etf2l_connect_sdr_block_immunity b");
	CreateSdrAdmin(Admin_Root);
	int player = ConnectSdrClient("kaiser");
	Runner.Frames(1);
	Assert.True(player != 0 && IsClientConnected(player), "stays");
}

public void Test_NonImmuneSdrClientIsKickedAfterAdminCheck() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Runner.Command("sm_etf2l_connect_sdr_block_immunity b");
	int player = ConnectSdrClient();
	Assert.NotEqual(player, 0, "let in until the admin check");
	Runner.Frames(1);
	Assert.False(IsClientConnected(player), "kicked");
	Assert.ClientReceived(player, RunnerMessage_Kick, "does not accept connections through Steam Datagram Relay");
	Assert.Equal(g_ClientSdrCount, 0, "no SDR client forward");
}

public void Test_ImmunityWithoutFlagLetterWarnsAndRefusesAtConnect() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Runner.Command("sm_etf2l_connect_sdr_block_immunity ?");
	Assert.ConsoleContains("sm_etf2l_connect_sdr_block_immunity \"?\" holds no admin flag letter, nobody is immune");
	Assert.Equal(ConnectSdrClient(), 0, "refused at connect");
}

public void Test_ImmunityIsLoggedWithItsCodes() {
	Runner.Command("sm_etf2l_connect_sdr_block_immunity \"{#123456}\"");
	Assert.ConsoleContains("sm_etf2l_connect_sdr_block_immunity \"{#123456}\" holds no admin flag letter");
}

public void Test_BlockForwardCanLetTheClientIn() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	g_BlockAnswer = Plugin_Handled;
	int player = ConnectSdrClient();
	Assert.NotEqual(player, 0, "let in");
	Runner.Frames(1);
	Assert.True(IsClientConnected(player), "not kicked after the admin check");
	Assert.Equal(g_BlockAskedCount, 1, "asked once, at connect");
	Assert.Equal(g_ClientSdrCount, 1, "an SDR client");
}

public void Test_BlockForwardIsAskedAtAdminCheckWithImmunity() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Runner.Command("sm_etf2l_connect_sdr_block_immunity b");
	g_BlockAnswer = Plugin_Changed;
	int player = ConnectSdrClient();
	Assert.NotEqual(player, 0, "let in until the admin check");
	Runner.Frames(1);
	Assert.Equal(g_BlockAskedCount, 1, "asked at the admin check");
	Assert.ClientReceived(player, RunnerMessage_Kick, "SDR is blocked for this match.");
}

public void Test_BlockingTurnedOnWhileLoadingRefusesAtAdminCheck() {
	int player = Runner.ConnectClient("kaiser", "", false, SDR_IP);
	Assert.NotEqual(player, 0, "connected while blocking is off");
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	RunAdminCheck(player);
	Runner.Frames(1);
	Assert.False(IsClientConnected(player), "kicked");
	Assert.Equal(g_ClientSdrCount, 0, "no SDR client forward");
}

public void Test_SdrClientOnTheServerStaysThroughMapChangeWhileBlocking() {
	int player = ConnectSdrClient();
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Assert.True(ReconnectAtMapChange(player), "let in again");
	Runner.Frames(1);
	Assert.True(IsClientConnected(player), "stays");
	Assert.Equal(g_BlockAskedCount, 0, "not asked");
	Assert.Equal(g_ClientSdrCount, 2, "an SDR client again after the map change");
}

public void Test_SdrClientOnTheServerStaysThroughMapChangeWithImmunity() {
	int player = ConnectSdrClient();
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Runner.Command("sm_etf2l_connect_sdr_block_immunity b");
	Assert.True(ReconnectAtMapChange(player), "let in again");
	Runner.Frames(1);
	Assert.True(IsClientConnected(player), "not kicked after the admin check");
	Assert.Equal(g_BlockAskedCount, 0, "not asked");
}

public void Test_SdrClientInGameAtLateLoadStaysThroughMapChange() {
	int player = ConnectSdrClient();
	Runner.Command("sm plugins reload " ... PLUGIN_FILE);
	Runner.Frames(LATE_LOAD_FRAMES);
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	Assert.True(ReconnectAtMapChange(player), "let in again");
	Assert.Equal(g_BlockAskedCount, 0, "not asked");
}

public void Test_BlockForwardCanChangeTheMessage() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	g_BlockAnswer = Plugin_Changed;
	Assert.Equal(ConnectSdrClient(), 0, "refused");
	char reason[256];
	Runner.GetRejectReason(reason, sizeof(reason));
	Assert.StrEqual(reason, "SDR is blocked for this match.");
}

// smrunner gives OnClientConnect 255 bytes for the message, the engine 128.
public void Test_RefusalMessageTooLongForTheEngineIsLoggedAsCut() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	char message[300];
	RepeatChar(message, 280, 'x');
	FindConVar("sm_etf2l_connect_sdr_block_message").SetString(message);
	Assert.Equal(ConnectSdrClient(), 0, "refused");
	Assert.ConsoleContains("The refusal message is longer than 254 bytes, the client reads it cut");
	char reason[300];
	Runner.GetRejectReason(reason, sizeof(reason));
	Assert.Equal(strlen(reason), 254, "cut to the buffer");
}
