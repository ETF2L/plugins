/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The map change wait: a changelevel during or after a match is held back
 * until SourceTV's delayed broadcast showed the end of the match (F2's
 * waitforstv). While it is on, tv_delaymapchange_protect is kept at 0, so
 * the engine does not hold the change back a second time.
 *
 * With the SourceTV Manager extension and sm_etf2l_sourcetv_count_viewers
 * on, the change is held back only while someone watches SourceTV: it goes
 * through at once without viewers, and a wait ends when the last one left.
 */

#if defined _etf2l_sourcetv_mapchange_included
#endinput
#endif
#define _etf2l_sourcetv_mapchange_included

// Added to tv_delay after a match ended, as F2's waitforstv did.
#define MAP_CHANGE_EXTRA_SECONDS 2.0
#define MAP_CHANGE_HINT_SECONDS 5

// A changelevel held back until SourceTV's viewers saw the end of the match.
char g_sPendingMap[PLATFORM_MAX_PATH];
int g_iMapChangeSecondsLeft = 0;
Handle g_hMapChangeTimer = null;
bool g_bMatchOverThisMap = false;
float g_fMatchOverTime = 0.0;

void MapChange_Init() {
	g_cvarWaitMapChange.AddChangeHook(OnDelayMapChangeProtectChanged);
	g_cvarTvDelayMapChangeProtect.AddChangeHook(OnDelayMapChangeProtectChanged);
	DisableDelayMapChangeProtect();
	RegServerCmd("changelevel", Command_Changelevel);
}

void MapChange_OnMapStart() {
	g_bMatchOverThisMap = false;
	ClearPendingMapChange();
}

void MapChange_OnMapEnd() {
	// TIMER_FLAG_NO_MAPCHANGE kills it.
	g_hMapChangeTimer = null;
}

// A match ended or was reset: SourceTV's broadcast still shows it for tv_delay.
void MapChange_OnMatchOver() {
	g_bMatchOverThisMap = true;
	g_fMatchOverTime = GetEngineTime();
}

void MapChange_OnMatchStart() {
	g_bMatchOverThisMap = false;
}

bool IsMapChangeWaiting() {
	return g_hMapChangeTimer != null;
}

