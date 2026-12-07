/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The menu of sm_etf2l: an ETF2L panel (etf2l/panel.inc) with one entry per
 * registration of another plugin, sorted by order and id, kept in a registry
 * (registrations.inc) that ends them with their plugin. A client who opened
 * the menu from the admin menu (adminmenu.inc) gets Back to it. While an
 * entry's select callback runs, ETF2L_CameFromMenu tells its plugin so, and
 * the first panel it shows then gets Back to this menu.
 */

#if defined _etf2l_menu_included
#endinput
#endif
#define _etf2l_menu_included

#include "registrations.inc"
#include "adminmenu.inc"
#include "branding.inc"

#define MENU_LABEL_LENGTH 128
#define MENU_OVERRIDE_PREFIX "sm_etf2l_menu_"
#define MENU_PANEL_ID "etf2l"

// Its registration's name is the id and its sort key the order; its
// callback is the select callback (client, id), its display callback
// (client, id, label, size of label) changes the label.
enum struct MenuEntry {
	Registration registration;
	char label[MENU_LABEL_LENGTH];
}

static Registry s_Entries;
// Whether the menu the client has open, or left by selecting an entry, was
// opened from the admin menu.
static bool s_CameFromAdminMenu[MAXPLAYERS + 1];
// The plugin whose entry's select callback runs for the client, null while
// none does.
static Handle s_Selecting[MAXPLAYERS + 1];

/**
 * Creates the registry of the menu entries.
 */
void Menu_Init() {
	s_Entries.Init(sizeof(MenuEntry), "menu entry", "id", "select callback", "was already added",
	               MENU_OVERRIDE_PREFIX);
}

/**
 * Creates the natives of the ETF2L menu.
 */
void Menu_CreateNatives() {
	CreateNative("ETF2L_AddMenuEntry", Menu_Native_Add);
	CreateNative("ETF2L_RemoveMenuEntry", Menu_Native_Remove);
	CreateNative("ETF2L_ShowMenu", Menu_Native_Show);
	CreateNative("ETF2L_CameFromMenu", Menu_Native_CameFromMenu);
}

/**
 * Whether the menu has an entry the client may see.
 */
bool Menu_HasEntryFor(int client) {
	ArrayList entries = s_Entries.Snapshot();
	bool hasEntry = false;
	for (int i = 0; i < entries.Length && !hasEntry; i++) {
		MenuEntry entry;
		entries.GetArray(i, entry);
		hasEntry = s_Entries.HasAccess(client, entry.registration);
	}
	delete entries;
	return hasEntry;
}

/**
 * Shows the client the menu with the entries they may see, with a back
 * button to the admin menu for one who came from there. False when there is
 * no entry or the menu could not be displayed; nothing is shown then.
 */
bool Menu_Show(int client, bool fromAdminMenu) {
	// A display callback may add or remove entries, so the menu is built
	// from the entries as they are now.
	ArrayList entries = s_Entries.Snapshot();
	ETF2LPanel panel = new ETF2LPanel(MENU_PANEL_ID, Menu_OnSelect);
	char title[ETF2L_LEAGUE_NAME_LENGTH];
	Branding_GetLongName(title, sizeof(title));
	panel.SetTitle("%s", title);
	for (int i = 0; i < entries.Length; i++) {
		MenuEntry entry;
		entries.GetArray(i, entry);
		if (!s_Entries.HasAccess(client, entry.registration)) {
			continue;
		}
		char label[MENU_LABEL_LENGTH];
		Menu_GetLabel(client, entry, label, sizeof(label));
		panel.AddItem(entry.registration.name, label);
	}
	delete entries;
	if (panel.ItemCount == 0) {
		delete panel;
		return false;
	}
	bool hasBackButton = fromAdminMenu && AdminMenu_IsAvailable();
	if (hasBackButton) {
		panel.OnBack(Menu_OnBack);
	}
	panel.OnClose(Menu_OnClose);
	// Showing closes a panel the client still has open, which forgets where
	// they came from, so that is remembered afterwards.
	if (!panel.Show(client, ETF2LPanelPlace_Root)) {
		return false;
	}
	s_CameFromAdminMenu[client] = hasBackButton;
	return true;
}

/**
 * Forgets where a client who leaves the server came from, so that the next
 * client in the slot gets no back button to the admin menu.
 */
