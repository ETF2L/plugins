/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Visibility: which clients are sent the medals and their paint wearables,
 * by sm_etf2l_branding_medals_visibility:
 *
 *   0  SourceTV and Replay only (the default),
 *   1  SourceTV, Replay and spectators (team spectator or unassigned),
 *   2  everyone.
 *
 * An admin who is editing, with a branding panel open, always sees them;
 * one who closed the panels stops being sent them at once. The entities' SetTransmit hook asks
 * once per entity, client and snapshot, so it only reads a cached answer
 * per client, worked out again when what it depends on changes: the
 * client's connect and team, the cvar, and a panel opening or closing (the
 * editor's selection changes ask too, though it does not count).
 */

#if defined _etf2l_branding_visibility_included
#endinput
#endif
#define _etf2l_branding_visibility_included

#include <sdkhooks>

#define VISIBILITY_CVAR "sm_etf2l_branding_medals_visibility"
#define VISIBILITY_SOURCETV 0
#define VISIBILITY_SPECTATORS 1
#define VISIBILITY_EVERYONE 2
#define TEAM_UNASSIGNED_NUMBER 0
#define TEAM_SPECTATOR_NUMBER 1

static ConVar s_CvarVisibility;
static int s_Visibility = VISIBILITY_SOURCETV;
static bool s_IsBroadcaster[MAXPLAYERS + 1];
static bool s_Sees[MAXPLAYERS + 1];

/**
 * Creates the cvar and hooks what the cached answers depend on.
 */
void Visibility_Init() {
	s_CvarVisibility = CreateConVar(VISIBILITY_CVAR, "0",
	                                "Who is sent the medals: 0 SourceTV and Replay only, 1 also spectators, "
	                                ... "2 everyone; admins editing them always see them",
	                                _, true, float(VISIBILITY_SOURCETV), true, float(VISIBILITY_EVERYONE));
	s_CvarVisibility.AddChangeHook(OnVisibilityChanged);
	s_Visibility = s_CvarVisibility.IntValue;
	HookEvent("player_team", Event_PlayerTeam, EventHookMode_Post);
}

static void OnVisibilityChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	s_Visibility = convar.IntValue;
	Visibility_UpdateAll();
}

// The team changes after the event, so the answer is worked out on the
// next frame.
public void Event_PlayerTeam(Event event, const char[] name, bool dontBroadcast) {
	RequestFrame(Frame_Update, event.GetInt("userid"));
}

static void Frame_Update(int userid) {
	int client = GetClientOfUserId(userid);
	if (client != 0) {
		Visibility_Update(client);
	}
}

/**
 * Works out again whether a client who joined sees the medals.
 */
void Visibility_OnClientPutInServer(int client) {
	s_IsBroadcaster[client] = IsClientSourceTV(client) || IsClientReplay(client);
	Visibility_Update(client);
}

void Visibility_OnClientDisconnect(int client) {
	s_IsBroadcaster[client] = false;
	s_Sees[client] = false;
}

/**
 * Works out again whether the client sees the medals.
 */
void Visibility_Update(int client) {
	if (!IsClientInGame(client)) {
		s_Sees[client] = false;
		return;
	}
	int team = GetClientTeam(client);
	bool isSpectator = team == TEAM_SPECTATOR_NUMBER || team == TEAM_UNASSIGNED_NUMBER;
	s_Sees[client] = s_IsBroadcaster[client] || s_Visibility == VISIBILITY_EVERYONE
		|| (s_Visibility == VISIBILITY_SPECTATORS && isSpectator) || Editor_IsEditing(client);
}

/**
 * Works out again for every client whether they see the medals.
 */
void Visibility_UpdateAll() {
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client)) {
			Visibility_Update(client);
		}
	}
}

/**
 * Has the game ask, for every client, whether to send it an entity of a
 * medal: its prop or its paint wearable.
 */
void Visibility_Hook(int entity) {
	SDKHook(entity, SDKHook_SetTransmit, Hook_Transmit);
}

static Action Hook_Transmit(int entity, int client) {
	return s_Sees[client] ? Plugin_Continue : Plugin_Handled;
}
