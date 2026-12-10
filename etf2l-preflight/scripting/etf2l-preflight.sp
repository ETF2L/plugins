/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Preflight: checks the server and the players before a match and
 * keeps a team (mp_tournament_readymode 0) or a player (readymode 1) from
 * readying up while a check fails. The checks: every player records a demo
 * (demo.inc), the ETF2L configs are current and their values set
 * (configs.inc, asked of etf2l-configs), no player is AFK (afk.inc, asked
 * of F2's afk plugin), SourceTV will record the match (sourcetv.inc, with
 * etf2l-sourcetv), the plugins ETF2L requires run (plugins.inc, their
 * versions compared by version.inc) and the game loaded the item whitelist
 * (whitelist.inc). checks.inc registers the checks and checklist.inc runs
 * them, once per request (a ready-up, a command, a panel selection). A
 * check whose plugin the server lacks fails; each check has a cvar that
 * turns it off, and sm_etf2l_preflight_enforce 0 only announces the failed
 * checks.
 *
 * The ready-up is asked by etf2l-tournament-state, which this plugin
 * requires (gate.inc). sm_etf2l_preflight (short sm_preflight), read with
 * the getopt extension, shows the checklist as a panel (panel.inc) or as
 * text (report.inc); when the etf2l plugin runs, which this plugin does not
 * need, the same is its subcommand "preflight" and an entry of its menu.
 *
 * The demo check and the whitelist check each detour a function of the
 * server (gamedata etf2l-preflight.games.txt, Linux only); where that
 * fails, the check fails. Without the gamedata file the plugin does not
 * load.
 */

#include <sourcemod>
#include <dhooks>
#include <getopt>
#include <etf2l-tournament-state>
#undef REQUIRE_PLUGIN
#include <etf2l>
#include <etf2l-configs>
#define REQUIRE_PLUGIN
#include <etf2l-common/strings>

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

#define GAMEDATA         "etf2l-preflight.games"
#define MENU_ENTRY_ID    "preflight"
#define MENU_ENTRY_ORDER 35

public Plugin myinfo = {
	name = "ETF2L Preflight",
	author = "ETF2L Contributors, davenonymous",
	description = "Checks the server and the players before a match and blocks the ready-up while a check fails",
	version = PLUGIN_VERSION,
	url = ""
};

#include <etf2l-preflight/checks>
#include <etf2l-preflight/verdict>
#include <etf2l-preflight/scope>
#include <etf2l-preflight/demo>
#include <etf2l-preflight/configs>
#include <etf2l-preflight/afk>
#include <etf2l-preflight/sourcetv>
#include <etf2l-preflight/version>
#include <etf2l-preflight/plugins>
#include <etf2l-preflight/whitelist>
#include <etf2l-preflight/checklist>
#include <etf2l-preflight/report>
#include <etf2l-preflight/gate>
#include <etf2l-preflight/panel>
#include <etf2l-preflight/commands>

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	Afk_MarkOptional();
	return APLRes_Success;
}

public void OnPluginStart() {
	CreateConVar("sm_etf2l_preflight_version", PLUGIN_VERSION, "ETF2L Preflight version",
	             FCVAR_NOTIFY | FCVAR_DONTRECORD);
	LoadTranslations("etf2l-preflight.phrases");
	ETF2L_SetTag("Preflight");

	Checks_Init();
	GameData gamedata = new GameData(GAMEDATA);
	Demo_Init(gamedata);
	Whitelist_Init(gamedata);
	delete gamedata;
	AutoExecConfig(true, "etf2l-preflight");
	Commands_Init();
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
	ETF2L_RegisterCommand(SUBCOMMAND_PREFLIGHT, Commands_OnPreflightSubcommand, DESCRIPTION_PREFLIGHT);
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "Preflight", Menu_OnSelect, MENU_ENTRY_ORDER, 0, Menu_OnDisplay);
}

static void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu entry", client);
}

static void Menu_OnSelect(int client, const char[] id) {
	Checklist checklist;
	Checklist_RunForViewer(client, checklist);
	Panel_Show(client, checklist);
}

public void OnMapStart() {
	Demo_OnMapStart();
}

public void OnClientConnected(int client) {
	Demo_OnClientConnected(client);
}

public Action ETF2LTournament_OnReadyUp(int client, int team, bool isPlayerReady) {
	return Gate_OnReadyUp(client, team, isPlayerReady);
}
