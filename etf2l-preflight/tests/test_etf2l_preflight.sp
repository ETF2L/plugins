/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-preflight plugin, with the real etf2l plugin
 * (prefix, subcommand, ETF2L menu, log). They cover the gate (a failed
 * check blocks the team or the player, warn-only mode, checks turned off,
 * the log), each of the six checks with its reasons, and the checklist as
 * text and as a panel.
 *
 * smrunner has no game and cannot load DHooks: test.sh compiles the plugin
 * with it optional, and this plugin stands in for everything
 * the checks ask:
 * - etf2l-tournament-state: its library, ETF2LTournament.IsInMatch and the
 *   forward ETF2LTournament_OnReadyUp, which ReadyUp() calls as that plugin
 *   does for a ready-up the game would act on.
 * - etf2l-configs, etf2l-sourcetv and F2's afk plugin: their libraries and
 *   the natives the checks call, answered from globals. A test takes a
 *   library away with g_MissingLibrary, which a mock of LibraryExists reads.
 * - The client's ds_enable: QueryClientConVar is mocked, answers at once
 *   from g_DsEnable and counts its calls in g_DsEnableQueries.
 * - player_team and player_changeclass are fired by calling the callback
 *   the plugin hooked; mocks of Event.GetInt and Event.GetBool answer for
 *   the event being fired.
 * - DHooks' detours are recorded by name and their callbacks called by the
 *   tests, as the server would call the detoured functions. The test named
 *   "WithoutTheDetours" finds no function to detour.
 * - The CBaseClient the full update detour gets is a fake address that
 *   holds the client's slot and entity index: the mocks of
 *   GameData.GetOffset and LoadFromAddress read the two fields from it. The
 *   test named "WithoutTheOffsets" finds no offsets in the gamedata.
 * - SourceTV is a bot that a mock of IsClientSourceTV knows.
 * - A client that is connected but not in game yet runs the command of
 *   g_CommandBeforeInGame from OnClientConnected.
 * - A new map on which the clients stay calls the plugin's OnMapStart, as
 *   Runner.ChangeMap disconnects them.
 * What only a real server shows is left to a test server: that the engine
 * calls the detoured functions when a client starts to record, and at a
 * map load and a tournament restart.
 *
 * This file holds the stand-ins and the helpers the tests share. The tests
 * are in test_etf2l_preflight/, one file per topic.
 */

#include <sourcemod>
#include <smrunner>
#undef REQUIRE_EXTENSIONS
#include <dhooks>
#define REQUIRE_EXTENSIONS
#undef REQUIRE_PLUGIN
#include <etf2l-configs>
#define REQUIRE_PLUGIN
#include <etf2l-preflight/version>

#pragma semicolon 1
#pragma newdecls required

// A version for the plugins check to compare.
public Plugin myinfo = {
	name = "ETF2L Preflight tests",
	author = "ETF2L Contributors, davenonymous",
	description = "sm-runner tests of etf2l-preflight",
	version = "1.16.2",
	url = ""
};

#define TEAM_SPECTATOR 1
#define TEAM_RED 2
#define TEAM_BLU 3
#define MAX_FAKES 8
#define FAKE_NAME_LENGTH 64
#define OUTPUT_LENGTH 4096
#define MENU_LENGTH 1024
#define WHITELIST "cfg/etf2l_whitelist_6v6.txt"
#define PLUGIN_LIST "cfg/etf2l_plugins.txt"
#define DETOUR_FULL_UPDATE "etf2l-preflight::CBaseClient::OnRequestFullUpdate"
#define DETOUR_WHITELIST "etf2l-preflight::CEconItemSystem::ReloadWhitelist"
// The offsets of the fake CBaseClient's fields; below 256, see FakeBaseClient.
#define OFFSET_CLIENT_SLOT 12
#define OFFSET_ENTITY_INDEX 16
// The key of the first check in the panel, and of Refresh.
#define KEY_DEMO 1
#define KEY_AFK 3
#define KEY_REFRESH 7

