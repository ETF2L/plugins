/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the answers of the include that arrive after their command:
 * where they go, an asker who left, long lists and the asker in a pack.
 */
// no critic (RequireTranslatedMessages) - tests the answer stocks with literal text

public void Test_AnswerGoesWhereTheCommandCameFrom() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2LAsker inChat;
	ETF2L_AskerInChat(GetClientUserId(kaiser), inChat);
	ETF2L_Answer(inChat, "to chat");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "to chat");

	ETF2LAsker inConsole;
	inConsole.userid = GetClientUserId(kaiser);
	inConsole.source = SM_REPLY_TO_CONSOLE;
	ETF2L_Answer(inConsole, "to console");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "to console");

	ETF2LAsker server;
	ETF2L_AskerOfCommand(0, server);
	ETF2L_Answer(server, "to the server");
	Assert.ConsoleContains("to the server");
}

public void Test_AnAskerWhoLeftGetsNothing() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2LAsker asker;
	ETF2L_AskerInChat(GetClientUserId(kaiser), asker);
	Runner.Disconnect(kaiser);
	Assert.True(ETF2L_IsAskerGone(asker));
	Assert.False(ETF2L_BeginAnswer(asker));
}

public void Test_LongListInChatPointsToTheConsole() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2LAsker asker;
	ETF2L_AskerInChat(GetClientUserId(kaiser), asker);
	ArrayList lines = new ArrayList(ByteCountToCells(16));
	for (int i = 1; i <= ETF2L_ASKER_CHAT_LINES + 2; i++) {
		char line[16];
		FormatEx(line, sizeof(line), "line %d", i);
		lines.PushString(line);
	}
	ETF2L_AnswerLines(asker, "heading", lines);
	delete lines;

	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "line 5");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Chat, "line 6"), "only five lines in chat");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "... and 2 more, see your console.");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "  line 7");
}

public void Test_AskerSurvivesAPack() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2LAsker asker;
	ETF2L_AskerInChat(GetClientUserId(kaiser), asker);
	DataPack pack = new DataPack();
	ETF2L_WriteAsker(asker, pack);
	pack.Reset();
	ETF2LAsker read;
	ETF2L_ReadAsker(pack, read);
	delete pack;
	Assert.Equal(ETF2L_GetAskerClient(read), kaiser);
	Assert.Equal(read.source, SM_REPLY_TO_CHAT);
	Assert.Equal(ETF2L_GetAskerLanguage(read), kaiser);
}
