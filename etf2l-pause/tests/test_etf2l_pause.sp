/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-pause plugin, with the real etf2l plugin
 * (prefix, ETF2L menu) and SourceMod's antiflood (sm_flood_time) and
 * basevotes (a vote the pause panel waits for) plugins.
 * They cover the pause commands with sv_pausable 0 and 1, the countdown and
 * its cancel, the freeze, the pause chat and the paused join as far as their
 * detours decide, the match rules (limits by number and length, the teams'
 * budgets through a switch of sides, a new map and the reset, the extra
 * pause, the agreement vote, the ready vote, referees, spectators), the
 * automatic pause with its cooldown and opt-out cookie, the pause panel as a
 * client sees it with its keys, the ETF2L menu entry and the cvars.
 *
 * smrunner has no game and cannot load SDKTools, DHooks or clientprefs:
 * test.sh compiles the plugin with them optional, and this plugin provides
 * their natives as fakes:
 * - The engine's pause state is g_Paused: the SDKCalls IsPaused and
 *   SetPausedForced read and set it (counted) and SV_ForceSend is counted.
 *   A CGameClient's address is its client index: GameData.GetOffset and
 *   LoadFromAddress are mocked so that its slot is read back from that.
 * - The game rules a live match is told from are globals; the team names
 *   are TF2's until a test renames a team in g_TeamNames.
 * - DHooks' detours are recorded by name and their callbacks are called by
 *   the tests, as the engine would call the detoured functions; a param and
 *   the return value are globals.
 * - clientprefs' cookies are per client slot; a test caches them by calling
 *   the plugin's OnClientCookiesCached.
 * - The engine's own pause, setpause and unpause commands exist as server
 *   commands of this plugin, so that the server console runs them.
 * What only the real game shows is left to the end-to-end test of the test
 * server: that the engine really pauses, stays paused through the countdown
 * and unpauses after it in real time, that cloak and ubercharge really stand
 * still, that chat really arrives, that a real player joins the paused game,
 * and that a real disconnect and timeout pause a live match.
 *
 * This file holds the fakes and the helpers the tests share. The tests are
 * in test_etf2l_pause/, one file per module of the plugin.
 */

#include <sourcemod>
#include <smrunner>
#undef REQUIRE_EXTENSIONS
#include <dhooks>
#define REQUIRE_EXTENSIONS

#pragma semicolon 1
#pragma newdecls required

#define PLUGIN_FILE "etf2l-pause.smx"
#define TEAM_SPECTATOR 1
#define TEAM_RED 2
#define TEAM_BLU 3
#define ROUND_RUNNING 4
#define ROUND_GAME_OVER 8
#define MAX_FAKES 16
#define FAKE_NAME_LENGTH 64
#define MENU_LENGTH 1024
#define TEAM_NAME_LENGTH 32
// The key of the pause panel's items, and 0 as SelectMenu presses it.
#define KEY_ACTION 6
#define KEY_RESET 7
#define KEY_OPT_OUT 8
#define KEY_ZERO 10
#define BIT_ACTION (1 << 5)
#define BIT_ZERO (1 << 9)

#define DETOUR_USERCMDS "etf2l-pause::CBasePlayer::ProcessUsercmds"
#define DETOUR_SIMULATE "etf2l-pause::CBasePlayer::PhysicsSimulate"
#define DETOUR_TALK "etf2l-pause::CBasePlayer::CanPlayerTalk"
#define DETOUR_SEND "etf2l-pause::CGameClient::ShouldSendMessages"
// The position of "paused" among the arguments of ProcessUsercmds.
#define PARAM_PAUSED 5
// The offset of CBaseClient's slot the GameData.GetOffset mock gives.
#define FAKE_SLOT_OFFSET 0x100

// The SDKCalls the plugin prepared, by handle - 1.
char g_CallNames[MAX_FAKES][FAKE_NAME_LENGTH];
int g_CallCount;
char g_PendingCall[FAKE_NAME_LENGTH];

