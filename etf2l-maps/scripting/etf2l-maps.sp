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

ConVar g_cvMaxAge;
ConVar g_cvDownload;
ConVar g_cvDownloadUrl;
ConVar g_cvDownloadMaxSize;
ConVar g_cvFastdlPath;

// The download URL and the fast download path as the first config execution
// left them; changes after it are reverted.
bool g_isLocked;
char g_lockedDownloadUrl[DOWNLOAD_URL_LENGTH];
char g_lockedFastdlPath[PLATFORM_MAX_PATH];

// The map change announced and waiting for its delay.
char g_pendingMap[PLATFORM_MAX_PATH];
Handle g_mapChangeTimer;

// The specs of sm_etf2l_maps and of the subcommand "maps" of sm_etf2l.
GetoptSpec g_spec;
GetoptSpec g_subSpec;

public void OnPluginStart() {
	LoadTranslations("common.phrases");
	LoadTranslations("etf2l-maps.phrases");
	ETF2L_SetTag("Maps");

	CreateConVar("sm_etf2l_maps_version", PLUGIN_VERSION, "ETF2L maps version", FCVAR_NOTIFY | FCVAR_DONTRECORD);
	g_cvMaxAge = CreateConVar("sm_etf2l_maps_maxage", "6",
	                          "Hours the etf2l-api plugin's stored answers are used before the ETF2L API is asked again",
	                          _, true, 1.0, true, 168.0);
	g_cvDownload = CreateConVar("sm_etf2l_maps_download", "1",
	                            "Download missing maps: from the menu, with sm_etf2l_maps download, and for sm_map and changelevel",
	                            _, true, 0.0, true, 1.0);
	g_cvDownloadUrl = CreateConVar("sm_etf2l_maps_download_url", "https://fastdl.serveme.tf/maps",
	                               "The fast download directory maps are downloaded from, as <url>/<map>.bsp(.bz2); locked after the first config execution until the plugin is reloaded or the server restarts");
	g_cvDownloadMaxSize = CreateConVar("sm_etf2l_maps_download_maxsize", "512",
	                                   "Largest map in megabytes to download, compressed and uncompressed", _, true,
	                                   1.0,
	                                   true, 2047.0);
	g_cvFastdlPath = CreateConVar("sm_etf2l_maps_fastdl_path", "",
	                              "Absolute path of a local fast download's maps directory, which every downloaded map is put into as well (as .bsp.bz2 with smarchive); empty for none; locked after the first config execution until the plugin is reloaded or the server restarts");
	g_cvDownload.AddChangeHook(OnDownloadChanged);
	g_cvDownloadUrl.AddChangeHook(OnLockedSettingChanged);
	g_cvDownloadMaxSize.AddChangeHook(OnDownloadSettingChanged);
	g_cvFastdlPath.AddChangeHook(OnLockedSettingChanged);
	AutoExecConfig(true, "etf2l-maps");

	g_spec = DeclareCommand(new GetoptSpec(COMMAND_NAME));
	g_subSpec = DeclareCommand(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegConsoleCmd(COMMAND_NAME, Command_Maps,
	              "sm_etf2l_maps [download <map>... [--force] | cancel] - the maps of ETF2L's competitions; admins change to one or download");
	Holds_Init();

	Downloads_Init();
	MapFiles_RemoveTempFiles();
	ApplyDownloadSettings();
}

static GetoptSpec DeclareCommand(GetoptSpec spec) {
	spec.Description(COMMAND_DESCRIPTION);

	GetoptLevel download = spec.Command("download");
	download.Description("Downloads maps from the fast download server, one after the other (changemap flag)");
	download.Arg("map").Multiple().Required().Help("The maps, such as cp_process_f12");
	download.Option("force|f", "flag").Help("Download a map the server has again, replacing its file");
	download.Example("Two maps", "cp_process_f12 koth_product_final");

	spec.Command("cancel").Description("Cancels the running and the queued map downloads (changemap flag)");
	// Without a command: the menu, or the maps in the server console.
	spec.CommandRequired(false);
	spec.Validate();
	return spec;
}

// Every map start, and a late load, loads the pools; a stored answer young
// enough saves the API the requests.
public void OnConfigsExecuted() {
	LockLocations();
	ApplyDownloadSettings();
	if (!Downloads_IsBusy()) {
		Fastdl_RemoveTempFiles();
	}
	LoadPools();
}

public void OnMapStart() {
	Holds_OnMapStart();
}

public void OnMapEnd() {
	// TIMER_FLAG_NO_MAPCHANGE kills it.
	g_mapChangeTimer = null;
	g_pendingMap[0] = '\0';
	Holds_OnMapEnd();
}

public void OnClientDisconnect(int client) {
	Progress_OnClientDisconnect(client);
	Menus_OnClientDisconnect(client);
}

/** Starts a load of the map pools unless one runs; a stored answer young enough saves the API the requests. */
void LoadPools() {
	Loader_Start(g_cvMaxAge.IntValue * SECONDS_PER_HOUR);
}

// ------------------------------------------------------------------ pools

void Loader_OnFinished(bool success) {
	if (!success) {
		ETF2L_LogError("The ETF2L map pools could not be loaded%s",
		               Pools_IsLoaded() ? "; the menu keeps the ones loaded before" : "; the menu has no maps");
	}
	Menus_OnLoadFinished();
}

// ---------------------------------------------------------------- commands

public Action Command_Maps(int client, int args) {
	RunMaps(client, Getopt_ParseCommand(g_spec, client));
	return Plugin_Handled;
}

static void Subcommand_Maps(int client, int args) {
	RunMaps(client, ETF2L_ParseCommand(g_subSpec, client));
}

// Takes the result of a parse, null when getopt has answered already.
static void RunMaps(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	char command[16];
	opt.GetCommand(command, sizeof(command));
	GetoptResult level = opt.Subcommand;
	delete opt;

	if (StrEqual(command, "download")) {
		RunDownload(client, level);
	} else if (StrEqual(command, "cancel")) {
		CancelDownloads(client);
	} else if (client == 0) {
		ReplyPools();
	} else {
		Menus_Open(client, false);
	}
	delete level;
}

static void RunDownload(int client, GetoptResult level) {
	if (!IsDownloadAllowed(client)) {
		return;
	}
	bool isForced = level.GetBool("force");
	int queued = 0;
	for (int i = 0; i < level.Count("map"); i++) {
		// One cell more than a valid name tells a longer one apart.
		char map[MAP_NAME_LENGTH + 1];
		level.GetStringAt("map", i, map, sizeof(map));
		if (!MapFiles_IsValidName(map)) {
			TellMap(client, "{error}", "ETF2L maps: Invalid map name", map);
			continue;
		}
		MapAvailability availability;
		Availability_Find(map, availability);
		if (!isForced && availability.IsOnServer()) {
			TellMap(client, "{warning}", "ETF2L maps: Already on server", map);
			continue;
		}
		if (RequestDownload(client, map, isForced) != 0) {
			queued++;
		}
	}
	if (queued > 0 && client != 0) {
		Progress_Watch(client, MenuReturn_Nothing);
	}
}

/** Lists every pool with maps in the server console, or says why there are none and starts a load. */
static void ReplyPools() {
	if (!Pools_IsLoaded()) {
		bool isLoading = Loader_IsLoading();
		ETF2L_Reply(0, isLoading ? "{muted}%t" : "{warning}%t",
		            isLoading ? "ETF2L maps: Loading" : "ETF2L maps: No pools");
		LoadPools();
		return;
	}

	MapGroup homeGroup;
	bool hasHomeGroup = Pools_FindHomeTeamGroup(homeGroup);
	bool hasListed = false;
	for (MapGroup group; group < MapGroup_Count; group++) {
		MapPool pool;
		Pools_Get(group, pool);
		if (pool.maps.Length > 0 && (!hasHomeGroup || group == homeGroup)) {
			ReplyPool(group, pool);
			hasListed = true;
		}
	}
	if (!hasListed) {
		ETF2L_Reply(0, "{warning}%t", "ETF2L maps: No maps");
	}
}

/** Lists a pool in the server console: the group, its competitions, its maps. */
static void ReplyPool(MapGroup group, MapPool pool) {
	char groupName[32];
	Pools_FormatGroupName(group, LANG_SERVER, groupName, sizeof(groupName));
	ArrayList maps = pool.maps;
	ETF2L_Reply(0, "%t", "ETF2L maps: Console group", groupName, maps.Length);
	// no critic (ProhibitRawOutput) - rows under the heading, without the prefix

	ArrayList competitions = pool.competitions;
	for (int i = 0; i < competitions.Length; i++) {
		char competition[COMPETITION_NAME_LENGTH];
		competitions.GetString(i, competition, sizeof(competition));
		ReplyToCommand(0, "  %T", pool.fromArchive ? "ETF2L maps: Console competition archived" :
		               "ETF2L maps: Console competition",
		               LANG_SERVER, competition);
	}

	for (int i = 0; i < maps.Length; i++) {
		char map[MAP_NAME_LENGTH];
		maps.GetString(i, map, sizeof(map));
		MapAvailability availability;
		Availability_Find(map, availability);
		if (!availability.IsOnServer()) {
			ReplyToCommand(0, "  %s %T", map, "ETF2L maps: Not on server", LANG_SERVER);
		} else if (availability.standing == MapStanding_Current) {
			ReplyToCommand(0, "  %s %T", map, "ETF2L maps: Current map", LANG_SERVER);
		} else {
			ReplyToCommand(0, "  %s", map);
		}
	}
}

// ------------------------------------------------------- download settings

static void ApplyDownloadSettings() {
	char url[DOWNLOAD_URL_LENGTH];
	g_cvDownloadUrl.GetString(url, sizeof(url));
	char fastdlPath[PLATFORM_MAX_PATH];
	g_cvFastdlPath.GetString(fastdlPath, sizeof(fastdlPath));
	Downloads_Configure(url, g_cvDownloadMaxSize.IntValue * BYTES_PER_MEGABYTE_INT);
	Fastdl_Configure(fastdlPath);
}

static void OnDownloadSettingChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	ApplyDownloadSettings();
}

