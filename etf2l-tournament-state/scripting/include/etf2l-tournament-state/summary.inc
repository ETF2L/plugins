/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The state of the match in one or two lines, for sm_etf2l_tournament_state:
 * the phase first, then the clock (time left, no time limit, or a met win
 * condition). In chat for a player, in the console for the server.
 */

#if defined _etf2l_tournament_state_summary_included
#endinput
#endif
#define _etf2l_tournament_state_summary_included

#include <etf2l-common/duration>

#define DURATION_LENGTH 16
#define ROUNDS_LENGTH 64

/**
 * Tells the client (0: the server console) the state of the match.
 */
void Summary_Tell(int client) {
	if (!Match_IsRunning()) {
		TellLine(client, "No match");
		return;
	}
	if (Match_IsCountdownRunning()) {
		TellLine(client, "Countdown");
		return;
	}

	int language = client == 0 ? LANG_SERVER : client;
	char duration[DURATION_LENGTH];
	Duration_Format(RoundToFloor(Match_SecondsSinceStart()), duration, sizeof(duration));
	int roundsPlayed = Match_GetRoundsPlayed();
	char rounds[ROUNDS_LENGTH];
	FormatEx(rounds, sizeof(rounds), "%T", roundsPlayed == 1 ? "One round played" : "Rounds played", language,
	         roundsPlayed);
	TellLine(client, Match_IsBonusRoundTime() ? "Running round over" : "Running", duration, rounds);

	if (!Match_HasFirstRoundStarted()) {
		return;
	}
	if (Conditions_IsWinConditionMet(false)) {
		TellLine(client, "Win condition met");
		return;
	}
	int timeLeft = Conditions_GetTimeLeft();
	if (timeLeft == -1) {
		TellLine(client, "No time limit");
		return;
	}
	char left[DURATION_LENGTH];
	Duration_Format(timeLeft, left, sizeof(left));
	TellLine(client, "Time left", left);
}

static void TellLine(int client, const char[] phrase, const char[] first = "", const char[] second = "") {
	if (client == 0) {
		ETF2L_Reply(client, "%t", phrase, first, second);
		return;
	}
	ETF2L_PrintToChat(client, "%t", phrase, first, second);
}
