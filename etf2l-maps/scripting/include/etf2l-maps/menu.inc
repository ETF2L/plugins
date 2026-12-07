/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The two levels of the menu, the groups with maps and then the maps of one
 * group, and the panel of a map the server has, all ETF2L panels. Everyone
 * sees the maps; a map is selectable only for who may do something with it:
 *
 *   - a map on the server: change to it, or with downloads open its panel
 *     (change to it, download it again);
 *   - a missing map: download it ("start download..."), with "download all"
 *     for a group with more than one missing map;
 *   - a map being downloaded or queued: watch the progress panel.
 *
 * Each panel is shown anew, and its 0 leads back to a new version of the
 * panel before it: the groups to the ETF2L menu when they came from there.
 * When the home team's group is the only one, its maps take the groups'
 * place. A client who asks before the first load of the pools finished gets
 * the menu when it finishes (Menus_OnLoadFinished).
 *
 * Part of etf2l-maps.sp, included at its end: it reads the pools of
 * pools.inc and calls the plugin's LoadPools, MapChange_IsAllowed and
 * MapChange_Request (mapchange.inc) and the download requests'
 * Requests_CanDownload, Requests_Download and Requests_DownloadAll
 * (requests.inc).
 */

#if defined _etf2l_maps_menu_included
#endinput
#endif
#define _etf2l_maps_menu_included

#include <etf2l-maps/availability>

#define MENU_ITEM_LENGTH 128
#define ITEM_DOWNLOAD_ALL "all"
#define ITEM_CHANGE "change"
#define ITEM_DOWNLOAD_AGAIN "again"
#define PANEL_GROUPS "groups"
#define PANEL_MAPS "maps"
#define PANEL_MAP "map"

/** Where a menu opened from another one returns to. */
enum {
	MenuReturn_Nothing = -2, /**< no menu, as after a chat command */
	MenuReturn_Groups = -1   /**< the groups; a group's index returns to its maps */
}

// Whether the client's panel of groups leads back to the menu of sm_etf2l.
static bool s_BackToEtf2l[MAXPLAYERS + 1];
// Whether the client asked for the menu before the pools were there.
static bool s_IsWaitingForPools[MAXPLAYERS + 1];
// The group whose maps the client was shown last, the maps of that panel in
// the order of its items, and the map of their map panel.
static MapGroup s_ShownGroup[MAXPLAYERS + 1];
static ArrayList s_ShownMaps[MAXPLAYERS + 1];
static char s_PanelMap[MAXPLAYERS + 1][MAP_NAME_LENGTH];

/**
 * Opens the menu, or makes the client wait for the load of the pools, which
 * starts unless one runs; with backToEtf2l its 0 opens the menu of sm_etf2l.
 */
void Menus_Open(int client, bool backToEtf2l) {
	if (Pools_IsLoaded()) {
		ShowGroups(client, backToEtf2l);
		return;
	}
	s_IsWaitingForPools[client] = true;
	s_BackToEtf2l[client] = backToEtf2l;
	LoadPools();
	ETF2L_PrintToChat(client, "{muted}%t", "ETF2L maps: Loading");
}

/** Shows the menu to the clients who waited for the pools, or tells them there are none. */
void Menus_OnLoadFinished() {
	for (int client = 1; client <= MaxClients; client++) {
		if (!s_IsWaitingForPools[client]) {
			continue;
		}
		s_IsWaitingForPools[client] = false;
		if (!IsClientInGame(client)) {
			continue;
		}
		if (!Pools_IsLoaded()) {
			ETF2L_PrintToChat(client, "{warning}%t", "ETF2L maps: No pools");
			continue;
		}
		ShowGroups(client, s_BackToEtf2l[client]);
	}
}

/**
 * Shows the groups that have maps, or the maps of the home team's group
 * alone (Pools_FindHomeTeamGroup); with backToEtf2l its 0 opens the menu of
 * sm_etf2l.
 */
