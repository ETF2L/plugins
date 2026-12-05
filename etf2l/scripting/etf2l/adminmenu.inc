/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * SourceMod's admin menu: one item in its "Server Commands" category that
 * opens the menu of sm_etf2l, drawn only for an admin the menu has an entry
 * for. The admin menu is optional; without it there is no item.
 */

#if defined _etf2l_adminmenu_included
#endinput
#endif
#define _etf2l_adminmenu_included

#undef REQUIRE_PLUGIN
#include <adminmenu>
#define REQUIRE_PLUGIN

#include "menu.inc"
#include "branding.inc"

#define ADMINMENU_ITEM "etf2l"

// Null while the admin menu has no item of ours.
static TopMenu s_AdminMenu;

// Adds the item to an admin menu that is there already when the plugin
// starts; one that comes later announces itself (AdminMenu_OnReady).
stock void AdminMenu_Init() {
	TopMenu menu;
	if (LibraryExists("adminmenu") && (menu = GetAdminTopMenu()) != null) {
		AdminMenu_OnReady(menu);
	}
}

// For the plugin's OnLibraryRemoved: the item went with the admin menu.
stock void AdminMenu_OnLibraryRemoved(const char[] name) {
	if (StrEqual(name, "adminmenu")) {
		s_AdminMenu = null;
	}
}

// For the plugin's OnAdminMenuReady: adds the item to the admin menu,
// unless it has it already.
stock void AdminMenu_OnReady(TopMenu menu) {
	if (menu == s_AdminMenu) {
		return;
	}
	TopMenuObject serverCommands = menu.FindCategory(ADMINMENU_SERVERCOMMANDS);
	if (serverCommands == INVALID_TOPMENUOBJECT) {
		ETF2L_LogError("The admin menu has no category \"%s\" for the ETF2L item", ADMINMENU_SERVERCOMMANDS);
		return;
	}
	if (menu.AddItem(ADMINMENU_ITEM, AdminMenu_Item, serverCommands) == INVALID_TOPMENUOBJECT) {
		ETF2L_LogError("The admin menu refused the ETF2L item \"%s\"", ADMINMENU_ITEM);
		return;
	}
	s_AdminMenu = menu;
}

// Whether a client can be sent back to the admin menu.
stock bool AdminMenu_IsAvailable() {
	return s_AdminMenu != null;
}

// Shows the client the category of the admin menu they were in last, which
// is "Server Commands" for one who came through our item.
stock void AdminMenu_ShowLastCategory(int client) {
	if (s_AdminMenu == null) {
		return;
	}
	s_AdminMenu.Display(client, TopMenuPosition_LastCategory);
}

static void AdminMenu_Item(TopMenu menu, TopMenuAction action, TopMenuObject item, int client, char[] buffer,
                           int maxlength) {
	switch (action) {
		case TopMenuAction_DisplayOption: {
			Branding_GetLongName(buffer, maxlength);
		}
		case TopMenuAction_DrawOption: {
			buffer[0] = Menu_HasEntryFor(client) ? ITEMDRAW_DEFAULT : ITEMDRAW_IGNORE;
		}
		case TopMenuAction_SelectOption: {
			// The last entry can go between the draw and the selection.
			if (!Menu_Show(client, true)) {
				menu.Display(client, TopMenuPosition_LastCategory);
			}
		}
	}
}
