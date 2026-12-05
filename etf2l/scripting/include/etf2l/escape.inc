/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Escaped text in ETF2L messages: the message stocks expand codes and
 * emotes in the whole formatted message, the arguments included, since a
 * message is formatted before it is expanded. Text from outside the plugin
 * (player names, ETF2L's data, map names, command arguments) goes in
 * through ETF2L_Escape or ETF2L_GetEscapedName, which mark it so that its
 * codes and emotes stay text.
 */

#if defined _etf2l_escape_included
#endinput
#endif
#define _etf2l_escape_included

// The bytes that open and close an escaped text, in which nothing is
// expanded: control characters, which the expansion drops otherwise and
// ETF2L_Escape drops from the text it marks, so no text can close the mark
// early.
#define ETF2L_ESCAPE_START '\x0E'
#define ETF2L_ESCAPE_END '\x0F'
// What ETF2L_Escape adds to a text: the two marks.
#define ETF2L_ESCAPE_BYTES 2
// The longest text ETF2L_Escape marks; the rest is cut.
#define ETF2L_ESCAPE_TEXT_LENGTH 1024
// A buffer for a player's name from ETF2L_GetEscapedName.
#define ETF2L_ESCAPED_NAME_LENGTH (MAX_NAME_LENGTH + ETF2L_ESCAPE_BYTES)

/**
 * Marks a text from outside the plugin, such as a team name from ETF2L's
 * API, a map name or a command argument, so that its codes and emotes stay
 * text in a message: "{admin}x" is shown as "{admin}x", not as "x" in the
 * admin color. Format the result into the message with %s, directly or as
 * a phrase's {1:s}. Control characters are dropped, except the tab.
 *
 * The result is meant for the message stocks only: it holds two control
 * bytes that only they remove. Do not cut it with a precision such as
 * "%.10s", which would leave the rest of the message unexpanded.
 *
 * @param text       The outside text; out may be the same buffer.
 * @param out        Buffer for the escaped text.
 * @param maxlength  Size of the buffer, at least ETF2L_ESCAPE_BYTES + 1;
 *                   a text that does not fit is cut between characters,
 *                   and the mark is always closed.
 * @error            A buffer too small for the marks.
 */
stock void ETF2L_Escape(const char[] text, char[] out, int maxlength) {
	if (maxlength < ETF2L_ESCAPE_BYTES + 1) {
		ThrowError("A buffer of %d bytes cannot hold an escaped text", maxlength);
	}
	char copy[ETF2L_ESCAPE_TEXT_LENGTH];
	strcopy(copy, sizeof(copy), text);
	int room = maxlength - ETF2L_ESCAPE_BYTES;
	int written = 0;
	out[written++] = ETF2L_ESCAPE_START;
	int read = 0;
	while (copy[read] != '\0') {
		int byte = copy[read] & 0xFF;
		if (byte < ' ' && byte != '\t') {
			read++;
			continue;
		}
		int length = ETF2L_EscapeCharLength(copy, read);
		if (written + length > room) {
			break;
		}
		for (int i = 0; i < length; i++) {
			out[written++] = copy[read++];
		}
	}
	out[written++] = ETF2L_ESCAPE_END;
	out[written] = '\0';
}

/**
 * A player's name, escaped as ETF2L_Escape does, for a message: the name
 * of a player called "{admin}ADMIN" stays that text. Use it with %s
 * instead of %N, and as a phrase's {1:s} instead of {1:N}.
 *
 * @param client     The player, or 0 for "Console" as %N has it.
 * @param name       Buffer for the name, ETF2L_ESCAPED_NAME_LENGTH bytes.
 * @param maxlength  Size of the buffer.
 * @error            Invalid client index or client not connected.
 */
stock void ETF2L_GetEscapedName(int client, char[] name, int maxlength) {
	if (client < 0 || client > MaxClients) {
		ThrowError("Invalid client index %d", client);
	}
	if (client == 0) {
		ETF2L_Escape("Console", name, maxlength);
		return;
	}
	if (!IsClientConnected(client)) {
		ThrowError("Client %d is not connected", client);
	}
	char raw[MAX_NAME_LENGTH];
	GetClientName(client, raw, sizeof(raw));
	ETF2L_Escape(raw, name, maxlength);
}

// The number of bytes of the UTF-8 character at text[at], as far as the
// text has them.
static int ETF2L_EscapeCharLength(const char[] text, int at) {
	int first = text[at] & 0xFF;
	int length = first >= 0xF0 ? 4 : (first >= 0xE0 ? 3 : (first >= 0xC0 ? 2 : 1));
	for (int i = 1; i < length; i++) {
		if (text[at + i] == '\0') {
			return i;
		}
	}
	return length;
}