public Action Command_Changelevel(int args) {
	if (TakeOwnCommand("changelevel")) {
		return Plugin_Continue;
	}
	if (args < 1 || !g_cvarWaitMapChange.BoolValue) {
		return Plugin_Continue;
	}
	if (!ETF2LTournament.IsInMatch() && !g_bMatchOverThisMap) {
		return Plugin_Continue;
	}
	if (!g_cvarTvEnable.BoolValue || !IsSourceTVActive()) {
		return Plugin_Continue;
	}

	char map[PLATFORM_MAX_PATH];
	GetCmdArg(1, map, sizeof(map));
	if (!IsMapValid(map)) {
		return Plugin_Continue;
	}

	int seconds = SecondsSourceTVLagsBehind();
	if (seconds < 1) {
		return Plugin_Continue;
	}

	char shownMap[SHOWN_PATH_LENGTH];
	ETF2L_Escape(map, shownMap, sizeof(shownMap));
	if (IsMapChangeWaiting()) {
		strcopy(g_sPendingMap, sizeof(g_sPendingMap), map);
		ETF2L_PrintToChatAll("{warning}%t", "Map change replaced", shownMap, g_iMapChangeSecondsLeft);
		ETF2L_LogInfo("Map change now goes to %s", shownMap);
		return Plugin_Handled;
	}

	if (!IsAnyoneWatchingSourceTV()) {
		ETF2L_PrintToChatAll("{highlight}%t", "Map change without viewers", shownMap);
		ETF2L_LogInfo("Changing map to %s at once, nobody watches SourceTV", shownMap);
		return Plugin_Continue;
	}

	strcopy(g_sPendingMap, sizeof(g_sPendingMap), map);
	g_iMapChangeSecondsLeft = seconds;
	g_hMapChangeTimer = CreateTimer(1.0, Timer_MapChangeCountdown, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
	ETF2L_PrintToChatAll("{warning}%t", "Map change waiting", shownMap, seconds);
	ETF2L_LogInfo("Holding back the map change to %s for %d seconds, until SourceTV caught up", shownMap, seconds);
	return Plugin_Handled;
}

// How long SourceTV's broadcast still runs behind the match: the whole
// tv_delay while it runs, what is left of it (plus a margin) after it ended.
int SecondsSourceTVLagsBehind() {
	float delay = g_cvarTvDelay.FloatValue;
	if (delay <= 0.0) {
		return 0;
	}
	if (ETF2LTournament.IsInMatch()) {
		return RoundToCeil(delay);
	}
	float remaining = g_fMatchOverTime + delay + MAP_CHANGE_EXTRA_SECONDS - GetEngineTime();
	return remaining < 1.0 ? 0 : RoundToCeil(remaining);
}

// Whether a held back map change would cut off anyone's broadcast. Without
// SourceTV Manager, or with sm_etf2l_sourcetv_count_viewers off, the
// viewers are unknown and taken to be there. A relay counts as a viewer.
bool IsAnyoneWatchingSourceTV() {
	if (!g_cvarCountViewers.BoolValue || !CanCountSourceTVViewers()) {
		return true;
	}
	int slots = SourceTV_GetClientCount();
	if (slots < 0) {
		// SourceTV Manager sees no SourceTV server.
		return true;
	}
	for (int spectator = 1; spectator <= slots; spectator++) {
		if (SourceTV_IsClientConnected(spectator)) {
			return true;
		}
	}
	return false;
}

bool CanCountSourceTVViewers() {
	return GetFeatureStatus(FeatureType_Native, "SourceTV_GetClientCount") == FeatureStatus_Available
		&& GetFeatureStatus(FeatureType_Native, "SourceTV_IsClientConnected") == FeatureStatus_Available;
}

public Action Timer_MapChangeCountdown(Handle timer) {
	if (!IsAnyoneWatchingSourceTV()) {
		g_hMapChangeTimer = null;
		char shownMap[SHOWN_PATH_LENGTH];
		ETF2L_Escape(g_sPendingMap, shownMap, sizeof(shownMap));
		ETF2L_PrintToChatAll("{highlight}%t", "Map change viewers left", shownMap);
		ETF2L_LogInfo("Changing map to %s now, the last SourceTV viewer left", shownMap);
		ChangeLevelNow();
		return Plugin_Stop;
	}

	g_iMapChangeSecondsLeft--;
	if (g_iMapChangeSecondsLeft <= 0) {
		g_hMapChangeTimer = null;
		ChangeLevelNow();
		return Plugin_Stop;
	}
	if (g_iMapChangeSecondsLeft > MAP_CHANGE_HINT_SECONDS) {
		return Plugin_Continue;
	}

	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client) && !IsFakeClient(client)) {
			PrintHintText(client, "%T", "Map change hint", client, g_iMapChangeSecondsLeft);
		}
	}
	return Plugin_Continue;
}

// Ends the wait: the map changes now, or the change is cancelled. Both are
// announced to everyone and logged.
void EndMapChangeWait(bool now) {
	char shownMap[SHOWN_PATH_LENGTH];
	ETF2L_Escape(g_sPendingMap, shownMap, sizeof(shownMap));
	if (now) {
		ETF2L_PrintToChatAll("{highlight}%t", "Map change now", shownMap);
		ETF2L_LogInfo("Changing map to %s now, before SourceTV caught up", shownMap);
		ChangeLevelNow();
		return;
	}
	ETF2L_PrintToChatAll("{warning}%t", "Map change cancelled", shownMap);
	ETF2L_LogInfo("Map change to %s cancelled", shownMap);
	ClearPendingMapChange();
}

void ChangeLevelNow() {
	char map[PLATFORM_MAX_PATH];
	strcopy(map, sizeof(map), g_sPendingMap);
	ClearPendingMapChange();
	RunOwnCommand("changelevel", "\"%s\"", map);
}

void ClearPendingMapChange() {
	delete g_hMapChangeTimer;
	g_sPendingMap[0] = '\0';
	g_iMapChangeSecondsLeft = 0;
}

// The engine's own protection would hold back the map change on its own.
public void OnDelayMapChangeProtectChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	DisableDelayMapChangeProtect();
}

void DisableDelayMapChangeProtect() {
	if (g_cvarWaitMapChange.BoolValue && g_cvarTvDelayMapChangeProtect.BoolValue) {
		g_cvarTvDelayMapChangeProtect.BoolValue = false;
	}
}