void Menu_ForgetClient(int client) {
	s_CameFromAdminMenu[client] = false;
	s_Selecting[client] = null;
}

static any Menu_Native_Add(Handle plugin, int numParams) {
	char id[REGISTERED_NAME_LENGTH];
	if (!s_Entries.ReadName(1, id, sizeof(id))) {
		return 0;
	}
	Function onSelect = s_Entries.ReadCallback(3, id);
	if (onSelect == INVALID_FUNCTION || !s_Entries.Claim(plugin, id)) {
		return 0;
	}

	MenuEntry entry;
	strcopy(entry.registration.name, sizeof(entry.registration.name), id);
	GetNativeString(2, entry.label, sizeof(entry.label));
	entry.registration.sortKey = GetNativeCell(4);
	entry.registration.adminFlags = GetNativeCell(5);
	entry.registration.owner = plugin;
	entry.registration.callback = new PrivateForward(ET_Ignore, Param_Cell, Param_String);
	entry.registration.callback.AddFunction(plugin, onSelect);
	Function onDisplay = GetNativeFunction(6);
	if (onDisplay != INVALID_FUNCTION) {
		entry.registration.displayCallback = new PrivateForward(ET_Ignore, Param_Cell, Param_String, Param_String,
		                                                        Param_Cell);
		entry.registration.displayCallback.AddFunction(plugin, onDisplay);
	}
	s_Entries.Insert(entry);
	return 0;
}

static any Menu_Native_Remove(Handle plugin, int numParams) {
	char id[REGISTERED_NAME_LENGTH];
	if (!Registry_ReadNameParam(1, id, sizeof(id))) {
		return false;
	}
	return s_Entries.RemoveOwned(plugin, id);
}

static any Menu_Native_Show(Handle plugin, int numParams) {
	int client = GetNativeCell(1);
	if (client < 1 || client > MaxClients) {
		return ThrowNativeError(SP_ERROR_INDEX, "Invalid client index %d", client);
	}
	if (!IsClientInGame(client)) {
		return ThrowNativeError(SP_ERROR_NOT_FOUND, "Client %d is not in game", client);
	}
	return Menu_Show(client, s_CameFromAdminMenu[client]);
}

static any Menu_Native_CameFromMenu(Handle plugin, int numParams) {
	int client = GetNativeCell(1);
	if (client < 1 || client > MaxClients) {
		return ThrowNativeError(SP_ERROR_INDEX, "Invalid client index %d", client);
	}
	return s_Selecting[client] == plugin;
}

// Back on the menu of a client who came from the admin menu.
static void Menu_OnBack(int client, const char[] panelId) {
	AdminMenu_ShowLastCategory(client);
}

// Selecting an entry keeps where the client came from, for ETF2L_ShowMenu
// from the entry's own menus; any other way out forgets it.
static void Menu_OnClose(int client, const char[] panelId, ETF2LPanelCloseReason reason) {
	if (reason != ETF2LPanelClose_Selected) {
		s_CameFromAdminMenu[client] = false;
	}
}

static void Menu_OnSelect(int client, const char[] panelId, const char[] id) {
	MenuEntry entry;
	if (!s_Entries.Find(id, entry) || !s_Entries.HasAccess(client, entry.registration)) {
		ETF2L_PrintToChat(client, "%t", "Menu entry gone");
		return;
	}
	s_Selecting[client] = entry.registration.owner;
	Call_StartForward(entry.registration.callback);
	Call_PushCell(client);
	Call_PushString(entry.registration.name);
	Call_Finish();
	s_Selecting[client] = null;
}

// The entry's label for a client: the one it was added with, changed by
// its display callback when it has one.
static void Menu_GetLabel(int client, MenuEntry entry, char[] label, int maxlength) {
	strcopy(label, maxlength, entry.label);
	PrivateForward onDisplay = entry.registration.displayCallback;
	if (!Registry_IsCallbackAlive(onDisplay)) {
		return;
	}
	Call_StartForward(onDisplay);
	Call_PushCell(client);
	Call_PushString(entry.registration.name);
	Call_PushStringEx(label, maxlength, SM_PARAM_STRING_UTF8 | SM_PARAM_STRING_COPY, SM_PARAM_COPYBACK);
	Call_PushCell(maxlength);
	Call_Finish();
}
