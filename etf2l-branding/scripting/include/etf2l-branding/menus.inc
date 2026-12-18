/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The branding panels, ETF2L panels. The menu opens on the kinds of
 * branding, Medals the only one so far, which leads to the medals panel:
 * create a medal at aim (through the picker, picker.inc), select the medal
 * at aim, list the medals nearest first, symmetry and mirrors
 * (mirrormenus.inc) and reading the map file again. Selecting a medal
 * opens its edit panel (editmenus.inc).
 *
 * Each panel is shown as a new stack whose 0 goes back to the panel before
 * it, the kinds panel's to the menu of sm_etf2l when it was opened from
 * there. A panel shows itself again after a change, so the admin sees the
 * result in it and in the world at once.
 */

#if defined _etf2l_branding_menus_included
#endinput
#endif
#define _etf2l_branding_menus_included

#include <etf2l-branding/medal>
#include <etf2l-branding/store>
#include <etf2l-branding/geometry>
#include <etf2l-branding/editor>

#define PANEL_KINDS "kinds"
#define PANEL_MEDALS "medals"
#define PANEL_LIST "list"
#define PANEL_LINE_LENGTH 128
#define ITEM_ID_LENGTH 16
// A medal that is not shown is listed last.
#define UNPLACED_DISTANCE 1000000.0

static bool s_FromEtf2l[MAXPLAYERS + 1];

/**
 * Shows the kinds panel; its 0 goes back to the menu of sm_etf2l when
 * fromEtf2l.
 */
void Menus_ShowKinds(int client, bool fromEtf2l) {
	s_FromEtf2l[client] = fromEtf2l;
	ShowKinds(client);
}

static void ShowKinds(int client) {
	char map[PLATFORM_MAX_PATH];
	CurrentMapName(map, sizeof(map));
	ETF2LPanel panel = new ETF2LPanel(PANEL_KINDS, Panel_OnKinds);
	panel.SetTitle("%T", "Kinds title", client, map);
	panel.AddText(" ");
	Menus_AddItem(panel, "medals", false, "%T", "Kind medals", client, Store_Count());
	if (s_FromEtf2l[client]) {
		panel.BackToMenu();
	}
	Menus_Show(panel, client);
}

static void Panel_OnKinds(int client, const char[] panelId, const char[] itemId) {
	Menus_ShowMedals(client);
}

static void CurrentMapName(char[] map, int maxlength) {
	GetCurrentMap(map, maxlength);
	GetMapDisplayName(map, map, maxlength);
}

// ---------------------------------------------------------------- medals

void Menus_ShowMedals(int client) {
	char map[PLATFORM_MAX_PATH];
	CurrentMapName(map, sizeof(map));
	ETF2LPanel panel = new ETF2LPanel(PANEL_MEDALS, Panel_OnMedals);
	panel.SetTitle("%T", "Medals title", client, map, Store_Count());
	char error[STORE_ERROR_LENGTH];
	if (Store_GetError(error, sizeof(error))) {
		panel.AddText("%T", "Medals file error", client);
	}
	char symmetry[SYMMETRY_DESCRIPTION_LENGTH];
	MirrorMenus_DescribeInUse(client, symmetry, sizeof(symmetry));
	panel.AddText("%T", "Medals symmetry", client, symmetry);
	int unplaced = Store_CountUnplaced();
	if (unplaced > 0) {
		panel.AddText("%T", "Mirrors not shown", client, unplaced);
	}
	panel.AddText(" ");
	Menus_AddItem(panel, "create", false, "%T", "Create at aim", client);
	Menus_AddItem(panel, "select", false, "%T", "Select at aim", client);
	Menus_AddItem(panel, "list", false, "%T", "List medals", client);
	Menus_AddItem(panel, "symmetry", false, "%T", "Symmetry and mirrors", client);
	Menus_AddItem(panel, "reload", false, "%T", "Reload map file", client);
	panel.OnBack(Panel_OnMedalsBack);
	Menus_Show(panel, client);
}

static void Panel_OnMedalsBack(int client, const char[] panelId) {
	ShowKinds(client);
}

static void Panel_OnMedals(int client, const char[] panelId, const char[] itemId) {
	if (StrEqual(itemId, "create")) {
		Picker_Show(client);
	} else if (StrEqual(itemId, "select")) {
		SelectAtAim(client);
	} else if (StrEqual(itemId, "list")) {
		ShowList(client);
	} else if (StrEqual(itemId, "symmetry")) {
		MirrorMenus_ShowSymmetry(client);
	} else if (StrEqual(itemId, "reload")) {
		ETF2LAsker asker;
		Menus_AskerOf(client, asker);
		Editor_ReloadAndAnswer(asker);
		Menus_ShowMedals(client);
	}
}

