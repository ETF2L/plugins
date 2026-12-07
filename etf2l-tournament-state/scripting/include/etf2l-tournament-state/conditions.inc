/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The game's settings the match is measured against: tournament mode, the
 * game mode (ctf, stopwatch, other), the time limit, the bonus time and the
 * win conditions (time limit, win limit, win difference with its minimum
 * score, max rounds).
 */

#if defined _etf2l_tournament_state_conditions_included
#endinput
#endif
#define _etf2l_tournament_state_conditions_included

#include <etf2l-common/math>

// With ish, a time limit with this many seconds or less left counts as met.
#define WIN_CONDITION_ISH_SECONDS 10
// The game rules' m_nGameType of a ctf map (tf_shareddefs.h).
#define TF_GAMETYPE_CTF 1
// The shortest bonus time the game keeps (CTeamplayRoundBasedRules::GetBonusRoundTime).
#define MIN_BONUS_ROUND_SECONDS 5

// What decides the score, and whether the stopwatch pair is followed.
enum GameMode {
	GameMode_Ctf,
	GameMode_Stopwatch,
	GameMode_Other
};

static ConVar s_CvarTournament;
static ConVar s_CvarTournamentStopwatch;
static ConVar s_CvarTournamentReadyMode;
static ConVar s_CvarTimelimit;
static ConVar s_CvarWinlimit;
static ConVar s_CvarWindifference;
static ConVar s_CvarWindifferenceMin;
static ConVar s_CvarMaxrounds;
static ConVar s_CvarBonusRoundTime;

/**
 * Finds the game's cvars the match conditions read; fails the plugin on a
 * game other than TF2.
 */
void Conditions_Init() {
	s_CvarTournament = FindGameConVar("mp_tournament");
	s_CvarTournamentStopwatch = FindGameConVar("mp_tournament_stopwatch");
	s_CvarTournamentReadyMode = FindGameConVar("mp_tournament_readymode");
	s_CvarTimelimit = FindGameConVar("mp_timelimit");
	s_CvarWinlimit = FindGameConVar("mp_winlimit");
	s_CvarWindifference = FindGameConVar("mp_windifference");
	s_CvarWindifferenceMin = FindGameConVar("mp_windifference_min");
	s_CvarMaxrounds = FindGameConVar("mp_maxrounds");
	s_CvarBonusRoundTime = FindGameConVar("mp_bonusroundtime");
}

/**
 * The cvar mp_tournament.
 */
ConVar Conditions_TournamentConVar() {
	return s_CvarTournament;
}

/**
 * Whether the tournament mode is on.
 */
bool Conditions_IsTournamentEnabled() {
	return s_CvarTournament.BoolValue;
}

/**
 * Players ready up one by one instead of per team.
 */
bool Conditions_IsPlayerReadyMode() {
	return s_CvarTournamentReadyMode.BoolValue;
}

/**
 * Whether the map is a ctf map.
 */
bool Conditions_IsCtf() {
	return GameRules_GetProp("m_nGameType") == TF_GAMETYPE_CTF;
}

/**
 * How long the game waits after a round win before the next round or game over.
 */
int Conditions_GetBonusRoundSeconds() {
	int seconds = s_CvarBonusRoundTime.IntValue;
	return seconds < MIN_BONUS_ROUND_SECONDS ? MIN_BONUS_ROUND_SECONDS : seconds;
}

/**
 * The game mode the match's score follows: ctf, stopwatch or another.
 */
GameMode Conditions_GetGameMode() {
	if (Conditions_IsCtf()) {
		return GameMode_Ctf;
	}
	return IsStopwatchPlayed() ? GameMode_Stopwatch : GameMode_Other;
}

// As CTFGameRules::ManageStopwatchTimer decides it.
static bool IsStopwatchPlayed() {
	return s_CvarTournament.BoolValue && s_CvarTournamentStopwatch.BoolValue && Teams_HaveAttackersAndDefenders();
}

static ConVar FindGameConVar(const char[] name) {
	ConVar convar = FindConVar(name);
	if (convar == null) {
		SetFailState("The game has no cvar %s: not Team Fortress 2?", name);
	}
	return convar;
}

/**
 * GetMapTimeLeft can succeed and give a negative number, so its -1 does not
 * tell a disabled time limit from one that ran out. This is -1 when the time
 * limit is disabled (or there is no match or first round yet), and otherwise
 * the seconds left, at least 0.
 */
int Conditions_GetTimeLeft() {
	if (!Match_IsRunning() || !Match_HasFirstRoundStarted() || s_CvarTimelimit.IntValue <= 0) {
		return -1;
	}
	int timeLeft;
	if (!GetMapTimeLeft(timeLeft)) {
		return -1;
	}
	return timeLeft < 0 ? 0 : timeLeft;
}

/**
 * The engine time the time limit ends at, UNKNOWN_TIME when
 * Conditions_GetTimeLeft is -1.
 */
float Conditions_GetEndTime() {
	int timeLeft = Conditions_GetTimeLeft();
	if (timeLeft == -1) {
		return UNKNOWN_TIME;
	}
	return GetEngineTime() + float(timeLeft);
}

/**
 * Never without a running match: the game's scores are not the match's then.
 */
bool Conditions_IsWinConditionMet(bool ish) {
	if (!Match_IsRunning()) {
		return false;
	}
	int timeLeft = Conditions_GetTimeLeft();
	if (timeLeft != -1 && timeLeft <= (ish ? WIN_CONDITION_ISH_SECONDS : 0)) {
		return true;
	}

	int redScore = GetTeamScore(TEAM_RED);
	int blueScore = GetTeamScore(TEAM_BLU);
	int winlimit = s_CvarWinlimit.IntValue;
	if (winlimit > 0 && (redScore >= winlimit || blueScore >= winlimit)) {
		return true;
	}

	// As CTFGameRules::CheckWinLimit: the leader needs mp_windifference_min too.
	int windifference = s_CvarWindifference.IntValue;
	int leaderScore = redScore > blueScore ? redScore : blueScore;
	if (windifference > 0 && Math_Abs(redScore - blueScore) >= windifference
	    && leaderScore >= s_CvarWindifferenceMin.IntValue) {
		return true;
	}

	int maxrounds = s_CvarMaxrounds.IntValue;
	return maxrounds > 0 && Match_GetRoundsPlayed() >= maxrounds;
}
