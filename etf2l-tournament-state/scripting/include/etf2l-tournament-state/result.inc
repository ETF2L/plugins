/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The match's result: the game mode (ctf, stopwatch, other), which the match
 * passes in at its start, what its score counts, and the score per team.
 * The result is kept after the match until the next match starts, across
 * map changes; before the first match and for a match taken over on a late
 * load it is unknown.
 *
 * A score counts either the game's score (game) or won full rounds
 * (rounds), chosen per game mode by sm_etf2l_tournament_state_score_*. The
 * game's score is read live while the match runs and frozen at its end. In
 * stopwatch each pair's score is banked at the pair's end and read live
 * again from the game's score at the next pair's start, which TF2 does not
 * always reset (see stopwatch.inc); rounds counts only the winner of each
 * pair.
 */

#if defined _etf2l_tournament_state_result_included
#endinput
#endif
#define _etf2l_tournament_state_result_included

#define SCORE_COUNT_LENGTH 16
// A value of a score cvar, escaped for the log.
#define SHOWN_VALUE_LENGTH (128 + ETF2L_ESCAPE_BYTES)

enum ScoreCount {
	ScoreCount_Game,
	ScoreCount_Rounds
};

enum struct MatchResult {
	bool known;
	GameMode mode;
	ScoreCount count;
	// By ETF2LTournamentTeam: the won rounds, or the game's score banked so far.
	int score[3];
	// Whether the game's live score adds to the banked score.
	bool readsLiveScore;
	// By ETF2LTournamentTeam: the game's score when reading it live started again.
	int liveScoreStart[3];
}

static MatchResult s_Result;

static ConVar s_CvarScoreCtf;
static ConVar s_CvarScoreStopwatch;
static ConVar s_CvarScoreOther;

/**
 * Creates the cvars that say what a mode's score counts.
 */
void Result_Init() {
	s_CvarScoreCtf = CreateScoreConVar("sm_etf2l_tournament_state_score_ctf", "game",
	                                   "What the score of a ctf match counts: game (the flag captures) or rounds");
	s_CvarScoreStopwatch = CreateScoreConVar(
		"sm_etf2l_tournament_state_score_stopwatch", "rounds",
		"What the score of a stopwatch match counts: game (the captures) or rounds (the pairs won)");
	s_CvarScoreOther = CreateScoreConVar("sm_etf2l_tournament_state_score_other", "game",
	                                     "What the score of any other match counts: game (the round wins) or rounds");
}

// A value set while the plugin was not loaded is checked here.
static ConVar CreateScoreConVar(const char[] name, const char[] defaultValue, const char[] description) {
	ConVar convar = CreateConVar(name, defaultValue, description);
	char value[SCORE_COUNT_LENGTH];
	convar.GetString(value, sizeof(value));
	ScoreCount count;
	if (!ParseScoreCount(value, count)) {
		char shownValue[SCORE_COUNT_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(value, shownValue, sizeof(shownValue));
		ETF2L_LogError("%s must be game or rounds, not \"%s\": using %s", name, shownValue, defaultValue);
		convar.SetString(defaultValue);
	}
	convar.AddChangeHook(OnScoreCountChanged);
	return convar;
}

// Only game and rounds are taken; anything else puts the old value back.
static void OnScoreCountChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	ScoreCount count;
	if (ParseScoreCount(newValue, count)) {
		return;
	}
	char name[64];
	convar.GetName(name, sizeof(name));
	char shownNewValue[SHOWN_VALUE_LENGTH];
	ETF2L_Escape(newValue, shownNewValue, sizeof(shownNewValue));
	char shownOldValue[SHOWN_VALUE_LENGTH];
	ETF2L_Escape(oldValue, shownOldValue, sizeof(shownOldValue));
	ETF2L_LogError("%s must be game or rounds, not \"%s\": keeping %s", name, shownNewValue, shownOldValue);
	convar.SetString(oldValue);
}

static bool ParseScoreCount(const char[] value, ScoreCount &count) {
	if (StrEqual(value, "game")) {
		count = ScoreCount_Game;
		return true;
	}
	if (StrEqual(value, "rounds")) {
		count = ScoreCount_Rounds;
		return true;
	}
	return false;
}

