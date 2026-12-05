/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-tournament-state plugin, with the real etf2l
 * plugin for its subcommand. smrunner has no game: no events and no
 * SDKTools. HookEvent is mocked to remember the plugin's event callbacks,
 * which the tests call as the game would fire the events, with the fields
 * the plugin reads answered by mocks of Event.GetBool, Event.GetInt and
 * Event.GetFloat. This plugin provides the SDKTools natives the plugin calls
 * (the game rules, the teams' scores and sizes, finding entities) from the
 * values a test sets, and mocks GetEntProp, GetEntPropFloat and
 * IsValidEntity for the entities it finds: the two tf_team entities with
 * their roles, the objective resource and the stopwatch timer. smrunner
 * lacks mp_tournament_stopwatch and mp_tournament_readymode, which this
 * plugin creates. It also registers tournament_readystate and
 * tournament_player_readystate as console commands, standing in for the
 * game's handling, which a blocked ready-up never reaches. A running match
 * comes from these events or from a late load (sm plugins reload), which
 * adopts it from those game rules. Whether the game fires the events and
 * sets the game rules and entities as assumed here is not tested.
 *
 * This file sets the tests up; the tests are in test_etf2l_tournament_state/,
 * one Test_ function each, a file per topic.
 */

#include <sourcemod>
#include <smrunner>
#undef REQUIRE_PLUGIN
#include <etf2l-tournament-state>
#define REQUIRE_PLUGIN

#pragma semicolon 1
#pragma newdecls required

#define PLUGIN_FILE "etf2l-tournament-state"
#define ROUND_STATE_RUNNING 4
#define ROUND_STATE_TEAM_WIN 5
#define ROUND_STATE_BETWEEN_ROUNDS 10
#define TEAM_RED 2
#define TEAM_BLUE 3
#define FLOAT_TOLERANCE 0.5
#define TF_GAMETYPE_CTF 1
#define TEAM_ROLE_DEFENDERS 1
#define TEAM_ROLE_ATTACKERS 2
#define WINREASON_ALL_POINTS_CAPTURED 1
#define WINREASON_DEFEND_UNTIL_TIME_LIMIT 4
#define WINREASON_STALEMATE 5
// The entities FindEntityByClassname finds: the RED and BLU tf_team, the
// objective resource and its stopwatch timer.
#define ENTITY_TEAM_RED 10
#define ENTITY_TEAM_BLUE 11
#define ENTITY_OBJECTIVE_RESOURCE 20
#define ENTITY_STOPWATCH_TIMER 21
// The etf2l plugin runs in every test, for its subcommand.
#define PREFIX "[ETF2L|Tournament] "

// The game rules and teams the provided natives answer with.
float g_RestartRoundIn;
int g_RoundState;
int g_RoundsPlayed;
float g_FirstRoundAgo;
int g_Score[4];
int g_GameType;
bool g_TeamsSwitched;
bool g_StopWatch;
// By color.
int g_Role[4];
float g_TimerTotalTime;
float g_TimerEndTime;
// A paused timer answers its time remaining instead of its end time.
bool g_TimerPaused;
float g_TimerRemaining;
bool g_InWaitingForPlayers;
// By color, and by client.
bool g_TeamReady[4];
bool g_PlayerReady[MAXPLAYERS + 1];
bool g_HaveMinPlayersToReady;

// The plugin's event callbacks by event name, and the plugin that hooked them.
StringMap g_EventCallbacks;
Handle g_EventPlugin;
// The fields of the event being fired, by key, for Event.GetBool and Event.GetInt.
StringMap g_EventFields;

int g_StartCount;
int g_ResetCount;
int g_EndCount;
bool g_LastEndedMidgame;
bool g_InMatchDuringEnd;
int g_FirstRoundStartCount;
int g_RoundStartCount;
int g_LastRound;
int g_AboutToEndCount;
int g_RoundWonCount;
ETF2LTournamentTeam g_LastWinner;
bool g_LastFullRound;
ETF2LWinReason g_LastReason;
float g_LastDuration;
int g_RoundsPlayedDuringWin;
int g_ScoreADuringWin;
int g_StalemateCount;
// The forwards in the order they were called, one letter each: S round start,
// W round won, T stalemate, E about to end.
char g_ForwardOrder[32];
int g_ReadyUpCount;
int g_LastReadyClient;
int g_LastReadyTeam;
bool g_LastIsPlayerReady;
bool g_BlockReadyUp;
// The ready commands that reached the game's stand-in.
int g_GameReadyCommands;

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	CreateNative("GameRules_GetProp", Native_GameRules_GetProp);
	CreateNative("GameRules_GetPropFloat", Native_GameRules_GetPropFloat);
	CreateNative("GetTeamScore", Native_GetTeamScore);
	CreateNative("GetTeamClientCount", Native_GetTeamClientCount);
	CreateNative("FindEntityByClassname", Native_FindEntityByClassname);
	CreateNative("Test_CellToFunction", Native_CellToFunction);
	return APLRes_Success;
}

