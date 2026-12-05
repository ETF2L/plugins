/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The panels, ETF2L panels: the SourceTV panel with the status above the
 * actions an admin may take, and the demo panels. The list panel shows every
 * demo with a short state tag, the upload panel only the demos left to
 * upload; a selection in either opens the demo panel with the demo's
 * details, Upload and setting the demo as uploaded or not uploaded. Each
 * panel is shown anew, and its 0 leads back to a new version of the panel
 * before it, the SourceTV panel's to the menu of sm_etf2l when it was opened
 * from there. A page holds as many demos as fit in a radio menu.
 */

#if defined _etf2l_sourcetv_menu_included
#endinput
#endif
#define _etf2l_sourcetv_menu_included

#define PANEL_SOURCETV "sourcetv"
#define PANEL_DEMOS "demos"
#define PANEL_DEMO "demo"

#define MENU_ITEM_START "start"
#define MENU_ITEM_STOP "stop"
#define MENU_ITEM_MATCH "match"
#define MENU_ITEM_DEMOS "demos"
#define MENU_ITEM_UPLOAD "upload"
#define MENU_ITEM_MAPCHANGE_NOW "now"
#define MENU_ITEM_MAPCHANGE_CANCEL "cancel"
#define MENU_ITEM_REFRESH "refresh"

#define DEMO_ITEM_UPLOAD "upload"
#define DEMO_ITEM_SET_UPLOADED "set"
#define DEMO_ITEM_SET_NOT_UPLOADED "unset"

#define DEMO_LINE_NAME_MAX 48
#define DEMO_LINE_NAME_TAIL 14

// Whether the client's SourceTV panel goes back to the menu of sm_etf2l.
bool g_bMenuFromEtf2l[MAXPLAYERS + 1];

// Whether the client's demo panel came from the upload panel (else the list
// panel), where its 0 and an upload lead.
bool g_bDemoMenuFromUpload[MAXPLAYERS + 1];

// The demos of the client's list or upload panel, in the order of its items,
// and the demo of their demo panel.
static ArrayList s_listedDemos[MAXPLAYERS + 1];
static char s_shownDemo[MAXPLAYERS + 1][PLATFORM_MAX_PATH];

void Menu_OnClientDisconnect(int client) {
	g_bMenuFromEtf2l[client] = false;
	g_bDemoMenuFromUpload[client] = false;
	delete s_listedDemos[client];
}

// -----------------------------------------------------------------------
// The SourceTV panel
// -----------------------------------------------------------------------

void Menu_ShowSourceTV(int client, bool viaEtf2l) {
	g_bMenuFromEtf2l[client] = viaEtf2l;
	ShowSourceTVMenu(client);
}

void ShowSourceTVMenu(int client) {
	BuildSourceTVPanel(client).Show(client, ETF2LPanelPlace_Root);
}

// The short status above the items, a text line each, cut in the middle to
// a panel line.
static ETF2LPanel BuildSourceTVPanel(int client) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_SOURCETV, OnSourceTVSelect);
	panel.SetTitle("%T", "Menu title", client);
	ArrayList lines = StatusLines(client, true);
	for (int i = 0; i < lines.Length; i++) {
		char status[STATUS_LINE_LENGTH];
		lines.GetString(i, status, sizeof(status));
		char line[ETF2L_PANEL_TEXT_LENGTH];
		ShortenInMiddle(status, 0, line, sizeof(line));
		panel.AddText("%s", line);
	}
	delete lines;
	panel.AddText(" ");

	if (IsRecordAdmin(client)) {
		AddRecordingItem(panel, client);
		AddPanelItemT(panel, client, MENU_ITEM_DEMOS, "Menu demos");
		AddPanelItemT(panel, client, MENU_ITEM_UPLOAD, "Menu upload");
		if (IsMapChangeWaiting()) {
			AddPanelItemT(panel, client, MENU_ITEM_MAPCHANGE_NOW, "Menu map change now");
			AddPanelItemT(panel, client, MENU_ITEM_MAPCHANGE_CANCEL, "Menu map change cancel");
		}
	}
	AddPanelItemT(panel, client, MENU_ITEM_REFRESH, "Menu refresh");
	if (g_bMenuFromEtf2l[client]) {
		panel.BackToMenu();
	}
	return panel;
}

// Start when idle, stop during a manual recording; a match recording stops
// only with the match.
static void AddRecordingItem(ETF2LPanel panel, int client) {
	switch (g_recording.kind) {
		case ETF2LSourceTVKind_None: {
			AddPanelItemT(panel, client, MENU_ITEM_START, "Menu start");
		}
		case ETF2LSourceTVKind_Manual: {
			AddPanelItemT(panel, client, MENU_ITEM_STOP, "Menu stop");
		}
		default: {
			AddPanelItemT(panel, client, MENU_ITEM_MATCH, "Menu match recording", true);
		}
	}
}

