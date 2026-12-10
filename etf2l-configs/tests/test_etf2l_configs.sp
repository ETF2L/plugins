/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-configs plugin, with the real etf2l plugin
 * for the prefix, the subcommand and the menu. They cover syncs (the newest
 * release by its numbers, the default branch, no release, the interval, the
 * URL, failed opens retried less often and at map changes, failed fetches),
 * deployments (changed files only, dropped files deleted, repairs, the
 * custom config never touched, the map configs on and off, a backslash
 * name, a file that cannot be written, the state file), matches (nothing
 * written, the waiting sync after the end, a reset, the last player, the
 * next sync or map start, a match starting during a deployment), applying
 * (the last ETF2L config executed again, the map reloaded on an empty
 * server, nothing without a config), notices (first seen, online, at the
 * next login, once, the override, five in chat, repairs, updates without a
 * managed file), every answer of sm_etf2l_configs (status, changelog,
 * check, update, load) with its access, five lines in chat and all in the
 * console, and getopt's help and errors, the mode of a map, autoload, the
 * panel and its subpanels, the etf2l plugin's subcommand with its help, the
 * subcommand registered again after a reload of the etf2l plugin, its menu,
 * running without it, and the cvars.
 *
 * Not tested, as only a real game server shows it: that the game finds the
 * deployed files in tf/custom/etf2l/ (and does not when that directory was
 * missing at its start) and a match the game really starts and ends.
 *
 * smrunner cannot load the git extension (HTTPS only) or SDKTools, so the
 * plugin is compiled with both optional (test.sh) and this plugin provides
 * their natives:
 *
 * - The git natives the plugin calls run on a fake repository kept here: a
 *   linear history of commits, each a snapshot of the files of configs/,
 *   with tags and HEAD. A merge commit is left out of the log of configs/,
 *   as the extension says it does; that the extension really does is for
 *   its own tests. Every call is queued like the extension does and
 *   answered on a later frame, all calls queued before a frame in that
 *   frame; Settle() runs frames until nothing is queued. WriteFile and
 *   CompareFile really write and read the files below tf/, so the tests
 *   look at the disk. Failures (open, fetch, a file's write) and a match
 *   that starts after a number of writes are switched on per test.
 * - FindEntityByClassname answers from a list of fake entities, and
 *   GetEntProp is mocked for their control points' owners, for the mode of
 *   a map.
 * - etf2l-tournament-state is this plugin: it registers the library, answers
 *   ETF2LTournament.IsInMatch from g_InMatch and fires the forwards
 *   ETF2LTournament_OnEnd and ETF2LTournament_OnReset itself.
 *
 * The valve file system of smrunner has no custom/ search path: exec and
 * the settings check find configs in tf/cfg/ only (the tests write theirs
 * there). A hook of FileExists answers the plugin's question whether the
 * game finds its deployed files (the path ID "custom_mod") from
 * tf/custom/etf2l/cfg/, or with no for the tests named "GameDoesNotFind",
 * as on a server where tf/custom/etf2l/ did not exist at its start.
 *
 * Executed configs are seen with a command listener on exec, map reloads
 * with a hook of ForceChangeLevel that skips it, log lines in the shared
 * ETF2L log file. smrunner has no chat triggers: ChatCommand runs a command
 * with its replies going to chat, as SourceMod does for a "!" trigger.
 *
 * This file sets the tests up and holds their shared helpers; the fake
 * repository, the natives and the tests themselves, one file per topic, are
 * in test_etf2l_configs/.
 */

#include <sourcemod>
#include <smrunner>
#undef REQUIRE_EXTENSIONS
#include <git>
#define REQUIRE_EXTENSIONS
// Optional, as tests unload and reload the plugin.
#undef REQUIRE_PLUGIN
#include <etf2l-configs>
#define REQUIRE_PLUGIN

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_FILE      "etf2l-configs.smx"
#define PREFIX           "[ETF2L|Configs] "
#define DEST_DIR         "custom/etf2l/cfg"
#define STATE_FILE       "addons/sourcemod/data/etf2l-configs.cfg"
#define DEFAULT_URL      "https://github.com/ETF2L/gameserver-configs"
#define SHA_LENGTH       48
#define NAME_LENGTH      96
#define CONTENT_LENGTH   256
#define SUMMARY_LENGTH   128
#define SETTLE_FRAMES    500
#define CONSOLE_LENGTH   16384
#define MENU_LENGTH      1024
#define ADMIN_STEAM_ID   "STEAM_0:1:4242"
#define PLAYER_STEAM_ID  "STEAM_0:1:4343"
#define MANAGED_FILES    10
#define SYNC_INTERVAL    3600.0
#define CHAT_CHECK_CVARS 7
// A file name of 97 characters, too long for the plugin's lists of names.
#define LONG_NAME        "etf2l_a_config_whose_name_is_far_too_long_to_be_written_by_the_plugin_into_its_" \
                         ... "lists_of_names.cfg"

// Commit times, UTC.
#define TIME_SEP_20      1789905600 // 2026-09-20 12:00
#define TIME_SEP_27      1790510400 // 2026-09-27 12:00
#define TIME_OCT_02      1790942400 // 2026-10-02 12:00
#define TIME_OCT_04      1791115200 // 2026-10-04 12:00
#define TIME_OCT_30      1793361600 // 2026-10-30 12:00

// ------------------------------------------------------- fake repository

/** One commit: the files of configs/ as name -> content, and its parent's. */
enum struct Commit {
	char sha[SHA_LENGTH];
	int time;
	char summary[SUMMARY_LENGTH];
	StringMap files;
	bool changesConfigs; /**< whether configs/ differs from the parent's */
	bool isMerge;        /**< a merge of a branch whose commit before it brought its change of configs/ */
}

enum struct Ref {
	char name[64];
	int commit;
	bool isTag;
}

enum struct TreeEntry {
	char path[PLATFORM_MAX_PATH];
	GitEntryType type;
}

enum JobKind {
	Job_Open = 0,
	Job_Fetch,
	Job_Resolve,
	Job_ListRefs,
	Job_Log,
	Job_ListTree,
	Job_WriteFile,
	Job_CompareFile
}

ArrayList g_Commits;    // Commit
ArrayList g_Refs;       // Ref
int g_Head;             // the commit of HEAD, the default branch
ArrayList g_Jobs;       // DataPack per queued call
StringMap g_RepoObject; // what the plugin's GitRepo handles are clones of
bool g_WithSubdir;      // configs/ also lists a directory

// Switches of a test.
bool g_OpenFails;
bool g_FetchFails;
bool g_LogFails;              // every Log fails
bool g_LogEmpty;              // every Log finds no commit
StringMap g_FailingWrites;    // names whose WriteFile fails
int g_MatchStartsAfterWrites; // > 0: the match starts after this many WriteFile calls

// What the plugin asked for.
int g_OpenCount;
int g_FetchCount;
int g_WriteCount;
char g_OpenedUrl[256];

// --------------------------------------------------------------- the rest

bool g_InMatch;
GlobalForward g_OnEnd;
GlobalForward g_OnReset;

ArrayList g_Execs;    // the arguments of every exec, in order
ArrayList g_Entities; // the classnames of the fake entities; the index + 1 is the entity
ArrayList g_CpOwners; // the default owner of each fake entity, for team_control_point
int g_ReloadCount;
bool g_Unmounted; // the game does not find the deployed files in its custom search path
int g_NotInGame;  // the client IsClientInGame denies to the plugins, as during its reconnect at a map change
char g_ReloadedMap[PLATFORM_MAX_PATH];

// What ETF2LConfigs_OnSyncDone told: how often, and the last result and revision.
int g_SyncDoneCount;
ETF2LConfigsSync g_SyncDoneResult;
char g_SyncDoneRevision[SHA_LENGTH];

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	RegPluginLibrary("etf2l-tournament-state");
	CreateNative("ETF2LTournament.IsInMatch", Native_IsInMatch);

	CreateNative("GitRepo.Open", Native_Open);
	CreateNative("GitRepo.Fetch", Native_Fetch);
	CreateNative("GitRepo.Resolve", Native_Resolve);
	CreateNative("GitRepo.ListRefs", Native_ListRefs);
	CreateNative("GitRepo.Log", Native_Log);
	CreateNative("GitRepo.ListTree", Native_ListTree);
	CreateNative("GitRepo.WriteFile", Native_WriteFile);
	CreateNative("GitRepo.CompareFile", Native_CompareFile);
	CreateNative("GitRefList.Length.get", Native_ListLength);
	CreateNative("GitRefList.GetName", Native_RefGetName);
	CreateNative("GitRefList.GetSha", Native_RefGetSha);
	CreateNative("GitRefList.IsTag", Native_RefIsTag);
	CreateNative("GitCommitList.Length.get", Native_ListLength);
	CreateNative("GitCommitList.GetSha", Native_CommitGetSha);
	CreateNative("GitCommitList.GetTime", Native_CommitGetTime);
	CreateNative("GitCommitList.GetSummary", Native_CommitGetSummary);
	CreateNative("GitTree.Length.get", Native_ListLength);
	CreateNative("GitTree.GetPath", Native_TreeGetPath);
	CreateNative("GitTree.GetType", Native_TreeGetType);
	CreateNative("GitChanges.Length.get", Native_ListLength);

	CreateNative("FindEntityByClassname", Native_FindEntityByClassname);

	g_OnEnd = new GlobalForward("ETF2LTournament_OnEnd", ET_Ignore, Param_Cell);
	g_OnReset = new GlobalForward("ETF2LTournament_OnReset", ET_Ignore);
	return APLRes_Success;
}