// The engine.
bool g_Paused;
int g_SetPausedCalls;
int g_ForceSendCalls;

// The game rules.
bool g_AwaitingReady;
bool g_WaitingForPlayers;
int g_RoundState = ROUND_RUNNING;
bool g_TeamsSwitched;
char g_TeamNames[][TEAM_NAME_LENGTH] = {"Unassigned", "Spectator", "Red", "Blue"};

// The detours by handle - 1, and their callbacks.
char g_DetourNames[MAX_FAKES][FAKE_NAME_LENGTH];
int g_DetourCount;
Handle g_DetourPlugin[MAX_FAKES];
Function g_DetourPre[MAX_FAKES];
Function g_DetourPost[MAX_FAKES];
bool g_ParamPaused;
any g_ReturnValue;

// The cookies, and who is timing out.
bool g_CookiesCached[MAXPLAYERS + 1];
char g_Cookie[MAXPLAYERS + 1][8];
int g_CookieSets[MAXPLAYERS + 1];
bool g_TimingOut[MAXPLAYERS + 1];

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	CreateNative("StartPrepSDKCall", Native_Nothing);
	CreateNative("PrepSDKCall_SetFromConf", Native_PrepSDKCall_SetFromConf);
	CreateNative("PrepSDKCall_SetReturnInfo", Native_Nothing);
	CreateNative("PrepSDKCall_AddParameter", Native_Nothing);
	CreateNative("EndPrepSDKCall", Native_EndPrepSDKCall);
	CreateNative("SDKCall", Native_SDKCall);
	CreateNative("GameRules_GetProp", Native_GameRules_GetProp);
	CreateNative("GetTeamName", Native_GetTeamName);
	CreateNative("DynamicDetour.FromConf", Native_DynamicDetour_FromConf);
	CreateNative("DynamicDetour.Enable", Native_DynamicDetour_Enable);
	CreateNative("DHookParam.Get", Native_DHookParam_Get);
	CreateNative("DHookReturn.Value.get", Native_DHookReturn_GetValue);
	CreateNative("DHookReturn.Value.set", Native_DHookReturn_SetValue);
	CreateNative("Cookie.Cookie", Native_Cookie);
	CreateNative("Cookie.Get", Native_Cookie_Get);
	CreateNative("Cookie.Set", Native_Cookie_Set);
	CreateNative("AreClientCookiesCached", Native_AreClientCookiesCached);
	return APLRes_Success;
}

public void OnPluginStart() {
	RegServerCmd("pause", Command_Engine);
	RegServerCmd("setpause", Command_Engine);
	RegServerCmd("unpause", Command_Engine);
}

// The engine's memory, before the plugin starts.
public void OnTestBoot(const char[] test) {
	Runner.MockNative("GameData.GetOffset", Mock_GameDataGetOffset);
	Runner.MockNative("LoadFromAddress", Mock_LoadFromAddress);
}

// The server cfg of a server the plugin is for, with the automatic pause on.
public void OnConfigsExecuted() {
	Runner.Command("sv_pausable 1");
	Runner.Command("sm_etf2l_pause_auto 1");
}

public void OnClientConnected(int client) {
	g_CookiesCached[client] = false;
	g_Cookie[client][0] = '\0';
	g_CookieSets[client] = 0;
	g_TimingOut[client] = false;
}

static Action Command_Engine(int args) {
	return Plugin_Continue;
}

// ---------------------------------------------------------------- natives

static any Native_Nothing(Handle plugin, int numParams) {
	return 0;
}

static any Native_PrepSDKCall_SetFromConf(Handle plugin, int numParams) {
	GetNativeString(3, g_PendingCall, sizeof(g_PendingCall));
	return true;
}

static any Native_EndPrepSDKCall(Handle plugin, int numParams) {
	strcopy(g_CallNames[g_CallCount], FAKE_NAME_LENGTH, g_PendingCall);
	g_CallCount++;
	return g_CallCount;
}

