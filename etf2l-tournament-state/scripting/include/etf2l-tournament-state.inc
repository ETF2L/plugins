/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Tournament State API for other plugins: the etf2l-tournament-state
 * plugin (library "etf2l-tournament-state") follows the tournament mode
 * (mp_tournament), tells through forwards when a match starts, is reset
 * before it got going, is about to end and ends, and answers what the match
 * looks like right now through the static methods of ETF2LTournament.
 *
 * A match starts when the ready-up countdown starts (or a round restarts
 * outside a match, which is how it starts in mp_tournament_readymode 1,
 * whose countdown fires no event) and lasts until game over or until it is stopped (a team
 * unreadies, mp_tournament_restart, mp_tournament 0, the map ends; the
 * teams or the server emptying out restarts the tournament). Stopped within
 * a minute of its start it is reset, later it ends midgame.
 *
 * During ETF2LTournament_OnReset and ETF2LTournament_OnEnd the methods still
 * show the match as running. Times are engine times (GetEngineTime), and the
 * durations of rounds and captures game times (GetGameTime: setup included,
 * server pauses left out); -1.0 means unknown or never.
 *
 * Team A is the team that played RED at the match's start; it stays Team A
 * through every swap of the colors (mp_switchteams, stopwatch halves).
 * Colors are team indexes as GetClientTeam gives them: 2 RED, 3 BLU.
 */

#if defined _etf2l_tournament_state_included
#endinput
#endif
#define _etf2l_tournament_state_included

/**
 * The two teams of a match, whatever color they play.
 */
enum ETF2LTournamentTeam {
	ETF2LTeam_None = 0, // no team: a stalemate, a tie, a spectator color or no match
	ETF2LTeam_A,        // played RED at the match's start
	ETF2LTeam_B         // played BLU at the match's start
};

/**
 * Why a round ended, TF2's WINREASON_* (teamplayroundbased_gamerules.h).
 */
enum ETF2LWinReason {
	ETF2LWinReason_None = 0,
	ETF2LWinReason_AllPointsCaptured,
	ETF2LWinReason_OpponentsDead,
	ETF2LWinReason_FlagCaptureLimit,
	ETF2LWinReason_DefendUntilTimeLimit,
	ETF2LWinReason_Stalemate,
	ETF2LWinReason_TimeLimit,
	ETF2LWinReason_WinLimit,
	ETF2LWinReason_WinDiffLimit,
	ETF2LWinReason_RDReactorCaptured,
	ETF2LWinReason_RDCoresCollected,
	ETF2LWinReason_RDReactorReturned,
	ETF2LWinReason_PDPoints,
	ETF2LWinReason_Scored,
	ETF2LWinReason_StopwatchWatchingRounds,
	ETF2LWinReason_StopwatchWatchingFinalRound,
	ETF2LWinReason_StopwatchPlayingRounds
};

/**
 * A match starts: the ready-up countdown started, or a round restarted
 * outside a match (in mp_tournament_readymode 1 always the latter, right
 * before the first round). Only in tournament mode.
 */
forward void ETF2LTournament_OnStart();

/**
 * A match was stopped within a minute of its start, before it got going.
 * Not followed by ETF2LTournament_OnEnd.
 */
forward void ETF2LTournament_OnReset();

/**
 * A match ended.
 *
 * @param endedMidgame  true when it was stopped more than a minute after its
 *                      start, false at game over.
 */
forward void ETF2LTournament_OnEnd(bool endedMidgame);

/**
 * A round of the match started, the stages of multi-stage maps included.
 *
 * @param round    The full round: the full rounds played plus 1, shared by
 *                 every stage of one full round.
 * @param isFirst  true only for the match's very first round start, after
 *                 the countdown.
 */
forward void ETF2LTournament_OnRoundStart(int round, bool isFirst);

/**
 * A round of the match was won. All state (rounds played, score, stopwatch
 * captures and the end of a stopwatch pair) is updated before; the stopwatch
 * half changes only at the next round start. The colors are still the
 * round's, TF2 swaps them when the next round starts. ETF2LTournament_OnAboutToEnd
 * follows when the win meets a win condition.
 *
 * @param team       The winner.
 * @param fullRound  false for a stage of a multi-stage map.
 * @param reason     Why the round ended.
 * @param duration   The round's game time in seconds.
 */