public void OnTestBoot(const char[] test) {
	g_Commits = new ArrayList(sizeof(Commit));
	g_Refs = new ArrayList(sizeof(Ref));
	g_Jobs = new ArrayList();
	g_RepoObject = new StringMap();
	g_FailingWrites = new StringMap();
	g_Execs = new ArrayList(ByteCountToCells(NAME_LENGTH));
	g_Entities = new ArrayList(ByteCountToCells(64));
	g_CpOwners = new ArrayList();

	BuildHistory();
	BootTest(test);

	Runner.HookNative("ForceChangeLevel", Pre_ForceChangeLevel);
	Runner.HookNative("FileExists", Pre_FileExists);
}

public void OnPluginStart() {
	AddCommandListener(OnExec, "exec");
	CreateConVar("etf2ltest_secret_key", "hunter2", "a secret of the settings check");
	CreateConVar("etf2ltest_bounded", "10", "a cvar with bounds for the settings check", _, true, 0.0, true,
	             10.0);
	CreateConVar("etf2ltest_protected", "server-value", "a protected cvar for the settings check", FCVAR_PROTECTED);
	for (int i = 1; i <= CHAT_CHECK_CVARS; i++) {
		char name[32];
		FormatEx(name, sizeof(name), "etf2ltest_chat_%d", i);
		CreateConVar(name, "0", "a cvar for the settings check in chat");
	}
}

