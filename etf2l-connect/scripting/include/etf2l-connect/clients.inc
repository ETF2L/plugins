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

#if !defined FAKE_IP_PREFIX
#define FAKE_IP_PREFIX "169.254."
#endif

static bool s_IsSdr[MAXPLAYERS + 1];

// For a late load, when OnClientConnected has passed for those connected.
void Clients_Init() {
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientConnected(client)) {
			Clients_OnConnected(client);
		}
	}
}

void Clients_OnConnected(int client) {
	s_IsSdr[client] = Clients_ComesThroughSdr(client);
}

// From the client's address, for a client still connecting.
bool Clients_ComesThroughSdr(int client) {
	return !IsFakeClient(client) && Clients_IsSdrAddress(client);
}

void Clients_OnDisconnect(int client) {
	s_IsSdr[client] = false;
}

bool Clients_IsSdr(int client) {
	return s_IsSdr[client];
}

int Clients_CountSdr() {
	int count = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (s_IsSdr[client]) {
			count++;
		}
	}
	return count;
}

bool Clients_IsSdrIp(const char[] ip) {
	return StrContains(ip, FAKE_IP_PREFIX) == 0;
}

static bool Clients_IsSdrAddress(int client) {
	char ip[ADDRESS_LENGTH];
	return GetClientIP(client, ip, sizeof(ip)) && Clients_IsSdrIp(ip);
}