// etf2l-tournament-state.
GlobalForward g_OnReadyUp;
bool g_InMatch;

// etf2l-configs.
bool g_HasSynced = true;
ETF2LConfigsSync g_SyncResult = ETF2LConfigsSync_Synced;
char g_LastConfig[64] = "etf2l_6v6_5cp.cfg";
bool g_ConfigFound = true;
int g_ConfigDifferences;

// The afk plugin and the clients.
bool g_Afk[MAXPLAYERS + 1];
char g_DsEnable[MAXPLAYERS + 1][8];
int g_DsEnableQueries[MAXPLAYERS + 1];
int g_SourceTV;

// A library the server lacks in this test.
char g_MissingLibrary[32];

// A command the next client to connect runs before it is in game.
char g_CommandBeforeInGame[32];

// The event callbacks the plugin hooked, by event name, and the userid and
// team of the event being fired.
StringMap g_EventCallbacks;
Handle g_EventPlugin;
int g_EventUserId;
int g_EventTeam;

// The detours by handle - 1, and their callbacks.
bool g_HasDetours = true;
char g_DetourNames[MAX_FAKES][FAKE_NAME_LENGTH];
int g_DetourCount;
Handle g_DetourPlugin[MAX_FAKES];
Function g_DetourPre[MAX_FAKES];
Function g_DetourPost[MAX_FAKES];

// Whether the gamedata has the offsets of the CBaseClient's fields.
bool g_HasOffsets = true;

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	RegPluginLibrary("etf2l-tournament-state");
	RegPluginLibrary("etf2l-configs");
	RegPluginLibrary("etf2l-sourcetv");
	RegPluginLibrary("afk");
	CreateNative("ETF2LTournament.IsInMatch", Native_IsInMatch);
	CreateNative("ETF2LConfigs_GetLastSync", Native_GetLastSync);
	CreateNative("ETF2LConfigs_CompareLastConfig", Native_CompareLastConfig);
	CreateNative("IsPlayerAFK", Native_IsPlayerAFK);
	CreateNative("DynamicDetour.FromConf", Native_DynamicDetour_FromConf);
	CreateNative("DynamicDetour.Enable", Native_DynamicDetour_Enable);
	CreateNative("Test_CellToFunction", Native_CellToFunction);
	g_OnReadyUp = new GlobalForward("ETF2LTournament_OnReadyUp", ET_Hook, Param_Cell, Param_Cell, Param_Cell);
	return APLRes_Success;
}

public void OnTestBoot(const char[] test) {
	g_EventCallbacks = new StringMap();
	g_HasDetours = StrContains(test, "WithoutTheDetours") == -1;
	g_HasOffsets = StrContains(test, "WithoutTheOffsets") == -1;
	Runner.MockNative("HookEvent", Mock_HookEvent);
	Runner.MockNative("Event.GetInt", Mock_EventGetInt);
	Runner.MockNative("Event.GetBool", Mock_EventGetBool);
	Runner.MockNative("QueryClientConVar", Mock_QueryClientConVar);
	Runner.MockNative("IsClientSourceTV", Mock_IsClientSourceTV);
	Runner.MockNative("LibraryExists", Mock_LibraryExists);
	Runner.MockNative("GameData.GetOffset", Mock_GameDataGetOffset);
	Runner.MockNative("LoadFromAddress", Mock_LoadFromAddress);
	Runner.HookNative("FileExists", Pre_FileExists);
	CreateConVar("mp_tournament_whitelist", WHITELIST);
}

// The server cfg of a server whose failed checks block the ready-up.
public void OnConfigsExecuted() {
	Runner.Command("sm_etf2l_preflight_enforce 1");
}

// A client that is connected but not in game yet runs a command, as
// SourceMod dispatches one: OnClientConnected comes before
// OnClientPutInServer.
public void OnClientConnected(int client) {
	if (g_CommandBeforeInGame[0] == '\0') {
		return;
	}
	Assert.False(IsClientInGame(client), "client %d is in game already", client);
	Runner.ClientCommand(client, "%s", g_CommandBeforeInGame);
	g_CommandBeforeInGame[0] = '\0';
}

