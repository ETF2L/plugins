/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The Connect menu, which sm_etf2l_connect shows a player without a command
 * and the entry "connect" of the etf2l plugin's menu opens: the connect
 * commands, the reconnect through SDR for a directly connected player on an
 * SDR server while the offer is allowed, the SourceTV commands while !stv is
 * allowed and SourceTV is on, and the info for admins: one item per action
 * of actions.inc that the player's command would not refuse.
 * Each item does what its command does and shows the panel again, except
 * the reconnect, whose connect dialog takes over.
 */

#if defined _etf2l_connect_menu_included
#endinput
#endif
#define _etf2l_connect_menu_included

#define MENU_ENTRY_ID "connect"
#define MENU_ENTRY_ORDER 60
#define MENU_LABEL_LENGTH 64
#define MENU_PHRASE_LENGTH 32
#define PANEL_ID "connect"

// The panel is an ETF2L panel: 0 goes back to the ETF2L menu when it was
// opened from there, and is Exit otherwise.
void Menu_ShowConnect(int client) {
	BuildConnectPanel(client).Show(client);
}

void Menu_AddEtf2lEntry() {
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "Connect", OnEtf2lEntrySelect, MENU_ENTRY_ORDER, 0, OnEtf2lEntryDisplay);
}

static void OnEtf2lEntryDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu Entry", client);
}

static void OnEtf2lEntrySelect(int client, const char[] id) {
	Menu_ShowConnect(client);
}

static ETF2LPanel BuildConnectPanel(int client) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_ID, OnConnectPanelSelect);
	panel.SetTitle("%T", "Menu Title", client);
	for (int i = 0; i < Actions_Count(); i++) {
		ConnectAction action = view_as<ConnectAction>(i);
		if (Actions_Check(client, action) == ActionRefusal_None) {
			AddItem(panel, client, action);
		}
	}
	return panel;
}

static void AddItem(ETF2LPanel panel, int client, ConnectAction action) {
	char item[ETF2L_PANEL_ID_LENGTH];
	Actions_GetName(action, item, sizeof(item));
	char phrase[MENU_PHRASE_LENGTH];
	Actions_GetMenuPhrase(action, phrase, sizeof(phrase));
	char label[MENU_LABEL_LENGTH];
	FormatEx(label, sizeof(label), "%T", phrase, client);
	panel.AddItem(item, label);
}

// The items answer in chat, as the commands do when typed there, and are
// checked again, as things may have changed since the panel was shown.
static void OnConnectPanelSelect(int client, const char[] panelId, const char[] item) {
	ConnectAction action;
	if (!Actions_FromName(item, action)) {
		ThrowError("The Connect panel holds the item \"%s\", which is no action", item);
	}
	ReplySource previous = SetCmdReplySource(SM_REPLY_TO_CHAT);
	Actions_Perform(client, action);
	SetCmdReplySource(previous);
	if (Actions_ReshowsMenu(action) && IsClientInGame(client)) {
		BuildConnectPanel(client).Redraw(client);
	}
}
