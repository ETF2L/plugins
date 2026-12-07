/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Where the plugin's lines go: to the server console for client 0, else to
 * the client's chat and console. Chat cannot be copied, so a line that holds
 * something to type goes to the console as it is, without prefix or colors,
 * and chat gets it highlighted.
 */

#if defined _etf2l_connect_output_included
#endinput
#endif
#define _etf2l_connect_output_included

// A connect command fits one chat line of the ETF2L stocks, 250 bytes. The
// longest line that carries one, the English offer, spends 93 on the
// leading color byte, the prefix "[ETF2L|Connect] " in color, its text and
// the highlight, which leaves 157 to the command; Address_FormatConnect
// takes the buffer's size less two.
#define CONNECT_COMMAND_LENGTH 159
#define CONSOLE_LINE_LENGTH 512
#define HIGHLIGHT_LENGTH 24

/**
 * A phrase in chat and in the console, in the color of a role (empty for
 * none). A connect command it holds is highlighted in chat, and the console
 * gets the line as it is, to copy; a line without one gets the prefix there.
 */
void Output_Tell(int client, const char[] color, const char[] phrase, const char[] command = "") {
	if (command[0] != '\0') {
		char text[CONSOLE_LINE_LENGTH];
		FormatEx(text, sizeof(text), "%T", phrase, client == 0 ? LANG_SERVER : client, command);
		Output_CopyableLine(client, text);
	} else {
		ETF2L_PrintToConsole(client, "%s%t", color, phrase);
	}
	if (client == 0) {
		return;
	}
	char highlighted[CONNECT_COMMAND_LENGTH + HIGHLIGHT_LENGTH];
	Output_Highlight(command, highlighted, sizeof(highlighted));
	ETF2L_PrintToChat(client, "%s%t", color, phrase, highlighted);
}

/**
 * A phrase as a warning reply, in chat or in the console where the command
 * came from.
 */
void Output_Reply(int client, const char[] phrase) {
	ETF2L_Reply(client, "{warning}%t", phrase);
}

/**
 * The hint in chat that the lines to copy are in the console; none for the
 * server console, which has only the console.
 */
void Output_CopyHint(int client) {
	if (client == 0) {
		return;
	}
	ETF2L_PrintToChat(client, "{muted}%t", "Copy From Console");
}

/**
 * The text in the highlight color, for an argument of a chat phrase. The
 * text is escaped, as a command holds a password and an address of the
 * server's settings, whose codes and emotes stay text.
 */
void Output_Highlight(const char[] text, char[] colored, int maxlength) {
	char escaped[CONNECT_COMMAND_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(text, escaped, sizeof(escaped));
	FormatEx(colored, maxlength, "{highlight}%s{default}", escaped);
}

/**
 * A line in the console as it is, without prefix or colors: to copy, or a
 * row of a table such as status's.
 */
void Output_CopyableLine(int client, const char[] text) {
	// no critic (ProhibitRawOutput) - a prefix would break the copy
	if (client == 0) {
		PrintToServer("%s", text);
		return;
	}
	PrintToConsole(client, "%s", text);
}