// ---------------------------------------------------------------- natives

static any Native_IsInMatch(Handle plugin, int numParams) {
	return g_InMatch;
}

static any Native_GetLastSync(Handle plugin, int numParams) {
	if (!g_HasSynced) {
		return false;
	}
	SetNativeCellRef(1, g_SyncResult);
	SetNativeString(2, "0123456789abcdef0123456789abcdef01234567", GetNativeCell(3));
	return true;
}

static any Native_CompareLastConfig(Handle plugin, int numParams) {
	SetNativeString(1, g_LastConfig, GetNativeCell(2));
	if (g_LastConfig[0] == '\0' || !g_ConfigFound) {
		return false;
	}
	SetNativeCellRef(3, g_ConfigDifferences);
	return true;
}

static any Native_IsPlayerAFK(Handle plugin, int numParams) {
	return g_Afk[GetNativeCell(1)];
}

static any Native_DynamicDetour_FromConf(Handle plugin, int numParams) {
	if (!g_HasDetours) {
		return 0;
	}
	GetNativeString(2, g_DetourNames[g_DetourCount], FAKE_NAME_LENGTH);
	g_DetourPlugin[g_DetourCount] = plugin;
	g_DetourPre[g_DetourCount] = INVALID_FUNCTION;
	g_DetourPost[g_DetourCount] = INVALID_FUNCTION;
	g_DetourCount++;
	return g_DetourCount;
}

static any Native_DynamicDetour_Enable(Handle plugin, int numParams) {
	int detour = GetNativeCell(1) - 1;
	if (view_as<HookMode>(GetNativeCell(2)) == Hook_Pre) {
		g_DetourPre[detour] = GetNativeFunction(3);
	} else {
		g_DetourPost[detour] = GetNativeFunction(3);
	}
	return true;
}

// The function id a mock read as a cell, typed again: SourcePawn does not
// coerce a cell to a Function, but a native returns either as a cell.
native Function Test_CellToFunction(any functionId);

static any Native_CellToFunction(Handle plugin, int numParams) {
	return GetNativeCell(1);
}

// ------------------------------------------------------------------ mocks

static any Mock_HookEvent(RunnerCall call) {
	char name[64];
	call.GetArgString(1, name, sizeof(name));
	g_EventCallbacks.SetValue(name, call.Arg(2));
	g_EventPlugin = call.Caller;
	return 0;
}

// Event.GetInt(this, key): the plugin reads the userid and the team.
static any Mock_EventGetInt(RunnerCall call) {
	char key[32];
	call.GetArgString(2, key, sizeof(key));
	if (StrEqual(key, "team")) {
		return g_EventTeam;
	}
	return g_EventUserId;
}

// Event.GetBool(this, key): the plugin reads player_team's "disconnect", and
// the tests fire no disconnects.
static any Mock_EventGetBool(RunnerCall call) {
	return false;
}

// QueryClientConVar(client, cvarName, callback, value): the client answers
// at once with its ds_enable, or that it has no such cvar.
static any Mock_QueryClientConVar(RunnerCall call) {
	int client = call.Arg(1);
	char cvar[32];
	call.GetArgString(2, cvar, sizeof(cvar));
	bool known = g_DsEnable[client][0] != '\0';
	g_DsEnableQueries[client]++;
	Call_StartFunction(call.Caller, Test_CellToFunction(call.Arg(3)));
	Call_PushCell(1);
	Call_PushCell(client);
	Call_PushCell(known ? ConVarQuery_Okay : ConVarQuery_NotFound);
	Call_PushString(cvar);
	Call_PushString(g_DsEnable[client]);
	Call_PushCell(call.Arg(4));
	Call_Finish();
	return 1;
}

static any Mock_IsClientSourceTV(RunnerCall call) {
	return g_SourceTV != 0 && call.Arg(1) == g_SourceTV;
}

static any Mock_LibraryExists(RunnerCall call) {
	char name[32];
	call.GetArgString(1, name, sizeof(name));
	if (g_MissingLibrary[0] != '\0' && StrEqual(name, g_MissingLibrary)) {
		return false;
	}
	return call.CallOriginal();
}

