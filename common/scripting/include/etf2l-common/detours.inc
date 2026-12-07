/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Detours of the server's functions by their name in a gamedata file, with
 * one wording for a function that cannot be found or detoured. A plugin
 * that cannot work without a detour fails to load (Detours_Require); one
 * that only loses a feature logs what is missing and goes on (Detours_Try).
 */

#if defined _etf2l_common_detours_included
#endinput
#endif
#define _etf2l_common_detours_included

#include <dhooks>

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

/**
 * Detours a function the plugin cannot work without, with a callback
 * before it, after it or both; the other may be INVALID_FUNCTION.
 *
 * @return           The enabled detour.
 * @error            Fails the plugin's load when the function cannot be
 *                   found or detoured.
 */
stock DynamicDetour Detours_Require(GameData gamedata, const char[] name, DHookCallback pre,
                                    DHookCallback post = INVALID_FUNCTION) {
	DynamicDetour detour = DynamicDetour.FromConf(gamedata, name);
	if (detour == null) {
		SetFailState("Cannot find %s in the server's binaries (Linux servers only)", name);
	}
	if (!EnableDetour(detour, pre, post)) {
		SetFailState("Cannot detour %s", name);
	}
	return detour;
}

/**
 * Detours a function a feature needs, with a callback before it, after it
 * or both; the other may be INVALID_FUNCTION. When that fails, logs it with
 * what is missing without it, such as "status shows no SDR lines".
 *
 * @return           The enabled detour, or null.
 */
stock DynamicDetour Detours_Try(GameData gamedata, const char[] name, DHookCallback pre, DHookCallback post,
                                const char[] withoutIt) {
	DynamicDetour detour = DynamicDetour.FromConf(gamedata, name);
	if (detour == null) {
		ETF2L_LogError("Cannot find %s in the server's binaries (Linux servers only): %s", name, withoutIt);
		return null;
	}
	if (!EnableDetour(detour, pre, post)) {
		ETF2L_LogError("Cannot detour %s: %s", name, withoutIt);
		delete detour;
		return null;
	}
	return detour;
}

static bool EnableDetour(DynamicDetour detour, DHookCallback pre, DHookCallback post) {
	if (pre != INVALID_FUNCTION && !detour.Enable(Hook_Pre, pre)) {
		return false;
	}
	return post == INVALID_FUNCTION || detour.Enable(Hook_Post, post);
}
