/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The stopwatch pair of a stopwatch match: its half, and per team the points
 * captured as attackers and the seconds from the end of setup to the last
 * capture. Whether the match is played in stopwatch is the match's to tell
 * at its start; outside stopwatch nothing is followed. Kept after the match
 * until the next match starts, like the result.
 *
 * Every half ends with a map reset (tf_gamerules.cpp InternalHandleTeamWin),
 * so it is a full round: counted from the pair's start, the first full round
 * is half 1, the next half 2. A half's captures are its attackers' game
 * score less their score at the pair's start: TF2 resets the scores after a
 * pair only when its stopwatch decides the second half
 * (CTFGameRules::StopWatchModeThink), not when the map's round timer ends it
 * after overtime, so the next pair starts with the scores kept. On a late load the half is unknown until a
 * pair ends; that shows in the game rules' m_bStopWatch, which TF2 clears
 * at the end of a pair's second half before the round win event.
 *
 * The seconds come from TF2's stopwatch timer (zz_stopwatch_timer, the
 * objective resource's m_iStopWatchTimer). In half 1 its total time grows at
 * each capture to the time since setup's end. In half 2 it counts down from
 * the first half's time in whole seconds, so a capture's seconds are that
 * minus the time remaining; when the first half's attackers captured
 * nothing, the game time since setup's end instead. The capture that wins
 * half 2 ends the round before its teamplay_point_captured
 * (CTeamControlPoint::SetOwner scores it first), so the win itself takes
 * its seconds.
 */

#if defined _etf2l_tournament_state_stopwatch_included
#endinput
#endif
#define _etf2l_tournament_state_stopwatch_included

#define UNKNOWN_HALF 0
#define UNKNOWN_CAPTURES -1
#define UNKNOWN_PAIR_START -1

enum struct StopwatchPair {
	// The match is played in stopwatch; otherwise the pair stays empty.
	bool isStopwatch;
	int half;
	// The full round (rounds played + 1) of the running half, 0 before one.
	int halfRound;
	// The rounds played when the running pair started; UNKNOWN_PAIR_START after a late load.
	int pairStartRounds;
	int captures[3];
	// By ETF2LTournamentTeam: the game's score when the pair's first half started.
	int pairStartScore[3];
	float captureSeconds[3];
	bool firstHalfCaptured;
	// What the second half's timer counts down from.
	int firstHalfWholeSeconds;
	bool setupEnded;
	float setupEndTime;
	// The seconds of the running half's last capture by its attackers.
	float lastCaptureSeconds;
}

static StopwatchPair s_Pair;

/**
 * Before any match: nothing is known.
 */
void Stopwatch_Forget() {
	s_Pair = NewPair(false, UNKNOWN_PAIR_START);
}

/**
 * Starts the first pair of a new match.
 */
void Stopwatch_Start(bool isStopwatch) {
	s_Pair = NewPair(isStopwatch, 0);
}

/**
 * A match taken over on a late load: the half is unknown until a pair ends.
 */
void Stopwatch_Adopt(bool isStopwatch) {
	s_Pair = NewPair(isStopwatch, UNKNOWN_PAIR_START);
}

static StopwatchPair NewPair(bool isStopwatch, int pairStartRounds) {
	StopwatchPair pair;
	pair.isStopwatch = isStopwatch;
	pair.pairStartRounds = pairStartRounds;
	ForgetCaptures(pair);
	return pair;
}

static void ForgetCaptures(StopwatchPair pair) {
	for (int team = 0; team < sizeof(pair.captures); team++) {
		pair.captures[team] = UNKNOWN_CAPTURES;
		pair.captureSeconds[team] = UNKNOWN_TIME;
	}
	pair.firstHalfCaptured = false;
	pair.firstHalfWholeSeconds = 0;
}

/**
 * UNKNOWN_HALF outside stopwatch too: only a stopwatch match sets a half.
 */
int Stopwatch_GetHalf() {
	return s_Pair.half;
}

/**
 * The points the team captured as attackers in the running (or last)
 * pair; -1 while it has not attacked yet in the pair.
 */
int Stopwatch_GetCaptures(ETF2LTournamentTeam team) {
	return s_Pair.captures[team];
}

/**
 * The game time from the end of setup to the team's last capture in the
 * running (or last) pair; -1.0 when it captured nothing or has not
 * attacked yet.
 */
float Stopwatch_GetCaptureSeconds(ETF2LTournamentTeam team) {
	return s_Pair.captureSeconds[team];
}

/**
 * The stages of a multi-stage map start rounds within the same half.
 */
