/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Who is an admin of the plugin, and the chat and console lines to the
 * caller, to everyone and to the admins.
 */

#if defined _etf2l_sourcetv_messages_included
#endinput
#endif
#define _etf2l_sourcetv_messages_included

// A demo's path, a cvar's value or another outside text of up to
// PLATFORM_MAX_PATH bytes, escaped with ETF2L_Escape for a message or the
// log: demo names hold the map's name, a foreign tv_record's name anything.
#define SHOWN_PATH_LENGTH (PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES)

// Admin override checked for everything but the status.
#define ADMIN_OVERRIDE "sm_etf2l_sourcetv_admin"
#define ADMIN_FLAGS ADMFLAG_CHANGEMAP

/**
 * Whether the client may record, upload and manage demos.
 */
bool Messages_IsRecordAdmin(int client) {
	return CheckCommandAccess(client, ADMIN_OVERRIDE, ADMIN_FLAGS, true);
}

/**
 * A record admin in game, no bot.
 */
bool Messages_IsAdminInGame(int client) {
	return IsClientInGame(client) && !IsFakeClient(client) && Messages_IsRecordAdmin(client);
}

/**
 * Replies in chat or console as the command came in, through etf2l.inc.
 */
void Messages_Reply(int client, const char[] format, any ...) {
	SetGlobalTransTarget(client == 0 ? LANG_SERVER : client);
	char buffer[ETF2L_MESSAGE_LENGTH];
	VFormat(buffer, sizeof(buffer), format, 3);
	ETF2L_Reply(client, "%s", buffer);
}

/**
 * For menu callbacks, where no command reply source applies.
 */
void Messages_ReplyOrPrint(int client, const char[] format, any ...) {
	SetGlobalTransTarget(client == 0 ? LANG_SERVER : client);
	char buffer[ETF2L_MESSAGE_LENGTH];
	VFormat(buffer, sizeof(buffer), format, 3);
	if (client == 0) {
		ETF2L_PrintToServer("%s", buffer);
		return;
	}
	ETF2L_PrintToChat(client, "%s", buffer);
}

/**
 * A phrase in the color of a role to the admins of the plugin in game.
 */
void Messages_PrintToAdmins(const char[] color, const char[] phrase) {
	for (int client = 1; client <= MaxClients; client++) {
		if (Messages_IsAdminInGame(client)) {
			ETF2L_PrintToChat(client, "%s%t", color, phrase);
		}
	}
}

/**
 * Like Messages_PrintToAdmins, for phrases with arguments: format holds the "%t".
 */
void Messages_PrintPhraseToAdmins(const char[] format, any ...) {
	for (int client = 1; client <= MaxClients; client++) {
		if (!Messages_IsAdminInGame(client)) {
			continue;
		}
		SetGlobalTransTarget(client);
		char message[ETF2L_MESSAGE_LENGTH];
		VFormat(message, sizeof(message), format, 2);
		ETF2L_PrintToChat(client, "%s", message);
	}
}

/**
 * Details for the admins in game, in their consoles.
 */
void Messages_PrintDetailsToAdmins(const char[] format, any ...) {
	char details[ETF2L_MESSAGE_LENGTH];
	VFormat(details, sizeof(details), format, 2);
	for (int client = 1; client <= MaxClients; client++) {
		if (Messages_IsAdminInGame(client)) {
			ETF2L_PrintToConsole(client, "%s", details);
		}
	}
}
