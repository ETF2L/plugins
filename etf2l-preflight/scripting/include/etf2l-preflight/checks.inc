/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The registry of the checks: the checks in the order they are run and
 * shown, each with its key (the end of its cvar's name and of its name's
 * phrase "Check <key>"), the cvars that turn single checks off and the one
 * that decides whether a failed check blocks a ready-up. A new check is one
 * value of PreflightCheck, one row of s_Checks, one case in checklist.inc
 * and the phrase of its name.
 */

#if defined _etf2l_preflight_checks_included
#endinput
#endif
#define _etf2l_preflight_checks_included

#define CHECK_KEY_LENGTH         16
#define CHECK_DESCRIPTION_LENGTH 128
#define CHECK_NAME_PHRASE_PREFIX "Check "

/** The checks, in the order they are run and shown. */
enum PreflightCheck {
	Check_Demo = 0,  // the players record a demo
	Check_Configs,   // the ETF2L configs are current and their values set
	Check_Afk,       // no player is AFK
	Check_SourceTV,  // SourceTV records the match
	Check_Plugins,   // the required plugins run
	Check_Whitelist, // the game loaded the item whitelist
	Check_Count
};

/** A check's row in the registry. */
enum struct CheckRow {
	char key[CHECK_KEY_LENGTH];
	char description[CHECK_DESCRIPTION_LENGTH]; // of its cvar
}

// One row per check, in the order of PreflightCheck.
static const CheckRow s_Checks[Check_Count] = {
	{"demo", "1: every player must record a demo (ds_enable 2 or 3 and a recording that started), 0: not checked"},
	{"configs", "1: the ETF2L configs must be current and their values set (etf2l-configs), 0: not checked"},
	{"afk", "1: no player may be AFK (F2's afk plugin), 0: not checked"},
	{"sourcetv", "1: SourceTV must be on the server to record the match (etf2l-sourcetv), 0: not checked"},
	{"plugins",
	 "1: the plugins of ETF2L's list etf2l_plugins.txt must run in the versions it asks for, 0: not checked"},
	{"whitelist", "1: the game must have loaded the item whitelist mp_tournament_whitelist names, 0: not checked"}
};

static ConVar s_CvarEnforce;
static ConVar s_CvarCheck[Check_Count];

/**
 * Creates the cvars.
 */
void Checks_Init() {
	s_CvarEnforce = CreateConVar("sm_etf2l_preflight_enforce", "1",
	                             "1: a failed check blocks the ready-up, 0: the failed checks are only announced",
	                             _, true, 0.0, true, 1.0);
	for (int check = 0; check < view_as<int>(Check_Count); check++) {
		char name[64];
		FormatEx(name, sizeof(name), "sm_etf2l_preflight_check_%s", s_Checks[check].key);
		s_CvarCheck[check] = CreateConVar(name, "1", s_Checks[check].description, _, true, 0.0, true, 1.0);
	}
}

/**
 * @return  Whether a failed check blocks the ready-up.
 */
bool Checks_IsEnforced() {
	return s_CvarEnforce.BoolValue;
}

/**
 * @return  Whether the check is turned on.
 */
bool Checks_IsOn(PreflightCheck check) {
	return s_CvarCheck[check].BoolValue;
}

/**
 * @param key  The check's short name, the end of its cvar's name.
 */
void Checks_GetKey(PreflightCheck check, char[] key, int maxlength) {
	strcopy(key, maxlength, s_Checks[check].key);
}

/**
 * @param name  The phrase of the check's name, "Check <key>".
 */
void Checks_GetNamePhrase(PreflightCheck check, char[] name, int maxlength) {
	FormatEx(name, maxlength, "%s%s", CHECK_NAME_PHRASE_PREFIX, s_Checks[check].key);
}

/**
 * Finds the check of a key.
 *
 * @param check  The check, when the key is one.
 * @return       Whether the key is a check's.
 */
bool Checks_FromKey(const char[] key, PreflightCheck &check) {
	for (int i = 0; i < view_as<int>(Check_Count); i++) {
		if (StrEqual(s_Checks[i].key, key)) {
			check = view_as<PreflightCheck>(i);
			return true;
		}
	}
	return false;
}
