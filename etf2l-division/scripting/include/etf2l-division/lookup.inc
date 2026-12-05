/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Lookups: the way from a client's Steam ID to their settled player state, by
 * asking the etf2l-api plugin for the player. A lookup starts when the
 * client's Steam ID is known, alone at a connect or together with the other
 * players already on the server, and settles in one of the final states:
 * unknown, unregistered or registered with a player record. Every settle
 * except one to unknown is told to the callback given to Lookup_Init, which
 * decides what to do with it; the lookup is forgotten when the client leaves.
 */

#if defined _etf2l_division_lookup_included
#endinput
#endif
#define _etf2l_division_lookup_included

#include <etf2l-api>
#include <etf2l-division/player>

#define STEAMID64_LENGTH ETF2L_STEAMID_LENGTH
#define LOOKUP_SECONDS_PER_DAY 86400
#define LOOKUP_NO_BATCH 0 // batches are numbered from 1

// Where a client's lookup stands. Only Player_Registered carries a record.
enum PlayerState {
	Player_Pending,      // no answer yet
	Player_Unknown,      // the lookup failed (timeout, rate limit, server error)
	Player_Unregistered, // ETF2L knows no account for this Steam ID
	Player_Registered
}

typedef LookupSettledCallback = function void (int client);

static ConVar s_CvarMaxAge;
static Function s_OnSettled;

// An empty Steam ID means no lookup has started.
static char s_SteamId[MAXPLAYERS + 1][STEAMID64_LENGTH];
static PlayerState s_State[MAXPLAYERS + 1];
static PlayerRecord s_Record[MAXPLAYERS + 1];
// The batch a client was asked for in, together with others; LOOKUP_NO_BATCH
// otherwise. Each batch has a number of its own, so one batch's answer never
// settles another's players.
static int s_Batch[MAXPLAYERS + 1];
static int s_LastBatch;

// maxAgeDays: the cvar with the days a stored answer settles a lookup.
// onSettled: called with the client when a lookup settles as unregistered or
// registered, on a later frame than the lookup started on.
stock void Lookup_Init(ConVar maxAgeDays, LookupSettledCallback onSettled) {
	s_CvarMaxAge = maxAgeDays;
	s_OnSettled = onSettled;
}

stock PlayerState Lookup_State(int client) {
	return s_State[client];
}

// Copies the client's player record, empty unless they are registered. The
// copy shares its teams list with the lookup, so it must not be cleared.
stock void Lookup_Record(int client, PlayerRecord record) {
	record = s_Record[client];
}

// Starts the lookup of a client whose Steam ID has just become known, asked
// for alone. A client without a usable Steam ID is unknown at once.
stock void Lookup_Start(int client) {
	if (!Lookup_Begin(client)) {
		return;
	}
	Lookup_AskAlone(client);
}

// Starts in one go the lookup of every authorized human client whose lookup
// has not started, in game or still connecting, and returns them in clients.
// Clients not yet authorized are started with Lookup_Start when they are.
stock int Lookup_StartPresent(int[] clients) {
	int batch = ++s_LastBatch;
	ArrayList steamIds = new ArrayList(ByteCountToCells(STEAMID64_LENGTH));
	int count = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (!IsClientConnected(client) || IsFakeClient(client) || !IsClientAuthorized(client)) {
			continue;
		}
		if (s_SteamId[client][0] != '\0') {
			continue;
		}
		clients[count++] = client;
		if (!Lookup_Begin(client)) {
			continue;
		}
		s_Batch[client] = batch;
		steamIds.PushString(s_SteamId[client]);
	}
	if (steamIds.Length > 0) {
		ETF2LPlayerList.Fetch(steamIds, Lookup_OnPlayersAnswered, batch, Lookup_MaxAgeSeconds());
	}
	delete steamIds;
	return count;
}