/**
 * Starts the result of a new match of the mode at 0:0.
 */
void Result_Start(GameMode mode) {
	MatchResult fresh;
	fresh.known = true;
	fresh.mode = mode;
	fresh.count = ScoreCountOf(fresh.mode);
	fresh.readsLiveScore = fresh.count == ScoreCount_Game;
	s_Result = fresh;
}

/**
 * The score of a match taken over is unknown, its game mode is not.
 */
void Result_Adopt(GameMode mode) {
	MatchResult unknown;
	unknown.mode = mode;
	unknown.count = ScoreCountOf(unknown.mode);
	s_Result = unknown;
}

/**
 * Before the forwards of the match's end, which see the match still running.
 */
void Result_Freeze() {
	BankLiveScore();
}

/**
 * Whether the match is played as stopwatch.
 */
bool Result_IsStopwatch() {
	return s_Result.mode == GameMode_Stopwatch;
}

/**
 * Whether the score is known: not before the first match since the plugin
 * loaded, nor for a match taken over on a late load.
 */
bool Result_IsScoreKnown() {
	return s_Result.known;
}

/**
 * The team's score, -1 when it is not known.
 */
int Result_GetScore(ETF2LTournamentTeam team) {
	if (!s_Result.known) {
		return -1;
	}
	int score = s_Result.score[team];
	if (s_Result.readsLiveScore) {
		score += LiveScoreOf(team);
	}
	return score;
}

/**
 * The team with the higher score, ETF2LTeam_None on a tie or while the
 * score is unknown.
 */
ETF2LTournamentTeam Result_GetWinner() {
	int scoreA = Result_GetScore(ETF2LTeam_A);
	int scoreB = Result_GetScore(ETF2LTeam_B);
	if (scoreA == scoreB) {
		return ETF2LTeam_None;
	}
	return scoreA > scoreB ? ETF2LTeam_A : ETF2LTeam_B;
}

/**
 * A new stopwatch pair counts the game's score from here.
 */
void Result_RoundStarted() {
	if (!s_Result.known || s_Result.count != ScoreCount_Game || s_Result.readsLiveScore) {
		return;
	}
	s_Result.liveScoreStart[ETF2LTeam_A] = GetTeamScore(Teams_GetColor(ETF2LTeam_A));
	s_Result.liveScoreStart[ETF2LTeam_B] = GetTeamScore(Teams_GetColor(ETF2LTeam_B));
	s_Result.readsLiveScore = true;
}

/**
 * pairEnded: the win ended a stopwatch pair, as Stopwatch_RoundWon tells it.
 */
void Result_RoundWon(ETF2LTournamentTeam winner, bool fullRound, bool pairEnded) {
	if (!s_Result.known || !fullRound) {
		return;
	}
	if (s_Result.count == ScoreCount_Game) {
		if (pairEnded) {
			BankLiveScore();
		}
		return;
	}
	if (!Teams_IsPlayingTeam(winner) || (Result_IsStopwatch() && !pairEnded)) {
		return;
	}
	s_Result.score[winner]++;
}

static void BankLiveScore() {
	if (!s_Result.readsLiveScore) {
		return;
	}
	s_Result.score[ETF2LTeam_A] += LiveScoreOf(ETF2LTeam_A);
	s_Result.score[ETF2LTeam_B] += LiveScoreOf(ETF2LTeam_B);
	s_Result.readsLiveScore = false;
}

static int LiveScoreOf(ETF2LTournamentTeam team) {
	return GetTeamScore(Teams_GetColor(team)) - s_Result.liveScoreStart[team];
}

static ScoreCount ScoreCountOf(GameMode mode) {
	ConVar convar = mode == GameMode_Ctf ? s_CvarScoreCtf :
		(mode == GameMode_Stopwatch ? s_CvarScoreStopwatch : s_CvarScoreOther);
	char value[SCORE_COUNT_LENGTH];
	convar.GetString(value, sizeof(value));
	ScoreCount count;
	if (!ParseScoreCount(value, count)) {
		// The change hook keeps the cvars valid, so this is a bug.
		SetFailState("Invalid score count \"%s\"", value);
	}
	return count;
}
