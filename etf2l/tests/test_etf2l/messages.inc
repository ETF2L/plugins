/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the messages of the include: prefix, tags, roles, emotes,
 * long messages, recipients, admin activity and console output.
 */
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - tests the message stocks with literal text

// -------------------------------------------------------------- messages

public void Test_MessageHasThePrefixWithTheTag() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_PrintToChat(kaiser, "hi");
	char chat[256];
	GetLastChat(kaiser, chat, sizeof(chat));
	Assert.StrEqual(chat, "\x01\x075B7BB0[ETF2L|Test]\x01 hi");
}

public void Test_EachPluginHasItsOwnTag() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.Command("other_say");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "[ETF2L|Other] other says \xE2\x98\x85");
}

public void Test_RolesEmotesAndHexColorsBecomeChatColors() {
	char out[256];
	ETF2L_ExpandMessage("{highlight}hi :heart: {value}x{default} {nope} :nope: {#ABCDEF}y {team}z", out, sizeof(out),
	                    true, false);
	Assert.StrEqual(out, "\x0799CCFFhi \xE2\x99\xA5 \x07DA790Bx\x01 {nope} :nope: \x07ABCDEFy \x01z");
}

public void Test_TeamIsTheSubjectsTeamColor() {
	char out[64];
	ETF2L_ExpandMessage("{team}z", out, sizeof(out), true, true);
	Assert.StrEqual(out, "\x03z");
}

public void Test_ConsoleTextHasNoColorsButKeepsEmotes() {
	char out[128];
	ETF2L_ExpandMessage("{highlight}hi :star: {#ABCDEF}y{default}", out, sizeof(out), false, false);
	Assert.StrEqual(out, "hi \xE2\x98\x85 y");
}

public void Test_RawControlCharactersAreDropped() {
	char out[64];
	ETF2L_ExpandMessage("a\x07FF0000b\x02c\td", out, sizeof(out), true, false);
	Assert.StrEqual(out, "abc\td");
}

public void Test_EscapedTextKeepsItsCodesAndEmotes() {
	char escaped[64];
	ETF2L_Escape("{admin}x :smile: {#FF0000}y", escaped, sizeof(escaped));
	char text[128];
	FormatEx(text, sizeof(text), "{highlight}%s{default} :star:", escaped);
	char out[128];
	ETF2L_ExpandMessage(text, out, sizeof(out), true, false);
	Assert.StrEqual(out, "\x0799CCFF{admin}x :smile: {#FF0000}y\x01 \xE2\x98\x85");
	ETF2L_ExpandMessage(text, out, sizeof(out), false, false);
	Assert.StrEqual(out, "{admin}x :smile: {#FF0000}y \xE2\x98\x85", "in a console");
}

public void Test_EscapedTextCannotCompleteACodeAroundIt() {
	char escaped[32];
	ETF2L_Escape("admin", escaped, sizeof(escaped));
	char text[64];
	FormatEx(text, sizeof(text), "{%s}x", escaped);
	char out[64];
	ETF2L_ExpandMessage(text, out, sizeof(out), true, false);
	Assert.StrEqual(out, "{admin}x");
}

public void Test_EscapedTextLosesControlCharactersButNotItsMark() {
	char escaped[32];
	ETF2L_Escape("a\x0Fb\x07FF0000{admin}\tc", escaped, sizeof(escaped));
	char text[64];
	FormatEx(text, sizeof(text), "%s{default}", escaped);
	char out[64];
	ETF2L_ExpandMessage(text, out, sizeof(out), true, false);
	Assert.StrEqual(out, "abFF0000{admin}\tc\x01");
}

public void Test_EscapedTextIsCutBetweenCharactersAndStaysClosed() {
	char escaped[8];
	ETF2L_Escape("ab\xE2\x98\x85{admin}", escaped, sizeof(escaped));
	char text[64];
	FormatEx(text, sizeof(text), "%s{default}", escaped);
	char out[64];
	ETF2L_ExpandMessage(text, out, sizeof(out), true, false);
	Assert.StrEqual(out, "ab\xE2\x98\x85\x01", "a whole symbol fits");
	char tight[6];
	ETF2L_Escape("ab\xE2\x98\x85", tight, sizeof(tight));
	FormatEx(text, sizeof(text), "%s{default}", tight);
	ETF2L_ExpandMessage(text, out, sizeof(out), true, false);
	Assert.StrEqual(out, "ab\x01", "half a symbol does not");
}

public void Test_EscapeWorksInPlace() {
	char text[64] = "{admin}x";
	ETF2L_Escape(text, text, sizeof(text));
	char out[64];
	ETF2L_ExpandMessage(text, out, sizeof(out), true, false);
	Assert.StrEqual(out, "{admin}x");
}

