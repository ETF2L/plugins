/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The demo check: every player records a demo. The server cannot ask a
 * client whether it records, so the check asks for two signs of TF2's demo
 * support:
 * - The client's ds_enable is 2 (record all matches) or 3 (record
 *   tournament matches). It is queried when the player's recording window
 *   opens, every few seconds before a match while it is not 2 or 3, and at
 *   every run of the check; the check uses the last answer.
 * - The client asked for a full update when its recording would start. The
 *   demo support starts recording once per map, as soon as the player is a
 *   spectator or on a team with a class, with ds_enable 3 only while
 *   mp_tournament is 1; a client that starts a recording asks the server
 *   for a full update (CBaseClient::OnRequestFullUpdate, detoured). So the
 *   recording window opens at the player's first move to spectator or
 *   first class choice on the map, whichever comes first, and opens again
 *   for every player past that moment when mp_tournament turns 1. A full
 *   update counts as the recording's start within
 *   sm_etf2l_preflight_demo_window seconds of the window's last opening,
 *   and at any time while the last answer for ds_enable was not 2 or 3: a
 *   player who turns ds_enable on starts to record then.
 * This shows that a recording started, not that it still runs.
 * sm_etf2l_preflight_demo_full_update 0 drops the second sign: the check
 * then asks only for ds_enable and needs neither the detour nor the
 * offsets.
 *
 * The detour gets the CBaseClient, and the gamedata the offsets of two of
 * its fields: the client's slot and its entity index. SourceTV's viewers
 * are CBaseClients too, of SourceTV's own server: their slot is one there
 * and their entity index is SourceTV's bot. A full update counts only for
 * a game client, whose entity index is its slot + 1.
 */

#if defined _etf2l_preflight_demo_included
#endinput
#endif
#define _etf2l_preflight_demo_included

#include <etf2l-common/detours>

#define DEMO_CVAR             "ds_enable"
#define DEMO_ALL_MATCHES      2
#define DEMO_TOURNAMENT       3
#define DEMO_UNKNOWN          -1
#define DEMO_QUERY_INTERVAL   5.0
#define DEMO_TEAM_SPECTATOR   1
#define DEMO_FULL_UPDATE      "etf2l-preflight::CBaseClient::OnRequestFullUpdate"
#define DEMO_CLIENT_SLOT      "CBaseClient::m_nClientSlot"
#define DEMO_ENTITY_INDEX     "CBaseClient::m_nEntityIndex"

static ConVar s_CvarWindow;
static ConVar s_CvarFullUpdate;
static int s_ClientSlotOffset;
static int s_EntityIndexOffset;
static bool s_SeesFullUpdates;

// Per client, for the map they are on.
static int s_DsEnable[MAXPLAYERS + 1];         // the last answer; DEMO_UNKNOWN without one
static float s_WindowOpenedAt[MAXPLAYERS + 1]; // engine time the recording window last opened; 0.0 before
static bool s_RecordingSeen[MAXPLAYERS + 1];

/**
 * Creates the check's cvar, detours the full update and starts to follow
 * the players' teams, class choices and ds_enable, and mp_tournament.
 */
void Demo_Init(GameData gamedata) {
	s_CvarWindow = CreateConVar("sm_etf2l_preflight_demo_window", "30",
	                            "Seconds after a player's first move to spectator or first class choice on a map, "
	                            ... "and after mp_tournament turns 1, within which the client must ask for a full "
	                            ... "update, the sign that its demo recording started",
	                            _, true, 1.0);
	s_CvarFullUpdate = CreateConVar("sm_etf2l_preflight_demo_full_update", "1",
	                                "1: a player's demo recording must be seen to start (a full update in the "
	                                ... "recording window), 0: ds_enable 2 or 3 is enough",
	                                _, true, 0.0, true, 1.0);
	s_SeesFullUpdates = DetourFullUpdate(gamedata);
	HookEvent("player_team", Event_Team);
	HookEvent("player_changeclass", Event_ChangeClass);
	ConVar tournament = FindConVar("mp_tournament");
	if (tournament != null) {
		tournament.AddChangeHook(OnTournamentChanged);
	}
	CreateTimer(DEMO_QUERY_INTERVAL, Timer_QueryPlayers, _, TIMER_REPEAT);
	for (int client = 1; client <= MaxClients; client++) {
		Forget(client);
	}
}

/**
 * A new map: every client's demo support may record once more.
 */
void Demo_OnMapStart() {
	for (int client = 1; client <= MaxClients; client++) {
		Forget(client);
	}
}

/**
 * A client takes the slot.
 */
void Demo_OnClientConnected(int client) {
	Forget(client);
}

/**
 * Finds the players of the scope who show no sign of a recording and asks
 * all of them for ds_enable again.
 */
void Demo_Check(Scope scope, Verdict verdict) {
	bool needsRecordingStart = s_CvarFullUpdate.BoolValue;
	if (needsRecordingStart && !s_SeesFullUpdates) {
		Verdict_Fail(verdict, "Demo not visible");
		return;
	}
	VerdictList withoutCvar;
	VerdictList withoutRecording;
	for (int client = 1; client <= MaxClients; client++) {
		if (!Scope_Includes(scope, client)) {
			continue;
		}
		Query(client);
		if (!RecordsByCvar(client)) {
			Verdict_AddPlayer(withoutCvar, client);
		} else if (needsRecordingStart && !s_RecordingSeen[client]) {
			Verdict_AddPlayer(withoutRecording, client);
		}
	}
	if (withoutCvar.count > 0) {
		Verdict_FailWithList(verdict, "Demo cvar", withoutCvar);
		return;
	}
	if (withoutRecording.count > 0) {
		Verdict_FailWithList(verdict, "Demo not started", withoutRecording);
		return;
	}
	Verdict_Pass(verdict);
}

