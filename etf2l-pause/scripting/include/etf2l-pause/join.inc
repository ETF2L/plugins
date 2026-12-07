/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Lets players join a paused game (sm_etf2l_pause_join). A joining client
 * waits for its first entity snapshot, and a paused engine sends none. From
 * the moment such a player is active, the engine is made to send snapshots
 * in every frame until this player's first one went out, a full update.
 * It must stay the only one: the paused game's tick does not advance, and a
 * client drops a later snapshot as a delta from the tick it is itself
 * ("Update self-referencing"). For the same reason nobody else is sent
 * anything in those frames, through a detour on
 * CGameClient::ShouldSendMessages. The engine sends once per host frame,
 * after its last tick, so a send asked for in an earlier tick stays
 * filtered until it went out, also when nobody awaits it any longer.
 * Afterwards the clients are told again
 * that the game is paused, which the new one never heard. That tells them
 * of a pause without an end, so only the plugin's own pauses let players
 * join: a pause something else started for a time (the game's pause vote)
 * would last until someone unpauses.
 */

#if defined _etf2l_pause_join_included
#endinput
#endif
#define _etf2l_pause_join_included

#define SHOULD_SEND_MESSAGES "etf2l-pause::CGameClient::ShouldSendMessages"
// How long a player's first snapshot is waited for, in seconds. Everyone
// else gets nothing from the server meanwhile, chat included.
#define SNAPSHOT_TIMEOUT 3.0

static ConVar s_CvarEnabled;
// The players who became active during a pause and whose first snapshot has
// not gone out, and the engine time at which the plugin stops waiting.
static bool s_AwaitsSnapshot[MAXPLAYERS + 1];
static float s_GiveUpAt[MAXPLAYERS + 1];
// Whether the engine sends snapshots in its next send to the clients, and
// whether that send has begun: from the game frame that asked for it until
// the game frame after it.
static bool s_SendingSnapshots;
static bool s_SendBegun;
// Whether a player got its snapshot and the clients need the pause state.
static bool s_PauseUntold;

/**
 * Creates sm_etf2l_pause_join and detours CGameClient::ShouldSendMessages.
 */
void Join_Init(GameData gamedata) {
	s_CvarEnabled = CreateConVar("sm_etf2l_pause_join", "1",
	                             "Whether players can join while the game is paused "
	                             ... "(a joining player is sent one snapshot)",
	                             _, true, 0.0, true, 1.0);

	Detours_Require(gamedata, SHOULD_SEND_MESSAGES, OnShouldSendMessages, OnShouldSendMessagesPost);
}

/**
 * A player who joins while the plugin's pause runs awaits their first
 * snapshot.
 */
void Join_OnClientPutInServer(int client) {
	// The engine has just made the client active: its first snapshot is due.
	if (IsFakeClient(client) || !s_CvarEnabled.BoolValue || !Engine_IsPaused() || !Pause_IsOwn()) {
		return;
	}
	s_AwaitsSnapshot[client] = true;
	s_GiveUpAt[client] = GetEngineTime() + SNAPSHOT_TIMEOUT;
}

/**
 * Forgets the snapshot a player who left awaited.
 */
void Join_OnClientDisconnect(int client) {
	s_AwaitsSnapshot[client] = false;
}

/**
 * Sends the awaited snapshots of the frame, and forgets them once the
 * engine runs again.
 */
void Join_OnGameFrame() {
	if (s_SendBegun) {
		s_SendBegun = false;
		s_SendingSnapshots = false;
	}
	if (!Engine_IsPaused()) {
		// The engine sends snapshots again by itself.
		ForgetEveryone();
		return;
	}
	if (s_PauseUntold) {
		s_PauseUntold = false;
		Engine_SetPaused(true);
	}
	GiveUpOnLatePlayers();
	if (!IsSomeoneAwaitingSnapshot()) {
		return;
	}
	s_SendingSnapshots = true;
	Engine_SendSnapshotsThisFrame();
}

static void ForgetEveryone() {
	s_SendingSnapshots = false;
	s_PauseUntold = false;
	for (int client = 1; client <= MaxClients; client++) {
		s_AwaitsSnapshot[client] = false;
	}
}

static void GiveUpOnLatePlayers() {
	float now = GetEngineTime();
	for (int client = 1; client <= MaxClients; client++) {
		if (s_AwaitsSnapshot[client] && now >= s_GiveUpAt[client]) {
			s_AwaitsSnapshot[client] = false;
		}
	}
}

static bool IsSomeoneAwaitingSnapshot() {
	for (int client = 1; client <= MaxClients; client++) {
		if (s_AwaitsSnapshot[client]) {
			return true;
		}
	}
	return false;
}

// In a send with snapshots, only the players awaiting theirs are sent
// anything.
static MRESReturn OnShouldSendMessages(Address gameClient, DHookReturn result) {
	if (!s_SendingSnapshots) {
		return MRES_Ignored;
	}
	s_SendBegun = true;
	if (s_AwaitsSnapshot[Engine_ClientOf(gameClient)]) {
		return MRES_Ignored;
	}
	result.Value = false;
	return MRES_Supercede;
}

// The engine sends an awaiting player its snapshot in the frame in which it
// decides to send to it at all.
static MRESReturn OnShouldSendMessagesPost(Address gameClient, DHookReturn result) {
	if (!s_SendingSnapshots) {
		return MRES_Ignored;
	}
	int client = Engine_ClientOf(gameClient);
	bool sends = result.Value;
	if (!s_AwaitsSnapshot[client] || !sends) {
		return MRES_Ignored;
	}
	s_AwaitsSnapshot[client] = false;
	s_PauseUntold = true;
	return MRES_Ignored;
}