public void OnTestBoot(const char[] test) {
	g_EventCallbacks = new StringMap();
	g_EventFields = new StringMap();
	Runner.MockNative("HookEvent", Mock_HookEvent);
	Runner.MockNative("Event.GetBool", Mock_EventField);
	Runner.MockNative("Event.GetInt", Mock_EventField);
	Runner.MockNative("Event.GetFloat", Mock_EventField);
	Runner.MockNative("GetEntProp", Mock_GetEntProp);
	Runner.MockNative("GetEntPropFloat", Mock_GetEntPropFloat);
	Runner.MockNative("IsValidEntity", Mock_IsValidEntity);
	CreateConVar("mp_tournament_stopwatch", "1");
	CreateConVar("mp_tournament_readymode", "0");
	CreateConVar("mp_bonusroundtime", "15");
	CreateConVar("mp_windifference_min", "0");
	RegConsoleCmd("tournament_readystate", Command_GameReadyState);
	RegConsoleCmd("tournament_player_readystate", Command_GameReadyState);
}

static Action Command_GameReadyState(int client, int args) {
	g_GameReadyCommands++;
	return Plugin_Handled;
}

// A reload hooks the events again, from the new plugin.
static any Mock_HookEvent(RunnerCall call) {
	char name[64];
	call.GetArgString(1, name, sizeof(name));
	g_EventCallbacks.SetValue(name, call.Arg(2));
	g_EventPlugin = call.Caller;
	return 0;
}

// Event.GetBool(key, defValue) and Event.GetInt(key, defValue); the event is arg 1.
static any Mock_EventField(RunnerCall call) {
	char key[64];
	call.GetArgString(2, key, sizeof(key));
	any value;
	return g_EventFields.GetValue(key, value) ? value : call.Arg(3);
}

static any Native_GameRules_GetProp(Handle plugin, int numParams) {
	char prop[64];
	GetNativeString(1, prop, sizeof(prop));
	if (StrEqual(prop, "m_iRoundState")) {
		return g_RoundState;
	}
	if (StrEqual(prop, "m_nRoundsPlayed")) {
		return g_RoundsPlayed;
	}
	if (StrEqual(prop, "m_nGameType")) {
		return g_GameType;
	}
	if (StrEqual(prop, "m_bTeamsSwitched")) {
		return g_TeamsSwitched;
	}
	if (StrEqual(prop, "m_bStopWatch")) {
		return g_StopWatch;
	}
	if (StrEqual(prop, "m_bInWaitingForPlayers")) {
		return g_InWaitingForPlayers;
	}
	if (StrEqual(prop, "m_bTeamReady")) {
		return g_TeamReady[GetNativeCell(3)];
	}
	if (StrEqual(prop, "m_bPlayerReady")) {
		return g_PlayerReady[GetNativeCell(3)];
	}
	if (StrEqual(prop, "m_bHaveMinPlayersToEnableReady")) {
		return g_HaveMinPlayersToReady;
	}
	return ThrowNativeError(SP_ERROR_NATIVE, "no stand-in for the game rules prop %s", prop);
}

static any Native_GameRules_GetPropFloat(Handle plugin, int numParams) {
	char prop[64];
	GetNativeString(1, prop, sizeof(prop));
	if (StrEqual(prop, "m_flRestartRoundTime")) {
		return GetGameTime() + g_RestartRoundIn;
	}
	if (StrEqual(prop, "m_flMapResetTime")) {
		return GetGameTime() - g_FirstRoundAgo;
	}
	return ThrowNativeError(SP_ERROR_NATIVE, "no stand-in for the game rules prop %s", prop);
}