// ------------------------------------------------------------ observation

public void ETF2LConfigs_OnSyncDone(ETF2LConfigsSync result, const char[] revision) {
	g_SyncDoneCount++;
	g_SyncDoneResult = result;
	strcopy(g_SyncDoneRevision, sizeof(g_SyncDoneRevision), revision);
}

Action OnExec(int client, const char[] command, int argc) {
	char config[NAME_LENGTH];
	GetCmdArg(1, config, sizeof(config));
	g_Execs.PushString(config);
	return Plugin_Continue;
}

Action Pre_ForceChangeLevel(RunnerCall call) {
	g_ReloadCount++;
	call.GetArgString(1, g_ReloadedMap, sizeof(g_ReloadedMap));
	return Plugin_Handled;
}

/** Answers a look into the custom search path from tf/custom/etf2l/, the plugin's directory. */
Action Pre_FileExists(RunnerCall call) {
	char pathId[32];
	call.GetArgString(3, pathId, sizeof(pathId));
	if (!call.Arg(2) || !StrEqual(pathId, "custom_mod")) {
		return Plugin_Continue;
	}
	char path[PLATFORM_MAX_PATH];
	call.GetArgString(1, path, sizeof(path));
	char deployed[PLATFORM_MAX_PATH];
	FormatEx(deployed, sizeof(deployed), "%s/%s", DEST_DIR, path[4]);
	call.Result = !g_Unmounted && strncmp(path, "cfg/", 4) == 0 && FileExists(deployed);
	return Plugin_Handled;
}

