/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The messages of the ETF2L plugins: every chat and console line goes
 * through these functions, which put the prefix in front, turn the color
 * roles of colors.inc and the emotes of emotes.inc into what the client
 * draws and format each recipient's message in their language, so that %t
 * and %T work as in SourceMod's PrintToChat.
 *
 * The prefix is the ETF2L plugin's (ETF2L_GetPrefix), by default
 * "{etf2l}[ETF2L{tag}]{default}", where {tag} is "|" and the tag the
 * plugin set with ETF2L_SetTag, or nothing. Without the ETF2L plugin a
 * message has no prefix, only "[tag]" in the color of {etf2l} when the
 * plugin set a tag. Consoles and logs get the prefix and message without
 * colors, the emotes kept.
 *
 * A chat message longer than a chat line takes several lines, split
 * between words, each with the prefix and the color the line before ended
 * in. The ...Ex functions name the player the message is about, whose team
 * color {team} is; without one {team} is {default}.
 *
 * Codes and emotes are expanded in the whole formatted message, the
 * arguments included; text from outside the plugin goes in escaped
 * (escape.inc).
 */

#if defined _etf2l_chat_included
#endinput
#endif
#define _etf2l_chat_included

#include <etf2l/colors>
#include <etf2l/emotes>
#include <etf2l/escape>

// A formatted message before its colors and emotes are expanded.
#define ETF2L_MESSAGE_LENGTH 1024
// What one chat line may hold in bytes, colors included: SayText2 carries
// at most 255 bytes, the author and chat bytes and the terminator among
// them.
#define ETF2L_CHAT_LINE_BYTES 250
#define ETF2L_TAG_LENGTH 32
#define ETF2L_PREFIX_LENGTH 128
// The longest {...} the expansion looks at: "{#RRGGBB}" and the role names.
#define ETF2L_TAG_NAME_MAX 15
static char s_Tag[ETF2L_TAG_LENGTH];

/**
 * Sets the calling plugin's tag, shown in the prefix as "[ETF2L|tag]", or
 * "[tag]" without the ETF2L plugin. An empty tag removes it.
 */
stock void ETF2L_SetTag(const char[] tag) {
	strcopy(s_Tag, sizeof(s_Tag), tag);
}

/**
 * The calling plugin's tag, empty when it has none.
 */
stock void ETF2L_GetTag(char[] tag, int maxlength) {
	strcopy(tag, maxlength, s_Tag);
}

/**
 * The prefix of the calling plugin's messages before it is expanded, with
 * its roles and with {tag} replaced; empty when there is none.
 */
stock void ETF2L_GetPrefixTemplate(char[] prefix, int maxlength) {
	if (!ETF2L_IsPluginNativeAvailable("ETF2L_GetPrefix")) {
		if (s_Tag[0] == '\0') {
			prefix[0] = '\0';
			return;
		}
		FormatEx(prefix, maxlength, "{etf2l}[%s]{default}", s_Tag);
		return;
	}
	ETF2L_GetPrefix(prefix, maxlength);
	char tag[ETF2L_TAG_LENGTH + 1] = "";
	if (s_Tag[0] != '\0') {
		FormatEx(tag, sizeof(tag), "|%s", s_Tag);
	}
	ReplaceString(prefix, maxlength, "{tag}", tag);
}

/**
 * Expands a message for chat or for a console: the roles, {default},
 * {team} and {#RRGGBB} become colors in chat and nothing in a console, and
 * the emotes become their symbols in both. A {...} or :...: that names
 * nothing stays as it is, and so does all of a text escaped with
 * ETF2L_Escape. Raw control characters, SourceMod's color bytes among
 * them, are dropped, except the tab.
 *
 * @param text        The message.
 * @param out         Buffer for the expanded message.
 * @param maxlength   Size of the buffer; what does not fit is cut off.
 * @param forChat     True for chat, false for a console or a log.
 * @param hasSubject  Whether the message is about a player, whose team
 *                    color {team} is; {default} otherwise.
 */