static void SelectAtAim(int client) {
	int bestId = NO_MEDAL;
	float bestDegrees = SELECT_MAX_DEGREES;
	for (int index = 0; index < Store_Count(); index++) {
		Medal medal;
		Store_GetAt(index, medal);
		if (!medal.placed) {
			continue;
		}
		float degrees = Geometry_DegreesOffAim(client, medal.origin);
		if (degrees < bestDegrees) {
			bestDegrees = degrees;
			bestId = medal.id;
		}
	}
	if (bestId == NO_MEDAL) {
		ETF2L_PrintToChat(client, "{warning}%t", "No medal at aim");
		Menus_ShowMedals(client);
		return;
	}
	Editor_Select(client, bestId);
	EditMenus_Show(client);
}

// ------------------------------------------------------------------ list

// The distance is the first field, block 0, which the sort compares.
enum struct ListEntry {
	float distance;
	int id;
}

static void ShowList(int client) {
	ArrayList entries = new ArrayList(sizeof(ListEntry));
	for (int index = 0; index < Store_Count(); index++) {
		Medal medal;
		Store_GetAt(index, medal);
		ListEntry entry;
		entry.distance = medal.placed ? Geometry_Distance(client, medal.origin) : UNPLACED_DISTANCE;
		entry.id = medal.id;
		entries.PushArray(entry);
	}
	entries.SortCustom(CompareByDistance);

	ETF2LPanel panel = new ETF2LPanel(PANEL_LIST, Panel_OnList);
	panel.SetTitle("%T", "List title", client);
	panel.AddText(" ");
	if (entries.Length == 0) {
		panel.AddText("%T", "List empty", client);
	}
	for (int index = 0; index < entries.Length; index++) {
		ListEntry entry;
		entries.GetArray(index, entry);
		Medal medal;
		Store_Find(entry.id, medal);
		char id[ITEM_ID_LENGTH];
		IntToString(medal.id, id, sizeof(id));
		char label[PANEL_LINE_LENGTH];
		ListLabel(client, medal, entry.distance, label, sizeof(label));
		panel.AddItem(id, label);
	}
	delete entries;
	panel.OnBack(Panel_OnListBack);
	Menus_Show(panel, client);
}

static void ListLabel(int client, const Medal medal, float distance, char[] label, int maxlength) {
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(medal.id, number, sizeof(number));
	char original[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(medal.mirrorOf, original, sizeof(original));
	if (!medal.placed) {
		FormatEx(label, maxlength, "%T", "List unplaced entry", client, number, original);
	} else {
		char name[MEDAL_LABEL_LENGTH];
		Medal_Label(medal, name, sizeof(name));
		int units = RoundToNearest(distance);
		if (Medal_IsMirror(medal)) {
			FormatEx(label, maxlength, "%T", "List mirror entry", client, number, name, original, units);
		} else {
			FormatEx(label, maxlength, "%T", "List entry", client, number, name, units);
		}
	}
	if (medal.shown) {
		Format(label, maxlength, "%s %T", label, "Not saved mark", client);
	}
}

static int CompareByDistance(int index1, int index2, Handle array, Handle hndl) {
	ArrayList entries = view_as<ArrayList>(array);
	float distance1 = entries.Get(index1, ListEntry::distance);
	float distance2 = entries.Get(index2, ListEntry::distance);
	return distance1 < distance2 ? -1 : (distance1 > distance2 ? 1 : 0);
}

static void Panel_OnListBack(int client, const char[] panelId) {
	Menus_ShowMedals(client);
}

static void Panel_OnList(int client, const char[] panelId, const char[] itemId) {
	Editor_Select(client, StringToInt(itemId));
	EditMenus_Show(client);
}

// --------------------------------------------------------------- helpers

/**
 * Shows a branding panel as a new stack. The panels decide whether the
 * client is editing, so it is worked out again whether they see the
 * medals, now and once the panel is closed.
 */
void Menus_Show(ETF2LPanel panel, int client) {
	panel.OnClose(Panel_OnClose);
	panel.Show(client, ETF2LPanelPlace_Root);
	Visibility_Update(client);
}

// The panels count as closed while their close callbacks run; a panel
// shown right after one closes asks again in Menus_Show.
static void Panel_OnClose(int client, const char[] panelId, ETF2LPanelCloseReason reason) {
	if (reason == ETF2LPanelClose_Disconnected || !IsClientConnected(client)) {
		return;
	}
	Visibility_Update(client);
}

/**
 * Adds an item whose label is formatted.
 */
void Menus_AddItem(ETF2LPanel panel, const char[] id, bool disabled, const char[] format, any ...) {
	char label[PANEL_LINE_LENGTH];
	VFormat(label, sizeof(label), format, 5);
	panel.AddItem(id, label, disabled);
}

/**
 * The client as an asker whose answers go to chat, for a panel's item.
 */
void Menus_AskerOf(int client, ETF2LAsker asker) {
	ETF2L_AskerInChat(GetClientUserId(client), asker);
}

/**
 * The client's selected medal, or the medals panel and a message when it is
 * gone.
 */
bool Menus_RequireSelected(int client, Medal medal) {
	if (Editor_GetSelected(client, medal)) {
		return true;
	}
	ETF2L_PrintToChat(client, "{warning}%t", "Selected gone");
	Menus_ShowMedals(client);
	return false;
}
