/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The SDR lines after the status command's output: a summary with the direct
 * and the fake address, then one line per SDR client in status's own column layout, with
 * round trip, loss and choke. A command listener notes who ran status, and a
 * DHooks post-detour on the engine's status callback prints the lines once
 * status printed its own, still inside the command, so they reach an RCON
 * caller too. Clients see no client addresses, as in status itself, and the
 * direct address only where sm_etf2l_connect_direct_show lets them read it.
 */

#if defined _etf2l_connect_status_included
#endinput
#endif
#define _etf2l_connect_status_included

#include <etf2l-common/detours>
#include <etf2l-common/duration>

#define STATUS_FUNCTION "etf2l-connect::status"
#define STATUS_LINE_LENGTH 256

enum StatusAudience {
	StatusAudience_None = 0,
	StatusAudience_Server,
	StatusAudience_Everyone
};

static DynamicDetour s_Detour;
// Who ran the status command now executing: 0 for the server console and
// RCON, else the client. Only valid on the tick it was noted, in case another
// plugin's listener stopped the command.
static int s_Caller;
static int s_CallerTick = -1;

/**
 * Detours the engine's status command, which then prints the SDR lines;
 * without the detour status shows none.
 */
void Status_Init() {
	GameData gamedata = new GameData(GAMEDATA);
	s_Detour = Detours_Try(gamedata, STATUS_FUNCTION, INVALID_FUNCTION, OnStatusPost, "status shows no SDR lines");
	delete gamedata;
	if (s_Detour == null) {
		return;
	}
	AddCommandListener(OnStatusCommand, "status");
}

/**
 * Whether status prints the SDR lines.
 */
bool Status_IsDetoured() {
	return s_Detour != null;
}

static Action OnStatusCommand(int client, const char[] command, int argc) {
	s_Caller = client;
	s_CallerTick = GetGameTickCount();
	return Plugin_Continue;
}

static MRESReturn OnStatusPost(DHookParam params) {
	int caller = s_CallerTick == GetGameTickCount() ? s_Caller : 0;
	s_Caller = 0;
	s_CallerTick = -1;
	if (!Address_ServerIsSdr() || !AudienceIncludes(caller)) {
		return MRES_Ignored;
	}
	if (caller != 0 && !IsClientInGame(caller)) {
		return MRES_Ignored;
	}
	Status_PrintSdrClients(caller, caller == 0);
	return MRES_Ignored;
}

static bool AudienceIncludes(int caller) {
	StatusAudience audience = view_as<StatusAudience>(g_CvarStatus.IntValue);
	if (audience == StatusAudience_Everyone) {
		return true;
	}
	return audience == StatusAudience_Server && caller == 0;
}

/**
 * The summary and the client lines, to the server console (0) or a
 * client's console.
 */
void Status_PrintSdrClients(int target, bool showAddress) {
	char line[STATUS_LINE_LENGTH];
	FormatSummary(target, line, sizeof(line));
	Output_CopyableLine(target, line);
	if (Clients_CountSdr() == 0) {
		return;
	}
	Output_CopyableLine(target, showAddress
	                    ? "# userid name                uniqueid            connected  rtt  avg loss choke adr"
	                    : "# userid name                uniqueid            connected  rtt  avg loss choke");
	for (int client = 1; client <= MaxClients; client++) {
		if (!Clients_IsSdr(client)) {
			continue;
		}
		FormatClientLine(client, showAddress, line, sizeof(line));
		Output_CopyableLine(target, line);
	}
}

// The summary for the target's console, with the direct address where the
// target may read it.
static void FormatSummary(int target, char[] buffer, int maxlength) {
	char address[ADDRESS_LENGTH];
	FakeAddressState fakeState = Address_GetFake(ConnectTarget_Game, address, sizeof(address));
	char where[STATUS_LINE_LENGTH];
	char sourceTvAddress[ADDRESS_LENGTH];
	if (fakeState == FakeAddress_NotSdr) {
		strcopy(where, sizeof(where), "server launched without " ... LAUNCH_OPTION);
	} else if (fakeState == FakeAddress_Pending) {
		strcopy(where, sizeof(where), "fake address pending");
	} else if (fakeState == FakeAddress_Unavailable) {
		strcopy(where, sizeof(where), "fake address unavailable (gamedata)");
	} else if (Address_GetFake(ConnectTarget_SourceTv, sourceTvAddress, sizeof(sourceTvAddress)) ==
	           FakeAddress_Allocated) {
		FormatEx(where, sizeof(where), "fake address %s, SourceTV %s", address, sourceTvAddress);
	} else {
		FormatEx(where, sizeof(where), "fake address %s", address);
	}
	char direct[ADDRESS_LENGTH];
	if (Visibility_ShowsDirectTo(target) && Address_GetDirect(ConnectTarget_Game, direct, sizeof(direct))) {
		Format(where, sizeof(where), "direct %s, %s", direct, where);
	}
	int count = Clients_CountSdr();
	if (count == 0) {
		FormatEx(buffer, maxlength, "# SDR clients: none (%s)", where);
		return;
	}
	FormatEx(buffer, maxlength, "# SDR clients: %d (%s)", count, where);
}

static void FormatClientLine(int client, bool showAddress, char[] buffer, int maxlength) {
	char name[MAX_NAME_LENGTH + 2];
	FormatEx(name, sizeof(name), "\"%N\"", client);
	char steamId[STEAMID_LENGTH];
	if (!GetClientAuthId(client, AuthId_Steam3, steamId, sizeof(steamId))) {
		strcopy(steamId, sizeof(steamId), "STEAM_ID_PENDING");
	}
	char connected[16];
	Duration_Format(RoundToFloor(GetClientTime(client)), connected, sizeof(connected));
	int roundTrip = RoundToNearest(GetClientLatency(client, NetFlow_Both) * 1000.0);
	int averageRoundTrip = RoundToNearest(GetClientAvgLatency(client, NetFlow_Both) * 1000.0);
	float loss = GetClientAvgLoss(client, NetFlow_Both) * 100.0;
	float choke = GetClientAvgChoke(client, NetFlow_Both) * 100.0;
	FormatEx(buffer, maxlength, "# %6d %-19s %-19s %9s %4d %4d %4.1f %5.1f", GetClientUserId(client), name, steamId,
	         connected, roundTrip, averageRoundTrip, loss, choke);
	if (!showAddress) {
		return;
	}
	char ip[ADDRESS_LENGTH];
	GetClientIP(client, ip, sizeof(ip), false);
	Format(buffer, maxlength, "%s %s", buffer, ip);
}
