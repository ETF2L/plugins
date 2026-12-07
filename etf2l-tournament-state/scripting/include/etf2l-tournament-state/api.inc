/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The library, natives and forwards of include/etf2l-tournament-state.inc.
 */

#if defined _etf2l_tournament_state_api_included
#endinput
#endif
#define _etf2l_tournament_state_api_included

/**
 * Registers the library, its forwards and the natives of ETF2LTournament.
 */
void Api_Init() {
	RegPluginLibrary("etf2l-tournament-state");
	Match_CreateForwards();
	Ready_CreateForward();

	CreateNative("ETF2LTournament.IsInMatch", Native_IsInMatch);
	CreateNative("ETF2LTournament.IsBonusRoundTime", Native_IsBonusRoundTime);
	CreateNative("ETF2LTournament.HasFirstRoundStarted", Native_HasFirstRoundStarted);
	CreateNative("ETF2LTournament.IsCountdownRunning", Native_IsCountdownRunning);
	CreateNative("ETF2LTournament.GetRoundsPlayed", Native_GetRoundsPlayed);
	CreateNative("ETF2LTournament.GetStartTime", Native_GetStartTime);
	CreateNative("ETF2LTournament.GetEndTime", Native_GetEndTime);
	CreateNative("ETF2LTournament.GetLastRoundStart", Native_GetLastRoundStart);
	CreateNative("ETF2LTournament.GetLastRoundEnd", Native_GetLastRoundEnd);
	CreateNative("ETF2LTournament.GetTimeLeft", Native_GetTimeLeft);
	CreateNative("ETF2LTournament.IsWinConditionMet", Native_IsWinConditionMet);
	CreateNative("ETF2LTournament.GetTeamColor", Native_GetTeamColor);
	CreateNative("ETF2LTournament.GetTeamOfColor", Native_GetTeamOfColor);
	CreateNative("ETF2LTournament.IsScoreKnown", Native_IsScoreKnown);
	CreateNative("ETF2LTournament.GetScore", Native_GetScore);
	CreateNative("ETF2LTournament.GetWinner", Native_GetWinner);
	CreateNative("ETF2LTournament.IsStopwatch", Native_IsStopwatch);
	CreateNative("ETF2LTournament.GetStopwatchHalf", Native_GetStopwatchHalf);
	CreateNative("ETF2LTournament.GetStopwatchCaptures", Native_GetStopwatchCaptures);
	CreateNative("ETF2LTournament.GetStopwatchCaptureSeconds", Native_GetStopwatchCaptureSeconds);
}

static any Native_IsInMatch(Handle plugin, int numParams) {
	return Match_IsRunning();
}

static any Native_IsBonusRoundTime(Handle plugin, int numParams) {
	return Match_IsBonusRoundTime();
}

static any Native_HasFirstRoundStarted(Handle plugin, int numParams) {
	return Match_HasFirstRoundStarted();
}

static any Native_IsCountdownRunning(Handle plugin, int numParams) {
	return Match_IsCountdownRunning();
}

static any Native_GetRoundsPlayed(Handle plugin, int numParams) {
	return Match_GetRoundsPlayed();
}

static any Native_GetStartTime(Handle plugin, int numParams) {
	return Match_GetStartTime();
}

static any Native_GetEndTime(Handle plugin, int numParams) {
	return Conditions_GetEndTime();
}

static any Native_GetLastRoundStart(Handle plugin, int numParams) {
	return Match_GetLastRoundStart();
}

static any Native_GetLastRoundEnd(Handle plugin, int numParams) {
	return Match_GetLastRoundEnd();
}

static any Native_GetTimeLeft(Handle plugin, int numParams) {
	return Conditions_GetTimeLeft();
}

static any Native_IsWinConditionMet(Handle plugin, int numParams) {
	return Conditions_IsWinConditionMet(GetNativeCell(1));
}

static any Native_GetTeamColor(Handle plugin, int numParams) {
	return Teams_GetColor(GetTeamParam(1));
}

static any Native_GetTeamOfColor(Handle plugin, int numParams) {
	return Teams_GetTeamOfColor(GetNativeCell(1));
}

static any Native_IsScoreKnown(Handle plugin, int numParams) {
	return Result_IsScoreKnown();
}

static any Native_GetScore(Handle plugin, int numParams) {
	return Result_GetScore(GetTeamParam(1));
}

static any Native_GetWinner(Handle plugin, int numParams) {
	return Result_GetWinner();
}

static any Native_IsStopwatch(Handle plugin, int numParams) {
	return Result_IsStopwatch();
}

static any Native_GetStopwatchHalf(Handle plugin, int numParams) {
	return Stopwatch_GetHalf();
}

static any Native_GetStopwatchCaptures(Handle plugin, int numParams) {
	return Stopwatch_GetCaptures(GetTeamParam(1));
}

static any Native_GetStopwatchCaptureSeconds(Handle plugin, int numParams) {
	return Stopwatch_GetCaptureSeconds(GetTeamParam(1));
}

// Team A or Team B; anything else is the caller's error.
static ETF2LTournamentTeam GetTeamParam(int param) {
	ETF2LTournamentTeam team = GetNativeCell(param);
	if (!Teams_IsPlayingTeam(team)) {
		ThrowNativeError(SP_ERROR_PARAM, "Invalid team %d: ETF2LTeam_A or ETF2LTeam_B expected", team);
	}
	return team;
}
