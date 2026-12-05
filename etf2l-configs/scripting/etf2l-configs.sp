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
 * a chain of callbacks: Sync -> OnFetched -> OnTarget... -> Deployment_Start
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
 * config (load.inc) and the panel (panel.inc). Included at the
 * top, as they need none of the plugin's globals: reading a config's
 * settings (settings.inc), the mode of a map (modes.inc), the rules of
 * config names (names.inc), where the managed files are (files.inc),
 * where answers go (asker.inc) and how their dates read (dates.inc).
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

#include <etf2l-configs/settings>
#include <etf2l-configs/modes>
#include <etf2l-configs/names>
#include <etf2l-configs/files>
#include <etf2l-configs/asker>
#include <etf2l-configs/dates>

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

// The specs of sm_etf2l_configs and of the subcommand "config" of sm_etf2l:
// the same declarations under two names.
GetoptSpec g_spec;
GetoptSpec g_subSpec;

ConVar g_cvUrl;
ConVar g_cvReleaseOnly;
ConVar g_cvMaps;
ConVar g_cvInterval;
ConVar g_cvAutoload;

bool g_isLateLoad;

// The repository's URL, locked at the first config execution: the configs
// it holds are executed by the server.
bool g_isUrlLocked;
char g_lockedUrl[URL_LENGTH];

GitRepo g_repo;
Handle g_timer;
Handle g_openTimer;                        // the next attempt to open the repository after a failed one
float g_openRetryDelay = OPEN_RETRY_FIRST; // doubles up to the sync interval
bool g_isOpenFailing;
bool g_isOpening;

// What the state file says is on disk; only state.inc writes it.
char g_deployed[SHA_LENGTH];
char g_announced[SHA_LENGTH]; // the revision of the last update that changed a file, which admins are told about
bool g_mapsDeployed;
int g_deployedAt;
int g_repairedAt;
char g_repairedFiles[256];

// The running sync; its deployment is deployment.inc's.
bool g_syncing;
SyncCause g_cause;
Asker g_syncAsker;

bool g_isWaiting; // a sync was cut short by a match
bool g_isFetchFailing;
bool g_isUnmounted; // the game does not see the destination directory
int g_lastFetch;
char g_knownTarget[SHA_LENGTH];
int g_deployedTime; // the newest change of configs/ in the deployed revision; 0 while unknown

// The ETF2L config executed last on this map: the first one of the last
// tick that executed any, which is the outermost of an exec chain.
char g_lastExec[CONFIG_NAME_LENGTH];
int g_lastExecTick = -1;

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	g_isLateLoad = late;
	return APLRes_Success;
}

public void OnPluginStart() {
	LoadTranslations("etf2l-configs.phrases");
	ETF2L_SetTag("Configs");

	CreateConVar("sm_etf2l_configs_version", PLUGIN_VERSION, "ETF2L configs version", FCVAR_NOTIFY | FCVAR_DONTRECORD);
	g_cvUrl = CreateConVar("sm_etf2l_configs_url", "https://github.com/ETF2L/gameserver-configs",
	                       "The git repository with the ETF2L configs in its configs/ directory (https only); "
	                       ... "locked after the first config execution until the plugin is reloaded or the server "
	                       ... "restarts");
	g_cvReleaseOnly = CreateConVar("sm_etf2l_configs_release_only", "1",
	                               "1: follow the newest release tag, 0: follow the repository's default branch",
	                               _, true, 0.0, true, 1.0);
	g_cvMaps = CreateConVar("sm_etf2l_configs_maps", "0",
	                        "1: also keep the per-map configs (cp_badlands.cfg, ...), which run on every load of "
	                        ... "their map",
	                        _, true, 0.0, true, 1.0);
	g_cvInterval = CreateConVar("sm_etf2l_configs_interval", "3600",
	                            "Seconds between two fetches of the repository", _, true, 60.0);
	g_cvAutoload = CreateConVar("sm_etf2l_configs_autoload", "",
	                            "6v6 or 9v9: at every map start, load the ETF2L config of the map's mode in that "
	                            ... "format; empty: none");
	AutoExecConfig(true, "etf2l-configs");

	g_cvInterval.AddChangeHook(OnIntervalChanged);
	g_cvUrl.AddChangeHook(OnUrlChanged);

	g_spec = DeclareCommands(new GetoptSpec(COMMAND_NAME));
	g_subSpec = DeclareCommands(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegConsoleCmd(COMMAND_NAME, Command_Configs,
	              "sm_etf2l_configs [status|changelog|check|update|load] - the ETF2L configs: current?, changes, "
	              ... "settings, update now, load");
	RegConsoleCmd(PANEL_COMMAND_NAME, Command_Panel, "sm_config - opens the panel of the ETF2L configs");
	AddCommandListener(OnExec, "exec");

	Deployment_Init();
	Status_Init();

	State_Load();
}

public void OnConfigsExecuted() {
	LockUrl();
	if (g_repo == null && !g_isOpening) {
		OpenRepository();
	}
	// A late load is no map start.
	if (g_isLateLoad) {
		g_isLateLoad = false;
		return;
	}
	Autoload();
}

public void OnMapStart() {
	if (g_isWaiting) {
		Sync(Sync_Timer);
	}
}

public void OnClientDisconnect(int client) {
	Panel_OnClientDisconnect(client);
}

public void OnMapEnd() {
	g_lastExec[0] = '\0';
	g_lastExecTick = -1;
	Load_OnMapEnd();
}

// ------------------------------------------------------------- repository

void OnIntervalChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (g_repo != null) {
		StartTimer();
	}
}

