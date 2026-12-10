/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Whose players a run of the checks looks at: a team's, one player's, or
 * those of both teams. Only human players on RED and BLU are ever looked
 * at; bots, SourceTV and spectators are not.
 */

#if defined _etf2l_preflight_scope_included
#endinput
#endif
#define _etf2l_preflight_scope_included

#include <etf2l-common/game>

#define SCOPE_BOTH_TEAMS 0
#define SCOPE_TEAM_NAME_LENGTH 4

/** The players a run of the checks looks at. */
enum struct Scope {
	int team;   // TEAM_RED, TEAM_BLU or SCOPE_BOTH_TEAMS
	int player; // the only player looked at; 0 for every player of the team
}

/**
 * The scope of a team's ready-up, or of one player's.
 */
void Scope_OfReadyUp(int client, int team, bool isPlayerReady, Scope scope) {
	scope.team = team;
	scope.player = isPlayerReady ? client : 0;
}

/**
 * The scope of someone who asks for the checklist: their team, or both
 * teams for a spectator and the server console.
 */
void Scope_OfViewer(int client, Scope scope) {
	scope.player = 0;
	scope.team = SCOPE_BOTH_TEAMS;
	if (client <= 0 || !IsClientInGame(client)) {
		return;
	}
	int team = GetClientTeam(client);
	if (Game_IsPlayingTeam(team)) {
		scope.team = team;
	}
}

/**
 * The name of a playing team, "RED" or "BLU", as messages and logs call it.
 */
void Scope_GetTeamName(int team, char[] name, int maxlength) {
	strcopy(name, maxlength, team == TEAM_RED ? "RED" : "BLU");
}

/**
 * Whether the client is a human player on RED or BLU.
 */
bool Scope_IsPlayer(int client) {
	return IsClientInGame(client) && !IsFakeClient(client) && Game_IsPlayingTeam(GetClientTeam(client));
}

/**
 * Whether the scope looks at the client.
 */
bool Scope_Includes(Scope scope, int client) {
	if (!Scope_IsPlayer(client)) {
		return false;
	}
	if (scope.player != 0) {
		return client == scope.player;
	}
	return scope.team == SCOPE_BOTH_TEAMS || GetClientTeam(client) == scope.team;
}