/** How many ETF2L configs were executed, of any name. */
int Etf2lExecCount() {
	int count = 0;
	for (int i = 0; i < g_Execs.Length; i++) {
		char name[NAME_LENGTH];
		g_Execs.GetString(i, name, sizeof(name));
		count += strncmp(name, "etf2l", 5) == 0 ? 1 : 0;
	}
	return count;
}

/** How often a config was executed, as exec names it. */
int ExecCount(const char[] config) {
	int count = 0;
	for (int i = 0; i < g_Execs.Length; i++) {
		char name[NAME_LENGTH];
		g_Execs.GetString(i, name, sizeof(name));
		count += StrEqual(name, config) ? 1 : 0;
	}
	return count;
}

bool ReadTextFile(const char[] path, char[] content, int maxlength) {
	content[0] = '\0';
	File file = OpenFile(path, "r");
	if (file == null) {
		return false;
	}
	int size = FileSize(path);
	if (size > 0) {
		file.ReadString(content, maxlength, size < maxlength ? size : maxlength - 1);
	}
	delete file;
	return true;
}

void WriteTextFile(const char[] path, const char[] content) {
	char directory[PLATFORM_MAX_PATH];
	strcopy(directory, sizeof(directory), path);
	for (int i = 1; directory[i] != '\0'; i++) {
		if (directory[i] != '/') {
			continue;
		}
		directory[i] = '\0';
		CreateDirectory(directory, 0o755);
		directory[i] = '/';
	}
	File file = OpenFile(path, "w");
	file.WriteString(content, false);
	delete file;
}

bool DeployedHas(const char[] name, const char[] content = "") {
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "%s/%s", DEST_DIR, name);
	char onDisk[CONTENT_LENGTH];
	if (!ReadTextFile(path, onDisk, sizeof(onDisk))) {
		return false;
	}
	return content[0] == '\0' || StrEqual(onDisk, content);
}

void ChangeDeployed(const char[] name, const char[] content) {
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "%s/%s", DEST_DIR, name);
	WriteTextFile(path, content);
}

/** The shared ETF2L log of today, null when nothing was logged yet. */
File OpenTodaysLog() {
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "addons/sourcemod/logs/etf2l_%s.log", date);
	return OpenFile(path, "r");
}

/** How many lines of the shared ETF2L log of today contain text. */
int LogCount(const char[] text) {
	File file = OpenTodaysLog();
	if (file == null) {
		return 0;
	}
	int count = 0;
	char line[1024];
	while (file.ReadLine(line, sizeof(line))) {
		count += StrContains(line, text) != -1 ? 1 : 0;
	}
	delete file;
	return count;
}

bool LogHas(const char[] text) {
	return LogCount(text) > 0;
}

/** The number of the first line of the shared ETF2L log of today that contains text, from 0; -1 when none does. */
int LogLineOf(const char[] text) {
	File file = OpenTodaysLog();
	if (file == null) {
		return -1;
	}
	char line[1024];
	for (int number = 0; file.ReadLine(line, sizeof(line)); number++) {
		if (StrContains(line, text) != -1) {
			delete file;
			return number;
		}
	}
	delete file;
	return -1;
}

/** How many messages of a kind a client received that contain text. */
int CountReceived(int client, RunnerMessage kind, const char[] text) {
	int count = 0;
	char message[CONTENT_LENGTH];
	for (int i = 0; i < Runner.ClientMessageCount(client); i++) {
		RunnerMessage received = Runner.GetClientMessage(client, i, message, sizeof(message));
		count += received == kind && StrContains(message, text) != -1 ? 1 : 0;
	}
	return count;
}

/** The plugin's config file, written before it loads; AutoExecConfig executes it. */
void WritePluginConfig(const char[] content) {
	CreateDirectory("cfg/sourcemod", 0o755);
	WriteTextFile("cfg/sourcemod/etf2l-configs.cfg", content);
}

void WriteGameConfig(const char[] name, const char[] content) {
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "cfg/%s", name);
	WriteTextFile(path, content);
}

// --------------------------------------------------------- per test setup

/** What a test needs before the plugin starts: its config, the repository, the switches. */
void BootTest(const char[] test) {
	BootPluginConfig(test);
	BootRepository(test);
	BootSwitches(test);
}