stock void ETF2L_ExpandMessage(const char[] text, char[] out, int maxlength, bool forChat, bool hasSubject) {
	int written = 0;
	int read = 0;
	bool isEscaped = false;
	while (text[read] != '\0') {
		if (text[read] == ETF2L_ESCAPE_START || text[read] == ETF2L_ESCAPE_END) {
			isEscaped = text[read] == ETF2L_ESCAPE_START;
			read++;
			continue;
		}
		char replacement[16];
		int consumed =
			isEscaped ? 0 : ETF2L_ExpandAt(text, read, replacement, sizeof(replacement), forChat, hasSubject);
		if (consumed > 0) {
			written = ETF2L_Append(out, maxlength, written, replacement);
			read += consumed;
			continue;
		}
		int byte = text[read] & 0xFF;
		if (byte < ' ' && byte != '\t') {
			// A raw color code is dropped with its digits.
			read += byte == 0x07 || byte == 0x08 ? ETF2L_PresentTokenLength(text, read) : 1;
			continue;
		}
		char single[2];
		single[0] = text[read];
		written = ETF2L_Append(out, maxlength, written, single);
		read++;
	}
	out[written < maxlength ? written : maxlength - 1] = '\0';
}

// The replacement of a tag or emote that starts at text[at], and the number
// of characters it covers; 0 when nothing starts there.
static int ETF2L_ExpandAt(const char[] text, int at, char[] replacement, int maxlength, bool forChat,
                          bool hasSubject) {
	char opener = text[at];
	if (opener != '{' && opener != ':') {
		return 0;
	}
	char closer = opener == '{' ? '}' : ':';
	char name[ETF2L_TAG_NAME_MAX + 1];
	int length = 0;
	while (length < ETF2L_TAG_NAME_MAX && text[at + 1 + length] != '\0' && text[at + 1 + length] != closer) {
		name[length] = text[at + 1 + length];
		length++;
	}
	if (length == 0 || text[at + 1 + length] != closer) {
		return 0;
	}
	name[length] = '\0';
	int covered = length + 2;

	if (opener == ':') {
		return ETF2L_GetEmote(name, replacement, maxlength) ? covered : 0;
	}
	if (StrEqual(name, "default")) {
		strcopy(replacement, maxlength, forChat ? "\x01" : "");
		return covered;
	}
	if (StrEqual(name, "team")) {
		strcopy(replacement, maxlength, forChat ? (hasSubject ? "\x03" : "\x01") : "");
		return covered;
	}
	char color[ETF2L_COLOR_LENGTH];
	bool isColor = name[0] == '#' ? ETF2L_IsHexColor(name[1]) : ETF2L_GetRoleColor(name, color, sizeof(color));
	if (!isColor) {
		return 0;
	}
	if (name[0] == '#') {
		strcopy(color, sizeof(color), name[1]);
	}
	if (forChat) {
		FormatEx(replacement, maxlength, "\x07%s", color);
	} else {
		replacement[0] = '\0';
	}
	return covered;
}

// The number of bytes of the raw color code or UTF-8 character at
// text[at], as far as the text has them.
static int ETF2L_PresentTokenLength(const char[] text, int at) {
	int length = ETF2L_TokenLength(text, at);
	for (int i = 1; i < length; i++) {
		if (text[at + i] == '\0') {
			return i;
		}
	}
	return length;
}

// Appends text at written, as far as it fits, and returns the new length.
static int ETF2L_Append(char[] out, int maxlength, int written, const char[] text) {
	for (int i = 0; text[i] != '\0' && written < maxlength - 1; i++) {
		out[written++] = text[i];
	}
	return written;
}

// The number of bytes the chat code or UTF-8 character at text[at] takes,
// which a line is never split inside.
static int ETF2L_TokenLength(const char[] text, int at) {
	int first = text[at] & 0xFF;
	if (first == 0x07) {
		return 7;
	}
	if (first == 0x08) {
		return 9;
	}
	if (first >= 0xF0) {
		return 4;
	}
	if (first >= 0xE0) {
		return 3;
	}
	if (first >= 0xC0) {
		return 2;
	}
	return 1;
}

// Where the line that starts at text[start] ends: the whole rest when it
// fits in budget bytes, else the last space that fits or the space right
// after it, else as much as fits without cutting a color or a character
// apart.
static int ETF2L_LineEnd(const char[] text, int start, int budget) {
	int at = start;
	int lastSpace = -1;
	while (text[at] != '\0') {
		int length = ETF2L_TokenLength(text, at);
		if (at + length - start > budget) {
			// A word that ends right at the budget still fits.
			if (text[at] == ' ' && at > start) {
				lastSpace = at;
			}
			break;
		}
		if (text[at] == ' ') {
			lastSpace = at;
		}
		at += length;
	}
	if (text[at] == '\0' || lastSpace <= start) {
		return at > start ? at : start + ETF2L_TokenLength(text, start);
	}
	return lastSpace;
}

