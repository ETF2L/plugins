/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What plugins ask about the clients: the humans on the server, whether a
 * client came through Steam Datagram Relay, and the SteamID64 of a player.
 */

#if defined _etf2l_common_clientinfo_included
#endinput
#endif
#define _etf2l_common_clientinfo_included

// The engine gives a client that came through Steam Datagram Relay a fake
// address of this link-local range.
#define CLIENTINFO_SDR_ADDRESS_PREFIX "169.254."
#define CLIENTINFO_ADDRESS_LENGTH     64
#define CLIENTINFO_STEAMID64_LENGTH   32

/** How far a human has come to count. */
enum ClientPresence {
	ClientPresence_Connected, /**< connected, also while still loading the map */
	ClientPresence_InGame     /**< in the game */
}

/**
 * Whether the client is a human (no bot, no SourceTV) at least as far as
 * presence.
 */
stock bool ClientInfo_IsHuman(int client, ClientPresence presence) {
	bool isThere = presence == ClientPresence_InGame ? IsClientInGame(client) : IsClientConnected(client);
	return isThere && !IsFakeClient(client);
}

/**
 * The number of humans on the server.
 */
stock int ClientInfo_CountHumans(ClientPresence presence) {
	int humans = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (ClientInfo_IsHuman(client, presence)) {
			humans++;
		}
	}
	return humans;
}

/**
 * Whether any human is on the server.
 */
stock bool ClientInfo_HasHumans(ClientPresence presence) {
	for (int client = 1; client <= MaxClients; client++) {
		if (ClientInfo_IsHuman(client, presence)) {
			return true;
		}
	}
	return false;
}

/**
 * The humans on the server, into clients (MaxClients long).
 *
 * @return           Their number.
 */
stock int ClientInfo_ListHumans(int[] clients, ClientPresence presence) {
	int count = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (ClientInfo_IsHuman(client, presence)) {
			clients[count++] = client;
		}
	}
	return count;
}

/**
 * Whether an address (with or without port) is one the engine gives a
 * client that came through Steam Datagram Relay.
 */
stock bool ClientInfo_IsSdrAddress(const char[] address) {
	return strncmp(address, CLIENTINFO_SDR_ADDRESS_PREFIX, sizeof(CLIENTINFO_SDR_ADDRESS_PREFIX) - 1) == 0;
}

/**
 * Whether a connected client came through Steam Datagram Relay.
 */
stock bool ClientInfo_IsSdr(int client) {
	char address[CLIENTINFO_ADDRESS_LENGTH];
	return GetClientIP(client, address, sizeof(address)) && ClientInfo_IsSdrAddress(address);
}

/**
 * The SteamID64 of an authorized human.
 *
 * @return           False for a client not connected, a bot or one Steam
 *                   has not authorized yet.
 */
stock bool ClientInfo_GetSteamId64(int client, char[] steamId64, int maxlength) {
	return IsClientConnected(client) && !IsFakeClient(client) && IsClientAuthorized(client)
		&& GetClientAuthId(client, AuthId_SteamID64, steamId64, maxlength);
}

/**
 * The authorized human with the SteamID64, 0 when none is connected.
 */
stock int ClientInfo_FindBySteamId64(const char[] steamId64) {
	for (int client = 1; client <= MaxClients; client++) {
		char clientSteamId64[CLIENTINFO_STEAMID64_LENGTH];
		if (ClientInfo_GetSteamId64(client, clientSteamId64, sizeof(clientSteamId64))
		    && StrEqual(clientSteamId64, steamId64)) {
			return client;
		}
	}
	return 0;
}