forward void ETF2LTournament_OnRoundWon(ETF2LTournamentTeam team, bool fullRound, ETF2LWinReason reason,
                                        float duration);

/**
 * A round of the match ended without a winner. The start of sudden death
 * calls nothing. Otherwise like ETF2LTournament_OnRoundWon.
 */
forward void ETF2LTournament_OnRoundStalemate(bool fullRound, ETF2LWinReason reason, float duration);

/**
 * A team (mp_tournament_readymode 0) or a player (readymode 1) is about to
 * ready up, before the match in tournament mode. Called only when the game
 * would act on it; unreadying is never asked. Readying up that other plugins
 * send with FakeClientCommand is asked too. A blocking plugin tells the
 * player why itself.
 *
 * @param client         The player who readies up their team or themselves.
 * @param team           The player's color: 2 RED, 3 BLU.
 * @param isPlayerReady  true when the player readies up only themselves
 *                       (readymode 1).
 * @return               Plugin_Handled or higher to block the ready-up,
 *                       Plugin_Continue to let it through.
 */
forward Action ETF2LTournament_OnReadyUp(int client, int team, bool isPlayerReady);

/**
 * The match is about to end, once per match: the time limit has 5 seconds
 * or less left, or a round was won after which a win condition is met
 * (time limit, win limit, win difference, max rounds). At such a round win
 * the game is over after mp_bonusroundtime.
 */
forward void ETF2LTournament_OnAboutToEnd();

methodmap ETF2LTournament {
	/**
	 * @return  Whether a match is running.
	 */
	public static native bool IsInMatch();

	/**
	 * @return  Whether the match is between the end of a round or stage (a
	 *          win or a stalemate) and the next round start.
	 */
	public static native bool IsBonusRoundTime();

	/**
	 * @return  Whether the match's first round started.
	 */
	public static native bool HasFirstRoundStarted();

	/**
	 * @return  Whether the match's ready-up countdown is running; never in
	 *          mp_tournament_readymode 1 but after a late load in it.
	 */
	public static native bool IsCountdownRunning();

	/**
	 * @return  The full rounds played in the match.
	 */
	public static native int GetRoundsPlayed();

	/**
	 * @return  When the match started, -1.0 when none ran on this map. For a
	 *          match already running when the plugin loaded: the start of its
	 *          first round when it was in a round, the plugin's load when it
	 *          was in its ready-up countdown.
	 */
	public static native float GetStartTime();

	/**
	 * @return  When the time limit will run out, -1.0 when there is no time
	 *          limit or GetTimeLeft is -1.
	 */
	public static native float GetEndTime();

	/**
	 * @return  When the match's last round started, -1.0 when none started
	 *          (yet, or since the plugin loaded).
	 */
	public static native float GetLastRoundStart();

	/**
	 * @return  When the match's last round ended (won or in a stalemate, a
	 *          stage too), -1.0 when none.
	 */
	public static native float GetLastRoundEnd();

	/**
	 * Unlike GetMapTimeLeft, tells a disabled time limit from one that ran
	 * out.
	 *
	 * @return  The seconds left on the time limit, 0 when it ran out, -1 when
	 *          there is no time limit, no match or the first round has not
	 *          started.
	 */
	public static native int GetTimeLeft();

	/**
	 * @param ish  Count a time limit with 10 seconds or less left as met.
	 * @return     Whether the time limit, win limit, win difference or max
	 *             rounds of the match is met; false when no match runs.
	 */
	public static native bool IsWinConditionMet(bool ish = true);

	/**
	 * @param team  ETF2LTeam_A or ETF2LTeam_B.
	 * @return      The team's color now, 0 when no match runs.
	 */
	public static native int GetTeamColor(ETF2LTournamentTeam team);

	/**
	 * @param team  A color (team index).
	 * @return      The team playing it, ETF2LTeam_None for another index or
	 *              when no match runs.
	 */
	public static native ETF2LTournamentTeam GetTeamOfColor(int team);

	/**
	 * The result is kept after the match until the next match starts, across
	 * map changes.
	 *
	 * @return  Whether the score is known: false before the first match since
	 *          the plugin loaded and for a match taken over on a late load.
	 */
	public static native bool IsScoreKnown();

	/**
	 * What the score counts depends on the game mode and its cvar
	 * (sm_etf2l_tournament_state_score_*): the game's score, or won full
	 * rounds (in stopwatch the pairs won).
	 *
	 * @param team  ETF2LTeam_A or ETF2LTeam_B.
	 * @return      The team's score in the match, -1 while it is unknown.
	 */
	public static native int GetScore(ETF2LTournamentTeam team);

	/**
	 * @return  The team with the higher score, ETF2LTeam_None on a tie,
	 *          before any score or while the score is unknown.
	 */
	public static native ETF2LTournamentTeam GetWinner();

	/**
	 * @return  Whether the match is (or was) played in stopwatch mode, fixed
	 *          at its start.
	 */
	public static native bool IsStopwatch();

	/**
	 * @return  1 or 2, the half of the running (or last) stopwatch pair; 0
	 *          outside stopwatch, before the first round, and after a late
	 *          load until the next pair.
	 */
	public static native int GetStopwatchHalf();

	/**
	 * @param team  ETF2LTeam_A or ETF2LTeam_B.
	 * @return      The points the team captured as attackers in the running
	 *              (or last) stopwatch pair, known at the end of its half; -1
	 *              while it has not attacked yet in the pair.
	 */
	public static native int GetStopwatchCaptures(ETF2LTournamentTeam team);

	/**
	 * As TF2's stopwatch counts it, known at the end of the team's half.
	 *
	 * @param team  ETF2LTeam_A or ETF2LTeam_B.
	 * @return      The game time in seconds from the end of setup to the
	 *              team's last capture in the running (or last) stopwatch
	 *              pair; -1.0 when it captured nothing or has not attacked
	 *              yet in the pair.
	 */
	public static native float GetStopwatchCaptureSeconds(ETF2LTournamentTeam team);
}