// GameData.GetOffset(this, key): the offsets of the fake CBaseClient's
// fields; other keys are looked up in the gamedata.
static any Mock_GameDataGetOffset(RunnerCall call) {
	char key[64];
	call.GetArgString(2, key, sizeof(key));
	if (StrEqual(key, "CBaseClient::m_nClientSlot")) {
		return g_HasOffsets ? OFFSET_CLIENT_SLOT : -1;
	}
	if (StrEqual(key, "CBaseClient::m_nEntityIndex")) {
		return g_HasOffsets ? OFFSET_ENTITY_INDEX : -1;
	}
	return call.CallOriginal();
}

// LoadFromAddress(addr, size): a field of a fake CBaseClient.
static any Mock_LoadFromAddress(RunnerCall call) {
	int address = call.Arg(1);
	switch (address & 0xFF) {
		case OFFSET_CLIENT_SLOT: {
			return address >>> 16;
		}
		case OFFSET_ENTITY_INDEX: {
			return (address >>> 8) & 0xFF;
		}
	}
	Assert.Fail("LoadFromAddress(0x%x) reads no field of a fake CBaseClient", address);
	return 0;
}

// A look through the game's search paths finds what is in the game
// directory, where the tests write their files. The plugin looks through
// all of them (NULL_STRING), as the game does for the whitelist, and never
// through one alone.
static Action Pre_FileExists(RunnerCall call) {
	if (!call.Arg(2)) {
		return Plugin_Continue;
	}
	char path[PLATFORM_MAX_PATH];
	call.GetArgString(1, path, sizeof(path));
	char pathId[32];
	call.GetArgString(3, pathId, sizeof(pathId));
	Assert.StrEqual(pathId, "", "FileExists(\"%s\") looks through the search path %s alone", path, pathId);
	call.Result = FileExists(path);
	return Plugin_Handled;
}

// ---------------------------------------------------------------- helpers

static int DetourOf(const char[] name) {
	for (int i = 0; i < g_DetourCount; i++) {
		if (StrEqual(g_DetourNames[i], name)) {
			return i;
		}
	}
	Assert.Fail("the plugin does not detour %s", name);
	return 0;
}

// The address of a fake CBaseClient: its slot in the bits from 16 up, its
// entity index in bits 8 to 15, and the low byte free for the offsets.
static Address FakeBaseClient(int slot, int entityIndex) {
	return view_as<Address>(slot << 16 | entityIndex << 8);
}

/** The engine prepares a full update for a CBaseClient with this slot and entity index. */
void RequestFullUpdateOf(int slot, int entityIndex) {
	int detour = DetourOf(DETOUR_FULL_UPDATE);
	Call_StartFunction(g_DetourPlugin[detour], g_DetourPre[detour]);
	Call_PushCell(FakeBaseClient(slot, entityIndex));
	Call_Finish();
}

/** The engine prepares a full update for the game client. */
void RequestFullUpdate(int client) {
	RequestFullUpdateOf(client - 1, client);
}

/** The game reads the whitelist mp_tournament_whitelist names, as at a map load or a tournament restart. */
void ReloadWhitelist() {
	int detour = DetourOf(DETOUR_WHITELIST);
	Call_StartFunction(g_DetourPlugin[detour], g_DetourPost[detour]);
	Call_Finish();
}

static void FireHookedEvent(const char[] name, int client) {
	any callback;
	if (!g_EventCallbacks.GetValue(name, callback)) {
		Assert.Fail("the plugin does not hook %s", name);
	}
	g_EventUserId = GetClientUserId(client);
	Call_StartFunction(g_EventPlugin, Test_CellToFunction(callback));
	Call_PushCell(INVALID_HANDLE);
	Call_PushString(name);
	Call_PushCell(false);
	Call_Finish();
}

/** The player picks a class. */
void ChooseClass(int client) {
	FireHookedEvent("player_changeclass", client);
}

