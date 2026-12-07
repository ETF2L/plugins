/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The ready vote (sm_etf2l_pause_ready): in a live match a player's
 * request to unpause does not start the countdown but a vote, in which the
 * countdown starts once every player of both teams is ready. A player is
 * ready with a pause command that asks for the unpause, with sm_ready
 * (!ready in chat) or with the pause panel, which also takes the ready
 * back. The vote has no end of its own: it lasts until everyone is ready,
 * the pause's time is up, a referee unpauses or sm_etf2l_pause_ready is
 * turned off, which ends it without a message. Players who leave or are
 * timing out are not waited for, but with none of them left the vote waits
 * for one who can answer. sm_ready follows the rules of the pause
 * commands: a referee's unpauses without the vote, and with sv_pausable 0
 * it does nothing.
 */

#if defined _etf2l_pause_ready_included
#endinput
#endif
#define _etf2l_pause_ready_included

static ConVar s_CvarEnabled;
static bool s_Voting;
static bool s_Ready[MAXPLAYERS + 1];

/**
 * Creates sm_etf2l_pause_ready and watches it.
 */
void Ready_Init() {
	s_CvarEnabled = CreateConVar("sm_etf2l_pause_ready", "0",
	                             "Whether a match is unpaused only after every player of both teams said to be ready",
	                             _, true, 0.0, true, 1.0);
	s_CvarEnabled.AddChangeHook(OnEnabledChanged);
	RegConsoleCmd("sm_ready", OnReadyCommand, "Says that you are ready for the unpause");
}

/**
 * Whether a player's unpause goes through the vote.
 */
bool Ready_IsRequired() {
	return s_CvarEnabled.BoolValue && Match_IsLive();
}

/**
 * Whether the client said to be ready.
 */
bool Ready_IsReady(int client) {
	return s_Ready[client];
}

/**
 * A player asks for the unpause: starts the vote or joins it.
 */
void Ready_Vote(int client) {
	if (s_Ready[client]) {
		return;
	}
	s_Ready[client] = true;
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	if (s_Voting) {
		ETF2L_PrintToChatAll("%t", "Ready count", name, Ready_CountReady(), Ready_CountVoters());
		return;
	}
	s_Voting = true;
	ETF2L_PrintToChatAll("%t", "Ready ask", name);
}

/**
 * A player takes the ready back.
 */
void Ready_Withdraw(int client) {
	if (!s_Ready[client]) {
		return;
	}
	s_Ready[client] = false;
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	ETF2L_PrintToChatAll("{warning}%t", "Ready withdrawn", name, Ready_CountReady(), Ready_CountVoters());
}

/**
 * The countdown starts once every voter is ready; while nobody can answer,
 * the vote waits.
 */
void Ready_OnGameFrame() {
	if (!s_Voting) {
		return;
	}
	int voters = Ready_CountVoters();
	if (voters == 0 || Ready_CountReady() < voters) {
		return;
	}
	Ready_Reset();
	Pause_OnEveryoneReady();
}

/**
 * Forgets whether a player who left was ready.
 */
void Ready_OnClientDisconnect(int client) {
	s_Ready[client] = false;
}

/**
 * Ends the vote without an unpause and forgets who was ready.
 */
void Ready_Reset() {
	s_Voting = false;
	for (int client = 1; client <= MaxClients; client++) {
		s_Ready[client] = false;
	}
}

/**
 * The players the vote waits for: those of both teams whose connection is
 * not timing out, who could not answer.
 */
bool Ready_IsVoter(int client) {
	return Match_IsPlayer(client) && !IsClientTimingOut(client);
}

/**
 * The players who vote in the ready vote.
 */
int Ready_CountVoters() {
	int voters = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (Ready_IsVoter(client)) {
			voters++;
		}
	}
	return voters;
}

/**
 * The voters of both teams who are ready.
 */
int Ready_CountReady() {
	return Ready_CountReadyOf(TEAM_RED) + Ready_CountReadyOf(TEAM_BLU);
}

/**
 * The voters of the team who are ready.
 */
int Ready_CountReadyOf(int team) {
	int ready = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (s_Ready[client] && Ready_IsVoter(client) && GetClientTeam(client) == team) {
			ready++;
		}
	}
	return ready;
}

static void OnEnabledChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (convar.BoolValue) {
		return;
	}
	Ready_Reset();
}

static Action OnReadyCommand(int client, int args) {
	if (!Engine_IsPaused() || !Ready_IsRequired()) {
		ETF2L_Reply(client, "{muted}%t", "Ready nothing");
		return Plugin_Handled;
	}
	if (!Pause_MayUseCommands(client)) {
		return Plugin_Handled;
	}
	Pause_RequestUnpause(client);
	return Plugin_Handled;
}