// The first config execution locks the download URL and the fast download
// path; a plugin reload starts over with what they hold then.
static void LockLocations() {
	if (g_isLocked) {
		return;
	}
	g_cvDownloadUrl.GetString(g_lockedDownloadUrl, sizeof(g_lockedDownloadUrl));
	g_cvFastdlPath.GetString(g_lockedFastdlPath, sizeof(g_lockedFastdlPath));
	g_isLocked = true;
}

// Reverts a change of a locked cvar, which calls this again with the locked
// value.
static void OnLockedSettingChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (!g_isLocked) {
		ApplyDownloadSettings();
		return;
	}
	char locked[DOWNLOAD_URL_LENGTH];
	strcopy(locked, sizeof(locked), convar == g_cvDownloadUrl ? g_lockedDownloadUrl : g_lockedFastdlPath);
	if (StrEqual(newValue, locked)) {
		ApplyDownloadSettings();
		return;
	}
	char name[64];
	convar.GetName(name, sizeof(name));
	convar.SetString(locked);
	char shownNewValue[SHOWN_URL_LENGTH];
	ETF2L_Escape(newValue, shownNewValue, sizeof(shownNewValue));
	char shownLocked[SHOWN_URL_LENGTH];
	ETF2L_Escape(locked, shownLocked, sizeof(shownLocked));
	ETF2L_LogError("Refused to change %s to \"%s\": it is locked to \"%s\" until the plugin is reloaded or the "
	               ... "server restarts", name, shownNewValue, shownLocked);
	ETF2L_PrintToServer("{warning}%t", "ETF2L maps: Cvar locked", name, shownLocked);
}

