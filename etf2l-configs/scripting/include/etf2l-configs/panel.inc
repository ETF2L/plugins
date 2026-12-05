/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The configs panels, ETF2L panels: when the repository was last fetched and
 * how new the deployed configs are, the actions (check for updates,
 * changelog, verify) and, for those who may load configs, the config of the
 * map's mode in 6v6 and 9v9 and the loadable configs by group, paged. The
 * keys of the top panel are fixed, so a key that is not shown leaves a gap.
 * Each panel is shown anew, and its 0 leads back to a new version of the
 * panel before it, the top panel's to the menu of sm_etf2l when it was
 * opened from there.
 *
 * Part of etf2l-configs.sp, included at its end: it uses the plugin's
 * actions, Asker and access checks, names.inc's ConfigGroup and the load
 * functions.
 */

#if defined _etf2l_configs_panel_included
#endinput
#endif
#define _etf2l_configs_panel_included

#define PANEL_LINE_LENGTH    192

#define PANEL_KEY_CHECK      1
#define PANEL_KEY_CHANGELOG  2
#define PANEL_KEY_VERIFY     3
#define PANEL_KEY_LOAD_6V6   4 // or the only config of a mode without a format
#define PANEL_KEY_LOAD_9V9   5
#define PANEL_KEY_CUSTOM     6

#define PANEL_TOP    "configs"
#define PANEL_GROUPS "groups"
#define PANEL_LIST   "list"

static bool s_backToEtf2l[MAXPLAYERS + 1];
static ConfigGroup s_group[MAXPLAYERS + 1];
// The configs of the client's list panel, in the order of its items.
static ArrayList s_listed[MAXPLAYERS + 1];

/** The title phrase of each group's list, per ConfigGroup. */
static char s_listTitles[][] = {"Panel list title 6v6", "Panel list title 9v9", "Panel list title other"};

/** Shows the top panel; its 0 goes back to the menu of sm_etf2l when backToEtf2l, else closes it. */
stock void Panel_Show(int client, bool backToEtf2l) {
	s_backToEtf2l[client] = backToEtf2l;
	DrawTop(client);
}

stock void Panel_OnClientDisconnect(int client) {
	delete s_listed[client];
}

// ---------------------------------------------------------------- top

static void DrawTop(int client) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_TOP, Panel_OnTop);
	panel.SetTitle("%T", "Panel title", client);
	panel.AddText(" ");
	char value[64];
	Dates_Ago(client, g_lastFetch, value, sizeof(value));
	AddLine(panel, client, "Panel last check", value);
	if (g_deployedTime == 0) {
		FormatEx(value, sizeof(value), "%T", "Panel unknown", client);
	} else {
		Dates_LongDate(client, g_deployedTime, value, sizeof(value));
	}
	AddLine(panel, client, "Panel last update", value);

	panel.AddText(" ");
	AddKey(panel, client, PANEL_KEY_CHECK, "Panel check updates");
	AddKey(panel, client, PANEL_KEY_CHANGELOG, "Panel changelog");
	AddKey(panel, client, PANEL_KEY_VERIFY, "Panel verify");

	if (MayLoad(client)) {
		panel.AddText(" ");
		AddLoadSection(panel, client);
	}
	if (s_backToEtf2l[client]) {
		panel.BackToMenu();
	}
	panel.Show(client, ETF2LPanelPlace_Root);
}

static void AddLoadSection(ETF2LPanel panel, int client) {
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	GetMapDisplayName(map, map, sizeof(map));
	AddLine(panel, client, "Panel current map", map);

	char name[CONFIG_NAME_LENGTH];
	if (TopConfig(PANEL_KEY_LOAD_6V6, name, sizeof(name))) {
		AddLoadKey(panel, client, PANEL_KEY_LOAD_6V6, name);
	}
	if (TopConfig(PANEL_KEY_LOAD_9V9, name, sizeof(name))) {
		AddLoadKey(panel, client, PANEL_KEY_LOAD_9V9, name);
	}
	AddKey(panel, client, PANEL_KEY_CUSTOM, "Panel load custom");
}

/**
 * The config a load key of the top panel loads: 4 the map's mode in 6v6, 5
 * in 9v9; a mode without a format has its one config at 4 only.
 */
static bool TopConfig(int key, char[] name, int maxlength) {
	if (key == PANEL_KEY_LOAD_9V9 && !Modes_HasFormat(CurrentMapMode())) {
		return false;
	}
	return ModeConfig(key == PANEL_KEY_LOAD_6V6 ? "6v6" : "9v9", name, maxlength);
}

