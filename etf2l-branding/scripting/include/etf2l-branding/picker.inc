/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The picker of a new medal, ETF2L panels: league, competition, then the
 * picker entry, one per distinct look with what it was awarded for below
 * it, and, for an entry with several styles (RED and BLU, or class
 * styles), the style. The medal is then created at the admin's aim:
 * upright, facing them, 50 units tall, and selected for editing.
 */

#if defined _etf2l_branding_picker_included
#endinput
#endif
#define _etf2l_branding_picker_included

#include <etf2l-branding/catalog>
#include <etf2l-branding/medal>
#include <etf2l-branding/geometry>
#include <etf2l-branding/editor>

#define PANEL_LEAGUES "leagues"
#define PANEL_COMPETITIONS "competitions"
#define PANEL_ENTRIES "entries"
#define PANEL_STYLES "styles"

// What the client's last picker panel listed, in the order of its items:
// league or competition names, or style indices.
static ArrayList s_Listed[MAXPLAYERS + 1];
static char s_League[MAXPLAYERS + 1][LEAGUE_LENGTH];
static char s_Competition[MAXPLAYERS + 1][COMPETITION_LENGTH];
static int s_Entry[MAXPLAYERS + 1];

/**
 * Shows the leagues, the picker's first panel.
 */
void Picker_Show(int client) {
	ShowLeagues(client);
}

/**
 * Forgets what a client who left was shown.
 */
void Picker_OnClientDisconnect(int client) {
	delete s_Listed[client];
}

static void Remember(int client, ArrayList listed) {
	delete s_Listed[client];
	s_Listed[client] = listed;
}

// --------------------------------------------------------------- leagues

static void ShowLeagues(int client) {
	ArrayList leagues = Catalog_ListLeagues();
	ETF2LPanel panel = new ETF2LPanel(PANEL_LEAGUES, Panel_OnLeagues);
	panel.SetTitle("%T", "Leagues title", client);
	panel.AddText(" ");
	if (leagues.Length == 0) {
		panel.AddText("%T", "Picker empty", client);
	}
	for (int index = 0; index < leagues.Length; index++) {
		char league[LEAGUE_LENGTH];
		leagues.GetString(index, league, sizeof(league));
		AddIndexItem(panel, index, league);
	}
	Remember(client, leagues);
	panel.OnBack(Panel_OnLeaguesBack);
	Menus_Show(panel, client);
}

static void Panel_OnLeaguesBack(int client, const char[] panelId) {
	Menus_ShowMedals(client);
}

static void Panel_OnLeagues(int client, const char[] panelId, const char[] itemId) {
	s_Listed[client].GetString(StringToInt(itemId), s_League[client], sizeof(s_League[]));
	ShowCompetitions(client);
}

// ---------------------------------------------------------- competitions

static void ShowCompetitions(int client) {
	ArrayList competitions = Catalog_ListCompetitions(s_League[client]);
	ETF2LPanel panel = new ETF2LPanel(PANEL_COMPETITIONS, Panel_OnCompetitions);
	panel.SetTitle("%T", "Competitions title", client, s_League[client]);
	panel.AddText(" ");
	for (int index = 0; index < competitions.Length; index++) {
		char competition[COMPETITION_LENGTH];
		competitions.GetString(index, competition, sizeof(competition));
		char label[PANEL_LINE_LENGTH];
		Picker_CompetitionLabel(client, competition, label, sizeof(label));
		AddIndexItem(panel, index, label);
	}
	Remember(client, competitions);
	panel.OnBack(Panel_OnCompetitionsBack);
	Menus_Show(panel, client);
}

/**
 * A competition's label: its name, or "Other" for medals newer than the
 * table.
 */
void Picker_CompetitionLabel(int client, const char[] competition, char[] label, int maxlength) {
	if (StrEqual(competition, COMPETITION_OTHER)) {
		FormatEx(label, maxlength, "%T", "Competition other", client);
		return;
	}
	strcopy(label, maxlength, competition);
}

static void Panel_OnCompetitionsBack(int client, const char[] panelId) {
	ShowLeagues(client);
}