static any Native_GetTeamScore(Handle plugin, int numParams) {
	return g_Score[GetNativeCell(1)];
}

static any Native_GetTeamClientCount(Handle plugin, int numParams) {
	return 0;
}

static any Native_FindEntityByClassname(Handle plugin, int numParams) {
	int start = GetNativeCell(1);
	char classname[64];
	GetNativeString(2, classname, sizeof(classname));
	if (StrEqual(classname, "tf_team")) {
		return start == -1 ? ENTITY_TEAM_RED : (start == ENTITY_TEAM_RED ? ENTITY_TEAM_BLUE : -1);
	}
	if (StrEqual(classname, "tf_objective_resource")) {
		return start == -1 ? ENTITY_OBJECTIVE_RESOURCE : -1;
	}
	return -1;
}

// GetEntProp(entity, type, prop, size, element).
static any Mock_GetEntProp(RunnerCall call) {
	int entity = call.Arg(1);
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	int color = entity == ENTITY_TEAM_RED ? TEAM_RED : TEAM_BLUE;
	if (StrEqual(prop, "m_iTeamNum")) {
		return color;
	}
	if (StrEqual(prop, "m_iRole")) {
		return g_Role[color];
	}
	if (StrEqual(prop, "m_iStopWatchTimer")) {
		return ENTITY_STOPWATCH_TIMER;
	}
	if (StrEqual(prop, "m_bTimerPaused")) {
		return g_TimerPaused;
	}
	Assert.Fail("no stand-in for the entity prop %s", prop);
	return 0;
}

// GetEntPropFloat(entity, type, prop, element).
static any Mock_GetEntPropFloat(RunnerCall call) {
	char prop[64];
	call.GetArgString(3, prop, sizeof(prop));
	if (StrEqual(prop, "m_flTotalTime")) {
		return g_TimerTotalTime;
	}
	if (StrEqual(prop, "m_flTimerEndTime")) {
		return g_TimerEndTime;
	}
	if (StrEqual(prop, "m_flTimeRemaining")) {
		return g_TimerRemaining;
	}
	Assert.Fail("no stand-in for the entity prop %s", prop);
	return 0;
}

static any Mock_IsValidEntity(RunnerCall call) {
	return call.Arg(1) == ENTITY_STOPWATCH_TIMER;
}

// The function id a mock read as a cell, typed again: SourcePawn does not
// coerce a cell to a Function, but a native returns either as a cell.
native Function Test_CellToFunction(any functionId);

static any Native_CellToFunction(Handle plugin, int numParams) {
	return GetNativeCell(1);
}

// ---------------------------------------------------------------- forwards

public void ETF2LTournament_OnStart() {
	g_StartCount++;
}

public void ETF2LTournament_OnReset() {
	g_ResetCount++;
}

public void ETF2LTournament_OnEnd(bool endedMidgame) {
	g_EndCount++;
	g_LastEndedMidgame = endedMidgame;
	g_InMatchDuringEnd = ETF2LTournament.IsInMatch();
}

public void ETF2LTournament_OnRoundStart(int round, bool isFirst) {
	g_RoundStartCount++;
	g_LastRound = round;
	if (isFirst) {
		g_FirstRoundStartCount++;
	}
	StrCat(g_ForwardOrder, sizeof(g_ForwardOrder), "S");
}

public void ETF2LTournament_OnRoundWon(ETF2LTournamentTeam team, bool fullRound, ETF2LWinReason reason,
                                       float duration) {
	g_RoundWonCount++;
	g_LastWinner = team;
	g_LastFullRound = fullRound;
	g_LastReason = reason;
	g_LastDuration = duration;
	g_RoundsPlayedDuringWin = ETF2LTournament.GetRoundsPlayed();
	g_ScoreADuringWin = ETF2LTournament.GetScore(ETF2LTeam_A);
	StrCat(g_ForwardOrder, sizeof(g_ForwardOrder), "W");
}