static void AddLoadKey(ETF2LPanel panel, int client, int key, const char[] name) {
	char label[CONFIG_NAME_LENGTH];
	ConfigLabel(client, name, true, label, sizeof(label));
	char line[PANEL_LINE_LENGTH];
	FormatEx(line, sizeof(line), "%T", "Panel load", client, label);
	char id[4];
	IntToString(key, id, sizeof(id));
	panel.AddItemOnKey(key, id, line);
}

static void Panel_OnTop(int client, const char[] panelId, const char[] itemId) {
	Asker asker;
	Asker_InChat(GetClientUserId(client), asker);

	int key = StringToInt(itemId);
	switch (key) {
		case PANEL_KEY_CHECK: {
			if (MayUpdate(client)) {
				Update(client, asker);
			} else {
				AskStatus(asker);
			}
		}
		case PANEL_KEY_CHANGELOG: {
			AskChangelog(asker, CHANGELOG_DEFAULT);
		}
		case PANEL_KEY_VERIFY: {
			Verify(asker);
		}
		case PANEL_KEY_LOAD_6V6, PANEL_KEY_LOAD_9V9: {
			char name[CONFIG_NAME_LENGTH];
			if (TopConfig(key, name, sizeof(name))) {
				LoadConfig(client, asker, name);
			}
		}
		case PANEL_KEY_CUSTOM: {
			DrawGroups(client);
			return;
		}
	}
	DrawTop(client);
}

// ------------------------------------------------------------- groups

static void DrawGroups(int client) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_GROUPS, Panel_OnGroups);
	panel.SetTitle("%T", "Panel groups title", client);
	panel.AddText(" ");
	AddItemT(panel, client, "0", "Group 6v6");
	AddItemT(panel, client, "1", "Group 9v9");
	AddItemT(panel, client, "2", "Group other");
	panel.OnBack(Panel_OnGroupsBack);
	panel.Show(client, ETF2LPanelPlace_Root);
}

static void Panel_OnGroupsBack(int client, const char[] panelId) {
	DrawTop(client);
}

static void Panel_OnGroups(int client, const char[] panelId, const char[] itemId) {
	s_group[client] = view_as<ConfigGroup>(StringToInt(itemId));
	DrawList(client);
}

// --------------------------------------------------------------- list

static void DrawList(int client) {
	ArrayList names = CollectLoadable(s_group[client]);
	ETF2LPanel panel = new ETF2LPanel(PANEL_LIST, Panel_OnList);
	panel.SetTitle("%T", s_listTitles[s_group[client]], client);
	panel.AddText(" ");
	if (names.Length == 0) {
		panel.AddText("%T", "Panel list empty", client);
	}
	for (int i = 0; i < names.Length; i++) {
		char name[CONFIG_NAME_LENGTH];
		names.GetString(i, name, sizeof(name));
		char label[CONFIG_NAME_LENGTH];
		ConfigLabel(client, name, false, label, sizeof(label));
		char id[8];
		IntToString(i, id, sizeof(id));
		panel.AddItem(id, label);
	}
	delete s_listed[client];
	s_listed[client] = names;
	panel.OnBack(Panel_OnListBack);
	panel.Show(client, ETF2LPanelPlace_Root);
}

static void Panel_OnListBack(int client, const char[] panelId) {
	DrawGroups(client);
}

static void Panel_OnList(int client, const char[] panelId, const char[] itemId) {
	char name[CONFIG_NAME_LENGTH];
	s_listed[client].GetString(StringToInt(itemId), name, sizeof(name));

	Asker asker;
	Asker_InChat(GetClientUserId(client), asker);
	LoadConfig(client, asker, name);
	DrawTop(client);
}

// -------------------------------------------------------------- lines

static void AddLine(ETF2LPanel panel, int client, const char[] phrase, const char[] value) {
	panel.AddText("%T", phrase, client, value);
}

// An item on a fixed key of the top panel, its id the key.
static void AddKey(ETF2LPanel panel, int client, int key, const char[] phrase) {
	char line[PANEL_LINE_LENGTH];
	FormatEx(line, sizeof(line), "%T", phrase, client);
	char id[4];
	IntToString(key, id, sizeof(id));
	panel.AddItemOnKey(key, id, line);
}

static void AddItemT(ETF2LPanel panel, int client, const char[] id, const char[] phrase) {
	char line[PANEL_LINE_LENGTH];
	FormatEx(line, sizeof(line), "%T", phrase, client);
	panel.AddItem(id, line);
}