/** The plugin's config of a test. */
void BootPluginConfig(const char[] test) {
	if (StrEqual(test, "Test_DefaultBranchIsFollowedWithReleaseOnlyOff")) {
		WritePluginConfig("sm_etf2l_configs_release_only 0\n");
	} else if (StrContains(test, "MapConfigsOn") != -1) {
		WritePluginConfig("sm_etf2l_configs_maps 1\n");
	} else if (StrEqual(test, "Test_UrlCvarNamesTheRepository")) {
		WritePluginConfig("sm_etf2l_configs_url \"https://git.example.org/etf2l/configs\"\n");
	} else if (StrContains(test, "Autoload6v6") != -1) {
		WritePluginConfig("sm_etf2l_configs_autoload 6v6\n");
	} else if (StrContains(test, "Autoload9v9") != -1) {
		WritePluginConfig("sm_etf2l_configs_autoload 9v9\n");
	} else if (StrEqual(test, "Test_AutoloadOfAnotherValueIsWarnedOnceAndLoadsNothing")) {
		WritePluginConfig("sm_etf2l_configs_autoload 7v7\n");
	}
}

/** The changes of a test to the history every test starts from. */
void BootRepository(const char[] test) {
	if (StrEqual(test, "Test_NewestReleaseHasTheHighestNumbers")) {
		Tag("1.0.10", 2);
		Tag("1.0.2", 4);
	} else if (StrContains(test, "WithoutARelease") != -1) {
		g_Refs.Clear();
		Tag("v1.0.9", 1);
		Tag("1.0.9-rc1", 1);
		Tag("1..9", 1);
		Tag("1.2.3.4.5.6.7.8.9", 1);
		Tag("1.0.1234567890", 1);
	} else if (StrEqual(test, "Test_FirstRunWritesOnlyEtf2lsOwnFiles")) {
		Commit first;
		g_Commits.GetArray(0, first);
		first.files.SetString("etf2l.txt", "// not etf2l.cfg\n");
		first.files.SetString("etf2lx.cfg", "// no etf2l_ name\n");
	} else if (StrEqual(test, "Test_FileWithABackslashIsNeverWritten")) {
		Commit first;
		g_Commits.GetArray(0, first);
		first.files.SetString("etf2l_bad\\name.cfg", "// a backslash\n");
	} else if (StrEqual(test, "Test_FileWithALongNameIsNeverWrittenAndTheOthersAre")) {
		Commit first;
		g_Commits.GetArray(0, first);
		first.files.SetString(LONG_NAME, "// too long\n");
	} else if (StrEqual(test, "Test_MapConfigsOnLeaveOutTheGamesConfigsAndOtherFiles")) {
		Commit first;
		g_Commits.GetArray(0, first);
		first.files.SetString("server.cfg", "hostname \"the repository's\"\n");
		first.files.SetString("config_default.cfg", "// the game's\n");
		first.files.SetString("cp_badlands_notes.txt", "// notes\n");
	} else if (StrEqual(test, "Test_DirectoriesOfConfigsAreNotManaged")) {
		g_WithSubdir = true;
	}
}

/** The failures and matches a test switches on. */
void BootSwitches(const char[] test) {
	if (StrContains(test, "CannotBeOpened") != -1 || StrEqual(test, "Test_StatusWithoutRepository")
	    || StrEqual(test, "Test_UpdateWithoutRepository")) {
		g_OpenFails = true;
	} else if (StrContains(test, "FailedFetch") != -1) {
		g_FetchFails = true;
	} else if (StrContains(test, "CannotBeWritten") != -1) {
		g_FailingWrites.SetValue("etf2l_6v6.cfg", true);
	} else if (StrContains(test, "GameDoesNotFind") != -1) {
		g_Unmounted = true;
	} else if (StrContains(test, "InAMatchAtTheStart") != -1) {
		g_InMatch = true;
	} else if (StrEqual(test, "Test_MatchStartingDuringADeploymentStopsItBeforeTheNextFile")) {
		g_MatchStartsAfterWrites = 3;
	} else if (StrContains(test, "OwnersCustomConfig") != -1) {
		ChangeDeployed("etf2l_custom.cfg", "// the owner's\n");
	}
}

