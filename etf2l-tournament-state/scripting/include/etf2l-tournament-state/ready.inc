/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The ready-up gate: ETF2LTournament_OnReadyUp lets other plugins block a
 * team (mp_tournament_readymode 0) or a player (readymode 1) from readying
 * up. Both come as client commands, tournament_readystate and
 * tournament_player_readystate, which the command listeners see before the
 * game does. The forward is called only when the game would act on the
 * command (CTFGameRules::ClientCommand, PlayerReadyStatus_UpdatePlayerState);
 * unreadying always goes through. Commands other plugins send with
 * FakeClientCommand are treated like a player's own.
 */

#if defined _etf2l_tournament_state_ready_included
#endinput
#endif
#define _etf2l_tournament_state_ready_included

// TF2's TOURNAMENT_NOCANCEL_TIME: in the countdown's last seconds a player's ready state is fixed.
#define TOURNAMENT_NOCANCEL_SECONDS 10.0

static GlobalForward s_OnReadyUp;

/**
 * Creates the forward ETF2LTournament_OnReadyUp.
 */
void Ready_CreateForward() {
	s_OnReadyUp = new GlobalForward("ETF2LTournament_OnReadyUp", ET_Hook, Param_Cell, Param_Cell, Param_Cell);
}

/**
 * Listens to the commands that ready up a team or a player.
 */
void Ready_Init() {
	AddCommandListener(Command_TeamReadyState, "tournament_readystate");
	AddCommandListener(Command_PlayerReadyState, "tournament_player_readystate");
}

static Action Command_TeamReadyState(int client, const char[] command, int argc) {
	if (!WouldReadyTeam(client, argc)) {
		return Plugin_Continue;
	}
	return AskToReadyUp(client, false);
}

static Action Command_PlayerReadyState(int client, const char[] command, int argc) {
	if (!WouldReadyPlayer(client, argc)) {
		return Plugin_Continue;
	}
	return AskToReadyUp(client, true);
}

static bool WouldReadyTeam(int client, int argc) {
	if (!IsReadyRequest(client, argc) || Conditions_IsPlayerReadyMode()) {
		return false;
	}
	return !GameRules_GetProp("m_bTeamReady", 1, GetClientTeam(client));
}

static bool WouldReadyPlayer(int client, int argc) {
	if (!IsReadyRequest(client, argc) || !Conditions_IsPlayerReadyMode()) {
		return false;
	}
	if (GameRules_GetRoundState() != RoundState_BetweenRounds || !GameRules_GetProp("m_bHaveMinPlayersToEnableReady")
	    || IsInFinalCountdown()) {
		return false;
	}
	return !GameRules_GetProp("m_bPlayerReady", 1, client);
}

// A player on RED or BLU asks to be ready, before the match in tournament mode.
static bool IsReadyRequest(int client, int argc) {
	if (client <= 0 || argc < 1 || GetCmdArgInt(1) != 1) {
		return false;
	}
	int team = GetClientTeam(client);
	if (team != TEAM_RED && team != TEAM_BLU) {
		return false;
	}
	return Conditions_IsTournamentEnabled() && GameRules_GetProp("m_bInWaitingForPlayers");
}

static bool IsInFinalCountdown() {
	float restartTime = GameRules_GetPropFloat("m_flRestartRoundTime");
	return restartTime > 0.0 && restartTime <= GetGameTime() + TOURNAMENT_NOCANCEL_SECONDS;
}

// Plugin_Handled or more from any plugin blocks the command.
static Action AskToReadyUp(int client, bool isPlayerReady) {
	int team = GetClientTeam(client);
	Action result = Plugin_Continue;
	Call_StartForward(s_OnReadyUp);
	Call_PushCell(client);
	Call_PushCell(team);
	Call_PushCell(isPlayerReady);
	Call_Finish(result);
	if (result < Plugin_Handled) {
		return Plugin_Continue;
	}

	char color[4];
	strcopy(color, sizeof(color), team == TEAM_RED ? "RED" : "BLU");
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	if (isPlayerReady) {
		ETF2L_LogInfo("Player ready-up of %s (%s) blocked", name, color);
	} else {
		ETF2L_LogInfo("Ready-up of %s by %s blocked", color, name);
	}
	return Plugin_Handled;
}