public void ETF2LTournament_OnRoundStalemate(bool fullRound, ETF2LWinReason reason, float duration) {
	g_StalemateCount++;
	g_LastFullRound = fullRound;
	g_LastReason = reason;
	g_LastDuration = duration;
	StrCat(g_ForwardOrder, sizeof(g_ForwardOrder), "T");
}

public Action ETF2LTournament_OnReadyUp(int client, int team, bool isPlayerReady) {
	g_ReadyUpCount++;
	g_LastReadyClient = client;
	g_LastReadyTeam = team;
	g_LastIsPlayerReady = isPlayerReady;
	return g_BlockReadyUp ? Plugin_Handled : Plugin_Continue;
}

public void ETF2LTournament_OnAboutToEnd() {
	g_AboutToEndCount++;
	StrCat(g_ForwardOrder, sizeof(g_ForwardOrder), "E");
}

// ----------------------------------------------------------------- helpers

void ReloadPlugin() {
	Runner.Command("sm plugins reload " ... PLUGIN_FILE);
	Runner.Frames(1);
}

// A late load in the ready-up countdown, 5 seconds before the first round.
void AdoptCountdown() {
	Runner.Command("mp_tournament 1");
	g_InWaitingForPlayers = true;
	g_RestartRoundIn = 5.0;
	ReloadPlugin();
}

// A late load in a round, the first round started seconds ago.
void AdoptRound(float firstRoundAgo, int roundsPlayed = 2) {
	Runner.Command("mp_tournament 1");
	g_RestartRoundIn = -1.0;
	g_RoundState = ROUND_STATE_RUNNING;
	g_RoundsPlayed = roundsPlayed;
	g_FirstRoundAgo = firstRoundAgo;
	ReloadPlugin();
}

static any Mock_GetMapTimeLeft(RunnerCall call) {
	call.SetArgRef(1, g_RestartRoundIn > 0.0 ? 0 : RoundToFloor(g_FirstRoundAgo));
	return true;
}

// GetMapTimeLeft answers g_FirstRoundAgo seconds while g_RestartRoundIn is
// not ahead; the tests set both for the time limit.
void MockTimeLeft(int seconds) {
	g_FirstRoundAgo = float(seconds);
	Runner.MockNative("GetMapTimeLeft", Mock_GetMapTimeLeft);
}

// Calls the plugin's callback of an event as the game fires it, with the
// fields set in g_EventFields, which are forgotten afterwards. The plugin
// hooks its events without needing the event's handle.
void FireGameEvent(const char[] name) {
	any callback;
	if (!g_EventCallbacks.GetValue(name, callback)) {
		Assert.Fail("the plugin does not hook %s", name);
	}
	Call_StartFunction(g_EventPlugin, Test_CellToFunction(callback));
	Call_PushCell(INVALID_HANDLE);
	Call_PushString(name);
	Call_PushCell(false);
	Call_Finish();
	g_EventFields.Clear();
}

// mp_restartgame in tournament mode: the ready-up countdown starts.
void StartCountdown() {
	Runner.Command("mp_tournament 1");
	FireGameEvent("teamplay_round_restart_seconds");
}

// The countdown's end: the game restarts the round, then starts it.
void StartFirstRound() {
	FireGameEvent("teamplay_restart_round");
	FireGameEvent("teamplay_round_start");
}

// A round won by the color (0 a stalemate), as the game fires it.
void WinRound(int color, bool fullRound = true, int reason = WINREASON_ALL_POINTS_CAPTURED,
              float duration = 300.0) {
	g_EventFields.SetValue("team", color);
	g_EventFields.SetValue("full_round", fullRound);
	g_EventFields.SetValue("winreason", reason);
	g_EventFields.SetValue("round_time", duration);
	FireGameEvent("teamplay_round_win");
}

// A new round; a swap of the teams takes their scores along, as the game does it.
void StartNextRound(bool swapTeams = false) {
	if (swapTeams) {
		g_TeamsSwitched = !g_TeamsSwitched;
		int redScore = g_Score[TEAM_RED];
		g_Score[TEAM_RED] = g_Score[TEAM_BLUE];
		g_Score[TEAM_BLUE] = redScore;
	}
	FireGameEvent("teamplay_round_start");
}