static void AddPanelItemT(ETF2LPanel panel, int client, const char[] id, const char[] phrase,
                          bool disabled = false) {
	char label[ETF2L_PANEL_TEXT_LENGTH];
	FormatEx(label, sizeof(label), "%T", phrase, client);
	panel.AddItem(id, label, disabled);
}

static void OnSourceTVSelect(int client, const char[] panelId, const char[] item) {
	// The panel may have been open for a while.
	if (StrEqual(item, MENU_ITEM_REFRESH) || !IsRecordAdmin(client)) {
		ShowSourceTVMenu(client);
		return;
	}
	if (StrEqual(item, MENU_ITEM_DEMOS)) {
		ShowDemosOrSourceTVMenu(client, false);
		return;
	}
	if (StrEqual(item, MENU_ITEM_UPLOAD)) {
		ShowDemosOrSourceTVMenu(client, true);
		return;
	}

	ETF2LSourceTVResult result = ETF2LSourceTVResult_Done;
	if (StrEqual(item, MENU_ITEM_START)) {
		result = Action_Start(client);
	} else if (StrEqual(item, MENU_ITEM_STOP)) {
		result = Action_Stop();
	} else if (StrEqual(item, MENU_ITEM_MAPCHANGE_NOW)) {
		result = Action_EndMapChangeWait(true);
	} else if (StrEqual(item, MENU_ITEM_MAPCHANGE_CANCEL)) {
		result = Action_EndMapChangeWait(false);
	}
	TellActionResult(client, result, true);
	ShowSourceTVMenu(client);
}

// -----------------------------------------------------------------------
// The demo panels
// -----------------------------------------------------------------------

// A demo panel opened by a command: its 0 leads to a SourceTV panel that no
// longer goes back to the menu of sm_etf2l.
void Menu_ShowDemosFromCommand(int client, bool onlyUploadable) {
	g_bMenuFromEtf2l[client] = false;
	ShowDemosOrSourceTVMenu(client, onlyUploadable);
}

// Without demos to show, the client is told so and gets the SourceTV panel.
void ShowDemosOrSourceTVMenu(int client, bool onlyUploadable) {
	if (!ShowDemos(client, onlyUploadable)) {
		ShowSourceTVMenu(client);
	}
}

// The list panel shows every demo with its state tag, the upload panel only
// those that can be uploaded; a selection opens the demo panel. False when
// it has no demo to show, which the client is told in chat.
bool ShowDemos(int client, bool onlyUploadable) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_DEMOS, OnDemosSelect);
	panel.SetTitle("%T", onlyUploadable ? "Menu upload title" : "Menu list title", client);

	ArrayList listed = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	ArrayList demos = ListDemos();
	int listMax = g_cvarListMax.IntValue;
	ListedDemo demo;
	for (int i = 0; i < demos.Length && listed.Length < listMax; i++) {
		demos.GetArray(i, demo);
		if (onlyUploadable && demo.state != ETF2LSourceTVDemo_None) {
			continue;
		}
		char line[ETF2L_PANEL_TEXT_LENGTH];
		FormatDemoLine(demo, client, line, sizeof(line));
		char id[8];
		IntToString(listed.Length, id, sizeof(id));
		panel.AddItem(id, line);
		listed.PushString(demo.file.path);
	}
	delete demos;

	if (listed.Length == 0) {
		delete listed;
		delete panel;
		ETF2L_PrintToChat(client, "{muted}%t", onlyUploadable ? "Upload menu empty" : "List empty");
		return false;
	}
	delete s_listedDemos[client];
	s_listedDemos[client] = listed;
	g_bDemoMenuFromUpload[client] = onlyUploadable;
	panel.OnBack(OnDemosBack);
	panel.Show(client, ETF2LPanelPlace_Root);
	return true;
}

// "[up] match-20261111-204243-cp_gullywash_f9.dem.bz2 (7.1 MB)": the state
// tag (none when it can be uploaded), the file name shortened in the middle
// and the size.
void FormatDemoLine(const ListedDemo demo, int client, char[] line, int maxlen) {
	int slash = FindCharInString(demo.file.path, '/', true);
	char name[DEMO_LINE_NAME_MAX + 1];
	ShortenInMiddle(demo.file.path[slash + 1], DEMO_LINE_NAME_TAIL, name, sizeof(name));
	char size[32];
	FormatFileSize(demo.file.size, size, sizeof(size));
	char tag[32];
	DescribeDemoTag(demo.file.path, demo.state, client, tag, sizeof(tag));
	if (tag[0] == '\0') {
		FormatEx(line, maxlen, "%s (%s)", name, size);
	} else {
		FormatEx(line, maxlen, "%s %s (%s)", tag, name, size);
	}
}

