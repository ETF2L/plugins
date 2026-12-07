/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The match and its transitions: start, the takeover of a running match on
 * a late load, stop (a reset or a midgame end), the end at game over, round
 * starts, round wins and stalemates, the stopwatch's setup ends and captures,
 * and the about-to-end moment. Only this file changes the match's state; the
 * other files read it through the Match_ getters. Every transition but the
 * takeover calls its forward; all but the round starts after the first and
 * the stopwatch's events are logged. The forwards see the match still
 * running when it stops or ends; it is left after them.
 */

#if defined _etf2l_tournament_state_match_included
#endinput
#endif
#define _etf2l_tournament_state_match_included

#include <etf2l-common/game>

#define UNKNOWN_TIME -1.0
// A match stopped within this many seconds of its start counts as never begun.
#define RESET_GRACE_SECONDS 60.0
// On ctf maps a game over only ends the match within the bonus time and
// this many seconds after a round win.
#define CTF_GAME_OVER_MARGIN_SECONDS 2.5

enum struct MatchState {
	bool inMatch;
	bool bonusRoundTime;
	bool firstRoundStarted;
	bool countdownRunning;
	bool aboutToEndFired;
	float startTime;
	float lastRoundStart;
	float lastRoundEnd;
	int roundsPlayed;
}

// How a running match is left.
enum MatchExit {
	MatchExit_Reset,
	MatchExit_EndedMidgame,
	MatchExit_EndedAtGameOver
};

static MatchState s_Match;

static GlobalForward s_OnStart;
static GlobalForward s_OnReset;
static GlobalForward s_OnEnd;
static GlobalForward s_OnRoundStart;
static GlobalForward s_OnRoundWon;
static GlobalForward s_OnRoundStalemate;
static GlobalForward s_OnAboutToEnd;

/**
 * Creates the forwards of the match: start, reset, end, round start, round
 * won, stalemate and about to end.
 */
void Match_CreateForwards() {
	s_OnStart = new GlobalForward("ETF2LTournament_OnStart", ET_Ignore);
	s_OnReset = new GlobalForward("ETF2LTournament_OnReset", ET_Ignore);
	s_OnEnd = new GlobalForward("ETF2LTournament_OnEnd", ET_Ignore, Param_Cell);
	s_OnRoundStart = new GlobalForward("ETF2LTournament_OnRoundStart", ET_Ignore, Param_Cell, Param_Cell);
	s_OnRoundWon = new GlobalForward("ETF2LTournament_OnRoundWon", ET_Ignore, Param_Cell, Param_Cell, Param_Cell,
	                                 Param_Float);
	s_OnRoundStalemate = new GlobalForward("ETF2LTournament_OnRoundStalemate", ET_Ignore, Param_Cell, Param_Cell,
	                                       Param_Float);
	s_OnAboutToEnd = new GlobalForward("ETF2LTournament_OnAboutToEnd", ET_Ignore);
}

/**
 * A new map has no match and no rounds; the last match's times are gone.
 */
void Match_ForgetMap() {
	MatchState empty;
	empty.startTime = UNKNOWN_TIME;
	empty.lastRoundStart = UNKNOWN_TIME;
	empty.lastRoundEnd = UNKNOWN_TIME;
	s_Match = empty;
}

/**
 * Whether a match runs.
 */
bool Match_IsRunning() {
	return s_Match.inMatch;
}

/**
 * Whether the match is in the bonus time after a round win.
 */
bool Match_IsBonusRoundTime() {
	return s_Match.bonusRoundTime;
}

/**
 * Whether the match's first round started.
 */
bool Match_HasFirstRoundStarted() {
	return s_Match.firstRoundStarted;
}

/**
 * Whether the ready-up countdown runs.
 */
bool Match_IsCountdownRunning() {
	return s_Match.countdownRunning;
}

/**
 * The rounds the match has played.
 */
int Match_GetRoundsPlayed() {
	return s_Match.roundsPlayed;
}

/**
 * The engine time the match started at.
 */
float Match_GetStartTime() {
	return s_Match.startTime;
}

/**
 * The engine time the last round started at.
 */
float Match_GetLastRoundStart() {
	return s_Match.lastRoundStart;
}

/**
 * The engine time the last round ended at.
 */
float Match_GetLastRoundEnd() {
	return s_Match.lastRoundEnd;
}

/**
 * The seconds since the match started.
 */
