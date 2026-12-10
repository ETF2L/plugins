/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The whitelist check: the game loaded the item whitelist that
 * mp_tournament_whitelist names. The game reads it at every map load and
 * when the tournament restarts (CEconItemSystem::ReloadWhitelist,
 * detoured), and only in tournament mode; it allows every item when it
 * did not read the file or did not find it. The check passes when the
 * game's last read was of the file the cvar names now, in tournament mode,
 * and the file was there.
 */

#if defined _etf2l_preflight_whitelist_included
#endinput
#endif
#define _etf2l_preflight_whitelist_included

#include <etf2l-common/detours>

#define WHITELIST_RELOAD "etf2l-preflight::CEconItemSystem::ReloadWhitelist"

static ConVar s_CvarTournament;
static ConVar s_CvarWhitelist;
static bool s_SeesLoads;

// The game's last read of a whitelist since the plugin loaded.
static bool s_HasLoaded;
static bool s_LoadedInTournament; // outside tournament mode the game does not look for the file
static bool s_LoadedFound;
static char s_LoadedFile[PLATFORM_MAX_PATH];

/**
 * Detours the game's read of the whitelist.
 */
void Whitelist_Init(GameData gamedata) {
	s_CvarTournament = FindConVar("mp_tournament");
	s_CvarWhitelist = FindConVar("mp_tournament_whitelist");
	if (s_CvarTournament == null || s_CvarWhitelist == null) {
		ETF2L_LogError("The game has no mp_tournament or mp_tournament_whitelist: the whitelist check fails");
		return;
	}
	s_SeesLoads = Detours_Try(gamedata, WHITELIST_RELOAD, INVALID_FUNCTION, OnReloadWhitelistPost,
	                          "the whitelist check fails")
		!= null;
}

/**
 * Whether the game loaded the whitelist the cvar names now.
 */
void Whitelist_Check(Verdict verdict) {
	if (!s_SeesLoads) {
		Verdict_Fail(verdict, "Whitelist not visible");
		return;
	}
	char file[PLATFORM_MAX_PATH];
	s_CvarWhitelist.GetString(file, sizeof(file));
	if (file[0] == '\0') {
		Verdict_Fail(verdict, "Whitelist not set");
		return;
	}
	if (!s_HasLoaded || !StrEqual(file, s_LoadedFile)) {
		Verdict_Fail(verdict, "Whitelist not loaded", file);
		return;
	}
	if (!s_LoadedInTournament) {
		Verdict_Fail(verdict, "Whitelist outside tournament", file);
		return;
	}
	if (!s_LoadedFound) {
		Verdict_Fail(verdict, "Whitelist not found", file);
		return;
	}
	Verdict_Pass(verdict);
}

// Whether the game finds the file: it loads the whitelist through all its
// search paths, not through "GAME" alone.
static bool FindsAsTheGame(const char[] file) {
	return FileExists(file, true, NULL_STRING);
}

// The game has read the whitelist, or found none to read.
static MRESReturn OnReloadWhitelistPost() {
	s_HasLoaded = true;
	s_CvarWhitelist.GetString(s_LoadedFile, sizeof(s_LoadedFile));
	s_LoadedInTournament = s_CvarTournament.BoolValue;
	s_LoadedFound = s_LoadedInTournament && s_LoadedFile[0] != '\0' && FindsAsTheGame(s_LoadedFile);
	char file[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(s_LoadedFile, file, sizeof(file));
	ETF2L_LogDebug("The game read its item whitelist \"%s\": %s", file, s_LoadedFound ? "found" : "not found");
	return MRES_Ignored;
}