// The last color code in text[start, end), copied to color; color is left
// alone when there is none.
static void ETF2L_LastColor(const char[] text, int start, int end, char[] color, int maxlength) {
	int at = start;
	while (at < end) {
		int length = ETF2L_TokenLength(text, at);
		int first = text[at] & 0xFF;
		if (first == 0x07 || first == 0x08) {
			strcopy(color, maxlength < length + 1 ? maxlength : length + 1, text[at]);
		} else if (first >= 0x01 && first <= 0x06) {
			color[0] = text[at];
			color[1] = '\0';
		}
		at += length;
	}
}

// Sends one chat line to a client through SayText2, whose author's team
// color \x03 is.
static void ETF2L_SendChatLine(int recipient, int author, const char[] line) {
	int clients[1];
	clients[0] = recipient;
	BfWrite message = UserMessageToBfWrite(StartMessage("SayText2", clients, 1,
	                                                    USERMSG_RELIABLE | USERMSG_BLOCKHOOKS));
	message.WriteByte(author);
	message.WriteByte(true);
	message.WriteString(line);
	EndMessage();
}

/**
 * Whether a client is sent chat messages: a player in game, or SourceTV or
 * Replay, which carry chat into their demos and broadcasts; not a bot.
 */
stock bool ETF2L_IsChatRecipient(int client) {
	return IsClientInGame(client) && (!IsFakeClient(client) || IsClientSourceTV(client) || IsClientReplay(client));
}

static void ETF2L_CheckSubject(int subject) {
	if (subject < 1 || subject > MaxClients || !IsClientInGame(subject)) {
		ThrowError("The player the message is about, client %d, is not in game", subject);
	}
}

static void ETF2L_CheckRecipient(int client) {
	if (client < 1 || client > MaxClients) {
		ThrowError("Invalid client index %d", client);
	}
	if (!IsClientInGame(client)) {
		ThrowError("Client %d is not in game", client);
	}
}

/**
 * Sends a formatted message to a client's chat, with the prefix, colors and
 * emotes, split over several lines when it is too long for one. A bot
 * gets nothing (ETF2L_IsChatRecipient).
 *
 * @param client     The recipient.
 * @param subject    The player the message is about, 0 for none.
 * @param text       The message, already formatted for the recipient.
 * @error            Recipient or subject not in game.
 */
stock void ETF2L_SendChat(int client, int subject, const char[] text) {
	ETF2L_CheckRecipient(client);
	if (subject != 0) {
		ETF2L_CheckSubject(subject);
	}
	if (!ETF2L_IsChatRecipient(client)) {
		return;
	}
	char body[ETF2L_MESSAGE_LENGTH * 2];
	ETF2L_ExpandMessage(text, body, sizeof(body), true, subject != 0);
	ETF2L_SendExpandedChat(client, subject, body);
}

// Sends a message whose colors and emotes are expanded already to a
// recipient's chat, with the prefix, split over as many lines as it takes.
static void ETF2L_SendExpandedChat(int client, int subject, const char[] body) {
	bool hasSubject = subject != 0;
	char template[ETF2L_PREFIX_LENGTH];
	ETF2L_GetPrefixTemplate(template, sizeof(template));
	char prefix[ETF2L_PREFIX_LENGTH * 2];
	ETF2L_ExpandMessage(template, prefix, sizeof(prefix), true, hasSubject);
	if (prefix[0] != '\0') {
		StrCat(prefix, sizeof(prefix), " ");
	}

	// "\x01" first, so that the client reads the colors of the line.
	int budget = ETF2L_CHAT_LINE_BYTES - 1 - strlen(prefix);
	if (budget < 32) {
		ThrowError("The prefix \"%s\" leaves too little of a chat line for the message", template);
	}
	int author = hasSubject ? subject : client;
	char color[10] = "";
	int start = 0;
	while (body[start] != '\0') {
		int lineBudget = budget - strlen(color);
		int end = ETF2L_LineEnd(body, start, lineBudget);
		char line[ETF2L_CHAT_LINE_BYTES + 1];
		FormatEx(line, sizeof(line), "\x01%s%s", prefix, color);
		int length = strlen(line);
		for (int i = start; i < end && length < sizeof(line) - 1; i++) {
			line[length++] = body[i];
		}
		line[length] = '\0';
		ETF2L_SendChatLine(client, author, line);

		ETF2L_LastColor(body, start, end, color, sizeof(color));
		start = end;
		while (body[start] == ' ') {
			start++;
		}
	}
}