float Match_SecondsSinceStart() {
	return GetEngineTime() - s_Match.startTime;
}

/**
 * Starts a match while the tournament mode is on and none runs;
 * isCountdownStart for one whose ready-up countdown started.
 */
void Match_Start(bool isCountdownStart) {
	if (s_Match.inMatch || !Conditions_IsTournamentEnabled()) {
		return;
	}
	Begin(GetEngineTime(), false);
	s_Match.countdownRunning = isCountdownStart;
	ETF2L_LogInfo("Match started: %s", isCountdownStart ? "the ready-up countdown started" : "a round restarted");

	Call_StartForward(s_OnStart);
	Call_Finish();
}

/**
 * A late load in the ready-up countdown: the match starts now, without a
 * forward.
 */
void Match_AdoptCountdown() {
	Begin(GetEngineTime(), true);
	s_Match.countdownRunning = true;
	ETF2L_LogInfo("Adopted a running match in its ready-up countdown");
}

/**
 * A late load in a round, without a forward: the match started with its
 * first round, and the last round start is unknown.
 */
void Match_AdoptRound(float secondsSinceFirstRound, int roundsPlayed, bool isBonusRoundTime) {
	Begin(GetEngineTime() - secondsSinceFirstRound, true);
	s_Match.firstRoundStarted = true;
	s_Match.bonusRoundTime = isBonusRoundTime;
	s_Match.roundsPlayed = roundsPlayed;
	ETF2L_LogInfo("Adopted a running match: first round %.0f seconds ago, %d rounds played", secondsSinceFirstRound,
	              roundsPlayed);
}

// The state of a new match, its teams, result and stopwatch pair. Taken
// over on a late load, Team A plays RED now and the score is unknown.
static void Begin(float startTime, bool isAdopted) {
	Match_ForgetMap();
	s_Match.inMatch = true;
	s_Match.startTime = startTime;

	GameMode mode = Conditions_GetGameMode();
	bool isStopwatch = mode == GameMode_Stopwatch;
	Teams_Start();
	if (isAdopted) {
		Result_Adopt(mode);
		Stopwatch_Adopt(isStopwatch);
		return;
	}
	Result_Start(mode);
	Stopwatch_Start(isStopwatch);
}

/**
 * A team unreadied, the tournament restarted or was turned off, or the map
 * ends: within a minute of the start the match is reset, later it ends
 * midgame.
 */
void Match_Stop() {
	if (!s_Match.inMatch) {
		return;
	}
	Leave(Match_SecondsSinceStart() > RESET_GRACE_SECONDS ? MatchExit_EndedMidgame : MatchExit_Reset);
}

/**
 * tf_game_over or teamplay_game_over. Other events such as the round win may
 * come in the same frame. A log with the game over before the round win has
 * no valid rounds for logs.tf, so the end waits for the next frame. On ctf
 * maps, as in F2's match.inc, only a game over at the end of a round win's
 * bonus time counts; F2's 7.5 seconds were the shortest bonus time plus the
 * margin, which a longer mp_bonusroundtime outlasted.
 */
void Match_GameOver() {
	if (!s_Match.inMatch) {
		return;
	}
	float window = float(Conditions_GetBonusRoundSeconds()) + CTF_GAME_OVER_MARGIN_SECONDS;
	if (Conditions_IsCtf() && GetEngineTime() - s_Match.lastRoundEnd > window) {
		return;
	}
	RequestFrame(Frame_EndAtGameOver);
}

// The match may have been stopped since the game over.
static void Frame_EndAtGameOver(any data) {
	if (!s_Match.inMatch) {
		return;
	}
	Leave(MatchExit_EndedAtGameOver);
}

// The forwards still see the match running; it is left after them.
static void Leave(MatchExit matchExit) {
	s_Match.bonusRoundTime = false;
	s_Match.countdownRunning = false;
	Result_Freeze();

	float seconds = Match_SecondsSinceStart();
	switch (matchExit) {
		case MatchExit_Reset: {
			ETF2L_LogInfo("Match reset %.0f seconds after its start", seconds);
			Call_StartForward(s_OnReset);
			Call_Finish();
		}
		case MatchExit_EndedMidgame: {
			ETF2L_LogInfo("Match ended midgame after %.0f seconds and %d rounds", seconds, s_Match.roundsPlayed);
			CallOnEnd(true);
		}
		case MatchExit_EndedAtGameOver: {
			ETF2L_LogInfo("Match ended at game over after %.0f seconds and %d rounds", seconds, s_Match.roundsPlayed);
			CallOnEnd(false);
		}
	}
	s_Match.inMatch = false;
}

