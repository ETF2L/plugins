/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The SourceTV check: the match will be recorded. The etf2l-sourcetv plugin
 * records every match from its start, or leaves a recording from outside
 * (tv_record, tv_autorecord) running, as long as SourceTV is on the server.
 * So the check asks for that plugin and for SourceTV's bot.
 */

#if defined _etf2l_preflight_sourcetv_included
#endinput
#endif
#define _etf2l_preflight_sourcetv_included

#define SOURCETV_LIBRARY "etf2l-sourcetv"

/**
 * Whether SourceTV will record the match.
 */
void SourceTV_Check(Verdict verdict) {
	if (!LibraryExists(SOURCETV_LIBRARY)) {
		Verdict_FailWithoutPlugin(verdict, SOURCETV_LIBRARY);
		return;
	}
	if (!IsSourceTVOnServer()) {
		Verdict_Fail(verdict, "SourceTV not running");
		return;
	}
	Verdict_Pass(verdict);
}

static bool IsSourceTVOnServer() {
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client) && IsClientSourceTV(client)) {
			return true;
		}
	}
	return false;
}
