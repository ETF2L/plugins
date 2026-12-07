/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L maps: a menu of the maps ETF2L's competitions are played on, from
 * the ETF2L API through the etf2l-api plugin. Its first level is the group
 * of competitions (6v6, 9v9, other modes), its second the merged map pools
 * of the group's running competitions; 6v6 and 9v9 fall back to the newest
 * archived season while none of theirs runs (loader.inc). When the server's
 * home team of etf2l-team (optional) is a 6v6 or a Highlander team, the
 * menu and the console list show only that group, without the group level.
 * Everyone sees the maps; admins with the changemap flag change to one.
 *
 * The map changes with the changelevel server command, after a short delay
 * for the announcement, so that a plugin holding changelevel back, such as
 * etf2l-sourcetv during a match, does so here too.
 *
 * Missing maps are downloaded from a fast download server (download.inc):
 * from the menu, with "sm_etf2l_maps download", and when sm_map or
 * changelevel asks for a map the server does not have, which then changes
 * to it once it is there. Admins with the changemap flag download
 * (requests.inc); the progress panel (progress.inc) shows how far it got. With a local fast
 * download directory (sm_etf2l_maps_fastdl_path) every downloaded map is
 * put there as well, before the download counts as done. A changelevel to a
 * missing map is held (holds.inc) before etf2l-sourcetv sees it, and the one
 * after the download goes through etf2l-sourcetv's map change wait like any
 * other.
 *
 * The download URL and the local fast download path decide where files come
 * from and are written to: they keep the values of the first config
 * execution until the plugin is reloaded or the server restarts.
 *
 * sm_etf2l_maps opens the menu, or lists the maps in the server console. While
 * the etf2l plugin runs, the same is its subcommand "maps" and an entry of
 * its menu; this plugin does not need it. The arguments are read with the
 * getopt extension.
 */

#include <sourcemod>
#include <getopt>
#include <etf2l-api>

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

#include <etf2l-maps/pools>
#include <etf2l-maps/availability>
#include <etf2l-maps/loader>
#include <etf2l-maps/download>
#include <etf2l-common/cvarlock>

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

public Plugin myinfo = {
	name = "ETF2L maps",
	author = "ETF2L Contributors, davenonymous",
	description = "A menu of the maps of ETF2L's competitions, to change to one",
	version = PLUGIN_VERSION,
	url = ""
};

#define SECONDS_PER_HOUR 3600
// The length of an escaped map name in a highlight color role, for a
// message; a name one longer than a valid one included.
#define SHOWN_MAP_LENGTH (MAP_NAME_LENGTH + 1 + ETF2L_ESCAPE_BYTES + 24)
#define COMMAND_NAME "sm_etf2l_maps"
#define SUBCOMMAND_NAME "maps"
#define COMMAND_DESCRIPTION "The maps of ETF2L's competitions; admins change to one"
#define CHANGE_OVERRIDE "sm_etf2l_maps_change"
#define DOWNLOAD_OVERRIDE "sm_etf2l_maps_download"
#define BYTES_PER_MEGABYTE_INT 1048576
#define MENU_ENTRY_ID "maps"
#define MENU_ENTRY_ORDER 40
// Seconds between the announcement and the changelevel, as sm_map waits.
#define MAP_CHANGE_DELAY 3.0

ConVar g_CvarMaxAge;
ConVar g_CvarDownload;
ConVar g_CvarDownloadUrl;
ConVar g_CvarDownloadMaxSize;
ConVar g_CvarFastdlPath;

public void OnPluginStart() {
	LoadTranslations("common.phrases");
	LoadTranslations("etf2l-maps.phrases");
	// The cvar lock's message.
	LoadTranslations("etf2l-common.phrases");
	ETF2L_SetTag("Maps");

	CreateConVar("sm_etf2l_maps_version", PLUGIN_VERSION, "ETF2L maps version", FCVAR_NOTIFY | FCVAR_DONTRECORD);
	g_CvarMaxAge = CreateConVar("sm_etf2l_maps_maxage", "6",
	                            "Hours the etf2l-api plugin's stored answers are used before the ETF2L API is asked again",
	                            _, true, 1.0, true, 168.0);
	g_CvarDownload = CreateConVar("sm_etf2l_maps_download", "1",
	                              "Download missing maps: from the menu, with sm_etf2l_maps download, and for sm_map and changelevel",
	                              _, true, 0.0, true, 1.0);
	g_CvarDownloadUrl = CreateConVar("sm_etf2l_maps_download_url", "https://fastdl.serveme.tf/maps",
	                                 "The fast download directory maps are downloaded from, as <url>/<map>.bsp(.bz2); locked after the first config execution until the plugin is reloaded or the server restarts");
	g_CvarDownloadMaxSize = CreateConVar("sm_etf2l_maps_download_maxsize", "512",
	                                     "Largest map in megabytes to download, compressed and uncompressed", _, true,
	                                     1.0,
	                                     true, 2047.0);
	g_CvarFastdlPath = CreateConVar("sm_etf2l_maps_fastdl_path", "",
	                                "Absolute path of a local fast download's maps directory, which every downloaded map is put into as well (as .bsp.bz2 with smarchive); empty for none; locked after the first config execution until the plugin is reloaded or the server restarts");
	DownloadSettings_Init();
	AutoExecConfig(true, "etf2l-maps");

	Commands_Init();
	Holds_Init();

	Downloads_Init();
	MapFiles_RemoveTempFiles();
	DownloadSettings_Apply();
}

// Every map start, and a late load, loads the pools; a stored answer young
// enough saves the API the requests.
public void OnConfigsExecuted() {
	CvarLock_Engage();
	DownloadSettings_Apply();
	if (!Downloads_IsBusy()) {
		Fastdl_RemoveTempFiles();
	}
	LoadPools();
}

public void OnMapStart() {
	Holds_OnMapStart();
}

public void OnMapEnd() {
	MapChange_OnMapEnd();
	Holds_OnMapEnd();
}

public void OnClientDisconnect(int client) {
	Progress_OnClientDisconnect(client);
	Menus_OnClientDisconnect(client);
}

/** Starts a load of the map pools unless one runs; a stored answer young enough saves the API the requests. */
void LoadPools() {
	Loader_Start(g_CvarMaxAge.IntValue * SECONDS_PER_HOUR);
}

// ------------------------------------------------------------------ pools

void Loader_OnFinished(bool success) {
	if (!success) {
		ETF2L_LogError("The ETF2L map pools could not be loaded%s",
		               Pools_IsLoaded() ? "; the menu keeps the ones loaded before" : "; the menu has no maps");
	}
	Menus_OnLoadFinished();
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
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Commands_OnMapsSubcommand, COMMAND_DESCRIPTION);
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "ETF2L maps", Menu_OnSelect, MENU_ENTRY_ORDER, 0, Menu_OnDisplay);
}

static void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "ETF2L maps: Menu entry", client);
}

static void Menu_OnSelect(int client, const char[] id) {
	Menus_Open(client, true);
}

#include <etf2l-maps/requests>
#include <etf2l-maps/menu>
#include <etf2l-maps/progress>
#include <etf2l-maps/holds>
#include <etf2l-maps/download-settings>
#include <etf2l-maps/mapchange>
#include <etf2l-maps/commands>