// Turning downloads off stops the running ones; an installed map's fast
// download copy finishes.
static void OnDownloadChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (convar.BoolValue || !Downloads_IsBusy()) {
		return;
	}
	int cancelled = Downloads_CancelAll();
	if (Downloads_IsFinishingFastdl()) {
		ETF2L_LogInfo("Downloads were turned off; cancelled %d queued map downloads, the running one finishes its "
		              ... "fast download copy", cancelled);
		return;
	}
	ETF2L_LogInfo("Downloads were turned off; cancelled %d map downloads", cancelled);
}

// -------------------------------------------------------------- map change

/** Whether a client may change the map from the menu. */
bool CanChangeMap(int client) {
	return CheckCommandAccess(client, CHANGE_OVERRIDE, ADMFLAG_CHANGEMAP, true);
}

/**
 * Announces the change to a pool's map and changes it after the delay,
 * replacing a change still waiting. Checks access and the map again: the
 * menu may have been open for a while.
 */
void RequestMapChange(int client, const char[] map) {
	if (!CanChangeMap(client)) {
		ETF2L_PrintToChat(client, "{error}%t", "ETF2L maps: No access");
		return;
	}
	MapAvailability availability;
	Availability_Find(map, availability);
	if (!availability.IsOnServer()) {
		TellMap(client, "{error}", "ETF2L maps: Map missing", map);
		return;
	}
	if (availability.standing == MapStanding_Current) {
		TellMap(client, "{warning}", "ETF2L maps: Map current", map);
		return;
	}

	strcopy(g_pendingMap, sizeof(g_pendingMap), availability.resolved);
	delete g_mapChangeTimer;
	g_mapChangeTimer = CreateTimer(MAP_CHANGE_DELAY, Timer_ChangeMap, _, TIMER_FLAG_NO_MAPCHANGE);
	char shown[SHOWN_MAP_LENGTH];
	HighlightMap(map, shown, sizeof(shown));
	ETF2L_ShowActivity(client, "%t", "ETF2L maps: Changing map", shown);
	LogAction(client, -1, "\"%L\" changed the map to \"%s\" from the ETF2L maps menu", client,
	          availability.resolved);
}

public Action Timer_ChangeMap(Handle timer) {
	g_mapChangeTimer = null;
	ServerCommand("changelevel \"%s\"", g_pendingMap);
	g_pendingMap[0] = '\0';
	return Plugin_Stop;
}

// ------------------------------------------------------------ etf2l plugin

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
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Subcommand_Maps, COMMAND_DESCRIPTION);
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