void Stopwatch_RoundStarted(int roundsPlayed) {
	if (!s_Pair.isStopwatch) {
		return;
	}
	int round = roundsPlayed + 1;
	if (round == s_Pair.halfRound) {
		return;
	}
	s_Pair.halfRound = round;
	s_Pair.setupEnded = false;
	s_Pair.setupEndTime = GetGameTime();
	s_Pair.lastCaptureSeconds = UNKNOWN_TIME;
	if (s_Pair.pairStartRounds == UNKNOWN_PAIR_START) {
		s_Pair.half = UNKNOWN_HALF;
		return;
	}
	s_Pair.half = roundsPlayed == s_Pair.pairStartRounds ? 1 : 2;
	if (s_Pair.half == 1) {
		ForgetCaptures(s_Pair);
		s_Pair.pairStartScore[ETF2LTeam_A] = GetTeamScore(Teams_GetColor(ETF2LTeam_A));
		s_Pair.pairStartScore[ETF2LTeam_B] = GetTeamScore(Teams_GetColor(ETF2LTeam_B));
	}
}

/**
 * Only the first setup of a half counts.
 */
void Stopwatch_SetupFinished() {
	if (!s_Pair.isStopwatch || s_Pair.half == UNKNOWN_HALF || s_Pair.setupEnded) {
		return;
	}
	s_Pair.setupEnded = true;
	s_Pair.setupEndTime = GetGameTime();
}

/**
 * A point was captured by the team of the color; notes the time of the
 * attackers' captures in the second half.
 */
void Stopwatch_PointCaptured(int cappingColor) {
	if (!s_Pair.isStopwatch || s_Pair.half != 2 || cappingColor != Teams_GetColorOfRole(TEAM_ROLE_ATTACKERS)) {
		return;
	}
	s_Pair.lastCaptureSeconds = SecondsOfCaptureNow();
}

// The seconds of a capture by half 2's attackers happening now.
static float SecondsOfCaptureNow() {
	if (!s_Pair.firstHalfCaptured) {
		return GetGameTime() - s_Pair.setupEndTime;
	}
	float remaining = GetTimerRemaining();
	return remaining < 0.0 ? UNKNOWN_TIME : float(s_Pair.firstHalfWholeSeconds) - remaining;
}

/**
 * After the rounds played were counted. Returns whether the win ended the
 * pair's second half.
 */
bool Stopwatch_RoundWon(int winnerColor, bool fullRound, int roundsPlayed) {
	if (!s_Pair.isStopwatch || !fullRound) {
		return false;
	}
	if (s_Pair.half == UNKNOWN_HALF) {
		if (GameRules_GetProp("m_bStopWatch")) {
			return false;
		}
		EndPair(roundsPlayed);
		return true;
	}

	int attackingColor = Teams_GetColorOfRole(TEAM_ROLE_ATTACKERS);
	ETF2LTournamentTeam attackers = Teams_GetTeamOfColor(attackingColor);
	if (!Teams_IsPlayingTeam(attackers)) {
		ETF2L_LogError("Stopwatch half %d won without an attacking team: captures unknown", s_Pair.half);
		return false;
	}
	int captures = GetTeamScore(attackingColor) - s_Pair.pairStartScore[attackers];
	s_Pair.captures[attackers] = captures;

	if (s_Pair.half == 1) {
		float totalTime = GetTimerTotalTime();
		s_Pair.firstHalfCaptured = captures > 0;
		s_Pair.firstHalfWholeSeconds = totalTime < 0.0 ? 0 : RoundToFloor(totalTime);
		s_Pair.captureSeconds[attackers] = captures > 0 ? totalTime : UNKNOWN_TIME;
		return false;
	}
	// Attackers win half 2 only by the capture that ties or beats the first half.
	if (winnerColor == attackingColor) {
		s_Pair.lastCaptureSeconds = SecondsOfCaptureNow();
	}
	s_Pair.captureSeconds[attackers] = captures > 0 ? s_Pair.lastCaptureSeconds : UNKNOWN_TIME;
	EndPair(roundsPlayed);
	return true;
}

// The next full round starts the next pair.
static void EndPair(int roundsPlayed) {
	s_Pair.pairStartRounds = roundsPlayed;
}

// -1.0 without a timer.
static float GetTimerTotalTime() {
	int timer = FindStopwatchTimer();
	if (timer == -1) {
		return UNKNOWN_TIME;
	}
	return GetEntPropFloat(timer, Prop_Send, "m_flTotalTime");
}

// As CTeamRoundTimer::GetTimeRemaining, outside its capture watch; -1.0 without a timer. The
// win of a half pauses the timer before its event.
static float GetTimerRemaining() {
	int timer = FindStopwatchTimer();
	if (timer == -1) {
		return UNKNOWN_TIME;
	}
	float remaining = GetEntProp(timer, Prop_Send, "m_bTimerPaused")
		? GetEntPropFloat(timer, Prop_Send, "m_flTimeRemaining")
		: GetEntPropFloat(timer, Prop_Send, "m_flTimerEndTime") - GetGameTime();
	return remaining < 0.0 ? 0.0 : remaining;
}

// -1 when there is none, which is logged.
static int FindStopwatchTimer() {
	int resource = Game_FindObjectiveResource();
	int timer = resource == -1 ? 0 : GetEntProp(resource, Prop_Send, "m_iStopWatchTimer");
	if (timer <= 0 || !IsValidEntity(timer)) {
		ETF2L_LogError("No stopwatch timer in stopwatch half %d: capture seconds unknown", s_Pair.half);
		return -1;
	}
	return timer;
}