public SharedPlugin __pl_etf2l_tournament_state = {
	name = "etf2l-tournament-state",
	file = "etf2l-tournament-state.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public void __pl_etf2l_tournament_state_SetNTVOptional() {
	MarkNativeAsOptional("ETF2LTournament.IsInMatch");
	MarkNativeAsOptional("ETF2LTournament.IsBonusRoundTime");
	MarkNativeAsOptional("ETF2LTournament.HasFirstRoundStarted");
	MarkNativeAsOptional("ETF2LTournament.IsCountdownRunning");
	MarkNativeAsOptional("ETF2LTournament.GetRoundsPlayed");
	MarkNativeAsOptional("ETF2LTournament.GetStartTime");
	MarkNativeAsOptional("ETF2LTournament.GetEndTime");
	MarkNativeAsOptional("ETF2LTournament.GetLastRoundStart");
	MarkNativeAsOptional("ETF2LTournament.GetLastRoundEnd");
	MarkNativeAsOptional("ETF2LTournament.GetTimeLeft");
	MarkNativeAsOptional("ETF2LTournament.IsWinConditionMet");
	MarkNativeAsOptional("ETF2LTournament.GetTeamColor");
	MarkNativeAsOptional("ETF2LTournament.GetTeamOfColor");
	MarkNativeAsOptional("ETF2LTournament.IsScoreKnown");
	MarkNativeAsOptional("ETF2LTournament.GetScore");
	MarkNativeAsOptional("ETF2LTournament.GetWinner");
	MarkNativeAsOptional("ETF2LTournament.IsStopwatch");
	MarkNativeAsOptional("ETF2LTournament.GetStopwatchHalf");
	MarkNativeAsOptional("ETF2LTournament.GetStopwatchCaptures");
	MarkNativeAsOptional("ETF2LTournament.GetStopwatchCaptureSeconds");
}
#endif
