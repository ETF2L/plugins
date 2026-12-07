/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The SourceTV slot (F2's fixstvslot): the SourceTV bot joins only when a
 * map starts, so turning SourceTV on later needs a map change, done here on
 * an empty server only.
 */

#if defined _etf2l_sourcetv_slot_included
#endinput
#endif
#define _etf2l_sourcetv_slot_included

#include <etf2l-common/clientinfo>

#define FIX_SLOT_DELAY_SECONDS 1.0

/**
 * Watches tv_enable.
 */
void Slot_Init() {
	g_CvarTvEnable.AddChangeHook(OnTvEnableChanged);
}

public void OnTvEnableChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	if (!g_CvarFixSlot.BoolValue) {
		return;
	}
	if (StringToInt(oldValue) != 0 || StringToInt(newValue) == 0) {
		return;
	}
	if (Recording_IsSourceTVActive() || ClientInfo_HasHumans(ClientPresence_Connected)) {
		return;
	}

	ETF2L_PrintToChatAll("{warning}%t", "Fix slot reload");
	ETF2L_LogInfo("tv_enable turned on without the SourceTV bot, reloading the map");
	CreateTimer(FIX_SLOT_DELAY_SECONDS, Timer_ReloadMapForSourceTV, _, TIMER_FLAG_NO_MAPCHANGE);
}

// Asked again: within the delay a player may have joined, the bot may have
// come or SourceTV may have been turned off.
public Action Timer_ReloadMapForSourceTV(Handle timer) {
	if (!g_CvarTvEnable.BoolValue || Recording_IsSourceTVActive() || ClientInfo_HasHumans(ClientPresence_Connected)) {
		ETF2L_LogInfo("Not reloading the map for SourceTV: it is off, its bot is there or a player joined");
		return Plugin_Stop;
	}
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	ForceChangeLevel(map, "SourceTV was enabled, reloading the map so its bot joins");
	return Plugin_Stop;
}
