/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * !sdr_me: the offer to reconnect through SDR.
 */

public void Test_SdrMeShowsDialogAndCommand() {
	SetPassword("sv_password", "scrim");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	Assert.Equal(g_DialogCount, 1, "the connect dialog");
	Assert.StrEqual(g_DialogTitle, FAKE_ADDRESS ... "/scrim", "the dialog's address and password");
	Assert.FloatEqual(g_DialogTime, 30.0);
	Assert.ClientReceived(player, RunnerMessage_Chat,
	                      PREFIX ... "Press F3 to reconnect through SDR, or type in your console: connect "
	                      ... FAKE_ADDRESS ... "; password \"scrim\"");
	Assert.True(ConsoleLineIs(player, "connect " ... FAKE_ADDRESS ... "; password \"scrim\""), "the command to copy");
}

public void Test_SdrMeShowsTheCodesOfThePasswordAsText() {
	SetPassword("sv_password", ":smile:{red}");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	Assert.ClientReceived(player, RunnerMessage_Chat, "; password \":smile:{red}\"\x01");
}

public void Test_SdrMeDialogStaysForOfferTime() {
	Runner.Command("sm_etf2l_connect_sdr_offer_time 60");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	Assert.FloatEqual(g_DialogTime, 60.0);
}

public void Test_SdrMeTellsPlayerWhoseGameHidesTheDialog() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	Assert.Equal(g_QueryClient, player, "cl_showpluginmessages is asked");
	AnswerPluginMessagesQuery("0");
	Assert.ClientReceived(player, RunnerMessage_Chat,
	                      "Your game hides the connect dialog: set cl_showpluginmessages 1");
}

public void Test_SdrMeDoesNotWarnWhenTheDialogShows() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	AnswerPluginMessagesQuery("1");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Chat, "hides the connect dialog"), "no warning");
}

public void Test_SdrMeForSdrClientSaysAlreadyConnected() {
	int player = ConnectSdrClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	Assert.ClientReceived(player, RunnerMessage_Console, "You are already connected through SDR.");
	Assert.Equal(g_DialogCount, 0, "no dialog");
}

public void Test_SdrMeWithoutSdrSaysNotEnabled() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	Assert.ClientReceived(player, RunnerMessage_Console, "SDR is not enabled on this server.");
	Assert.Equal(g_DialogCount, 0, "no dialog");
}

public void Test_SdrMeDisabledByCvar() {
	Runner.Command("sm_etf2l_connect_sdr_offer 0");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	Assert.ClientReceived(player, RunnerMessage_Console, "Reconnecting through SDR is disabled on this server.");
	Assert.Equal(g_DialogCount, 0, "no dialog");
}

public void Test_SdrMeWhilePendingSaysSo() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_sdr_me");
	Assert.ClientReceived(player, RunnerMessage_Console, PENDING);
	Assert.Equal(g_DialogCount, 0, "no dialog");
}

public void Test_SdrMeFromServerConsoleIsForPlayers() {
	char output[TEXT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_sdr_me");
	Assert.StrContains(output, "This command is for players in game.");
}