static any Native_SDKCall(Handle plugin, int numParams) {
	char name[FAKE_NAME_LENGTH];
	strcopy(name, sizeof(name), g_CallNames[GetNativeCell(1) - 1]);
	if (StrEqual(name, "CVEngineServer::IsPaused")) {
		return g_Paused;
	}
	if (StrEqual(name, "CVEngineServer::SetPausedForced")) {
		g_Paused = GetNativeCellRef(2);
		g_SetPausedCalls++;
		return 0;
	}
	if (StrEqual(name, "SV_ForceSend")) {
		g_ForceSendCalls++;
		return 0;
	}
	return ThrowNativeError(SP_ERROR_NATIVE, "no stand-in for the call %s", name);
}

static any Mock_GameDataGetOffset(RunnerCall call) {
	char name[FAKE_NAME_LENGTH];
	call.GetArgString(2, name, sizeof(name));
	if (StrEqual(name, "CBaseClient::m_nClientSlot")) {
		return FAKE_SLOT_OFFSET;
	}
	return ThrowNativeError(SP_ERROR_NATIVE, "no stand-in for the offset %s", name);
}

// The slot of the CGameClient whose address is a client index.
static any Mock_LoadFromAddress(RunnerCall call) {
	int client = call.Arg(1) - FAKE_SLOT_OFFSET;
	return client - 1;
}

static any Native_GameRules_GetProp(Handle plugin, int numParams) {
	char prop[64];
	GetNativeString(1, prop, sizeof(prop));
	if (StrEqual(prop, "m_bAwaitingReadyRestart")) {
		return g_AwaitingReady;
	}
	if (StrEqual(prop, "m_bInWaitingForPlayers")) {
		return g_WaitingForPlayers;
	}
	if (StrEqual(prop, "m_iRoundState")) {
		return g_RoundState;
	}
	if (StrEqual(prop, "m_bTeamsSwitched")) {
		return g_TeamsSwitched;
	}
	return ThrowNativeError(SP_ERROR_NATIVE, "no stand-in for the game rules prop %s", prop);
}

static any Native_GetTeamName(Handle plugin, int numParams) {
	SetNativeString(2, g_TeamNames[GetNativeCell(1)], GetNativeCell(3));
	return 0;
}

