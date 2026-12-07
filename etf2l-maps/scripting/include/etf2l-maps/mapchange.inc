/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The map change from the menu: announced, then made after
 * MAP_CHANGE_DELAY.
 */

#if defined _etf2l_maps_mapchange_included
#endinput
#endif
#define _etf2l_maps_mapchange_included

// The map change announced and waiting for its delay.
static char s_PendingMap[PLATFORM_MAX_PATH];
static Handle s_MapChangeTimer;

/**
 * Forgets the change waiting, whose timer the map change kills
 * (TIMER_FLAG_NO_MAPCHANGE).
 */
void MapChange_OnMapEnd() {
	s_MapChangeTimer = null;
	s_PendingMap[0] = '\0';
}

/** Whether a client may change the map from the menu. */
bool MapChange_IsAllowed(int client) {
	return CheckCommandAccess(client, CHANGE_OVERRIDE, ADMFLAG_CHANGEMAP, true);
}

/**
 * Announces the change to a pool's map and changes it after the delay,
 * replacing a change still waiting. Checks access and the map again: the
 * menu may have been open for a while.
 */
void MapChange_Request(int client, const char[] map) {
	if (!MapChange_IsAllowed(client)) {
		ETF2L_PrintToChat(client, "{error}%t", "ETF2L maps: No access");
		return;
	}
	MapAvailability availability;
	Availability_Find(map, availability);
	if (!availability.IsOnServer()) {
		Requests_TellMap(client, "{error}", "ETF2L maps: Map missing", map);
		return;
	}
	if (availability.standing == MapStanding_Current) {
		Requests_TellMap(client, "{warning}", "ETF2L maps: Map current", map);
		return;
	}

	strcopy(s_PendingMap, sizeof(s_PendingMap), availability.resolved);
	delete s_MapChangeTimer;
	s_MapChangeTimer = CreateTimer(MAP_CHANGE_DELAY, Timer_ChangeMap, _, TIMER_FLAG_NO_MAPCHANGE);
	char shown[SHOWN_MAP_LENGTH];
	Requests_HighlightMap(map, shown, sizeof(shown));
	ETF2L_ShowActivity(client, "%t", "ETF2L maps: Changing map", shown);
	LogAction(client, -1, "\"%L\" changed the map to \"%s\" from the ETF2L maps menu", client,
	          availability.resolved);
}

static Action Timer_ChangeMap(Handle timer) {
	s_MapChangeTimer = null;
	ServerCommand("changelevel \"%s\"", s_PendingMap);
	s_PendingMap[0] = '\0';
	return Plugin_Stop;
}