/**
 * A round of the match started.
 */
void Match_RoundStarted() {
	if (!s_Match.inMatch) {
		return;
	}
	s_Match.bonusRoundTime = false;
	s_Match.countdownRunning = false;
	s_Match.lastRoundStart = GetEngineTime();
	bool isFirst = !s_Match.firstRoundStarted;
	s_Match.firstRoundStarted = true;
	Stopwatch_RoundStarted(s_Match.roundsPlayed);
	Result_RoundStarted();
	if (isFirst) {
		ETF2L_LogInfo("First round started");
	}

	Call_StartForward(s_OnRoundStart);
	Call_PushCell(s_Match.roundsPlayed + 1);
	Call_PushCell(isFirst);
	Call_Finish();
}

/**
 * The colors are still the round's: TF2 swaps them at the next round's
 * respawn. A winner of team 0 is a stalemate.
 */
void Match_RoundWon(int winnerColor, bool fullRound, ETF2LWinReason reason, float duration) {
	if (!s_Match.inMatch) {
		return;
	}
	s_Match.bonusRoundTime = true;
	s_Match.lastRoundEnd = GetEngineTime();
	if (fullRound) {
		s_Match.roundsPlayed++;
	}
	ETF2LTournamentTeam winner = Teams_GetTeamOfColor(winnerColor);
	bool pairEnded = Stopwatch_RoundWon(winnerColor, fullRound, s_Match.roundsPlayed);
	Result_RoundWon(winner, fullRound, pairEnded);

	if (Teams_IsPlayingTeam(winner)) {
		ETF2L_LogInfo("Round %d won by team %s (%s)%s after %.0f seconds", RoundOfWin(fullRound),
		              winner == ETF2LTeam_A ? "A" : "B", winnerColor == TEAM_RED ? "RED" : "BLU",
		              fullRound ? "" : ", a stage", duration);
		CallOnRoundWon(winner, fullRound, reason, duration);
	} else {
		ETF2L_LogInfo("Round %d ended in a stalemate%s after %.0f seconds", RoundOfWin(fullRound),
		              fullRound ? "" : ", a stage", duration);
		CallOnRoundStalemate(fullRound, reason, duration);
	}

	// The winner's score is counted before the event.
	if (Conditions_IsWinConditionMet(false)) {
		Match_AboutToEnd();
	}
}

// The full round the win belongs to, before or after it was counted.
static int RoundOfWin(bool fullRound) {
	return fullRound ? s_Match.roundsPlayed : s_Match.roundsPlayed + 1;
}

/**
 * teamplay_setup_finished: the stopwatch's clock of the half starts.
 */
void Match_SetupFinished() {
	if (!s_Match.inMatch) {
		return;
	}
	Stopwatch_SetupFinished();
}

/**
 * teamplay_point_captured by the color: the stopwatch's capture times. A
 * capture that won the round comes after the win, which took it into account.
 */
void Match_PointCaptured(int cappingColor) {
	if (!s_Match.inMatch || s_Match.bonusRoundTime) {
		return;
	}
	Stopwatch_PointCaptured(cappingColor);
}

/**
 * Once per match.
 */
void Match_AboutToEnd() {
	if (!s_Match.inMatch || s_Match.aboutToEndFired) {
		return;
	}
	s_Match.aboutToEndFired = true;
	ETF2L_LogInfo("Match about to end after %d rounds", s_Match.roundsPlayed);

	Call_StartForward(s_OnAboutToEnd);
	Call_Finish();
}

static void CallOnRoundWon(ETF2LTournamentTeam winner, bool fullRound, ETF2LWinReason reason, float duration) {
	Call_StartForward(s_OnRoundWon);
	Call_PushCell(winner);
	Call_PushCell(fullRound);
	Call_PushCell(reason);
	Call_PushFloat(duration);
	Call_Finish();
}

static void CallOnRoundStalemate(bool fullRound, ETF2LWinReason reason, float duration) {
	Call_StartForward(s_OnRoundStalemate);
	Call_PushCell(fullRound);
	Call_PushCell(reason);
	Call_PushFloat(duration);
	Call_Finish();
}

static void CallOnEnd(bool endedMidgame) {
	Call_StartForward(s_OnEnd);
	Call_PushCell(endedMidgame);
	Call_Finish();
}