public void Test_EscapedNameKeepsThePlayersCodes() {
	int kaiser = Runner.ConnectClient("kaiser");
	int faker = Runner.ConnectClient("{admin}x:smile:");
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(faker, name, sizeof(name));
	ETF2L_PrintToChatEx(kaiser, faker, "{team}%s{default} joined", name);
	char chat[256];
	GetLastChat(kaiser, chat, sizeof(chat));
	Assert.StrEqual(chat, "\x01\x075B7BB0[ETF2L|Test]\x01 \x03{admin}x:smile:\x01 joined");
	ETF2L_GetEscapedName(0, name, sizeof(name));
	ETF2L_PrintToConsole(kaiser, "%s", name);
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "Console");
}

public void Test_MessageAboutAPlayerUsesTheirTeamColor() {
	int kaiser = Runner.ConnectClient("kaiser");
	int mirai = Runner.ConnectClient("mirai");
	ETF2L_PrintToChatEx(kaiser, mirai, "{team}mirai{default} joined");
	char chat[256];
	GetLastChat(kaiser, chat, sizeof(chat));
	Assert.StrEqual(chat, "\x01\x075B7BB0[ETF2L|Test]\x01 \x03mirai\x01 joined");
}

public void Test_MessageAboutAPlayerNotInGameIsAnError() {
	g_ErrorClient = Runner.ConnectClient("kaiser");
	Runner.ExpectError("The player the message is about, client");
	Runner.Command("test_error chatsubject");
}

public void Test_ReplyToTheConsoleAboutAPlayerNotInGameIsAnError() {
	Runner.ExpectError("The player the message is about, client");
	Runner.Command("test_error replysubject");
}

public void Test_MessageToAClientNotInGameIsAnError() {
	Runner.ExpectError("is not in game");
	Runner.Command("test_error chatrecipient");
}

public void Test_LongMessageIsSplitBetweenWords() {
	int kaiser = Runner.ConnectClient("kaiser");
	char text[ETF2L_MESSAGE_LENGTH] = "{warning}long";
	for (int i = 0; i < 60; i++) {
		StrCat(text, sizeof(text), " word");
	}
	StrCat(text, sizeof(text), " end");
	ETF2L_PrintToChat(kaiser, "%s", text);

	int lines = Runner.ClientMessageCount(kaiser, RunnerMessage_Chat);
	Assert.True(lines >= 2, "several lines: %d", lines);
	char joined[ETF2L_MESSAGE_LENGTH];
	for (int i = 0; i < Runner.ClientMessageCount(kaiser); i++) {
		char line[256];
		Runner.GetClientMessage(kaiser, i, line, sizeof(line));
		Assert.True(strlen(line) <= ETF2L_CHAT_LINE_BYTES, "a line fits: %d bytes", strlen(line));
		Assert.True(StrContains(line, "\x01\x075B7BB0[ETF2L|Test]\x01 \x07FFB000") == 0,
		            "each line has the prefix and goes on in the color of the line before: %s", line);
		Assert.True(line[strlen(line) - 1] != ' ', "split between words");
		StrCat(joined, sizeof(joined), line[strlen("\x01\x075B7BB0[ETF2L|Test]\x01 \x07FFB000")]);
		StrCat(joined, sizeof(joined), " ");
	}
	TrimString(joined);
	char expected[ETF2L_MESSAGE_LENGTH];
	strcopy(expected, sizeof(expected), text[strlen("{warning}")]);
	Assert.StrEqual(joined, expected);
}

public void Test_WordEndingAtTheEndOfALineStaysOnIt() {
	int kaiser = Runner.ConnectClient("kaiser");
	// After "\x01" and the prefix of 21 bytes, a line holds 228 bytes.
	char text[ETF2L_MESSAGE_LENGTH];
	for (int i = 0; i < 228; i++) {
		text[i] = i == 100 ? ' ' : 'x';
	}
	StrCat(text, sizeof(text), " end");
	ETF2L_PrintToChat(kaiser, "%s", text);

	Assert.Equal(Runner.ClientMessageCount(kaiser, RunnerMessage_Chat), 2);
	char line[256];
	Runner.GetClientMessage(kaiser, 0, line, sizeof(line));
	Assert.Equal(strlen(line), ETF2L_CHAT_LINE_BYTES, "a full line: %s", line);
	Runner.GetClientMessage(kaiser, 1, line, sizeof(line));
	Assert.StrEqual(line, "\x01\x075B7BB0[ETF2L|Test]\x01 end");
}

public void Test_PrefixDefault() {
	char prefix[ETF2L_PREFIX_LENGTH];
	ETF2L_GetPrefix(prefix, sizeof(prefix));
	Assert.StrEqual(prefix, "{etf2l}[ETF2L{tag}]{default}");
}

