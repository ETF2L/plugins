/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The join lines in chat and console and the tags in the game log.
 */

public void Test_SdrJoinLineSaysViaSdrForEveryone() {
	int observer = ConnectDirectClient();
	FireConnectEvents("kaiser", SDR_IP);
	Assert.True(g_EventBroadcastDisabled, "the stock join line is suppressed");
	ConnectSdrClient();
	Assert.ClientReceived(observer, RunnerMessage_Chat, PREFIX ... "kaiser has joined the game via SDR");
}

public void Test_DirectJoinLineIsLeftAlone() {
	int observer = ConnectDirectClient();
	FireConnectEvents("zed", DIRECT_IP);
	Assert.False(g_EventBroadcastDisabled, "the stock join line stays");
	ConnectDirectClient("zed");
	Assert.False(Runner.ClientReceived(observer, RunnerMessage_Chat, "via SDR"), "no line of the plugin");
}

public void Test_RefusedSdrClientHasNoJoinLine() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	int observer = ConnectDirectClient();
	FireConnectEvents("kaiser", SDR_IP);
	Assert.Equal(ConnectSdrClient(), 0, "refused");
	Assert.False(Runner.ClientReceived(observer, RunnerMessage_Chat, "kaiser has joined"), "no join line");
}

public void Test_SdrClientLetInByForwardGetsJoinLine() {
	Runner.Command("sm_etf2l_connect_sdr_block 1");
	g_BlockAnswer = Plugin_Handled;
	int observer = ConnectDirectClient();
	FireConnectEvents("kaiser", SDR_IP);
	Assert.NotEqual(ConnectSdrClient(), 0, "let in");
	Assert.ClientReceived(observer, RunnerMessage_Chat, PREFIX ... "kaiser has joined the game via SDR");
}

public void Test_AdminsGetNoticeWithAnnounceOne() {
	Runner.Command("sm_etf2l_connect_sdr_announce 1");
	int admin = ConnectAdmin();
	int player = ConnectDirectClient();
	FireConnectEvents("kaiser", SDR_IP);
	Assert.False(g_EventBroadcastDisabled, "the stock join line stays");
	ConnectSdrClient();
	Assert.ClientReceived(admin, RunnerMessage_Chat, PREFIX ... "kaiser is connecting via SDR.");
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Chat, "via SDR"), "not for players");
}

public void Test_JoinLinesShowTheCodesOfTheNameAsText() {
	Runner.Command("sm_etf2l_connect_sdr_announce 1");
	int admin = ConnectAdmin();
	FireConnectEvents(CODES_NAME, SDR_IP);
	ConnectSdrClient(CODES_NAME);
	Assert.ClientReceived(admin, RunnerMessage_Chat, CODES_NAME ... " is connecting via SDR.");
	Runner.Command("sm_etf2l_connect_sdr_announce 2");
	int observer = ConnectDirectClient();
	FireConnectEvents(CODES_NAME, SDR_IP);
	ConnectSdrClient(CODES_NAME);
	Assert.ClientReceived(observer, RunnerMessage_Chat, PREFIX ... CODES_NAME ... " has joined the game via SDR");
}

public void Test_NoJoinLinesWithAnnounceZero() {
	Runner.Command("sm_etf2l_connect_sdr_announce 0");
	int admin = ConnectAdmin();
	FireConnectEvents("kaiser", SDR_IP);
	Assert.False(g_EventBroadcastDisabled, "the stock join line stays");
	ConnectSdrClient();
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "via SDR"), "nothing");
}

// The game's #Game_connected TextMsg for the SDR client kaiser, sent to the
// observer as the engine does.
static void SendGameConnected(int observer, const char[] name) {
	BfWrite message = view_as<BfWrite>(StartMessageOne("TextMsg", observer));
	message.WriteByte(2);
	message.WriteString("#Game_connected");
	message.WriteString(name);
	for (int i = 0; i < 3; i++) {
		message.WriteString("");
	}
	EndMessage();
}