// An attack/defense map in stopwatch: the attackers play this color.
void SetAttackers(int color) {
	g_Role[color] = TEAM_ROLE_ATTACKERS;
	g_Role[color == TEAM_RED ? TEAM_BLUE : TEAM_RED] = TEAM_ROLE_DEFENDERS;
}

// A stopwatch match on a map where BLU attacks: Team B attacks first.
void StartStopwatchMatch() {
	SetAttackers(TEAM_BLUE);
	StartCountdown();
	StartFirstRound();
	FireGameEvent("teamplay_setup_finished");
}

// The next stopwatch half: the teams swap, BLU still attacks.
void StartStopwatchHalf() {
	StartNextRound(true);
	FireGameEvent("teamplay_setup_finished");
}

void CapturePoint(int color) {
	g_Score[color]++;
	FirePointCaptured(color);
}

// The capture that wins the round, as the game orders it: the score, the
// round win with the stopwatch timer paused, then the capture's event.
void WinByCapture(int color) {
	g_Score[color]++;
	g_TimerPaused = true;
	WinRound(color);
	FirePointCaptured(color);
}

// A stopwatch pair from StartStopwatchMatch whose second half goes to
// overtime and ends by the map's round timer, which leaves the game's scores
// as they are (only CTFGameRules::StopWatchModeThink resets them): Team B
// captures 2 points, Team A 1, and the next pair's first half starts.
void PlayPairHeldInOvertime() {
	CapturePoint(TEAM_BLUE);
	CapturePoint(TEAM_BLUE);
	g_TimerTotalTime = 200.0;
	WinRound(TEAM_RED, true, WINREASON_DEFEND_UNTIL_TIME_LIMIT);
	StartStopwatchHalf();
	g_TimerEndTime = GetGameTime() + 150.0;
	CapturePoint(TEAM_BLUE);
	g_TimerPaused = true;
	g_TimerRemaining = 0.0;
	WinRound(TEAM_RED, true, WINREASON_DEFEND_UNTIL_TIME_LIMIT);
	g_TimerPaused = false;
	StartStopwatchHalf();
}

static void FirePointCaptured(int color) {
	g_EventFields.SetValue("team", color);
	FireGameEvent("teamplay_point_captured");
}

// Before a match in tournament mode, with no countdown running: a player on
// RED who may ready up, in the ready mode given.
int ConnectReadyPlayer(bool playerReadyMode) {
	Runner.Command("mp_tournament 1");
	Runner.Command("mp_tournament_readymode %d", playerReadyMode);
	g_InWaitingForPlayers = true;
	g_RoundState = ROUND_STATE_BETWEEN_ROUNDS;
	g_HaveMinPlayersToReady = true;
	g_RestartRoundIn = -GetGameTime() - 1.0;
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.SetClientTeam(kaiser, TEAM_RED);
	return kaiser;
}

void AssertEtf2lLogContains(const char[] text) {
	Assert.True(Etf2lLogContains(text), "the ETF2L log has \"%s\"", text);
}

void AssertEtf2lLogLacks(const char[] text) {
	Assert.False(Etf2lLogContains(text), "the ETF2L log lacks \"%s\"", text);
}

// Whether the shared log file of the etf2l include, of today, has the text;
// false when there is none.
static bool Etf2lLogContains(const char[] text) {
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "logs/etf2l_%s.log", date);
	File file = OpenFile(path, "r");
	if (file == null) {
		return false;
	}
	char line[512];
	bool found;
	while (!found && file.ReadLine(line, sizeof(line))) {
		found = StrContains(line, text) != -1;
	}
	delete file;
	return found;
}

// ------------------------------------------------------------------- tests

#include "test_etf2l_tournament_state/match.inc"
#include "test_etf2l_tournament_state/late-load.inc"
#include "test_etf2l_tournament_state/stop.inc"
#include "test_etf2l_tournament_state/conditions.inc"
#include "test_etf2l_tournament_state/summary.inc"
#include "test_etf2l_tournament_state/rounds.inc"
#include "test_etf2l_tournament_state/teams.inc"
#include "test_etf2l_tournament_state/score.inc"
#include "test_etf2l_tournament_state/stopwatch.inc"
#include "test_etf2l_tournament_state/ready.inc"