static any Native_DynamicDetour_FromConf(Handle plugin, int numParams) {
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

static any Native_DHookParam_Get(Handle plugin, int numParams) {
	int num = GetNativeCell(2);
	if (num != PARAM_PAUSED) {
		return ThrowNativeError(SP_ERROR_NATIVE, "no stand-in for param %d", num);
	}
	return g_ParamPaused;
}

static any Native_DHookReturn_GetValue(Handle plugin, int numParams) {
	return g_ReturnValue;
}

static any Native_DHookReturn_SetValue(Handle plugin, int numParams) {
	g_ReturnValue = GetNativeCell(2);
	return 0;
}

static any Native_Cookie(Handle plugin, int numParams) {
	return 1;
}

static any Native_Cookie_Get(Handle plugin, int numParams) {
	SetNativeString(3, g_Cookie[GetNativeCell(2)], GetNativeCell(4));
	return 0;
}

static any Native_Cookie_Set(Handle plugin, int numParams) {
	int client = GetNativeCell(2);
	GetNativeString(3, g_Cookie[client], sizeof(g_Cookie[]));
	g_CookieSets[client]++;
	return 0;
}

static any Native_AreClientCookiesCached(Handle plugin, int numParams) {
	return g_CookiesCached[GetNativeCell(1)];
}

any Mock_IsClientTimingOut(RunnerCall call) {
	return g_TimingOut[call.Arg(1)];
}

// ---------------------------------------------------------------- helpers

int Player(const char[] name, int team) {
	int client = Runner.ConnectClient(name);
	Runner.SetClientTeam(client, team);
	return client;
}

// An admin with the generic flag, on a team or not.
int Admin(const char[] name, int team) {
	int client = Player(name, team);
	SetUserFlagBits(client, ADMFLAG_GENERIC);
	return client;
}

void StartMatch() {
	Runner.Command("mp_tournament 1");
}

// A live match with the ready vote.
void ReadyVoteMatch() {
	Runner.Command("sm_etf2l_pause_ready 1");
	StartMatch();
}

void Received(int client, const char[] text) {
	Assert.ClientReceived(client, RunnerMessage_Chat, text);
}

void NotReceived(int client, const char[] text) {
	Assert.False(Runner.ClientReceived(client, RunnerMessage_Chat, text), "%N received \"%s\"", client, text);
}

bool HasMenu(int client) {
	char menu[MENU_LENGTH];
	return Runner.GetClientMenu(client, menu, sizeof(menu));
}

void MenuLacks(int client, const char[] text) {
	char menu[MENU_LENGTH];
	Runner.GetClientMenu(client, menu, sizeof(menu));
	Assert.True(StrContains(menu, text) == -1, "the menu shows \"%s\":\n%s", text, menu);
}

// Pauses through a player's command and runs the frame after it.
void PauseBy(int client) {
	Runner.ClientCommand(client, "pause");
	Runner.Frames(1);
}

// Unpauses from the console at once, with a zero countdown, for tests about
// what happens around a pause.
void UnpauseNow() {
	Runner.Command("sm_etf2l_pause_countdown 0");
	Runner.Command("unpause");
	Runner.Frames(1);
}

int DetourOf(const char[] name) {
	for (int detour = 0; detour < g_DetourCount; detour++) {
		if (StrEqual(g_DetourNames[detour], name)) {
			return detour;
		}
	}
	Assert.Fail("no detour %s", name);
	return -1;
}

// Calls a detour's callback as the engine calls the detoured function: on
// "this" (an entity or an address), with a handle of params or the return
// value when it has one.
MRESReturn CallDetour(const char[] name, HookMode mode, any self, bool withHandle) {
	int detour = DetourOf(name);
	Function callback = mode == Hook_Pre ? g_DetourPre[detour] : g_DetourPost[detour];
	Assert.True(callback != INVALID_FUNCTION, "%s has no callback", name);
	Call_StartFunction(g_DetourPlugin[detour], callback);
	Call_PushCell(self);
	if (withHandle) {
		Call_PushCell(1);
	}
	MRESReturn result;
	Call_Finish(result);
	return result;
}

MRESReturn ProcessUsercmds(int client, bool paused) {
	g_ParamPaused = paused;
	return CallDetour(DETOUR_USERCMDS, Hook_Pre, client, true);
}

MRESReturn CanPlayerTalk(int client) {
	g_ReturnValue = true;
	return CallDetour(DETOUR_TALK, Hook_Pre, client, true);
}

void LoadCookies(int client, const char[] optOut) {
	g_CookiesCached[client] = true;
	strcopy(g_Cookie[client], sizeof(g_Cookie[]), optOut);
	Handle plugin = FindPluginByFile(PLUGIN_FILE);
	Call_StartFunction(plugin, GetFunctionByName(plugin, "OnClientCookiesCached"));
	Call_PushCell(client);
	Call_Finish();
}

void OptOutInPanel(int client) {
	Runner.ClientCommand(client, "sm_pause");
	Runner.SelectMenu(client, KEY_OPT_OUT);
	Assert.ClientMenu(client, "->8. [ ] Automatic pause if I disconnect");
}

// ------------------------------------------------------------------ tests

#include "test_etf2l_pause/cvars.inc"
#include "test_etf2l_pause/commands.inc"
#include "test_etf2l_pause/freeze.inc"
#include "test_etf2l_pause/chat.inc"
#include "test_etf2l_pause/join.inc"
#include "test_etf2l_pause/match.inc"
#include "test_etf2l_pause/budget.inc"
#include "test_etf2l_pause/extra.inc"
#include "test_etf2l_pause/agree.inc"
#include "test_etf2l_pause/ready.inc"
#include "test_etf2l_pause/auto.inc"
#include "test_etf2l_pause/panel.inc"
#include "test_etf2l_pause/menu.inc"