public void Test_ConnectedConsoleLineSaysViaSdr() {
	int observer = ConnectDirectClient();
	ConnectSdrClient();
	Runner.ClearClientMessages(observer);
	SendGameConnected(observer, "kaiser");
	Assert.False(Runner.ClientReceived(observer, RunnerMessage_Any, "#Game_connected"), "the stock line is blocked");
	Runner.Frames(1);
	Assert.ClientReceived(observer, RunnerMessage_Any, "kaiser connected via SDR");
}

// The game sends every "%" of the name as a space.
public void Test_ConnectedConsoleLineOfNameWithPercentSaysViaSdr() {
	int observer = ConnectDirectClient();
	ConnectSdrClient("100%sdr");
	SendGameConnected(observer, "100 sdr");
	Assert.False(Runner.ClientReceived(observer, RunnerMessage_Any, "#Game_connected"), "the stock line is blocked");
	Runner.Frames(1);
	Assert.ClientReceived(observer, RunnerMessage_Any, "100 sdr connected via SDR");
}

public void Test_ConnectedConsoleLineOfDirectClientIsLeftAlone() {
	int observer = ConnectDirectClient();
	ConnectSdrClient();
	SendGameConnected(observer, "mirai");
	Runner.Frames(1);
	Assert.ClientReceived(observer, RunnerMessage_Any, "#Game_connected");
	Assert.False(Runner.ClientReceived(observer, RunnerMessage_Any, "via SDR"), "no line of the plugin");
}

public void Test_ConnectedConsoleLineIsLeftAloneWithAnnounceOne() {
	Runner.Command("sm_etf2l_connect_sdr_announce 1");
	int observer = ConnectDirectClient();
	ConnectSdrClient();
	SendGameConnected(observer, "kaiser");
	Runner.Frames(1);
	Assert.ClientReceived(observer, RunnerMessage_Any, "#Game_connected");
}

public void Test_GameLogTagsSdrConnectedLine() {
	Runner.ClearConsole();
	Action result = LogLine("\"kaiser<3><[U:1:47]><>\" connected, address \"" ... SDR_IP ... "\"\n");
	Assert.Equal(result, Plugin_Handled, "the original line is blocked");
	Assert.ConsoleContains("\"kaiser<3><[U:1:47]><>\" connected, address \"" ... SDR_IP ... "\" (sdr \"1\")");
}

public void Test_GameLogTagsSdrClientsEnteredLine() {
	int player = ConnectSdrClient();
	char line[128];
	FormatEx(line, sizeof(line), "\"kaiser<%d><[U:1:47]><>\" entered the game", GetClientUserId(player));
	Assert.Equal(LogLine(line), Plugin_Handled, "the original line is blocked");
	Assert.ConsoleContains("entered the game (sdr \"1\")");
}

public void Test_GameLogLeavesDirectLinesAlone() {
	int player = ConnectDirectClient();
	Assert.Equal(LogLine("\"mirai<2><[U:1:48]><>\" connected, address \"" ... DIRECT_IP ... "\""), Plugin_Continue,
	             "the connected line");
	char line[128];
	FormatEx(line, sizeof(line), "\"mirai<%d><[U:1:48]><>\" entered the game", GetClientUserId(player));
	Assert.Equal(LogLine(line), Plugin_Continue, "the entered line");
}

public void Test_GameLogIsLeftAloneWithLogCvarOff() {
	Runner.Command("sm_etf2l_connect_sdr_log 0");
	Assert.Equal(LogLine("\"kaiser<3><[U:1:47]><>\" connected, address \"" ... SDR_IP ... "\""), Plugin_Continue);
}

public void Test_GameLogNameWithMarkerIsReadFromTheBack() {
	Assert.Equal(LogLine("\"x>\" connected, address \"169.254.0.1<3><[U:1:47]><>\" connected, address \""
	                     ... DIRECT_IP ... "\""), Plugin_Continue, "the last marker decides");
}
