/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The AFK check, answered by F2's afk plugin (library "afk",
 * https://github.com/F2/F2s-sourcemod-plugins): no player of the scope is
 * marked as AFK. Its native is declared here as that plugin's afk.inc
 * declares it, so that building needs no file of it.
 */

#if defined _etf2l_preflight_afk_included
#endinput
#endif
#define _etf2l_preflight_afk_included

#define AFK_LIBRARY "afk"
#define AFK_NATIVE  "IsPlayerAFK"

native bool IsPlayerAFK(int client);

/**
 * Makes the afk plugin's native optional; called while the plugin loads.
 */
void Afk_MarkOptional() {
	MarkNativeAsOptional(AFK_NATIVE);
}

/**
 * Finds the players of the scope who are AFK.
 */
void Afk_Check(Scope scope, Verdict verdict) {
	if (!LibraryExists(AFK_LIBRARY)) {
		Verdict_FailWithoutPlugin(verdict, AFK_LIBRARY);
		return;
	}
	VerdictList afk;
	for (int client = 1; client <= MaxClients; client++) {
		if (Scope_Includes(scope, client) && IsPlayerAFK(client)) {
			Verdict_AddPlayer(afk, client);
		}
	}
	if (afk.count == 0) {
		Verdict_Pass(verdict);
		return;
	}
	Verdict_FailWithList(verdict, "Afk players", afk);
}