/**
 * The message as a console or log line: the prefix and message without
 * colors, the emotes kept.
 */
stock void ETF2L_FormatPlain(const char[] text, char[] line, int maxlength) {
	char template[ETF2L_PREFIX_LENGTH];
	ETF2L_GetPrefixTemplate(template, sizeof(template));
	char prefix[ETF2L_PREFIX_LENGTH];
	ETF2L_ExpandMessage(template, prefix, sizeof(prefix), false, false);
	char body[ETF2L_MESSAGE_LENGTH * 2];
	ETF2L_ExpandMessage(text, body, sizeof(body), false, false);
	FormatEx(line, maxlength, "%s%s%s", prefix, prefix[0] != '\0' ? " " : "", body);
}

// ------------------------------------------------------------------- chat

/**
 * Prints a message to a client's chat, formatted in their language.
 *
 * @error            Invalid client index or client not in game.
 */
stock void ETF2L_PrintToChat(int client, const char[] format, any ...) {
	ETF2L_CheckRecipient(client);
	SetGlobalTransTarget(client);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 3);
	ETF2L_SendChat(client, 0, text);
}

/**
 * Prints a message about a player to a client's chat; {team} is that
 * player's team color.
 *
 * @param client     The recipient.
 * @param subject    The player the message is about, 0 for a message about
 *                   nobody.
 * @error            Recipient not in game, or subject not 0 and not in game.
 */
stock void ETF2L_PrintToChatEx(int client, int subject, const char[] format, any ...) {
	ETF2L_CheckRecipient(client);
	SetGlobalTransTarget(client);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 4);
	ETF2L_SendChat(client, subject, text);
}

/**
 * Prints a message to every player's chat, each in their language, and to
 * SourceTV and Replay.
 */
stock void ETF2L_PrintToChatAll(const char[] format, any ...) {
	for (int client = 1; client <= MaxClients; client++) {
		if (!ETF2L_IsChatRecipient(client)) {
			continue;
		}
		SetGlobalTransTarget(client);
		char text[ETF2L_MESSAGE_LENGTH];
		VFormat(text, sizeof(text), format, 2);
		ETF2L_SendChat(client, 0, text);
	}
}

/**
 * Prints a message about a player to every player's chat.
 *
 * @error            Subject not in game.
 */
stock void ETF2L_PrintToChatAllEx(int subject, const char[] format, any ...) {
	ETF2L_CheckSubject(subject);
	for (int client = 1; client <= MaxClients; client++) {
		if (!ETF2L_IsChatRecipient(client)) {
			continue;
		}
		SetGlobalTransTarget(client);
		char text[ETF2L_MESSAGE_LENGTH];
		VFormat(text, sizeof(text), format, 3);
		ETF2L_SendChat(client, subject, text);
	}
}

/**
 * Prints a message to the chat of every player of a team.
 *
 * @param team       The team's index (2 RED, 3 BLU, 1 spectators).
 */
stock void ETF2L_PrintToTeam(int team, const char[] format, any ...) {
	for (int client = 1; client <= MaxClients; client++) {
		if (!ETF2L_IsChatRecipient(client) || GetClientTeam(client) != team) {
			continue;
		}
		SetGlobalTransTarget(client);
		char text[ETF2L_MESSAGE_LENGTH];
		VFormat(text, sizeof(text), format, 3);
		ETF2L_SendChat(client, 0, text);
	}
}

/**
 * Prints a message about a player to the chat of every player of a team.
 *
 * @error            Subject not in game.
 */
stock void ETF2L_PrintToTeamEx(int team, int subject, const char[] format, any ...) {
	ETF2L_CheckSubject(subject);
	for (int client = 1; client <= MaxClients; client++) {
		if (!ETF2L_IsChatRecipient(client) || GetClientTeam(client) != team) {
			continue;
		}
		SetGlobalTransTarget(client);
		char text[ETF2L_MESSAGE_LENGTH];
		VFormat(text, sizeof(text), format, 4);
		ETF2L_SendChat(client, subject, text);
	}
}