public void Test_WithoutThePluginAMessageHasOnlyTheTag() {
	UnloadPlugin("etf2l");
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_PrintToChat(kaiser, "hi");
	char chat[256];
	GetLastChat(kaiser, chat, sizeof(chat));
	Assert.StrEqual(chat, "\x01\x075B7BB0[Test]\x01 hi");
	LoadPlugin("etf2l");
}

public void Test_WithoutThePluginAndATagAMessageHasNoPrefix() {
	UnloadPlugin("etf2l");
	ETF2L_SetTag("");
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_PrintToChat(kaiser, "hi");
	char chat[256];
	GetLastChat(kaiser, chat, sizeof(chat));
	Assert.StrEqual(chat, "\x01hi");
	ETF2L_SetTag("Test");
	LoadPlugin("etf2l");
}

public void Test_EmptyTagLeavesThePrefixWithoutIt() {
	ETF2L_SetTag("");
	char template[ETF2L_PREFIX_LENGTH];
	ETF2L_GetPrefixTemplate(template, sizeof(template));
	Assert.StrEqual(template, "{etf2l}[ETF2L]{default}");
	char tag[ETF2L_TAG_LENGTH];
	ETF2L_GetTag(tag, sizeof(tag));
	Assert.StrEqual(tag, "");
	ETF2L_SetTag("Test");
}

public void Test_MessagesAreTranslatedForTheRecipient() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_PrintToChat(kaiser, "%t", "No access");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "You do not have access to this subcommand.");
}

public void Test_ChatToABotSendsNothing() {
	int bot = Runner.ConnectBot("Bot01");
	ETF2L_PrintToChat(bot, "hi");
	Assert.Equal(Runner.ClientMessageCount(bot, RunnerMessage_Chat), 0);
}

public void Test_ChatToAllReachesEveryPlayerButBots() {
	int kaiser = Runner.ConnectClient("kaiser");
	int mirai = Runner.ConnectClient("mirai");
	int bot = Runner.ConnectBot("Bot01");
	ETF2L_PrintToChatAll("to all");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "to all");
	Assert.ClientReceived(mirai, RunnerMessage_Chat, PREFIX ... "to all");
	Assert.Equal(Runner.ClientMessageCount(bot, RunnerMessage_Chat), 0, "not the bot");
}

public void Test_ChatToAllAboutAPlayer() {
	int kaiser = Runner.ConnectClient("kaiser");
	int mirai = Runner.ConnectClient("mirai");
	ETF2L_PrintToChatAllEx(mirai, "{team}mirai");
	char chat[256];
	GetLastChat(kaiser, chat, sizeof(chat));
	Assert.StrEqual(chat, "\x01\x075B7BB0[ETF2L|Test]\x01 \x03mirai");
}

public void Test_ChatToATeamReachesOnlyItsPlayers() {
	int kaiser = Runner.ConnectClient("kaiser");
	int mirai = Runner.ConnectClient("mirai");
	Runner.SetClientTeam(kaiser, 2);
	Runner.SetClientTeam(mirai, 3);
	ETF2L_PrintToTeam(2, "red only");
	ETF2L_PrintToTeamEx(3, kaiser, "blu about {team}kaiser");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "red only");
	Assert.False(Runner.ClientReceived(mirai, RunnerMessage_Chat, "red only"), "not BLU");
	Assert.ClientReceived(mirai, RunnerMessage_Chat, "blu about kaiser");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Chat, "blu about"), "not RED");
}

public void Test_ChatToAdminsReachesAdminsWithAFlagAndRoot() {
	int kaiser = Runner.ConnectClient("kaiser");
	int mirai = Runner.ConnectClient("mirai");
	int tobi = Runner.ConnectClient("tobi");
	int zed = Runner.ConnectClient("zed");
	SetUserFlagBits(kaiser, ADMFLAG_CONFIG);
	SetUserFlagBits(mirai, ADMFLAG_ROOT);
	SetUserFlagBits(tobi, ADMFLAG_KICK);
	ETF2L_PrintToAdmins(ADMFLAG_CONFIG, "for config admins");
	ETF2L_PrintToAdminsEx(0, zed, "for any admin");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "for config admins");
	Assert.ClientReceived(mirai, RunnerMessage_Chat, "for config admins");
	Assert.False(Runner.ClientReceived(tobi, RunnerMessage_Chat, "for config admins"), "not another flag");
	Assert.ClientReceived(tobi, RunnerMessage_Chat, "for any admin");
	Assert.False(Runner.ClientReceived(zed, RunnerMessage_Chat, "for"), "not a player");
}

