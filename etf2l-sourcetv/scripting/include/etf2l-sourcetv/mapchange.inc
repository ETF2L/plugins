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
char g_PendingMap[PLATFORM_MAX_PATH];
int g_MapChangeSecondsLeft = 0;
Handle g_MapChangeTimer = null;
bool g_MatchOverThisMap = false;
float g_MatchOverTime = 0.0;

/**
 * Watches the map change cvars and takes over changelevel.
 */
void MapChange_Init() {
	g_CvarWaitMapChange.AddChangeHook(OnDelayMapChangeProtectChanged);
	g_CvarTvDelayMapChangeProtect.AddChangeHook(OnDelayMapChangeProtectChanged);
	DisableDelayMapChangeProtect();
	RegServerCmd("changelevel", Command_Changelevel);
}

/**
 * Forgets the last map's match and its waiting change.
 */
void MapChange_OnMapStart() {
	g_MatchOverThisMap = false;
	ClearPendingMapChange();
}

/**
 * Forgets the wait's timer, which the map change kills.
 */
void MapChange_OnMapEnd() {
	// TIMER_FLAG_NO_MAPCHANGE kills it.
	g_MapChangeTimer = null;
}

/**
 * A match ended or was reset: SourceTV's broadcast still shows it for tv_delay.
 */
void MapChange_OnMatchOver() {
	g_MatchOverThisMap = true;
	g_MatchOverTime = GetEngineTime();
}

/**
 * A match started on this map.
 */
void MapChange_OnMatchStart() {
	g_MatchOverThisMap = false;
}

/**
 * Whether a changelevel waits for SourceTV's broadcast.
 */
bool MapChange_IsWaiting() {
	return g_MapChangeTimer != null;
}

public Action Command_Changelevel(int args) {
	if (OwnCommands_Take("changelevel")) {
		return Plugin_Continue;
	}
	if (args < 1 || !g_CvarWaitMapChange.BoolValue) {
		return Plugin_Continue;
	}
	if (!ETF2LTournament.IsInMatch() && !g_MatchOverThisMap) {
		return Plugin_Continue;
	}
	if (!g_CvarTvEnable.BoolValue || !Recording_IsSourceTVActive()) {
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
	if (MapChange_IsWaiting()) {
		strcopy(g_PendingMap, sizeof(g_PendingMap), map);
		ETF2L_PrintToChatAll("{warning}%t", "Map change replaced", shownMap, g_MapChangeSecondsLeft);
		ETF2L_LogInfo("Map change now goes to %s", shownMap);
		return Plugin_Handled;
	}

	if (!IsAnyoneWatchingSourceTV()) {
		ETF2L_PrintToChatAll("{highlight}%t", "Map change without viewers", shownMap);
		ETF2L_LogInfo("Changing map to %s at once, nobody watches SourceTV", shownMap);
		return Plugin_Continue;
	}

	strcopy(g_PendingMap, sizeof(g_PendingMap), map);
	g_MapChangeSecondsLeft = seconds;
	g_MapChangeTimer = CreateTimer(1.0, Timer_MapChangeCountdown, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
	ETF2L_PrintToChatAll("{warning}%t", "Map change waiting", shownMap, seconds);
	ETF2L_LogInfo("Holding back the map change to %s for %d seconds, until SourceTV caught up", shownMap, seconds);
	return Plugin_Handled;
}

/**
 * How long SourceTV's broadcast still runs behind the match: the whole
 * tv_delay while it runs, what is left of it (plus a margin) after it ended.
 */
static int SecondsSourceTVLagsBehind() {
	float delay = g_CvarTvDelay.FloatValue;
	if (delay <= 0.0) {
		return 0;
	}
	if (ETF2LTournament.IsInMatch()) {
		return RoundToCeil(delay);
	}
	float remaining = g_MatchOverTime + delay + MAP_CHANGE_EXTRA_SECONDS - GetEngineTime();
	return remaining < 1.0 ? 0 : RoundToCeil(remaining);
}

/**
 * Whether a held back map change would cut off anyone's broadcast. Without
 * SourceTV Manager, or with sm_etf2l_sourcetv_count_viewers off, the
 * viewers are unknown and taken to be there. A relay counts as a viewer.
 */
static bool IsAnyoneWatchingSourceTV() {
	if (!g_CvarCountViewers.BoolValue || !CanCountSourceTVViewers()) {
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

static bool CanCountSourceTVViewers() {
	return ETF2L_IsPluginNativeAvailable("SourceTV_GetClientCount")
		&& ETF2L_IsPluginNativeAvailable("SourceTV_IsClientConnected");
}

public Action Timer_MapChangeCountdown(Handle timer) {
	if (!IsAnyoneWatchingSourceTV()) {
		g_MapChangeTimer = null;
		char shownMap[SHOWN_PATH_LENGTH];
		ETF2L_Escape(g_PendingMap, shownMap, sizeof(shownMap));
		ETF2L_PrintToChatAll("{highlight}%t", "Map change viewers left", shownMap);
		ETF2L_LogInfo("Changing map to %s now, the last SourceTV viewer left", shownMap);
		ChangeLevelNow();
		return Plugin_Stop;
	}

	g_MapChangeSecondsLeft--;
	if (g_MapChangeSecondsLeft <= 0) {
		g_MapChangeTimer = null;
		ChangeLevelNow();
		return Plugin_Stop;
	}
	if (g_MapChangeSecondsLeft > MAP_CHANGE_HINT_SECONDS) {
		return Plugin_Continue;
	}

	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client) && !IsFakeClient(client)) {
			PrintHintText(client, "%T", "Map change hint", client, g_MapChangeSecondsLeft);
		}
	}
	return Plugin_Continue;
}

/**
 * Ends the wait: the map changes now, or the change is cancelled. Both are
 * announced to everyone and logged.
 */
void MapChange_EndWait(bool now) {
	char shownMap[SHOWN_PATH_LENGTH];
	ETF2L_Escape(g_PendingMap, shownMap, sizeof(shownMap));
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

static void ChangeLevelNow() {
	char map[PLATFORM_MAX_PATH];
	strcopy(map, sizeof(map), g_PendingMap);
	ClearPendingMapChange();
	OwnCommands_Run("changelevel", "\"%s\"", map);
}

static void ClearPendingMapChange() {
	delete g_MapChangeTimer;
	g_PendingMap[0] = '\0';
	g_MapChangeSecondsLeft = 0;
}

// The engine's own protection would hold back the map change on its own.
public void OnDelayMapChangeProtectChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	DisableDelayMapChangeProtect();
}

static void DisableDelayMapChangeProtect() {
	if (g_CvarWaitMapChange.BoolValue && g_CvarTvDelayMapChangeProtect.BoolValue) {
		g_CvarTvDelayMapChangeProtect.BoolValue = false;
	}
}
