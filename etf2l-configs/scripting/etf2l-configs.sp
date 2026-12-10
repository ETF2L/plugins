/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L configs: keeps the ETF2L config files of a server current from
 * ETF2L's git repository, through the git extension of sm-git.
 *
 * A sync fetches the repository, picks the target revision (the newest
 * release tag or the default branch) and, unless a match runs, deploys it:
 * every managed file of the repository's configs/ directory is written to
 * tf/custom/etf2l/cfg/ unless it already has that content, and files that
 * are no longer managed are deleted. A deployment with a new revision is an
 * update, one that only replaced files is a repair. Both are logged, told to
 * the admins once each, and followed by executing the last ETF2L config
 * again or, on an empty server, by reloading the map.
 *
 * Everything git does is queued and answered on a later frame, so a sync is
 * a chain of callbacks: Sync_Start -> OnFetched -> OnTarget... -> Deployment_Start
 * -> OnNewTree -> OnDeployedTree -> OnLeftoverTree -> OnFileWritten (once
 * per file, one after the other) -> FinishDeployment, which ends in one
 * outcome. The deployment checks for a match before it starts, before files
 * are deleted, before every file is written and before it is finished; a
 * match that started in between cuts it short, and it is finished after the
 * match.
 *
 * sm_etf2l_configs, read with the getopt extension, tells the status, lists
 * the changes, compares the settings of an ETF2L config with the server's
 * cvars, updates and loads an ETF2L config; in game without a command, and
 * as sm_config, it opens the configs panel (panel.inc). While the etf2l
 * plugin runs, the same is its subcommand "config" and an entry of its
 * menu; this plugin does not need it.
 *
 * The ETF2L config of the map's mode (modes.inc) in a format can be loaded
 * from the panel and the command, and is loaded at every map start in the
 * format of sm_etf2l_configs_autoload.
 *
 * Its parts are included at the end of this file: syncing (sync.inc),
 * deploying (deployment.inc), the state file with what was deployed and
 * told (state.inc), the commits and notices of an update (updates.inc),
 * the answers of status, changelog and check (answers.inc), loading a
 * config (load.inc), the panel (panel.inc), the repository and its timer
 * (repository.inc), the config executed last (exec.inc), the commands
 * (commands.inc) and the library with its natives for other plugins
 * (api.inc). Included at the top, as they need none of the plugin's
 * globals: reading a config's settings (settings.inc), the mode of a map
 * (modes.inc), the rules of config names (names.inc) and where the managed
 * files are (files.inc). Answers go where their command came from through
 * etf2l.inc's ETF2LAsker; their dates are common/'s.
 */

#pragma semicolon 1
#pragma newdecls required
// The settings check reads configs up to 8 executes deep, with two line
// buffers of 1024 bytes per level; the default 16 KB of heap and stack
// runs out before that.
#pragma dynamic 65536

#include <sourcemod>
#include <sdktools>
#include <git>
#include <getopt>
#include <etf2l-tournament-state>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

#include <etf2l-configs>
#include <etf2l-configs/settings>
#include <etf2l-configs/modes>
#include <etf2l-configs/names>
#include <etf2l-configs/files>
#include <etf2l-common/clientinfo>
#include <etf2l-common/cvarlock>
#include <etf2l-common/dates>
#include <etf2l-common/secrets>
#include <etf2l-common/strings>

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

#define SHA_LENGTH         48
#define SUMMARY_LENGTH     160
#define MAX_LOG_COMMITS    200
#define MAX_LISTED_FILES   5
#define FAILURE_LENGTH     384
// An error of git or a failure, escaped for a message or a log.
#define ESCAPED_ERROR_LENGTH (FAILURE_LENGTH + ETF2L_ESCAPE_BYTES)
#define URL_LENGTH         256
#define OPEN_RETRY_FIRST   60.0

#define COMMAND_NAME       "sm_etf2l_configs"
#define PANEL_COMMAND_NAME "sm_config"
#define LOAD_OVERRIDE      "sm_etf2l_configs_load"
#define UPDATE_OVERRIDE    "sm_etf2l_configs_update"
#define FORMAT_LENGTH      8
#define SUBCOMMAND_NAME    "config"
#define MENU_ENTRY_ID      "config"
#define MENU_ENTRY_ORDER   30
#define CHANGELOG_DEFAULT  5
#define CHANGELOG_MOST     50

public Plugin myinfo = {
	name = "ETF2L configs",
	author = "ETF2L Contributors, davenonymous",
	description = "Keeps the ETF2L config files current from ETF2L's git repository",
	version = PLUGIN_VERSION,
	url = "https://github.com/ETF2L/gameserver-configs"
};

/** Who started a sync. */
enum SyncCause {
	Sync_Timer = 0, /**< The plugin itself: its start, its timer, a waiting deployment */
	Sync_Command    /**< sm_etf2l_configs update */
};

ConVar g_CvarUrl;
ConVar g_CvarReleaseOnly;
ConVar g_CvarMaps;
ConVar g_CvarInterval;
ConVar g_CvarAutoload;

