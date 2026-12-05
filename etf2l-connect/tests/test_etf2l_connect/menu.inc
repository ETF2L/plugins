/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The Connect menu and its entry in the ETF2L menu.
 */

public void Test_MenuListsEveryActionForDirectAdmin() {
	Runner.Command("tv_enable 1");
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_connect");
	Assert.ClientMenu(admin, "Connect\n");
	Assert.ClientMenu(admin, "->1. Connect commands\n->2. Reconnect through SDR\n->3. SourceTV connect commands\n"
	                  ... "->4. Info (console)\n");
	Assert.ClientMenu(admin, "0. Exit");
}

public void Test_MenuHidesWhatThePlayerMayNotUse() {
	int player = ConnectSdrClient();
	Runner.ClientCommand(player, "sm_etf2l_connect");
	char menu[TEXT_LENGTH];
	Assert.True(Runner.GetClientMenu(player, menu, sizeof(menu)), "the Connect menu");
	Assert.StrContains(menu, "->1. Connect commands");
	Assert.False(StrContains(menu, "Reconnect") != -1, "no offer for an SDR client");
	Assert.False(StrContains(menu, "SourceTV") != -1, "no SourceTV while it is off");
	Assert.False(StrContains(menu, "Info") != -1, "no info for players");
}

public void Test_MenuHidesReconnectWithoutSdr() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l_connect");
	char menu[TEXT_LENGTH];
	Assert.True(Runner.GetClientMenu(player, menu, sizeof(menu)), "the Connect menu");
	Assert.False(StrContains(menu, "Reconnect") != -1, "no offer without SDR");
}

public void Test_MenuItemAnswersInChatAndShowsMenuAgain() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l_connect");
	Runner.SelectMenuItem(player, "Connect commands");
	Assert.ClientReceived(player, RunnerMessage_Chat, PREFIX ... "Through SDR: connect " ... FAKE_ADDRESS);
	Assert.ClientMenu(player, "->1. Connect commands");
}

public void Test_MenuReconnectHandsOverToTheDialog() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l_connect");
	Runner.SelectMenuItem(player, "Reconnect through SDR");
	Assert.Equal(g_DialogCount, 1, "the connect dialog");
	char menu[TEXT_LENGTH];
	Assert.False(Runner.GetClientMenu(player, menu, sizeof(menu)), "the menu is not shown again");
}

public void Test_MenuInfoPointsToTheConsole() {
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_etf2l_connect");
	Runner.SelectMenuItem(admin, "Info (console)");
	Assert.ClientReceived(admin, RunnerMessage_Chat, PREFIX ... "See your console for the output.");
	Assert.ClientReceived(admin, RunnerMessage_Console, PREFIX ... "Steam: logged on");
	Assert.ClientMenu(admin, "->3. Info (console)");
}

public void Test_MenuStvRefusalIsToldInChat() {
	Runner.Command("tv_enable 1");
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l_connect");
	Runner.Command("sm_etf2l_connect_stv 0");
	Runner.SelectMenuItem(player, "SourceTV connect commands");
	Assert.ClientReceived(player, RunnerMessage_Chat, "The SourceTV connect commands are disabled on this server.");
	char menu[TEXT_LENGTH];
	Assert.True(Runner.GetClientMenu(player, menu, sizeof(menu)), "the menu is shown again");
	Assert.False(StrContains(menu, "SourceTV") != -1, "without the SourceTV item");
}

public void Test_Etf2lMenuEntryOpensConnectMenuWithBack() {
	int player = ConnectDirectClient();
	Runner.ClientCommand(player, "sm_etf2l");
	Runner.SelectMenuItem(player, "Connect");
	Assert.ClientMenu(player, "->1. Connect commands");
	Assert.ClientMenu(player, "0. Back");
	Runner.SelectMenu(player, 10);
	Assert.ClientMenu(player, "ETF2L");
}
