/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Players by SteamID64: the human players whose Steam ID is authorized.
 */

#if defined _etf2l_team_clients_included
#endinput
#endif
#define _etf2l_team_clients_included

#include <etf2l-team/roster>

// The client's SteamID64; false for a bot or a client not yet authorized.
stock bool Clients_GetSteamId64(int client, char[] steamId64, int maxlength) {
	return IsClientConnected(client) && !IsFakeClient(client) && IsClientAuthorized(client)
		&& GetClientAuthId(client, AuthId_SteamID64, steamId64, maxlength);
}

// The authorized human player with the SteamID64, 0 when none is connected.
stock int Clients_FindBySteamId64(const char[] steamId64) {
	for (int client = 1; client <= MaxClients; client++) {
		char clientSteamId64[STEAMID64_LENGTH];
		if (Clients_GetSteamId64(client, clientSteamId64, sizeof(clientSteamId64))
		    && StrEqual(clientSteamId64, steamId64)) {
			return client;
		}
	}
	return 0;
}