bool g_IsLateLoad;

// The repository's URL, locked at the first config execution: the configs
// it holds are executed by the server.

GitRepo g_Repo;
Handle g_Timer;
Handle g_OpenTimer;                        // the next attempt to open the repository after a failed one
float g_OpenRetryDelay = OPEN_RETRY_FIRST; // doubles up to the sync interval
bool g_IsOpenFailing;
bool g_IsOpening;

// What the state file says is on disk; only state.inc writes it.
char g_Deployed[SHA_LENGTH];
char g_Announced[SHA_LENGTH]; // the revision of the last update that changed a file, which admins are told about
bool g_MapsDeployed;
int g_DeployedAt;
int g_RepairedAt;
char g_RepairedFiles[256];

// The running sync; its deployment is deployment.inc's.
bool g_Syncing;
SyncCause g_Cause;
ETF2LAsker g_SyncAsker;

bool g_IsWaiting; // a sync was cut short by a match
bool g_IsFetchFailing;
bool g_IsUnmounted; // the game does not see the destination directory
int g_LastFetch;
char g_KnownTarget[SHA_LENGTH];
char g_SyncTarget[SHA_LENGTH]; // the target of the running sync; empty until it is picked
GlobalForward g_OnSyncDone;
int g_DeployedTime; // the newest change of configs/ in the deployed revision; 0 while unknown

// The ETF2L config executed last on this map: the first one of the last
// tick that executed any, which is the outermost of an exec chain.
char g_LastExec[CONFIG_NAME_LENGTH];
int g_LastExecTick = -1;

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	Api_Init();
	g_IsLateLoad = late;
	return APLRes_Success;
}

public void OnPluginStart() {
	LoadTranslations("etf2l-configs.phrases");
	// The dates of the answers, the URL lock and long lists in chat.
	LoadTranslations("etf2l-common.phrases");
	ETF2L_SetTag("Configs");

	CreateConVar("sm_etf2l_configs_version", PLUGIN_VERSION, "ETF2L configs version", FCVAR_NOTIFY | FCVAR_DONTRECORD);
	g_CvarUrl = CreateConVar("sm_etf2l_configs_url", "https://github.com/ETF2L/gameserver-configs",
	                         "The git repository with the ETF2L configs in its configs/ directory (https only); "
	                         ... "locked after the first config execution until the plugin is reloaded or the server "
	                         ... "restarts");
	g_CvarReleaseOnly = CreateConVar("sm_etf2l_configs_release_only", "1",
	                                 "1: follow the newest release tag, 0: follow the repository's default branch",
	                                 _, true, 0.0, true, 1.0);
	g_CvarMaps = CreateConVar("sm_etf2l_configs_maps", "0",
	                          "1: also keep the per-map configs (cp_badlands.cfg, ...), which run on every load of "
	                          ... "their map",
	                          _, true, 0.0, true, 1.0);
	g_CvarInterval = CreateConVar("sm_etf2l_configs_interval", "3600",
	                              "Seconds between two fetches of the repository", _, true, 60.0);
	g_CvarAutoload = CreateConVar("sm_etf2l_configs_autoload", "",
	                              "6v6 or 9v9: at every map start, load the ETF2L config of the map's mode in that "
	                              ... "format; empty: none");
	AutoExecConfig(true, "etf2l-configs");
	g_OnSyncDone = new GlobalForward("ETF2LConfigs_OnSyncDone", ET_Ignore, Param_Cell, Param_String);

	Repository_Init();
	CvarLock_Guard(g_CvarUrl);

	Commands_Init();
	Exec_Init();

	Deployment_Init();
	Answers_Init();

	State_Load();
}

public void OnConfigsExecuted() {
	CvarLock_Engage();
	if (g_Repo == null && !g_IsOpening) {
		Repository_Open();
	}
	// A late load is no map start.
	if (g_IsLateLoad) {
		g_IsLateLoad = false;
		return;
	}
	Load_Autoload();
}

public void OnMapStart() {
	if (g_IsWaiting) {
		Sync_Start(Sync_Timer);
	}
}

public void OnClientDisconnect(int client) {
	Panel_OnClientDisconnect(client);
}

public void OnMapEnd() {
	Exec_OnMapEnd();
	Load_OnMapEnd();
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
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Commands_OnConfigSubcommand,
	                      "The ETF2L configs: whether they are current, changes, settings and loading");
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "ETF2L configs", Menu_OnSelect, MENU_ENTRY_ORDER, 0, Menu_OnDisplay);
}

static void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu entry", client);
}

static void Menu_OnSelect(int client, const char[] id) {
	Panel_Show(client, true);
}

#include <etf2l-configs/api>
#include <etf2l-configs/panel>
#include <etf2l-configs/sync>
#include <etf2l-configs/deployment>
#include <etf2l-configs/state>
#include <etf2l-configs/updates>
#include <etf2l-configs/answers>
#include <etf2l-configs/load>
#include <etf2l-configs/repository>
#include <etf2l-configs/exec>
#include <etf2l-configs/commands>
