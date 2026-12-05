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

static ConVar s_Tournament;
static ConVar s_TournamentStopwatch;
static ConVar s_TournamentReadyMode;
static ConVar s_Timelimit;
static ConVar s_Winlimit;
static ConVar s_Windifference;
static ConVar s_WindifferenceMin;
static ConVar s_Maxrounds;
static ConVar s_BonusRoundTime;

void Conditions_Init() {
	s_Tournament = FindGameConVar("mp_tournament");
	s_TournamentStopwatch = FindGameConVar("mp_tournament_stopwatch");
	s_TournamentReadyMode = FindGameConVar("mp_tournament_readymode");
	s_Timelimit = FindGameConVar("mp_timelimit");
	s_Winlimit = FindGameConVar("mp_winlimit");
	s_Windifference = FindGameConVar("mp_windifference");
	s_WindifferenceMin = FindGameConVar("mp_windifference_min");
	s_Maxrounds = FindGameConVar("mp_maxrounds");
	s_BonusRoundTime = FindGameConVar("mp_bonusroundtime");
}

ConVar Conditions_TournamentConVar() {
	return s_Tournament;
}

bool Conditions_IsTournamentEnabled() {
	return s_Tournament.BoolValue;
}

// Players ready up one by one instead of per team.
bool Conditions_IsPlayerReadyMode() {
	return s_TournamentReadyMode.BoolValue;
}

bool Conditions_IsCtf() {
	return GameRules_GetProp("m_nGameType") == TF_GAMETYPE_CTF;
}

// How long the game waits after a round win before the next round or game over.
int Conditions_GetBonusRoundSeconds() {
	int seconds = s_BonusRoundTime.IntValue;
	return seconds < MIN_BONUS_ROUND_SECONDS ? MIN_BONUS_ROUND_SECONDS : seconds;
}

GameMode Conditions_GetGameMode() {
	if (Conditions_IsCtf()) {
		return GameMode_Ctf;
	}
	return IsStopwatchPlayed() ? GameMode_Stopwatch : GameMode_Other;
}

// As CTFGameRules::ManageStopwatchTimer decides it.
static bool IsStopwatchPlayed() {
	return s_Tournament.BoolValue && s_TournamentStopwatch.BoolValue && Teams_HaveAttackersAndDefenders();
}

static ConVar FindGameConVar(const char[] name) {
	ConVar convar = FindConVar(name);
	if (convar == null) {
		SetFailState("The game has no cvar %s: not Team Fortress 2?", name);
	}
	return convar;
}

/*
 * GetMapTimeLeft can succeed and give a negative number, so its -1 does not
 * tell a disabled time limit from one that ran out. This is -1 when the time
 * limit is disabled (or there is no match or first round yet), and otherwise
 * the seconds left, at least 0.
 */
int Conditions_GetTimeLeft() {
	if (!Match_IsRunning() || !Match_HasFirstRoundStarted() || s_Timelimit.IntValue <= 0) {
		return -1;
	}
	int timeLeft;
	if (!GetMapTimeLeft(timeLeft)) {
		return -1;
	}
	return timeLeft < 0 ? 0 : timeLeft;
}

float Conditions_GetEndTime() {
	int timeLeft = Conditions_GetTimeLeft();
	if (timeLeft == -1) {
		return UNKNOWN_TIME;
	}
	return GetEngineTime() + float(timeLeft);
}

// Never without a running match: the game's scores are not the match's then.
bool Conditions_IsWinConditionMet(bool ish) {
	if (!Match_IsRunning()) {
		return false;
	}
	int timeLeft = Conditions_GetTimeLeft();
	if (timeLeft != -1 && timeLeft <= (ish ? WIN_CONDITION_ISH_SECONDS : 0)) {
		return true;
	}

	int redScore = GetTeamScore(TEAM_RED);
	int blueScore = GetTeamScore(TEAM_BLUE);
	int winlimit = s_Winlimit.IntValue;
	if (winlimit > 0 && (redScore >= winlimit || blueScore >= winlimit)) {
		return true;
	}

	// As CTFGameRules::CheckWinLimit: the leader needs mp_windifference_min too.
	int windifference = s_Windifference.IntValue;
	int leaderScore = redScore > blueScore ? redScore : blueScore;
	if (windifference > 0 && AbsoluteValue(redScore - blueScore) >= windifference
	    && leaderScore >= s_WindifferenceMin.IntValue) {
		return true;
	}

	int maxrounds = s_Maxrounds.IntValue;
	return maxrounds > 0 && Match_GetRoundsPlayed() >= maxrounds;
}

static int AbsoluteValue(int value) {
	return value < 0 ? -value : value;
}