static void ShowGroups(int client, bool backToEtf2l) {
	s_BackToEtf2l[client] = backToEtf2l;
	MapGroup homeGroup;
	if (Pools_FindHomeTeamGroup(homeGroup)) {
		ShowHomeTeamMaps(client, homeGroup);
		return;
	}

	ETF2LPanel panel = new ETF2LPanel(PANEL_GROUPS, OnGroupSelect);
	panel.SetTitle("%T", "ETF2L maps: Groups title", client);
	for (MapGroup group; group < MapGroup_Count; group++) {
		MapPool pool;
		Pools_Get(group, pool);
		int count = pool.maps.Length;
		if (count == 0) {
			continue;
		}
		char id[8];
		IntToString(view_as<int>(group), id, sizeof(id));
		char groupName[32];
		Pools_FormatGroupName(group, client, groupName, sizeof(groupName));
		char label[MENU_ITEM_LENGTH];
		FormatEx(label, sizeof(label), "%T", "ETF2L maps: Group item", client, groupName, count);
		panel.AddItem(id, label);
	}

	if (panel.ItemCount == 0) {
		delete panel;
		ETF2L_PrintToChat(client, "{warning}%t", "ETF2L maps: No maps");
		return;
	}
	if (backToEtf2l) {
		panel.BackToMenu();
	}
	panel.Show(client, ETF2LPanelPlace_Root);
}

/** Opens what a client returns to (MenuReturn_* or a group's index). */
void Menus_Return(int client, int returnTo) {
	if (returnTo == MenuReturn_Nothing || !Pools_IsLoaded()) {
		return;
	}
	if (returnTo == MenuReturn_Groups) {
		ShowGroups(client, s_BackToEtf2l[client]);
		return;
	}
	ShowMaps(client, view_as<MapGroup>(returnTo));
}

/**
 * Forgets the maps a client who left was shown and their wait for the
 * pools.
 */
void Menus_OnClientDisconnect(int client) {
	s_IsWaitingForPools[client] = false;
	delete s_ShownMaps[client];
}

static void OnGroupSelect(int client, const char[] panelId, const char[] itemId) {
	ShowMaps(client, view_as<MapGroup>(StringToInt(itemId)));
}

// ------------------------------------------------------------------- maps

// The maps of the home team's group as the first level, without the groups
// before them.
static void ShowHomeTeamMaps(int client, MapGroup group) {
	MapPool pool;
	Pools_Get(group, pool);
	if (pool.maps.Length == 0) {
		ETF2L_PrintToChat(client, "{warning}%t", "ETF2L maps: No maps");
		return;
	}
	ShowMaps(client, group);
}

static void ShowMaps(int client, MapGroup group) {
	MapPool pool;
	Pools_Get(group, pool);
	ETF2LPanel panel = new ETF2LPanel(PANEL_MAPS, OnMapSelect);
	char groupName[32];
	Pools_FormatGroupName(group, client, groupName, sizeof(groupName));
	if (pool.fromArchive) {
		panel.SetTitle("%T", "ETF2L maps: Maps title archived", client, groupName, pool.season);
	} else {
		panel.SetTitle("%T", "ETF2L maps: Maps title", client, groupName);
	}

	bool mayDownload = Requests_CanDownload(client);
	int missing = CountMissingMaps(pool.maps);
	char label[MENU_ITEM_LENGTH];
	if (mayDownload && missing > 1) {
		FormatEx(label, sizeof(label), "%T", "ETF2L maps: Download all", client, missing);
		panel.AddItem(ITEM_DOWNLOAD_ALL, label);
	}

	bool mayChange = MapChange_IsAllowed(client);
	ArrayList maps = pool.maps;
	for (int i = 0; i < maps.Length; i++) {
		char map[MAP_NAME_LENGTH];
		maps.GetString(i, map, sizeof(map));
		bool isSelectable = AddMapLabel(client, map, mayChange, mayDownload, label, sizeof(label));
		char id[8];
		IntToString(i, id, sizeof(id));
		panel.AddItem(id, label, !isSelectable);
	}
	MapGroup homeGroup;
	if (!Pools_FindHomeTeamGroup(homeGroup)) {
		panel.OnBack(OnMapsBack);
	} else if (s_BackToEtf2l[client]) {
		panel.BackToMenu();
	}
	delete s_ShownMaps[client];
	s_ShownMaps[client] = maps.Clone();
	s_ShownGroup[client] = group;
	panel.Show(client, ETF2LPanelPlace_Root);
}

static void OnMapsBack(int client, const char[] panelId) {
	ShowGroups(client, s_BackToEtf2l[client]);
}

static int CountMissingMaps(ArrayList maps) {
	ArrayList missing = MissingMapsOf(maps);
	int count = missing.Length;
	delete missing;
	return count;
}

