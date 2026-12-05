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

#define FIX_SLOT_DELAY_SECONDS 1.0

void Slot_Init() {
	g_cvarTvEnable.AddChangeHook(OnTvEnableChanged);
}

public void OnTvEnableChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	if (!g_cvarFixSlot.BoolValue) {
		return;
	}
	if (StringToInt(oldValue) != 0 || StringToInt(newValue) == 0) {
		return;
	}
	if (IsSourceTVActive() || HasRealPlayers()) {
		return;
	}

	ETF2L_PrintToChatAll("{warning}%t", "Fix slot reload");
	ETF2L_LogInfo("tv_enable turned on without the SourceTV bot, reloading the map");
	CreateTimer(FIX_SLOT_DELAY_SECONDS, Timer_ReloadMapForSourceTV, _, TIMER_FLAG_NO_MAPCHANGE);
}

// Asked again: within the delay a player may have joined, the bot may have
// come or SourceTV may have been turned off.
public Action Timer_ReloadMapForSourceTV(Handle timer) {
	if (!g_cvarTvEnable.BoolValue || IsSourceTVActive() || HasRealPlayers()) {
		ETF2L_LogInfo("Not reloading the map for SourceTV: it is off, its bot is there or a player joined");
		return Plugin_Stop;
	}
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	ForceChangeLevel(map, "SourceTV was enabled, reloading the map so its bot joins");
	return Plugin_Stop;
}

bool HasRealPlayers() {
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientConnected(client) && !IsFakeClient(client)) {
			return true;
		}
	}
	return false;
}