// Forgets the client's lookup; an answer still on its way is dropped.
stock void Lookup_Forget(int client) {
	s_SteamId[client][0] = '\0';
	s_State[client] = Player_Pending;
	s_Batch[client] = LOOKUP_NO_BATCH;
	s_Record[client].Clear();
}

static int Lookup_MaxAgeSeconds() {
	return s_CvarMaxAge.IntValue * LOOKUP_SECONDS_PER_DAY;
}

// Records the client's Steam ID and marks the lookup as running. Fails for
// clients without a usable Steam ID, who end up unknown.
static bool Lookup_Begin(int client) {
	Lookup_Forget(client);
	if (!GetClientAuthId(client, AuthId_SteamID64, s_SteamId[client], STEAMID64_LENGTH)) {
		s_SteamId[client][0] = '\0';
		s_State[client] = Player_Unknown;
		return false;
	}
	return true;
}

static void Lookup_AskAlone(int client) {
	ETF2LPlayer.Fetch(s_SteamId[client], Lookup_OnPlayerAnswered, GetClientUserId(client), Lookup_MaxAgeSeconds());
}

static void Lookup_SettleRegistered(int client, ETF2LPlayer player) {
	if (!Player_Read(player, s_Record[client])) {
		char name[ETF2L_ESCAPED_NAME_LENGTH];
		ETF2L_GetEscapedName(client, name, sizeof(name));
		ETF2L_LogError("Player data for %s (%s) carries no player id", name, s_SteamId[client]);
		Lookup_Settle(client, Player_Unknown);
		return;
	}
	Lookup_Settle(client, Player_Registered);
}

static void Lookup_Settle(int client, PlayerState state) {
	s_State[client] = state;
	s_Batch[client] = LOOKUP_NO_BATCH;
	if (state == Player_Unknown) {
		char name[ETF2L_ESCAPED_NAME_LENGTH];
		ETF2L_GetEscapedName(client, name, sizeof(name));
		ETF2L_LogInfo("No ETF2L data for %s (%s)", name, s_SteamId[client]);
		return;
	}
	Call_StartFunction(null, s_OnSettled);
	Call_PushCell(client);
	Call_Finish();
}

// From answers to player states. The two kinds of answer differ only in what
// ETF2LStatus_Stale means: for one player it is the player as ETF2L last told
// (a stored "not found" comes as ETF2LStatus_NotFound), for a list it says a
// request failed, so the list cannot tell a missing player's state.

// Without any answer the player is unknown until they reconnect.
static void Lookup_OnPlayerAnswered(ETF2LStatus status, ETF2LPlayer player, int userId) {
	int client = GetClientOfUserId(userId);
	if (client == 0 || s_State[client] != Player_Pending) {
		return;
	}
	switch (status) {
		case ETF2LStatus_OK, ETF2LStatus_Stale: {
			Lookup_SettleRegistered(client, player);
		}
		case ETF2LStatus_NotFound: {
			Lookup_Settle(client, Player_Unregistered);
		}
		default: {
			Lookup_Settle(client, Player_Unknown);
		}
	}
}

// The list holds the registered players, stale ones too. Whoever is missing
// from it is unregistered with ETF2LStatus_OK. Otherwise they are asked for
// alone and Lookup_OnPlayerAnswered decides, as at a connect: a young stored
// answer costs no request.
static void Lookup_OnPlayersAnswered(ETF2LStatus status, ETF2LPlayerList players, int batch) {
	for (int client = 1; client <= MaxClients; client++) {
		if (s_Batch[client] != batch) {
			continue;
		}
		ETF2LPlayer player = players.Find(s_SteamId[client]);
		if (player != null) {
			Lookup_SettleRegistered(client, player);
			continue;
		}
		if (status == ETF2LStatus_OK) {
			Lookup_Settle(client, Player_Unregistered);
			continue;
		}
		s_Batch[client] = LOOKUP_NO_BATCH;
		Lookup_AskAlone(client);
	}
}