// ---------------------------------------------------------------- helpers

/** ETF2L releases 1.0.10 at HEAD (commit 5): commits 2, 4 and 5 changed configs/, 4 dropped etf2l_old.cfg. */
void ReleaseUpdate() {
	Tag("1.0.10", g_Head);
}

/** Runs the sync of the timer and lets it finish. */
void SyncNow() {
	Runner.Seconds(SYNC_INTERVAL);
	Settle();
}

void EndMatch() {
	g_InMatch = false;
	Call_StartForward(g_OnEnd);
	Call_PushCell(false);
	Call_Finish();
	Runner.Seconds(1.1);
	Settle();
}

/** Connects a client that SourceMod's admin check finds as an admin with flags. */
int ConnectAdmin(const char[] name, const char[] steamId, int flags) {
	AdminId admin = CreateAdmin(name);
	admin.BindIdentity(AUTHMETHOD_STEAM, steamId);
	for (int bit = 0; bit < view_as<int>(AdminFlags_TOTAL); bit++) {
		if ((flags & (1 << bit)) != 0) {
			admin.SetFlag(view_as<AdminFlag>(bit), true);
		}
	}
	return Runner.ConnectClient(name, steamId);
}

/** A client with the config flag, given after its connect. */
int ConnectConfigAdmin(const char[] name) {
	int client = Runner.ConnectClient(name);
	SetUserFlagBits(client, ADMFLAG_CONFIG);
	return client;
}

/**
 * Settles with the client connected but not in game for the plugins, as a
 * client is while it reconnects during a map change.
 */
void LeaveGameUntilSettled(int client) {
	g_NotInGame = client;
	Runner.MockNative("IsClientInGame", Mock_IsClientInGame);
	Settle();
	g_NotInGame = 0;
}

any Mock_IsClientInGame(RunnerCall call) {
	int client = call.Arg(1);
	return client != g_NotInGame && IsClientInGame(client);
}

void Command(int client, const char[] command) {
	Runner.ClientCommand(client, "%s", command);
	Settle();
}

/** A command as a chat trigger runs it: with the replies going to chat. */
void ChatCommand(int client, const char[] command) {
	ReplySource previous = SetCmdReplySource(SM_REPLY_TO_CHAT);
	Runner.ClientCommand(client, "%s", command);
	SetCmdReplySource(previous);
	Settle();
}

bool HasMenu(int client, const char[] text) {
	char menu[MENU_LENGTH];
	Runner.GetClientMenu(client, menu, sizeof(menu));
	return StrContains(menu, text) != -1;
}

/** The configs of the settings check, in tf/cfg/ where exec and the check find them. */
void WriteCheckConfigs() {
	WriteGameConfig("etf2l_testcheck.cfg",
	                "// the test's config\n"
	                ... "mp_timelimit 30; mp_winlimit \"5\" // a comment\n"
	                ... "exec etf2l_testinner\n"
	                ... "sm_cvar etf2ltest_bounded 15\n"
	                ... "etf2ltest_secret_key \"letmein\"\n"
	                ... "sm_improvedtimers_chat 1\n"
	                ... "echo hello\n"
	                ... "exec server_extra\n"
	                ... "exec etf2l_missing\n"
	                ... "exec etf2l_custom\n");
	WriteGameConfig("etf2l_testinner.cfg", "mp_timelimit 20\nmp_maxrounds 10.0\n");
	WriteGameConfig("server_extra.cfg", "mp_timelimit 99\n");
	WriteGameConfig("etf2l_custom.cfg", "mp_timelimit 98\n");
	Runner.Command("mp_timelimit 20; mp_winlimit 3; mp_maxrounds 10; etf2ltest_bounded 10");
}

#include "test_etf2l_configs/repository.inc"
#include "test_etf2l_configs/natives.inc"
#include "test_etf2l_configs/api.inc"
#include "test_etf2l_configs/deploy.inc"
#include "test_etf2l_configs/matches.inc"
#include "test_etf2l_configs/notices.inc"
#include "test_etf2l_configs/answers.inc"
#include "test_etf2l_configs/commands.inc"
#include "test_etf2l_configs/modes.inc"
#include "test_etf2l_configs/panel.inc"
#include "test_etf2l_configs/etf2l.inc"
