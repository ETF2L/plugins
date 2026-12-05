/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Who asked, and where their answers go: an Asker is the client or the
 * server console that gave a command, and whether it was typed in chat.
 * Answers arrive a few frames after the command, after git has answered,
 * so an Asker is kept or packed until then; an answer to a client who left
 * is dropped. Answers are formatted in the asker's language and go to chat
 * for a command typed in chat, else to the console. A list in chat shows
 * at most MAX_CHAT_LINES lines and points to the console, which gets all
 * of them.
 *
 * Prints with the chat stocks of etf2l.inc, which the plugin includes
 * before it, with the etf2l plugin optional.
 */

#if defined _etf2l_configs_asker_included
#endinput
#endif
#define _etf2l_configs_asker_included

#define MAX_CHAT_LINES     5
#define ANSWER_LINE_LENGTH 1024

/** Where an answer goes that arrives after its command returned. */
enum struct Asker {
	int userid; /**< 0 for the server console */
	ReplySource source;
	bool thenCheck; /**< after the status, the settings check of the last ETF2L config (verify) */
}

/** The asker of the command running now: client 0 is the server console. */
stock void Asker_OfCommand(int client, Asker asker) {
	asker.userid = client == 0 ? 0 : GetClientUserId(client);
	asker.source = GetCmdReplySource();
	asker.thenCheck = false;
}

/** A client, by their userid, as an asker whose answers go to chat, as for a panel's key or a notice. */
stock void Asker_InChat(int userid, Asker asker) {
	asker.userid = userid;
	asker.source = SM_REPLY_TO_CHAT;
	asker.thenCheck = false;
}

stock void Asker_Write(Asker asker, DataPack pack) {
	pack.WriteCell(asker.userid);
	pack.WriteCell(asker.source);
	pack.WriteCell(asker.thenCheck);
}

stock void Asker_Read(DataPack pack, Asker asker) {
	asker.userid = pack.ReadCell();
	asker.source = pack.ReadCell();
	asker.thenCheck = pack.ReadCell();
}

/**
 * The client of an asker, 0 for the server console and for a client who
 * left or is not in game, such as one reconnecting during a map change.
 */
stock int AskerClient(Asker asker) {
	int client = GetClientOfUserId(asker.userid);
	if (client == 0 || !IsClientInGame(client)) {
		return 0;
	}
	return client;
}

/** Whether a client asked and is no longer there to read the answer. */
stock bool IsAskerGone(Asker asker) {
	return asker.userid != 0 && AskerClient(asker) == 0;
}

/** The language of an asker: the client's, or the server's for the console. */
stock int AskerLanguage(Asker asker) {
	int client = AskerClient(asker);
	return client == 0 ? LANG_SERVER : client;
}

/**
 * Makes the asker's language the one of the next format, for an answer
 * that formats its own text, such as one with its arguments.
 *
 * @return          False when the asker left: nothing is to be answered.
 */
stock bool Asker_BeginAnswer(Asker asker) {
	if (IsAskerGone(asker)) {
		return false;
	}
	SetGlobalTransTarget(AskerLanguage(asker));
	return true;
}

/** Prints an answer formatted after Asker_BeginAnswer where the asker's command came from. */
stock void Asker_Print(Asker asker, const char[] text) {
	int client = AskerClient(asker);
	if (asker.userid == 0) {
		ETF2L_PrintToServer("%s", text);
	} else if (asker.source == SM_REPLY_TO_CHAT) {
		ETF2L_PrintToChat(client, "%s", text);
	} else {
		ETF2L_PrintToConsole(client, "%s", text);
	}
}

/** Prints to where the asker's command came from, in their language; nothing when they left. */
stock void Answer(Asker asker, const char[] format, any ...) {
	if (!Asker_BeginAnswer(asker)) {
		return;
	}
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 3);
	Asker_Print(asker, text);
}

/**
 * Prints a heading and a list of lines, already in the asker's language,
 * to the asker: in chat at most MAX_CHAT_LINES of them and a pointer to the
 * console, which then gets the heading and all of them; in a console all of
 * them. Heading and lines may have colors, which a console leaves out.
 */
stock void AnswerLines(Asker asker, const char[] heading, ArrayList lines) {
	if (IsAskerGone(asker)) {
		return;
	}
	Answer(asker, "%s", heading);
	bool isChat = asker.userid != 0 && asker.source == SM_REPLY_TO_CHAT;
	char line[ANSWER_LINE_LENGTH];
	if (!isChat) {
		for (int i = 0; i < lines.Length; i++) {
			lines.GetString(i, line, sizeof(line));
			Answer(asker, "  %s", line);
		}
		return;
	}

	int client = AskerClient(asker);
	bool isLong = lines.Length > MAX_CHAT_LINES;
	if (isLong) {
		ETF2L_PrintToConsole(client, "%s", heading);
	}
	for (int i = 0; i < lines.Length; i++) {
		lines.GetString(i, line, sizeof(line));
		if (i < MAX_CHAT_LINES) {
			ETF2L_PrintToChat(client, "%s", line);
		}
		if (isLong) {
			char row[ANSWER_LINE_LENGTH];
			ETF2L_ExpandMessage(line, row, sizeof(row), false, false);
			PrintToConsole(client, "  %s", row); // no critic (ProhibitRawOutput) - a row under the heading
		}
	}
	if (isLong) {
		ETF2L_PrintToChat(client, "{muted}%t", "More in console", lines.Length - MAX_CHAT_LINES);
	}
}