static void Panel_OnCompetitions(int client, const char[] panelId, const char[] itemId) {
	s_Listed[client].GetString(StringToInt(itemId), s_Competition[client], sizeof(s_Competition[]));
	ShowEntries(client);
}

// --------------------------------------------------------------- entries

static void ShowEntries(int client) {
	ArrayList entries = Catalog_ListEntries(s_League[client], s_Competition[client]);
	char competition[PANEL_LINE_LENGTH];
	Picker_CompetitionLabel(client, s_Competition[client], competition, sizeof(competition));
	ETF2LPanel panel = new ETF2LPanel(PANEL_ENTRIES, Panel_OnEntries);
	panel.SetTitle("%T", "Entries title", client, s_League[client], competition);
	panel.AddText(" ");
	for (int index = 0; index < entries.Length; index++) {
		Style style;
		Catalog_GetStyle(entries.Get(index), style);
		char label[PANEL_LINE_LENGTH];
		EntryLabel(style, label, sizeof(label));
		AddIndexItem(panel, index, label);
	}
	Remember(client, entries);
	panel.OnBack(Panel_OnEntriesBack);
	Menus_Show(panel, client);
}

// The entry, and below it what it was awarded for.
static void EntryLabel(const Style style, char[] label, int maxlength) {
	if (style.awarded[0] == '\0' || StrEqual(style.awarded, style.entry)) {
		strcopy(label, maxlength, style.entry);
		return;
	}
	FormatEx(label, maxlength, "%s\n    %s", style.entry, style.awarded);
}

static void Panel_OnEntriesBack(int client, const char[] panelId) {
	ShowCompetitions(client);
}

static void Panel_OnEntries(int client, const char[] panelId, const char[] itemId) {
	s_Entry[client] = s_Listed[client].Get(StringToInt(itemId));
	ArrayList styles = Catalog_ListEntryStyles(s_Entry[client]);
	bool hasChoice = styles.Length > 1;
	delete styles;
	if (hasChoice) {
		ShowStyles(client);
		return;
	}
	CreateAtAim(client, s_Entry[client]);
}

// ---------------------------------------------------------------- styles

static void ShowStyles(int client) {
	ArrayList styles = Catalog_ListEntryStyles(s_Entry[client]);
	Style entry;
	Catalog_GetStyle(s_Entry[client], entry);
	ETF2LPanel panel = new ETF2LPanel(PANEL_STYLES, Panel_OnStyles);
	panel.SetTitle("%T", "Styles title", client, entry.entry);
	panel.AddText(" ");
	for (int index = 0; index < styles.Length; index++) {
		Style style;
		Catalog_GetStyle(styles.Get(index), style);
		AddIndexItem(panel, index, style.label);
	}
	Remember(client, styles);
	panel.OnBack(Panel_OnStylesBack);
	Menus_Show(panel, client);
}

static void Panel_OnStylesBack(int client, const char[] panelId) {
	ShowEntries(client);
}

static void Panel_OnStyles(int client, const char[] panelId, const char[] itemId) {
	CreateAtAim(client, s_Listed[client].Get(StringToInt(itemId)));
}

// ---------------------------------------------------------------- create

static void CreateAtAim(int client, int styleIndex) {
	Style style;
	Catalog_GetStyle(styleIndex, style);
	Medal medal;
	Medal_Init(medal, Store_NewId(false), style.look);
	medal.style = styleIndex;
	if (!Geometry_PlaceAtAim(client, medal.look, medal.height, medal.origin, medal.angles)) {
		ETF2L_PrintToChat(client, "{warning}%t", "Aim at a surface");
		ShowEntries(client);
		return;
	}
	ETF2LAsker asker;
	Menus_AskerOf(client, asker);
	if (!Editor_Apply(asker, medal)) {
		Menus_ShowMedals(client);
		return;
	}
	Editor_Select(client, medal.id);
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(medal.id, number, sizeof(number));
	ETF2L_PrintToChat(client, "%t", "Created", number);
	EditMenus_Show(client);
}

// ---------------------------------------------------------------- helpers

static void AddIndexItem(ETF2LPanel panel, int index, const char[] label) {
	char id[ITEM_ID_LENGTH];
	IntToString(index, id, sizeof(id));
	panel.AddItem(id, label);
}