/** The player moves to the team. */
void JoinTeam(int client, int team) {
	g_EventTeam = team;
	FireHookedEvent("player_team", client);
	Runner.SetClientTeam(client, team);
}

/**
 * A new map starts and the clients stay, as on a game server. Runner.ChangeMap
 * disconnects every client, so the plugin's OnMapStart is called as the
 * engine would.
 */
void StartMapKeepingClients() {
	Handle preflight = FindPluginByFile("etf2l-preflight.smx");
	Call_StartFunction(preflight, GetFunctionByName(preflight, "OnMapStart"));
	Call_Finish();
}

/** A player on a team who has not picked a class yet. */
int ConnectPlayer(const char[] name, int team, const char[] dsEnable = "3") {
	int client = Runner.ConnectClient(name);
	Runner.SetClientTeam(client, team);
	strcopy(g_DsEnable[client], sizeof(g_DsEnable[]), dsEnable);
	return client;
}

/** A player on a team whose demo recording started with the class choice. */
int ConnectRecordingPlayer(const char[] name, int team) {
	int client = ConnectPlayer(name, team);
	ChooseClass(client);
	RequestFullUpdate(client);
	return client;
}

void WriteTextFile(const char[] path, const char[] content) {
	File file = OpenFile(path, "w");
	Assert.True(file != null, "cannot write %s", path);
	file.WriteString(content, false);
	delete file;
}

/** A server every check passes on: SourceTV, a loaded whitelist, a plugin list with a plugin that runs. */
void PrepareServer() {
	g_SourceTV = Runner.ConnectBot("SourceTV");
	Runner.Command("mp_tournament 1");
	CreateDirectory("cfg", 0o755);
	WriteTextFile(WHITELIST, "\"item_whitelist\"\n{\n}\n");
	WriteTextFile(PLUGIN_LIST, "etf2l.smx\n");
	ReloadWhitelist();
}

/** Asks the plugin, as etf2l-tournament-state does, whether the ready-up goes through. */
bool ReadyUp(int client, bool isPlayerReady = false) {
	Action result = Plugin_Continue;
	Call_StartForward(g_OnReadyUp);
	Call_PushCell(client);
	Call_PushCell(GetClientTeam(client));
	Call_PushCell(isPlayerReady);
	Call_Finish(result);
	return result < Plugin_Handled;
}

/** The checklist as the server console gets it. */
void Checklist(char[] output, int maxlength) {
	Runner.CommandOutput(output, maxlength, "sm_etf2l_preflight");
}

/** Whether the shared ETF2L log of today has a line containing text. */
bool SharedLogContains(const char[] text) {
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "logs/etf2l_%s.log", date);
	File file = OpenFile(path, "r");
	if (file == null) {
		return false;
	}
	char line[1024];
	bool found = false;
	while (!found && file.ReadLine(line, sizeof(line))) {
		found = StrContains(line, text) != -1;
	}
	delete file;
	return found;
}

/** The check's line is its name with a check mark and nothing after it. */
void AssertCheckPasses(const char[] name) {
	char output[OUTPUT_LENGTH];
	Checklist(output, sizeof(output));
	char line[128];
	FormatEx(line, sizeof(line), "\xE2\x9C\x93 %s\n", name);
	Assert.True(StrContains(output, line) != -1, "the checklist lacks a passed \"%s\":\n%s", name, output);
}

void AssertChecklistContains(const char[] text) {
	char output[OUTPUT_LENGTH];
	Checklist(output, sizeof(output));
	Assert.True(StrContains(output, text) != -1, "the checklist lacks \"%s\":\n%s", text, output);
}

// ------------------------------------------------------------------ tests

#include "test_etf2l_preflight/gate.inc"
#include "test_etf2l_preflight/demo.inc"
#include "test_etf2l_preflight/configs.inc"
#include "test_etf2l_preflight/afk-sourcetv.inc"
#include "test_etf2l_preflight/plugins.inc"
#include "test_etf2l_preflight/whitelist.inc"
#include "test_etf2l_preflight/checklist.inc"
