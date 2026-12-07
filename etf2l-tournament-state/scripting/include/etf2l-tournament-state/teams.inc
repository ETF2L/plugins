/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Team A and Team B of the match and their colors. Team A played RED at the
 * match's start (on a late load at the takeover); a swap shows in the game
 * rules' m_bTeamsSwitched, which TF2 flips when it swaps the teams at a
 * round's respawn and resets with a new map. Also the teams' roles, which
 * tell the attackers of an attack/defense map.
 */

#if defined _etf2l_tournament_state_teams_included
#endinput
#endif
#define _etf2l_tournament_state_teams_included

// CTFTeam's m_iRole (tf_shareddefs.h).
#define TEAM_ROLE_DEFENDERS 1
#define TEAM_ROLE_ATTACKERS 2

static bool s_SwitchedAtStart;

/**
 * Notes the sides the teams start the match on.
 */
void Teams_Start() {
	s_SwitchedAtStart = Game_AreTeamsSwitched();
}

/**
 * 0 when no match runs: after it the game may have reset m_bTeamsSwitched.
 */
int Teams_GetColor(ETF2LTournamentTeam team) {
	if (!Match_IsRunning()) {
		return 0;
	}
	bool playsRed = (team == ETF2LTeam_A) != IsSwappedSinceStart();
	return playsRed ? TEAM_RED : TEAM_BLU;
}

/**
 * The match's team that plays as the color, ETF2LTeam_None when no match
 * runs or for another color.
 */
ETF2LTournamentTeam Teams_GetTeamOfColor(int color) {
	if (!Match_IsRunning() || (color != TEAM_RED && color != TEAM_BLU)) {
		return ETF2LTeam_None;
	}
	bool isTeamA = (color == TEAM_RED) != IsSwappedSinceStart();
	return isTeamA ? ETF2LTeam_A : ETF2LTeam_B;
}

/**
 * Whether a team is one of the match's two.
 */
bool Teams_IsPlayingTeam(ETF2LTournamentTeam team) {
	return team == ETF2LTeam_A || team == ETF2LTeam_B;
}

/**
 * Whether one team attacks and the other defends, as on attack/defend
 * maps.
 */
bool Teams_HaveAttackersAndDefenders() {
	return Teams_GetColorOfRole(TEAM_ROLE_ATTACKERS) != 0 && Teams_GetColorOfRole(TEAM_ROLE_DEFENDERS) != 0;
}

/**
 * The color whose team has the role, 0 when none has it.
 */
int Teams_GetColorOfRole(int role) {
	int team = -1;
	while ((team = FindEntityByClassname(team, "tf_team")) != -1) {
		if (GetEntProp(team, Prop_Send, "m_iRole") == role) {
			return GetEntProp(team, Prop_Send, "m_iTeamNum");
		}
	}
	return 0;
}

static bool IsSwappedSinceStart() {
	return Game_AreTeamsSwitched() != s_SwitchedAtStart;
}
