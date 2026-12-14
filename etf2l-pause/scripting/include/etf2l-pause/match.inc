/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The match the pause rules apply to: whether one is being played, who its
 * players are and who stands above it. A match is live in tournament mode
 * from the restart that follows both teams' ready until the game is over;
 * the plugin reads that from the game rules. Outside a live match every
 * pause is as free as without the rules.
 */

#if defined _etf2l_pause_match_included
#endinput
#endif
#define _etf2l_pause_match_included

#define TEAM_NONE 0
// The size of an array indexed by team.
#define TEAM_SLOTS 4
// The two teams by the side they started the map on, which they keep through
// a switch of sides: the size of an array indexed by roster.
#define ROSTERS 2
#define TEAM_NAME_LENGTH 32
// A team's name from Match_GetEscapedTeamName.
#define ESCAPED_TEAM_NAME_LENGTH (TEAM_NAME_LENGTH + ETF2L_ESCAPE_BYTES)

// The admin override a referee needs, and the flag it has by default.
#define REFEREE_OVERRIDE "sm_etf2l_pause_referee"
#define REFEREE_FLAG ADMFLAG_GENERIC

static ConVar s_CvarTournament;
// The game rules can only be read while a map runs.
static bool s_MapRunning;

/**
 * Finds mp_tournament.
 */
void Match_Init() {
	s_CvarTournament = FindConVar("mp_tournament");
}

/**
 * A map runs.
 */
void Match_OnMapStart() {
	s_MapRunning = true;
}

/**
 * No map runs.
 */
void Match_OnMapEnd() {
	s_MapRunning = false;
}

/**
 * Whether a tournament match is live: a map runs, the teams readied up and
 * the game is not over.
 */
bool Match_IsLive() {
	return s_MapRunning
		&& s_CvarTournament.BoolValue
		&& GameRules_GetProp("m_bAwaitingReadyRestart") == 0
		&& GameRules_GetProp("m_bInWaitingForPlayers") == 0
		&& GameRules_GetRoundState() != RoundState_GameOver;
}

/**
 * The roster that plays as the team now: 0 for the one that started the map
 * as RED, 1 for the other.
 */
int Match_RosterOf(int team) {
	if (!Game_IsPlayingTeam(team)) {
		ThrowError("Team %d is no roster", team);
	}
	bool startedAsRed = (team == TEAM_RED) != Game_AreTeamsSwitched();
	return startedAsRed ? 0 : 1;
}

/**
 * The team the roster plays as now: Match_RosterOf the other way round.
 */
int Match_TeamOfRoster(int roster) {
	if (roster != 0 && roster != 1) {
		ThrowError("Roster %d is no roster", roster);
	}
	bool playsAsRed = (roster == 0) != Game_AreTeamsSwitched();
	return playsAsRed ? TEAM_RED : TEAM_BLU;
}

/**
 * A human on one of the two teams. Bots never count.
 */
bool Match_IsPlayer(int client) {
	return client > 0
		&& IsClientInGame(client)
		&& !IsFakeClient(client)
		&& Game_IsPlayingTeam(GetClientTeam(client));
}

/**
 * The console, RCON, and admins in the game on neither team: no rule binds
 * them. A client still connecting has no team and is no referee yet.
 */
bool Match_IsReferee(int client) {
	if (client == 0) {
		return true;
	}
	return IsClientInGame(client)
		&& !Game_IsPlayingTeam(GetClientTeam(client))
		&& CheckCommandAccess(client, REFEREE_OVERRIDE, REFEREE_FLAG, true);
}

/**
 * The game's name of the team ("Red" or "Blue").
 */
void Match_TeamName(int team, char[] name, int length) {
	GetTeamName(team, name, length);
}

/**
 * The game's name of the team ("Red" or "Blue"), escaped as outside text for
 * a message.
 */
void Match_GetEscapedTeamName(int team, char[] name, int length) {
	char raw[TEAM_NAME_LENGTH];
	Match_TeamName(team, raw, sizeof(raw));
	ETF2L_Escape(raw, name, length);
}