/**
 * Whether a client is an admin with one of the flags, or a root admin;
 * with flags 0 whether they are an admin at all.
 */
stock bool ETF2L_IsAdminWith(int client, int flags) {
	int has = GetUserFlagBits(client);
	if (has & ADMFLAG_ROOT) {
		return true;
	}
	return flags == 0 ? has != 0 : (has & flags) != 0;
}

/**
 * Prints a message to the chat of every admin with one of the flags (any
 * admin for 0); root admins always get it.
 */
stock void ETF2L_PrintToAdmins(int flags, const char[] format, any ...) {
	for (int client = 1; client <= MaxClients; client++) {
		if (!ETF2L_IsChatRecipient(client) || !ETF2L_IsAdminWith(client, flags)) {
			continue;
		}
		SetGlobalTransTarget(client);
		char text[ETF2L_MESSAGE_LENGTH];
		VFormat(text, sizeof(text), format, 3);
		ETF2L_SendChat(client, 0, text);
	}
}

/**
 * Prints a message about a player to the chat of every admin with one of
 * the flags.
 *
 * @error            Subject not in game.
 */
stock void ETF2L_PrintToAdminsEx(int flags, int subject, const char[] format, any ...) {
	ETF2L_CheckSubject(subject);
	for (int client = 1; client <= MaxClients; client++) {
		if (!ETF2L_IsChatRecipient(client) || !ETF2L_IsAdminWith(client, flags)) {
			continue;
		}
		SetGlobalTransTarget(client);
		char text[ETF2L_MESSAGE_LENGTH];
		VFormat(text, sizeof(text), format, 4);
		ETF2L_SendChat(client, subject, text);
	}
}

// --------------------------------------------------------------- activity

// The bits of SourceMod's sm_show_activity.
#define ETF2L_ACTIVITY_NON_ADMINS 1
#define ETF2L_ACTIVITY_NON_ADMINS_NAMES 2
#define ETF2L_ACTIVITY_ADMINS 4
#define ETF2L_ACTIVITY_ADMINS_NAMES 8
#define ETF2L_ACTIVITY_ROOT_NAMES 16
#define ETF2L_ACTIVITY_DEFAULT 13

/**
 * Tells what an admin did, as SourceMod's ShowActivity2 does, with the
 * prefix and colors of ETF2L messages: the admin gets the message, the
 * others as sm_show_activity says, after the admin's name or "ADMIN"
 * ("PLAYER" for an actor without the generic admin flag, "Console" for the
 * server).
 *
 * @param client     The admin, 0 for the server console.
 * @error            Client not in game.
 */
stock void ETF2L_ShowActivity(int client, const char[] format, any ...) {
	if (client != 0) {
		ETF2L_CheckSubject(client);
	}
	SetGlobalTransTarget(client == 0 ? LANG_SERVER : client);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 3);
	if (client == 0) {
		char line[ETF2L_MESSAGE_LENGTH * 2];
		ETF2L_FormatPlain(text, line, sizeof(line));
		PrintToServer("%s", line); // no critic (ProhibitRawOutput) - the stock
	} else {
		ETF2L_SendChat(client, 0, text);
	}

	ConVar cvar = FindConVar("sm_show_activity");
	int activity = cvar == null ? ETF2L_ACTIVITY_DEFAULT : cvar.IntValue;
	bool isAdmin = client != 0 && ETF2L_IsAdminWith(client, ADMFLAG_GENERIC);
	char sign[16];
	strcopy(sign, sizeof(sign), client == 0 ? "Console" : (isAdmin ? "ADMIN" : "PLAYER"));
	for (int other = 1; other <= MaxClients; other++) {
		if (other == client || !ETF2L_IsChatRecipient(other)) {
			continue;
		}
		bool showsName;
		if (!ETF2L_ActivityReaches(other, activity, showsName)) {
			continue;
		}
		SetGlobalTransTarget(other);
		VFormat(text, sizeof(text), format, 3);
		if (showsName && client != 0) {
			ETF2L_SendActivityWithName(other, client, text);
			continue;
		}
		char line[ETF2L_MESSAGE_LENGTH + 32];
		FormatEx(line, sizeof(line), "{admin}%s{default}: %s", sign, text);
		ETF2L_SendChat(other, 0, line);
	}
}