// The maps the server does not have and that are not downloading or queued
// yet.
static ArrayList MissingMapsOf(ArrayList maps) {
	ArrayList missing = new ArrayList(ByteCountToCells(MAP_NAME_LENGTH));
	for (int i = 0; i < maps.Length; i++) {
		char map[MAP_NAME_LENGTH];
		maps.GetString(i, map, sizeof(map));
		MapAvailability availability;
		Availability_Find(map, availability);
		if (!availability.IsOnServer() && !Downloads_IsQueued(map)) {
			missing.PushString(map);
		}
	}
	return missing;
}

// Writes a map's label and returns whether its item can be selected.
static bool AddMapLabel(int client, const char[] map, bool mayChange, bool mayDownload, char[] label,
                        int maxlength) {
	DownloadProgress progress;
	if (Downloads_IsRunning(map) && Downloads_GetProgress(progress)) {
		FormatEx(label, maxlength, "%s %T", map, "ETF2L maps: Downloading percent", client, progress.percent);
		return mayDownload;
	}
	if (Downloads_IsQueued(map)) {
		FormatEx(label, maxlength, "%s %T", map, "ETF2L maps: Queued", client);
		return mayDownload;
	}

	MapAvailability availability;
	Availability_Find(map, availability);
	if (!availability.IsOnServer()) {
		FormatEx(label, maxlength, "%s %T", map,
		         mayDownload ? "ETF2L maps: Start download" : "ETF2L maps: Not on server", client);
		return mayDownload;
	}
	if (availability.standing == MapStanding_Current) {
		FormatEx(label, maxlength, "%s %T", map, "ETF2L maps: Current map", client);
		return false;
	}
	strcopy(label, maxlength, map);
	return mayChange || mayDownload;
}

static void OnMapSelect(int client, const char[] panelId, const char[] itemId) {
	MapGroup group = s_ShownGroup[client];
	int returnTo = view_as<int>(group);
	if (StrEqual(itemId, ITEM_DOWNLOAD_ALL)) {
		RequestDownloadOfMissing(client, group);
		Progress_Watch(client, returnTo);
		return;
	}
	char map[MAP_NAME_LENGTH];
	s_ShownMaps[client].GetString(StringToInt(itemId), map, sizeof(map));
	if (Downloads_IsQueued(map)) {
		Progress_Watch(client, returnTo);
		return;
	}

	MapAvailability availability;
	Availability_Find(map, availability);
	if (!availability.IsOnServer()) {
		Requests_Download(client, map, false);
		Progress_Watch(client, returnTo);
		return;
	}
	if (Requests_CanDownload(client)) {
		ShowMapPanel(client, group, map, availability);
		return;
	}
	MapChange_Request(client, map);
}

static void RequestDownloadOfMissing(int client, MapGroup group) {
	MapPool pool;
	Pools_Get(group, pool);
	ArrayList missing = MissingMapsOf(pool.maps);
	Requests_DownloadAll(client, missing);
	delete missing;
}

// -------------------------------------------------------------- map panel

// A map the server has: change to it, or download it again.
static void ShowMapPanel(int client, MapGroup group, const char[] map, MapAvailability availability) {
	strcopy(s_PanelMap[client], sizeof(s_PanelMap[]), map);
	s_ShownGroup[client] = group;

	ETF2LPanel panel = new ETF2LPanel(PANEL_MAP, OnMapPanelSelect);
	panel.SetTitle("%s", map);
	bool isReplaceable = availability.isReplaceable;
	if (isReplaceable) {
		panel.AddText("%T", "ETF2L maps: On server at", client, availability.replaceablePath);
	} else {
		panel.AddText("%T", "ETF2L maps: On server packed", client);
	}
	panel.AddText(" ");

	char text[MENU_ITEM_LENGTH];
	FormatEx(text, sizeof(text), "%T", "ETF2L maps: Change to map", client);
	panel.AddItem(ITEM_CHANGE, text, !MapChange_IsAllowed(client));
	FormatEx(text, sizeof(text), "%T", "ETF2L maps: Download again", client);
	panel.AddItem(ITEM_DOWNLOAD_AGAIN, text, !isReplaceable);
	panel.OnBack(OnMapPanelBack);
	panel.Show(client, ETF2LPanelPlace_Root);
}

static void OnMapPanelSelect(int client, const char[] panelId, const char[] itemId) {
	if (StrEqual(itemId, ITEM_CHANGE)) {
		MapChange_Request(client, s_PanelMap[client]);
		return;
	}
	Requests_Download(client, s_PanelMap[client], true);
	Progress_Watch(client, view_as<int>(s_ShownGroup[client]));
}

static void OnMapPanelBack(int client, const char[] panelId) {
	ShowMaps(client, s_ShownGroup[client]);
}
