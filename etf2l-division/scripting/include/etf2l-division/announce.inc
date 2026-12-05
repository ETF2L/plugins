/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The connect announcement: a player's division line in chat, once per
 * connection, as soon as their lookup has settled with an answer and they
 * are in game. A map change keeps a client's user id, so the same
 * connection is not announced again, while a new connection in the slot has
 * a new one. Every human player reads it, and SourceTV and Replay so it is
 * in their demos, or only the admins; each in their own language.
 */

#if defined _etf2l_division_announce_included
#endinput
#endif
#define _etf2l_division_announce_included

#include <etf2l-division/lookup>
#include <etf2l-division/line>

static ConVar s_CvarAnnounce;
static ConVar s_CvarAdminsOnly;
// The user id of the connection last announced from each slot.
static int s_AnnouncedUserId[MAXPLAYERS + 1];

// announce: the cvar that turns the announcement on. adminsOnly: the cvar
// that shows it to admins only.
stock void Announce_Init(ConVar announce, ConVar adminsOnly) {
	s_CvarAnnounce = announce;
	s_CvarAdminsOnly = adminsOnly;
}

// Announces client when their announcement is due: they are in game, their
// lookup settled as registered or unregistered and their connection has not
// been announced yet. Call it whenever one of those may have become true.
stock void Announce_IfDue(int client) {
	if (!IsClientInGame(client)) {
		return;
	}
	PlayerState state = Lookup_State(client);
	if (state != Player_Registered && state != Player_Unregistered) {
		return;
	}
	int userId = GetClientUserId(client);
	if (s_AnnouncedUserId[client] == userId) {
		return;
	}
	s_AnnouncedUserId[client] = userId;
	if (!s_CvarAnnounce.BoolValue) {
		return;
	}
	Announce_Broadcast(client);
}

// Counts client's connection as announced without announcing it.
stock void Announce_Skip(int client) {
	s_AnnouncedUserId[client] = GetClientUserId(client);
}

// Prints client's line in chat to every recipient of ETF2L chat (human
// players, SourceTV and Replay), or only to admins.
static void Announce_Broadcast(int client) {
	bool adminsOnly = s_CvarAdminsOnly.BoolValue;
	for (int recipient = 1; recipient <= MaxClients; recipient++) {
		if (!ETF2L_IsChatRecipient(recipient)) {
			continue;
		}
		if (adminsOnly && !ETF2L_IsAdminWith(recipient, 0)) {
			continue;
		}
		char line[LINE_LENGTH];
		Line_Format(client, false, recipient, line, sizeof(line));
		ETF2L_PrintToChatEx(recipient, client, "%s", line);
	}
}
