/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What plugins read of a TF2 match from the game: the two teams, whether
 * they switched sides, and the objective resource entity.
 */

#if defined _etf2l_common_game_included
#endinput
#endif
#define _etf2l_common_game_included

#include <sdktools>

#define TEAM_RED 2
#define TEAM_BLU 3

/**
 * Whether a team is one of the two that play, RED or BLU.
 */
stock bool Game_IsPlayingTeam(int team) {
	return team == TEAM_RED || team == TEAM_BLU;
}

/**
 * The other playing team.
 *
 * @error            A team that does not play.
 */
stock int Game_OpponentOf(int team) {
	if (!Game_IsPlayingTeam(team)) {
		ThrowError("Team %d does not play and has no opponent", team);
	}
	return team == TEAM_RED ? TEAM_BLU : TEAM_RED;
}

/**
 * Whether the teams play on the other side than at the start of the map.
 */
stock bool Game_AreTeamsSwitched() {
	return GameRules_GetProp("m_bTeamsSwitched") != 0;
}

/**
 * The tf_objective_resource entity, -1 when the map has none.
 */
stock int Game_FindObjectiveResource() {
	return FindEntityByClassname(-1, "tf_objective_resource");
}
