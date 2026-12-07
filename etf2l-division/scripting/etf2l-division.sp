/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Division: shows each player's ETF2L team and division. When a player
 * connects, the etf2l-api plugin is asked for them and they are announced in
 * chat, once per connection. sm_div lists everyone, sm_divdetail opens a
 * profile; both are subcommands of sm_etf2l too. Their arguments are read
 * with the getopt extension.
 *
 * The modules: player.inc keeps what the plugin copies of a player's
 * answer, lookup.inc asks etf2l-api for each client and holds where their
 * lookup stands, line.inc builds a client's division line and owns the team
 * type, announce.inc announces each connection once, commands.inc holds the
 * commands. This file wires them to SourceMod's events.
 */

#include <sourcemod>
#include <getopt>
#include <etf2l-api>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

#include <etf2l-division/player>
#include <etf2l-division/lookup>
#include <etf2l-division/line>
#include <etf2l-division/announce>
#include <etf2l-division/commands>

#pragma semicolon 1
#pragma newdecls required

public Plugin myinfo = {
	name = "ETF2L Division",
	author = "ETF2L Contributors, davenonymous",
	description = "Shows each player's ETF2L team and division",
	version = PLUGIN_VERSION,
	url = ""
};

ConVar g_CvarEnabled;
bool g_LateLoadHandled;

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	g_LateLoadHandled = !late;
	return APLRes_Success;
}

public void OnPluginStart() {
	// The cvar outlives the plugin and keeps its value, so a reload of
	// another version sets it again.
	ConVar version = CreateConVar("sm_etf2l_division_version", PLUGIN_VERSION, "ETF2L Division version",
	                              FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	version.SetString(PLUGIN_VERSION);
	g_CvarEnabled = CreateConVar("sm_etf2l_division_enable", "1", "Look up and show ETF2L divisions", _, true, 0.0,
	                             true, 1.0);
	ConVar announce = CreateConVar("sm_etf2l_division_announce", "1",
	                               "Announce a player's team and division in chat when they connect", _, true, 0.0,
	                               true, 1.0);
	ConVar announceAdminsOnly = CreateConVar("sm_etf2l_division_announce_adminsonly", "0",
	                                         "Show the connect announcement to admins only", _, true, 0.0, true, 1.0);
	ConVar teamType = CreateConVar("sm_etf2l_division_teamtype", "6v6",
	                               "The team type to show, as the API names it: 6v6, Highlander, 2v2, 1v1; the home "
	                               ... "team's type of etf2l-team wins when it is 6v6 or Highlander");
	ConVar seasonsOnly = CreateConVar("sm_etf2l_division_seasonsonly", "1",
	                                  "Judge a team by its newest season only; 0 counts cups too", _, true, 0.0, true,
	                                  1.0);
	ConVar maxAge = CreateConVar("sm_etf2l_division_maxage", "7",
	                             "Days a player's stored answer is used before the ETF2L API is asked again", _, true,
	                             1.0, true, 31.0);
	g_CvarEnabled.AddChangeHook(OnEnabledChanged);
	AutoExecConfig(true, "etf2l-division");
	LoadTranslations("common.phrases");
	LoadTranslations("etf2l-division.phrases");
	ETF2L_SetTag("Division");

	Lookup_Init(maxAge, OnLookupSettled);
	Line_Init(teamType, seasonsOnly);
	Announce_Init(announce, announceAdminsOnly);
	Commands_Init(g_CvarEnabled);
}

// The etf2l plugin forgets its subcommands when it is reloaded, and this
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
	ETF2L_RegisterCommand(SUBCOMMAND_DIVISIONS, Commands_OnDivisionsSubcommand, DESCRIPTION_DIVISIONS);
	ETF2L_RegisterCommand(SUBCOMMAND_PROFILE, Commands_OnProfileSubcommand, DESCRIPTION_PROFILE);
}

// On a late load the players already on the server are asked for in one go
// after the first configs and announced as if they had just connected.
public void OnConfigsExecuted() {
	Line_OnConfigsExecuted();
	if (g_LateLoadHandled) {
		return;
	}
	g_LateLoadHandled = true;
	if (!g_CvarEnabled.BoolValue) {
		return;
	}
	LookUpPresent(true);
}

// Lookups turned on at runtime: the players already on the server are asked
// for, so sm_div shows them, but not announced. Before the late load's
// configs, OnConfigsExecuted does that.
static void OnEnabledChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (!convar.BoolValue || !g_LateLoadHandled) {
		return;
	}
	LookUpPresent(false);
}

public void OnClientAuthorized(int client, const char[] auth) {
	if (IsFakeClient(client) || !g_CvarEnabled.BoolValue) {
		return;
	}
	Lookup_Start(client);
}

public void OnClientPutInServer(int client) {
	if (IsFakeClient(client)) {
		return;
	}
	AnnounceOrSkip(client);
}

static void OnLookupSettled(int client) {
	AnnounceOrSkip(client);
}

// While lookups are off a connection counts as announced, whether its
// lookup settles then or the player enters the game then: turning them on
// again, or a later map change, announces nobody who is already there.
static void AnnounceOrSkip(int client) {
	if (!g_CvarEnabled.BoolValue) {
		Announce_Skip(client);
		return;
	}
	Announce_IfDue(client);
}

public void OnClientDisconnect(int client) {
	Lookup_Forget(client);
}

// Asks for the players already on the server whose lookup has not started.
// Without announce, their connection counts as announced already.
static void LookUpPresent(bool announce) {
	int clients[MAXPLAYERS];
	int count = Lookup_StartPresent(clients);
	if (announce) {
		return;
	}
	for (int i = 0; i < count; i++) {
		Announce_Skip(clients[i]);
	}
}