public void Test_IsAdminWith() {
	int kaiser = Runner.ConnectClient("kaiser");
	Assert.False(ETF2L_IsAdminWith(kaiser, 0), "no admin");
	SetUserFlagBits(kaiser, ADMFLAG_KICK);
	Assert.True(ETF2L_IsAdminWith(kaiser, 0), "an admin");
	Assert.True(ETF2L_IsAdminWith(kaiser, ADMFLAG_KICK | ADMFLAG_BAN), "one of the flags");
	Assert.False(ETF2L_IsAdminWith(kaiser, ADMFLAG_BAN), "not that flag");
	SetUserFlagBits(kaiser, ADMFLAG_ROOT);
	Assert.True(ETF2L_IsAdminWith(kaiser, ADMFLAG_BAN), "root has every flag");
}

public void Test_ActivityOfTheConsoleIsToldAfterConsole() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_ShowActivity(0, "did a thing");
	Assert.ConsoleContains(PREFIX ... "did a thing");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "Console: did a thing");
}

public void Test_ActivityOfAPlayerIsToldAsSmShowActivitySays() {
	int kaiser = Runner.ConnectClient("kaiser");
	int mirai = Runner.ConnectClient("mirai");
	int tobi = Runner.ConnectClient("tobi");
	SetUserFlagBits(kaiser, ADMFLAG_GENERIC);
	SetUserFlagBits(tobi, ADMFLAG_GENERIC);
	ETF2L_ShowActivity(kaiser, "did a thing");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, PREFIX ... "did a thing");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Chat, ": did a thing"), "the actor without a name");
	Assert.ClientReceived(mirai, RunnerMessage_Chat, PREFIX ... "ADMIN: did a thing", "a player without the name");
	Assert.ClientReceived(tobi, RunnerMessage_Chat, PREFIX ... "kaiser: did a thing", "an admin with the name");
}

public void Test_ActivityKeepsTheCodesOfTheAdminsName() {
	int faker = Runner.ConnectClient("{admin}ADMIN:star:");
	int tobi = Runner.ConnectClient("tobi");
	SetUserFlagBits(faker, ADMFLAG_GENERIC);
	SetUserFlagBits(tobi, ADMFLAG_GENERIC);
	ETF2L_ShowActivity(faker, "{success}did a thing");
	char chat[256];
	GetLastChat(tobi, chat, sizeof(chat));
	Assert.StrEqual(chat, "\x01\x075B7BB0[ETF2L|Test]\x01 \x03{admin}ADMIN:star:\x01: \x079EC34Fdid a thing");
}

public void Test_ActivityOfANonAdminIsSignedPlayer() {
	int kaiser = Runner.ConnectClient("kaiser");
	int mirai = Runner.ConnectClient("mirai");
	ETF2L_ShowActivity(kaiser, "did a thing");
	Assert.ClientReceived(mirai, RunnerMessage_Chat, PREFIX ... "PLAYER: did a thing");
}

public void Test_ConsoleMessagesArePlain() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_PrintToConsole(kaiser, "{highlight}console :star: plain");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "console \xE2\x98\x85 plain");
	ETF2L_PrintToServer("{value}server :check:");
	Assert.ConsoleContains(PREFIX ... "server \xE2\x9C\x93");
	ETF2L_PrintToConsole(0, "to the server");
	Assert.ConsoleContains(PREFIX ... "to the server");
}

public void Test_FormatPlainHasThePrefixWithoutColors() {
	char line[256];
	ETF2L_FormatPlain("{error}broke :cross:", line, sizeof(line));
	Assert.StrEqual(line, PREFIX ... "broke \xE2\x9C\x97");
}

public void Test_EmotesHaveTheirSymbols() {
	char glyph[ETF2L_EMOTE_GLYPH_LENGTH] = "?";
	Assert.True(ETF2L_GetEmote("heart", glyph, sizeof(glyph)));
	Assert.StrEqual(glyph, "\xE2\x99\xA5");
	Assert.False(ETF2L_GetEmote("nope", glyph, sizeof(glyph)), "no such emote");
	Assert.StrEqual(glyph, "\xE2\x99\xA5", "left alone");
	Assert.Equal(ETF2L_GetEmoteCount(), EMOTE_COUNT);
	char code[ETF2L_EMOTE_CODE_LENGTH];
	ETF2L_GetEmoteAt(EMOTE_COUNT - 1, code, sizeof(code), glyph, sizeof(glyph));
	Assert.StrEqual(code, "ten");
}

public void Test_HexColorsAreSixHexDigits() {
	Assert.True(ETF2L_IsHexColor("abcDEF"));
	Assert.True(ETF2L_IsHexColor("012345"));
	Assert.False(ETF2L_IsHexColor("12345"), "five digits");
	Assert.False(ETF2L_IsHexColor("1234567"), "seven digits");
	Assert.False(ETF2L_IsHexColor("12345g"), "not hex");
	Assert.False(ETF2L_IsHexColor("#12345"), "with #");
}
