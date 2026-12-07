/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Taking over a match that was already running when the plugin loaded: reads
 * from the game rules whether one runs, in its countdown or in a round, and
 * hands it to the match, which calls no forward for it.
 *
 * Before a match the game waits for players (m_bInWaitingForPlayers), in
 * both ready modes, until the restart at the end of the countdown starts the
 * first round; mp_tournament_restart waits again. m_bAwaitingReadyRestart
 * does not tell it: in mp_tournament_readymode 1 the game never clears it.
 */

#if defined _etf2l_tournament_state_adopt_included
#endinput
#endif
#define _etf2l_tournament_state_adopt_included

/**
 * Takes over a match that ran before a late load: its countdown, or its
 * running round.
 */
void Adopt_RunningMatch() {
	if (!Conditions_IsTournamentEnabled()) {
		return;
	}
	if (GameRules_GetProp("m_bInWaitingForPlayers")) {
		// The countdown has set when its restart comes.
		if (GameRules_GetPropFloat("m_flRestartRoundTime") > GetGameTime()) {
			Match_AdoptCountdown();
		}
		return;
	}

	RoundState state = GameRules_GetRoundState();
	if (!IsRoundInProgress(state)) {
		return;
	}
	// The game resets the map time when the countdown's restart starts the first round.
	float secondsSinceFirstRound = GetGameTime() - GameRules_GetPropFloat("m_flMapResetTime");
	Match_AdoptRound(secondsSinceFirstRound, GameRules_GetProp("m_nRoundsPlayed"), state == RoundState_TeamWin);
}

static bool IsRoundInProgress(RoundState state) {
	return state == RoundState_Preround || state == RoundState_RoundRunning || state == RoundState_TeamWin
		|| state == RoundState_Stalemate || state == RoundState_Bonus;
}
