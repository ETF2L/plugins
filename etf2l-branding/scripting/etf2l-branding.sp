/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L branding: places tournament medals anywhere on a map, at any size,
 * picked by league and competition, through ETF2L panels or the command
 * sm_etf2l_branding. Medals are the first kind of branding; the map file
 * has a section per kind.
 *
 * The placements of a map are kept in configs/etf2l-branding/<map>.cfg,
 * read at every map start and on reload and written at once by every
 * change (store.inc). Which medals there are comes from the medal table
 * that ships with the plugin and from TF2's item list, read once at plugin
 * start (catalog.inc, medaltable.inc, itemlist.inc). Every medal is a
 * prop_dynamic_override, spawned upright and centred through the table's correction (geometry.inc,
 * entities.inc), with a hidden paint can wearable as its owner when it is
 * painted. A round restart removes them, so they are spawned again then.
 * Who is sent them follows sm_etf2l_branding_medals_visibility: SourceTV
 * and Replay only by default, also spectators, or everyone; admins with
 * a branding panel open always (visibility.inc).
 *
 * Mirrors put a medal's counterpart on the other half of the map through
 * the map's symmetry, detected at every map start (symmetry.inc,
 * mirrors.inc). The panels (menus.inc, picker.inc, editmenus.inc,
 * mirrormenus.inc) and the commands (commands.inc) change the store through
 * the editor (editor.inc), which also keeps what each admin edits. While
 * the etf2l plugin runs, the command is its subcommand "branding" and an
 * entry of its menu; this plugin does not need it.
 */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <getopt>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

#define SUBCOMMAND_NAME "branding"
#define MENU_ENTRY_ID "branding"
#define MENU_ENTRY_ORDER 70
#define COMMAND_DESCRIPTION "Places tournament medals on the map; opens the branding menu in game"

#include <etf2l-branding/numbers>
#include <etf2l-branding/catalog>
#include <etf2l-branding/medaltable>
#include <etf2l-branding/itemlist>
#include <etf2l-branding/medal>
#include <etf2l-branding/geometry>
#include <etf2l-branding/symmetry>
#include <etf2l-branding/mirrors>
#include <etf2l-branding/store>
#include <etf2l-branding/entities>
#include <etf2l-branding/editor>
#include <etf2l-branding/visibility>
#include <etf2l-branding/menus>
#include <etf2l-branding/picker>
#include <etf2l-branding/editmenus>
#include <etf2l-branding/mirrormenus>
#include <etf2l-branding/commands>

public Plugin myinfo = {
	name = "ETF2L branding",
	author = "ETF2L Contributors, davenonymous",
	description = "Places tournament medals on the map through ETF2L panels and commands",
	version = PLUGIN_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

public void OnPluginStart() {
	LoadTranslations("etf2l-branding.phrases");
	// The pointer to the console of long lists.
	LoadTranslations("etf2l-common.phrases");
	ETF2L_SetTag("Branding");
	CreateConVar("sm_etf2l_branding_version", PLUGIN_VERSION, "ETF2L branding version",
	             FCVAR_NOTIFY | FCVAR_DONTRECORD);
	Visibility_Init();
	AutoExecConfig(true, "etf2l-branding");

	float started = GetEngineTime();
	Catalog_Init();
	MedalTable_Read();
	ItemList_Read();
	ETF2L_LogInfo("Catalog: read in %.3f seconds", GetEngineTime() - started);
	Store_Init();
	Entities_Init();
	Commands_Init();
	HookEvent("teamplay_round_start", Event_RoundStart, EventHookMode_PostNoCopy);
	CreateTimer(MARKER_INTERVAL, Timer_DrawMarkers, _, TIMER_REPEAT);

	for (int client = 1; client <= MaxClients; client++) {
		Editor_ResetClient(client);
		if (IsClientInGame(client)) {
			Visibility_OnClientPutInServer(client);
		}
	}
}

public void OnPluginEnd() {
	Entities_RemoveAll();
}

// Also called after OnPluginStart when the plugin is loaded during a map.
public void OnMapStart() {
	Editor_OnMapStart();
	Symmetry_DetectMap();
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	GetMapDisplayName(map, map, sizeof(map));
	Store_Open(map);
	Entities_SpawnAll();
}

public void OnMapEnd() {
	Entities_RemoveAll();
}

// The round restart cleans up the map, the medals included.
public void Event_RoundStart(Event event, const char[] name, bool dontBroadcast) {
	Entities_SpawnAll();
}

public void OnClientPutInServer(int client) {
	Visibility_OnClientPutInServer(client);
}

public void OnClientDisconnect(int client) {
	Visibility_OnClientDisconnect(client);
	Editor_ResetClient(client);
	Picker_OnClientDisconnect(client);
}

public Action Timer_DrawMarkers(Handle timer) {
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client) && !IsFakeClient(client)) {
			Editor_DrawMarker(client);
		}
	}
	return Plugin_Continue;
}

// The etf2l plugin forgets its registrations when it is reloaded, and this
// plugin runs without it.
public void OnAllPluginsLoaded() {
	if (LibraryExists("etf2l")) {
		RegisterWithEtf2l();
	}
}

public void OnLibraryAdded(const char[] name) {
	if (StrEqual(name, "etf2l")) {
		RegisterWithEtf2l();
	}
}

static void RegisterWithEtf2l() {
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Commands_OnBrandingSubcommand, COMMAND_DESCRIPTION, EDITOR_FLAGS);
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "Branding", Menu_OnSelect, MENU_ENTRY_ORDER, EDITOR_FLAGS, Menu_OnDisplay);
}

static void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu entry", client);
}

static void Menu_OnSelect(int client, const char[] id) {
	if (!Editor_MayEdit(client)) {
		ETF2L_PrintToChat(client, "{error}%t", "No access");
		return;
	}
	Menus_ShowKinds(client, true);
}
