/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Team: the home team, the one ETF2L team the server is for. Its
 * members get admin rights by their team role, its details, roster, results,
 * fixtures and transfers are shown in the Team panel (sm_etf2l_team, short
 * sm_team, also the subcommand "team" of sm_etf2l and an entry of its menu),
 * and other plugins read its type and roles through ETF2LHomeTeam
 * (include/etf2l-team.inc). Everything is asked from the ETF2L API v2
 * through the etf2l-api plugin at start and on every map, by
 * include/etf2l-team/home-team.inc; that plugin keeps the last good answer
 * for when the API fails. Admins from admins.cfg, admins_simple.ini or SQL
 * win outright over team rights, and all cvars lock after the first config
 * execution. Whether a SteamID or player is a team admin, and with which
 * rights, is decided in include/etf2l-team/team-admin.inc alone, for the
 * game and the natives alike; include/etf2l-team/grants.inc gives the
 * players online what it decides.
 */

#include <sourcemod>
#include <getopt>
#include <etf2l-api>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-team>

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

#include <etf2l-team/roster>
#include <etf2l-team/rights>
#include <etf2l-team/team-admin>
#include <etf2l-team/home-team>
#include <etf2l-team/grants>
#include <etf2l-team/panels>
#include <etf2l-common/cvarlock>
#include <etf2l-team/commands>
#include <etf2l-team/api>

#pragma semicolon 1
#pragma newdecls required

public Plugin myinfo = {
	name = "ETF2L Team",
	author = "ETF2L Contributors, davenonymous",
	description =
		"The ETF2L team the server is for: team admins by role, the Team panel and its type for other plugins",
	version = PLUGIN_VERSION,
	url = ""
};

#define MENU_ENTRY_ID "team"
#define MENU_ENTRY_ORDER 10

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int errorLength) {
	Api_Init();
	Roster_Init();
	return APLRes_Success;
}

public void OnPluginStart() {
	CreateConVar("sm_etf2l_team_version", PLUGIN_VERSION, "ETF2L Team version",
	             FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	// The config AutoExecConfig writes lists the cvars in this order.
	HomeTeam_Init(Grants_ReconcileAll, Api_NotifyChanged);
	TeamAdmin_Init();
	Rights_Init();
	Grants_Init();
	AutoExecConfig(true, "etf2l-team");
	LoadTranslations("etf2l-team.phrases");
	// The cvar lock and the dates of the panels.
	LoadTranslations("etf2l-common.phrases");
	ETF2L_SetTag("Team");
	Commands_Init();
}

// The etf2l plugin forgets a plugin's subcommands and menu entries when it
// is reloaded, and this plugin runs without it.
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
	ETF2L_RegisterCommand(SUBCOMMAND_TEAM, Commands_OnTeamSubcommand, DESCRIPTION_TEAM);
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "Team", Menu_OnSelect, MENU_ENTRY_ORDER, 0, Menu_OnDisplay);
}

static void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu entry", client);
}

static void Menu_OnSelect(int client, const char[] id) {
	Commands_OpenPanels(client, false);
}

// ------------------------------------------------------------- lifecycle

// The first run locks the cvars and reads them; every run refreshes the
// home team.
public void OnConfigsExecuted() {
	if (!CvarLock_IsEngaged()) {
		CvarLock_Engage();
		HomeTeam_LoadId();
		TeamAdmin_Load();
		Rights_Load();
	}
	if (HomeTeam_Id() == 0) {
		return;
	}
	Rights_ResetGroupWarnings();
	HomeTeam_Refresh();
}

public void OnPluginEnd() {
	Grants_DropAll();
}

// --------------------------------------------------------------- granting

public void OnClientConnected(int client) {
	Grants_OnClientConnected(client);
}

// Runs after the admin sources have set a client's explicit admin, if any.
public void OnClientPostAdminFilter(int client) {
	Grants_OnClientAdminChecked(client);
}

public void OnRebuildAdminCache(AdminCachePart part) {
	if (part == AdminCache_Admins) {
		Grants_ReconcileAllNextFrame();
	}
}