void StartTimer() {
	delete g_timer;
	g_timer = CreateTimer(g_cvInterval.FloatValue, Timer_Sync, _, TIMER_REPEAT);
}

void OpenRepository() {
	delete g_openTimer;
	g_isOpening = true;
	GitRepo.Open(g_lockedUrl, OnOpened);
}

/** Locks sm_etf2l_configs_url to its value at the first config execution; a plugin reload starts over. */
void LockUrl() {
	if (g_isUrlLocked) {
		return;
	}
	g_cvUrl.GetString(g_lockedUrl, sizeof(g_lockedUrl));
	g_isUrlLocked = true;
}

/** Reverts a change of the locked URL, which calls this again with the locked value. */
void OnUrlChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (!g_isUrlLocked || StrEqual(newValue, g_lockedUrl)) {
		return;
	}
	convar.SetString(g_lockedUrl);
	char refusedUrl[URL_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(newValue, refusedUrl, sizeof(refusedUrl));
	char lockedUrl[URL_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(g_lockedUrl, lockedUrl, sizeof(lockedUrl));
	ETF2L_LogError("Refused to change sm_etf2l_configs_url to \"%s\": it is locked to \"%s\" until the plugin is "
	               ... "reloaded or the server restarts", refusedUrl, lockedUrl);
	ETF2L_PrintToServer("{warning}%t", "Url locked", lockedUrl);
}

void OnOpened(GitStatus status, GitRepo repo, bool cloned, const char[] error, any data) {
	g_isOpening = false;
	if (status != Git_OK) {
		float delay = NextOpenRetryDelay();
		if (!g_isOpenFailing) {
			char escapedError[ESCAPED_ERROR_LENGTH];
			ETF2L_Escape(error, escapedError, sizeof(escapedError));
			ETF2L_LogError("Cannot open the repository of the ETF2L configs, trying again in %.0f seconds and then "
			               ... "less often (logged once until it opens): %s", delay, escapedError);
		}
		g_isOpenFailing = true;
		g_openTimer = CreateTimer(delay, Timer_OpenRepository);
		return;
	}
	if (g_isOpenFailing) {
		ETF2L_LogInfo("The repository of the ETF2L configs is open now");
	}
	g_isOpenFailing = false;
	g_openRetryDelay = OPEN_RETRY_FIRST;
	g_repo = repo;
	RequestDeployedTime();
	NotifyAdmins();
	StartTimer();
	Sync(Sync_Timer);
}

/** The delay before the next attempt to open: a minute, doubled each time, at most the sync interval. */
float NextOpenRetryDelay() {
	float interval = g_cvInterval.FloatValue;
	float delay = g_openRetryDelay < interval ? g_openRetryDelay : interval;
	g_openRetryDelay = delay * 2.0;
	return delay;
}

Action Timer_OpenRepository(Handle timer) {
	g_openTimer = null;
	if (g_repo == null && !g_isOpening) {
		OpenRepository();
	}
	return Plugin_Stop;
}

Action Timer_Sync(Handle timer) {
	Sync(Sync_Timer);
	return Plugin_Continue;
}

// ------------------------------------------------------- executed configs

Action OnExec(int client, const char[] command, int argc) {
	if (client != 0 || argc < 1) {
		return Plugin_Continue;
	}
	char config[CONFIG_NAME_LENGTH];
	GetCmdArg(1, config, sizeof(config));
	if (!Names_IsEtf2lConfig(config)) {
		return Plugin_Continue;
	}

	int tick = GetGameTickCount();
	if (tick == g_lastExecTick) {
		return Plugin_Continue;
	}
	g_lastExecTick = tick;
	strcopy(g_lastExec, sizeof(g_lastExec), config);
	return Plugin_Continue;
}

// --------------------------------------------------------------- commands

/**
 * Declares the command line of sm_etf2l_configs on a spec: a command per
 * action, none for the panel in game and the status in the console.
 */
GetoptSpec DeclareCommands(GetoptSpec spec) {
	spec.Description("The ETF2L configs: whether they are current, changes, settings and loading");
	spec.Command("status").Description("Whether the files are those of the repository; the default in the console");
	spec.Command("update").Description("Fetches the ETF2L configs and deploys them now (config flag)");

	GetoptLevel changelog = spec.Command("changelog");
	changelog.Description("The newest changes of the ETF2L configs on this server");
	GetoptOption count = changelog.Option("count|n", "int");
	char countDefault[4];
	IntToString(CHANGELOG_DEFAULT, countDefault, sizeof(countDefault));
	count.Default(countDefault).Min(1).Max(CHANGELOG_MOST).Help("Changes to list");
	changelog.Example("The ten newest changes", "-n 10");

	GetoptLevel check = spec.Command("check").Description("Compares the values an ETF2L config sets with the server's");
	check.Arg("config").Help("The ETF2L config, such as etf2l_6v6_5cp; without, the one executed last on this map");
	check.Example("The settings of 6v6 on 5CP maps", "etf2l_6v6_5cp");

	GetoptLevel load = spec.Command("load").Description("Loads an ETF2L config (config flag); refused during a match");
	load.Arg("config").Required().Help(
		"The ETF2L config, such as etf2l_6v6_5cp, or 6v6 or 9v9 for the one of the map's mode");
	load.Example("6v6 in the mode of the current map", "6v6");
	load.Example("Ultiduo", "etf2l_ultiduo");

	spec.CommandRequired(false);
	spec.Validate();
	return spec;
}

Action Command_Configs(int client, int args) {
	RunCommand(client, Getopt_ParseCommand(g_spec, client), false);
	return Plugin_Handled;
}

void Subcommand_Config(int client, int args) {
	RunCommand(client, ETF2L_ParseCommand(g_subSpec, client), true);
}

Action Command_Panel(int client, int args) {
	if (client == 0) {
		ETF2L_Reply(client, "{warning}%t", "Panel in game only");
		return Plugin_Handled;
	}
	Panel_Show(client, false);
	return Plugin_Handled;
}

/**
 * Runs what a parsed command line asks for; null when getopt has answered
 * already. No command opens the panel in game, its 0 going back to the menu
 * of sm_etf2l when the command was its subcommand, and is the status in the
 * server console.
 */
void RunCommand(int client, GetoptResult opt, bool viaEtf2l) {
	if (opt == null) {
		return;
	}
	Asker asker;
	Asker_OfCommand(client, asker);

	char command[16];
	opt.GetCommand(command, sizeof(command));
	GetoptResult level = opt.Subcommand;
	delete opt;

	char config[CONFIG_NAME_LENGTH];
	if (StrEqual(command, "changelog")) {
		AskChangelog(asker, level.GetInt("count"));
	} else if (StrEqual(command, "check")) {
		level.GetString("config", config, sizeof(config));
		CheckSettings(asker, config);
	} else if (StrEqual(command, "load")) {
		level.GetString("config", config, sizeof(config));
		LoadConfig(client, asker, config);
	} else if (StrEqual(command, "update")) {
		Update(client, asker);
	} else if (command[0] == '\0' && client != 0) {
		Panel_Show(client, viaEtf2l);
	} else {
		AskStatus(asker);
	}
	delete level;
}

void Update(int client, Asker asker) {
	if (!MayUpdate(client)) {
		Answer(asker, "{error}%t", "No Access");
		return;
	}
	if (ETF2LTournament.IsInMatch()) {
		Answer(asker, "{warning}%t", "Update refused");
		return;
	}
	if (g_repo == null) {
		Answer(asker, "{error}%t", "Repository unavailable");
		return;
	}
	if (!Sync(Sync_Command)) {
		Answer(asker, "{warning}%t", "Update busy");
		return;
	}
	g_syncAsker = asker;
	Answer(asker, "{muted}%t", "Update started");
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

void RegisterWithEtf2l() {
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Subcommand_Config,
	                      "The ETF2L configs: whether they are current, changes, settings and loading");
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "ETF2L configs", Menu_OnSelect, MENU_ENTRY_ORDER, 0, Menu_OnDisplay);
}

void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu entry", client);
}

void Menu_OnSelect(int client, const char[] id) {
	Panel_Show(client, true);
}

#include <etf2l-configs/panel>
#include <etf2l-configs/sync>
#include <etf2l-configs/deployment>
#include <etf2l-configs/state>
#include <etf2l-configs/updates>
#include <etf2l-configs/answers>
#include <etf2l-configs/load>
