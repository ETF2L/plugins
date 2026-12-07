/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Answers that arrive after their command returned: an ETF2LAsker is the
 * client or the server console that gave a command, and whether it was
 * typed in chat. It is kept, or packed into a DataPack, until the answer is
 * there; an answer to a client who left is dropped. Answers are formatted
 * in the asker's language and go to chat for a command typed in chat, else
 * to the console. A list in chat shows at most ETF2L_ASKER_CHAT_LINES lines
 * and points to the console, which gets all of them; that pointer is a
 * phrase of etf2l-common.phrases.txt, which a plugin using
 * ETF2L_AnswerLines loads.
 */

#if defined _etf2l_asker_included
#endinput
#endif
#define _etf2l_asker_included

#define ETF2L_ASKER_CHAT_LINES  5
#define ETF2L_ASKER_LINE_LENGTH 1024

/** Where an answer goes that arrives after its command returned. */
enum struct ETF2LAsker {
	int userid; /**< 0 for the server console */
	ReplySource source;
}

/**
 * The asker of the command running now; client 0 is the server console.
 */
stock void ETF2L_AskerOfCommand(int client, ETF2LAsker asker) {
	asker.userid = client == 0 ? 0 : GetClientUserId(client);
	asker.source = GetCmdReplySource();
}

/**
 * A client, by their userid, as an asker whose answers go to chat, as for a
 * panel's key or a notice.
 */
stock void ETF2L_AskerInChat(int userid, ETF2LAsker asker) {
	asker.userid = userid;
	asker.source = SM_REPLY_TO_CHAT;
}

/**
 * Writes an asker into a pack, for ETF2L_ReadAsker.
 */
stock void ETF2L_WriteAsker(ETF2LAsker asker, DataPack pack) {
	pack.WriteCell(asker.userid);
	pack.WriteCell(asker.source);
}

/**
 * Reads an asker ETF2L_WriteAsker wrote.
 */
stock void ETF2L_ReadAsker(DataPack pack, ETF2LAsker asker) {
	asker.userid = pack.ReadCell();
	asker.source = pack.ReadCell();
}

/**
 * The client of an asker, 0 for the server console and for a client who
 * left or is not in game, such as one reconnecting during a map change.
 */
stock int ETF2L_GetAskerClient(ETF2LAsker asker) {
	int client = GetClientOfUserId(asker.userid);
	if (client == 0 || !IsClientInGame(client)) {
		return 0;
	}
	return client;
}

/**
 * Whether a client asked and is no longer there to read the answer.
 */
stock bool ETF2L_IsAskerGone(ETF2LAsker asker) {
	return asker.userid != 0 && ETF2L_GetAskerClient(asker) == 0;
}

/**
 * The language of an asker: the client's, or the server's for the console.
 */
stock int ETF2L_GetAskerLanguage(ETF2LAsker asker) {
	int client = ETF2L_GetAskerClient(asker);
	return client == 0 ? LANG_SERVER : client;
}

/**
 * Makes the asker's language the one of the next format, for an answer
 * that formats its own text, such as one with its arguments.
 *
 * @return           False when the asker left: nothing is to be answered.
 */
stock bool ETF2L_BeginAnswer(ETF2LAsker asker) {
	if (ETF2L_IsAskerGone(asker)) {
		return false;
	}
	SetGlobalTransTarget(ETF2L_GetAskerLanguage(asker));
	return true;
}

/**
 * Prints a text, formatted after ETF2L_BeginAnswer, where the asker's
 * command came from.
 */
stock void ETF2L_PrintToAsker(ETF2LAsker asker, const char[] text) {
	if (asker.userid == 0) {
		ETF2L_PrintToServer("%s", text);
		return;
	}
	int client = ETF2L_GetAskerClient(asker);
	if (client == 0) {
		return;
	}
	if (asker.source == SM_REPLY_TO_CHAT) {
		ETF2L_PrintToChat(client, "%s", text);
		return;
	}
	ETF2L_PrintToConsole(client, "%s", text);
}

/**
 * Prints to where the asker's command came from, in their language;
 * nothing when they left.
 */
stock void ETF2L_Answer(ETF2LAsker asker, const char[] format, any ...) {
	if (!ETF2L_BeginAnswer(asker)) {
		return;
	}
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 3);
	ETF2L_PrintToAsker(asker, text);
}

/**
 * Prints a heading and a list of lines, already in the asker's language,
 * to the asker: in chat at most ETF2L_ASKER_CHAT_LINES of them and a
 * pointer to the console, which then gets the heading and all of them; in
 * a console all of them. Heading and lines may have colors, which a console
 * leaves out.
 */
stock void ETF2L_AnswerLines(ETF2LAsker asker, const char[] heading, ArrayList lines) {
	if (ETF2L_IsAskerGone(asker)) {
		return;
	}
	ETF2L_Answer(asker, "%s", heading);
	bool isChat = asker.userid != 0 && asker.source == SM_REPLY_TO_CHAT;
	if (!isChat) {
		for (int i = 0; i < lines.Length; i++) {
			char line[ETF2L_ASKER_LINE_LENGTH];
			lines.GetString(i, line, sizeof(line));
			ETF2L_Answer(asker, "  %s", line);
		}
		return;
	}

	int client = ETF2L_GetAskerClient(asker);
	bool isLong = lines.Length > ETF2L_ASKER_CHAT_LINES;
	if (isLong) {
		ETF2L_PrintToConsole(client, "%s", heading);
	}
	for (int i = 0; i < lines.Length; i++) {
		char line[ETF2L_ASKER_LINE_LENGTH];
		lines.GetString(i, line, sizeof(line));
		if (i < ETF2L_ASKER_CHAT_LINES) {
			ETF2L_PrintToChat(client, "%s", line);
		}
		if (isLong) {
			char row[ETF2L_ASKER_LINE_LENGTH];
			ETF2L_ExpandMessage(line, row, sizeof(row), false, false);
			PrintToConsole(client, "  %s", row); // no critic (ProhibitRawOutput) - a row under the heading
		}
	}
	if (isLong) {
		ETF2L_PrintToChat(client, "{muted}%t", "ETF2L common: More in console", lines.Length - ETF2L_ASKER_CHAT_LINES);
	}
}