// Whether the detour and the offsets it needs to find the client are there.
static bool DetourFullUpdate(GameData gamedata) {
	s_ClientSlotOffset = OffsetOf(gamedata, DEMO_CLIENT_SLOT);
	s_EntityIndexOffset = OffsetOf(gamedata, DEMO_ENTITY_INDEX);
	if (s_ClientSlotOffset == -1 || s_EntityIndexOffset == -1) {
		return false;
	}
	return Detours_Try(gamedata, DEMO_FULL_UPDATE, OnRequestFullUpdate, INVALID_FUNCTION, "the demo check fails")
		!= null;
}

// The offset of a field, or -1, logged, where the gamedata has none for this
// server.
static int OffsetOf(GameData gamedata, const char[] field) {
	int offset = gamedata.GetOffset(field);
	if (offset == -1) {
		ETF2L_LogError("The gamedata %s has no offset %s for this server (Linux servers only): the demo check fails",
		               GAMEDATA, field);
	}
	return offset;
}

static void Forget(int client) {
	s_DsEnable[client] = DEMO_UNKNOWN;
	s_WindowOpenedAt[client] = 0.0;
	s_RecordingSeen[client] = false;
}

static bool RecordsByCvar(int client) {
	return s_DsEnable[client] == DEMO_ALL_MATCHES || s_DsEnable[client] == DEMO_TOURNAMENT;
}

static void Event_Team(Event event, const char[] name, bool dontBroadcast) {
	if (event.GetInt("team") != DEMO_TEAM_SPECTATOR || event.GetBool("disconnect")) {
		return;
	}
	OpenFirstWindow(GetClientOfUserId(event.GetInt("userid")));
}

static void Event_ChangeClass(Event event, const char[] name, bool dontBroadcast) {
	OpenFirstWindow(GetClientOfUserId(event.GetInt("userid")));
}

// The first moment on the map at which the client's demo support would
// start to record.
static void OpenFirstWindow(int client) {
	if (client <= 0 || IsFakeClient(client) || s_WindowOpenedAt[client] > 0.0) {
		return;
	}
	OpenWindow(client);
}

// mp_tournament turned 1: with ds_enable 3, the demo support of every client
// whose window opened before starts to record now.
static void OnTournamentChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (StringToInt(oldValue) != 0 || !convar.BoolValue) {
		return;
	}
	for (int client = 1; client <= MaxClients; client++) {
		if (s_WindowOpenedAt[client] > 0.0 && IsClientInGame(client)) {
			OpenWindow(client);
		}
	}
}

static void OpenWindow(int client) {
	s_WindowOpenedAt[client] = GetEngineTime();
	Query(client);
}

// The engine is about to send a CBaseClient a full update.
static MRESReturn OnRequestFullUpdate(Address baseClient) {
	int client = GameClientOf(baseClient);
	if (client == 0) {
		return MRES_Ignored;
	}
	bool counts = IsRecordingStart(client);
	ETF2L_LogDebug("Client %d asked for a full update%s", client, counts ? ": its demo recording started" : "");
	if (counts) {
		s_RecordingSeen[client] = true;
	}
	return MRES_Ignored;
}

// The game client a CBaseClient is, or 0 for SourceTV, its viewers and a
// client whose entity index is not its own (the engine's replay mode).
static int GameClientOf(Address baseClient) {
	int slot = LoadFromAddress(baseClient + view_as<Address>(s_ClientSlotOffset), NumberType_Int32);
	int entityIndex = LoadFromAddress(baseClient + view_as<Address>(s_EntityIndexOffset), NumberType_Int32);
	if (entityIndex != slot + 1 || entityIndex < 1 || entityIndex > MaxClients) {
		return 0;
	}
	if (!IsClientConnected(entityIndex) || IsClientSourceTV(entityIndex)) {
		return 0;
	}
	return entityIndex;
}

// Whether a full update now is the sign that the client started to record.
static bool IsRecordingStart(int client) {
	if (s_WindowOpenedAt[client] <= 0.0 || s_RecordingSeen[client]) {
		return false;
	}
	bool inWindow = GetEngineTime() - s_WindowOpenedAt[client] <= s_CvarWindow.FloatValue;
	return inWindow || !RecordsByCvar(client);
}

// Before a match, the players whose ds_enable is not known to be 2 or 3 are
// asked again, so that the check knows of a change before the next ready-up.
static Action Timer_QueryPlayers(Handle timer) {
	if (!Checks_IsOn(Check_Demo) || ETF2LTournament.IsInMatch()) {
		return Plugin_Continue;
	}
	for (int client = 1; client <= MaxClients; client++) {
		if (Scope_IsPlayer(client) && !RecordsByCvar(client)) {
			Query(client);
		}
	}
	return Plugin_Continue;
}

static void Query(int client) {
	QueryClientConVar(client, DEMO_CVAR, OnDsEnable, GetClientSerial(client));
}

static void OnDsEnable(QueryCookie cookie, int client, ConVarQueryResult result, const char[] cvarName,
                       const char[] cvarValue, any serial) {
	if (GetClientFromSerial(serial) != client) {
		return;
	}
	s_DsEnable[client] = result == ConVarQuery_Okay ? StringToInt(cvarValue) : DEMO_UNKNOWN;
}
