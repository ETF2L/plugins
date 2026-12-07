/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Which clients came through Steam Datagram Relay: those whose address the
 * engine reports in Steam's fake range, decided once the connect was
 * accepted.
 */

#if defined _etf2l_connect_clients_included
#endinput
#endif
#define _etf2l_connect_clients_included

#include <etf2l-common/clientinfo>

static bool s_IsSdr[MAXPLAYERS + 1];

/**
 * For a late load, when OnClientConnected has passed for those connected.
 */
void Clients_Init() {
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientConnected(client)) {
			Clients_OnConnected(client);
		}
	}
}

/**
 * Notes whether a client whose connect was accepted came through SDR.
 */
void Clients_OnConnected(int client) {
	s_IsSdr[client] = Clients_ComesThroughSdr(client);
}

/**
 * From the client's address, for a client still connecting.
 */
bool Clients_ComesThroughSdr(int client) {
	return !IsFakeClient(client) && ClientInfo_IsSdr(client);
}

/**
 * Forgets a client that left.
 */
void Clients_OnDisconnect(int client) {
	s_IsSdr[client] = false;
}

/**
 * Whether a connected client came through SDR.
 */
bool Clients_IsSdr(int client) {
	return s_IsSdr[client];
}

/**
 * The number of clients that came through SDR.
 */
int Clients_CountSdr() {
	int count = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (s_IsSdr[client]) {
			count++;
		}
	}
	return count;
}