// Sends an admin's action after the admin's name in their team color. The
// name is escaped, so that a name such as "{admin}ADMIN" cannot pass for
// the line of a hidden admin.
static void ETF2L_SendActivityWithName(int recipient, int admin, const char[] text) {
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(admin, name, sizeof(name));
	char line[ETF2L_MESSAGE_LENGTH + ETF2L_ESCAPED_NAME_LENGTH + 32];
	FormatEx(line, sizeof(line), "{team}%s{default}: %s", name, text);
	ETF2L_SendChat(recipient, admin, line);
}

// Whether sm_show_activity shows an admin's action to a player, and with
// the admin's name.
static bool ETF2L_ActivityReaches(int client, int activity, bool &showsName) {
	if (!ETF2L_IsAdminWith(client, ADMFLAG_GENERIC)) {
		showsName = (activity & ETF2L_ACTIVITY_NON_ADMINS_NAMES) != 0;
		return (activity & (ETF2L_ACTIVITY_NON_ADMINS | ETF2L_ACTIVITY_NON_ADMINS_NAMES)) != 0;
	}
	bool isRoot = (GetUserFlagBits(client) & ADMFLAG_ROOT) != 0;
	bool rootSeesName = isRoot && (activity & ETF2L_ACTIVITY_ROOT_NAMES) != 0;
	showsName = (activity & ETF2L_ACTIVITY_ADMINS_NAMES) != 0 || rootSeesName;
	return (activity & (ETF2L_ACTIVITY_ADMINS | ETF2L_ACTIVITY_ADMINS_NAMES)) != 0 || rootSeesName;
}

// ---------------------------------------------------------------- console

/**
 * Prints a message to the server console, in the server's language.
 */
stock void ETF2L_PrintToServer(const char[] format, any ...) {
	SetGlobalTransTarget(LANG_SERVER);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 2);
	char line[ETF2L_MESSAGE_LENGTH * 2];
	ETF2L_FormatPlain(text, line, sizeof(line));
	PrintToServer("%s", line); // no critic (ProhibitRawOutput) - the stock
}

/**
 * Prints a message to a client's console, or the server console for
 * client 0, in their language.
 *
 * @error            Invalid client index or client not in game.
 */
stock void ETF2L_PrintToConsole(int client, const char[] format, any ...) {
	if (client != 0) {
		ETF2L_CheckRecipient(client);
	}
	SetGlobalTransTarget(client == 0 ? LANG_SERVER : client);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 3);
	char line[ETF2L_MESSAGE_LENGTH * 2];
	ETF2L_FormatPlain(text, line, sizeof(line));
	if (client == 0) {
		PrintToServer("%s", line); // no critic (ProhibitRawOutput) - the stock
		return;
	}
	PrintToConsole(client, "%s", line); // no critic (ProhibitRawOutput) - the stock
}

// ------------------------------------------------------------------ reply

/**
 * Answers the command that is running where it was given: in chat for a
 * command typed in chat, else in the client's or the server's console.
 */
stock void ETF2L_Reply(int client, const char[] format, any ...) {
	SetGlobalTransTarget(client == 0 ? LANG_SERVER : client);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 3);
	ETF2L_ReplyText(client, 0, text);
}

/**
 * Answers the running command with a message about a player.
 *
 * @error            Subject not in game.
 */
stock void ETF2L_ReplyEx(int client, int subject, const char[] format, any ...) {
	ETF2L_CheckSubject(subject);
	SetGlobalTransTarget(client == 0 ? LANG_SERVER : client);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 4);
	ETF2L_ReplyText(client, subject, text);
}

static void ETF2L_ReplyText(int client, int subject, const char[] text) {
	if (client != 0 && GetCmdReplySource() == SM_REPLY_TO_CHAT) {
		ETF2L_SendChat(client, subject, text);
		return;
	}
	char line[ETF2L_MESSAGE_LENGTH * 2];
	ETF2L_FormatPlain(text, line, sizeof(line));
	if (client == 0) {
		PrintToServer("%s", line); // no critic (ProhibitRawOutput) - the stock
		return;
	}
	PrintToConsole(client, "%s", line); // no critic (ProhibitRawOutput) - the stock
}
