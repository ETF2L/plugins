/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Pause: makes the game's pause usable in a match. While the game is
 * paused the players are frozen as they are (ubercharge, cloak and other
 * meters stop), chat works without the one message limit, and the game is
 * unpaused after a countdown in chat, and players can join a paused game.
 * In a live match the teams' pauses can be limited in number and length, a
 * team without one can ask its opponents, a team missing a player can be
 * paused for automatically and the unpause can wait for everyone's ready.
 * Once a match ran long enough on a map, one extra pause is there for the
 * first team without a pause of its own left.
 * The pause panel (sm_pause, and an entry of the ETF2L menu when the etf2l
 * plugin runs) shows all of it and is forced open during every pause.
 * Linux and Windows servers, 32-bit and 64-bit: the gamedata finds the
 * game's and the engine's functions.
 */

#include <sourcemod>
#include <sdktools>
#include <dhooks>
#include <clientprefs>

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

#pragma semicolon 1
#pragma newdecls required

#define GAMEDATA "etf2l-pause.games"
#define MENU_ENTRY_ID "pause"
#define MENU_ENTRY_ORDER 20

#include <etf2l-common/detours>
#include <etf2l-common/duration>
#include <etf2l-common/game>
#include <etf2l-pause/engine>
#include <etf2l-pause/match>
#include <etf2l-pause/budget>
#include <etf2l-pause/extra>
#include <etf2l-pause/freeze>
#include <etf2l-pause/chat>
#include <etf2l-pause/pause>
#include <etf2l-pause/agree>
#include <etf2l-pause/ready>
#include <etf2l-pause/auto>
#include <etf2l-pause/join>
#include <etf2l-pause/panel>

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif

public Plugin myinfo = {
	name = "ETF2L Pause",
	author = "ETF2L Contributors, davenonymous",
	description =
		"Freezes players, keeps chat working and counts down the unpause while the game is paused, "
		... "with pause rules for matches",
	version = ETF2L_VERSION,
	url = ""
};

public void OnPluginStart() {
	LoadTranslations("etf2l-pause.phrases");
	ETF2L_SetTag("Pause");

	GameData gamedata = new GameData(GAMEDATA);
	if (gamedata == null) {
		SetFailState("Cannot load gamedata/%s.txt", GAMEDATA);
	}
	Engine_Init(gamedata);
	Freeze_Init(gamedata);
	Chat_Init(gamedata);
	Join_Init(gamedata);
	delete gamedata;

	Match_Init();
	Budget_Init();
	Extra_Init();
	Pause_Init();
	Agree_Init();
	Ready_Init();
	Auto_Init();
	Panel_Init();
	AutoExecConfig(true, "etf2l-pause");
}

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

// The entry of the ETF2L menu, whenever the etf2l plugin is (re)loaded.
static void RegisterWithEtf2l() {
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "Pause", Menu_OnSelect, MENU_ENTRY_ORDER, 0, Menu_OnDisplay);
}

static void Menu_OnSelect(int client, const char[] id) {
	Panel_OpenFromMenu(client);
}

static void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	Panel_FormatMenuEntry(client, label, maxlength);
}

public void OnPluginEnd() {
	Chat_OnUnpaused();
}

public void OnMapStart() {
	Match_OnMapStart();
	Budget_Reset();
	Extra_OnMapStart();
	Agree_OnMapStart();
	Auto_OnMapStart();
}

public void OnMapEnd() {
	Match_OnMapEnd();
	Pause_OnMapEnd();
	Budget_OnMapEnd();
	Ready_Reset();
	Panel_OnMapEnd();
}

public void OnGameFrame() {
	Engine_OnGameFrame();
	Pause_OnGameFrame();
	Extra_OnGameFrame();
	Agree_OnGameFrame();
	Ready_OnGameFrame();
	Auto_OnGameFrame();
	Join_OnGameFrame();
	Panel_OnGameFrame();
}

public void OnClientConnected(int client) {
	Auto_OnClientConnected(client);
}

public void OnClientCookiesCached(int client) {
	Auto_OnClientCookiesCached(client);
}

public void OnClientPutInServer(int client) {
	Join_OnClientPutInServer(client);
}

// The game got paused: by the plugin for the team (TEAM_NONE for nobody's)
// with a pause of the kind, or by something else for nobody.
void OnGamePaused(int team, PauseKind kind) {
	if (team != TEAM_NONE) {
		Budget_StartTeamPause(team, kind);
	}
	Chat_OnPaused();
	Panel_OnPaused();
}

// The game got unpaused, whoever unpaused it, after the pause of the team
// (TEAM_NONE for nobody's), which was for a missing player of it or not.
void OnGameUnpaused(int team, bool forMissingPlayer) {
	Budget_EndTeamPause();
	Auto_OnUnpaused(team, forMissingPlayer);
	Ready_Reset();
	Chat_OnUnpaused();
	Panel_OnUnpaused();
}

public void OnClientDisconnect(int client) {
	Join_OnClientDisconnect(client);
	Agree_OnClientDisconnect(client);
	Ready_OnClientDisconnect(client);
	Auto_OnClientDisconnect(client);
	Panel_OnClientDisconnect(client);
}