static void OnDemosBack(int client, const char[] panelId) {
	ShowSourceTVMenu(client);
}

static void OnDemosSelect(int client, const char[] panelId, const char[] item) {
	char demo[PLATFORM_MAX_PATH];
	s_listedDemos[client].GetString(StringToInt(item), demo, sizeof(demo));
	ShowDemoMenu(client, demo);
}

// The demo panel: path, size and state above Upload, disabled when the demo
// cannot be uploaded, and Set as not uploaded for an uploaded demo, else Set
// as uploaded, disabled while it is recorded or uploaded. An uploaded demo's
// URL is also said in chat, where it can be copied.
void ShowDemoMenu(int client, const char[] demo) {
	if (!FileExists(demo)) {
		char shownDemo[SHOWN_PATH_LENGTH];
		ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
		ETF2L_PrintToChat(client, "{error}%t", "Upload not found", shownDemo);
		ShowDemosOrSourceTVMenu(client, g_bDemoMenuFromUpload[client]);
		return;
	}

	char url[256];
	ETF2LSourceTVDemoState state = GetDemoState(demo, url, sizeof(url));
	char stateText[300];
	DescribeState(state, url, client, stateText, sizeof(stateText));
	char size[32];
	FormatFileSize(FileSize(demo), size, sizeof(size));

	ETF2LPanel panel = new ETF2LPanel(PANEL_DEMO, OnDemoSelect);
	char line[ETF2L_PANEL_TEXT_LENGTH];
	ShortenInMiddle(demo, DEMO_LINE_NAME_TAIL, line, sizeof(line));
	panel.SetTitle("%s", line);
	char details[sizeof(stateText) + 40];
	FormatEx(details, sizeof(details), "%s %s", size, stateText);
	ShortenInMiddle(details, 0, line, sizeof(line));
	panel.AddText("%s", line);
	panel.AddText(" ");
	AddDemoItem(panel, client, DEMO_ITEM_UPLOAD, "Menu demo upload", UploadRefusal(state));
	if (state == ETF2LSourceTVDemo_Uploaded) {
		AddDemoItem(panel, client, DEMO_ITEM_SET_NOT_UPLOADED, "Menu demo set not uploaded",
		            ETF2LSourceTVResult_Done);
	} else {
		AddDemoItem(panel, client, DEMO_ITEM_SET_UPLOADED, "Menu demo set uploaded", SetUploadedRefusal(state));
	}
	panel.OnBack(OnDemoBack);
	strcopy(s_shownDemo[client], sizeof(s_shownDemo[]), demo);
	panel.Show(client, ETF2LPanelPlace_Root);

	if (url[0] == '\0') {
		return;
	}
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	char shownUrl[sizeof(url) + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(url, shownUrl, sizeof(shownUrl));
	ETF2L_PrintToChat(client, "{muted}%t", "Upload already", shownDemo, shownUrl);
}

// An item of the demo panel, disabled when the action would refuse.
static void AddDemoItem(ETF2LPanel panel, int client, const char[] id, const char[] phrase,
                        ETF2LSourceTVResult refusal) {
	AddPanelItemT(panel, client, id, phrase, refusal != ETF2LSourceTVResult_Done);
}

static void OnDemoBack(int client, const char[] panelId) {
	ShowDemosOrSourceTVMenu(client, g_bDemoMenuFromUpload[client]);
}

static void OnDemoSelect(int client, const char[] panelId, const char[] item) {
	RunDemoItem(client, item, s_shownDemo[client]);
	ShowDemosOrSourceTVMenu(client, g_bDemoMenuFromUpload[client]);
}

// Checks the access again: the panel may have been open for a while.
void RunDemoItem(int client, const char[] item, const char[] path) {
	if (!IsRecordAdmin(client)) {
		return;
	}
	ListedDemo demo;
	if (StrEqual(item, DEMO_ITEM_UPLOAD)) {
		TellResult(client, Action_Upload(path, demo), path, demo, true);
	} else if (StrEqual(item, DEMO_ITEM_SET_UPLOADED)) {
		TellSetResult(client, Action_SetUploaded(path, demo), path, demo, true, true);
	} else {
		TellSetResult(client, Action_SetNotUploaded(path, demo), path, demo, false, true);
	}
}
