/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Detours by gamedata function name. A function that cannot be found or
 * detoured fails the plugin's load: every part of the plugin needs its own.
 */

#if defined _etf2l_pause_detour_included
#endinput
#endif
#define _etf2l_pause_detour_included

// A detour that runs the callback before the function.
void Detour_Enable(GameData gamedata, const char[] name, DHookCallback callback) {
	Detour_Hook(Detour_Find(gamedata, name), name, Hook_Pre, callback);
}

DynamicDetour Detour_Find(GameData gamedata, const char[] name) {
	DynamicDetour detour = DynamicDetour.FromConf(gamedata, name);
	if (detour == null) {
		SetFailState("Cannot find %s in the server's binaries (Linux servers only)", name);
	}
	return detour;
}

void Detour_Hook(DynamicDetour detour, const char[] name, HookMode mode, DHookCallback callback) {
	if (!detour.Enable(mode, callback)) {
		SetFailState("Cannot detour %s", name);
	}
}
