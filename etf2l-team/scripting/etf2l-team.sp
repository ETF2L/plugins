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
#include <etf2l-team/lock>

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

#define SUBCOMMAND_TEAM "team"
#define MENU_ENTRY_ID "team"
#define MENU_ENTRY_ORDER 10
#define DESCRIPTION_TEAM "The ETF2L team of this server: members, results, fixtures and player history"

// The specs of sm_etf2l_team, sm_team and the subcommand of sm_etf2l.
GetoptSpec g_TeamSpec;
GetoptSpec g_ShortSpec;
GetoptSpec g_SubSpec;

GlobalForward g_OnChanged;

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int errorLength) {
	CreateNative("ETF2LHomeTeam.IsLoaded", Native_IsLoaded);
	CreateNative("ETF2LHomeTeam.GetId", Native_GetId);
	CreateNative("ETF2LHomeTeam.GetName", Native_GetName);
	CreateNative("ETF2LHomeTeam.GetTag", Native_GetTag);
	CreateNative("ETF2LHomeTeam.GetType", Native_GetType);
	CreateNative("ETF2LHomeTeam.GetRole", Native_GetRole);
	CreateNative("ETF2LHomeTeam.FindTeamAdmin", Native_FindTeamAdmin);
	CreateNative("ETF2LHomeTeam.ListTeamAdmins", Native_ListTeamAdmins);
	Roster_Init();
	g_OnChanged = new GlobalForward("OnETF2LHomeTeamChanged", ET_Ignore);
	RegPluginLibrary("etf2l-team");
	return APLRes_Success;
}

public void OnPluginStart() {
	CreateConVar("sm_etf2l_team_version", PLUGIN_VERSION, "ETF2L Team version",
	             FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	// The config AutoExecConfig writes lists the cvars in this order.
	HomeTeam_Init(Grants_ReconcileAll, NotifyChanged);
	TeamAdmin_Init();
	Rights_Init();
	Grants_Init();
	AutoExecConfig(true, "etf2l-team");
	LoadTranslations("etf2l-team.phrases");
	ETF2L_SetTag("Team");

	g_TeamSpec = DeclareTeamCommand(new GetoptSpec("sm_etf2l_team"));
	g_ShortSpec = DeclareTeamCommand(new GetoptSpec("sm_team"));
	g_SubSpec = DeclareTeamCommand(ETF2L_CreateCommandSpec(SUBCOMMAND_TEAM));
	RegConsoleCmd("sm_etf2l_team", Command_Team, "sm_etf2l_team: open the Team panel of this server's ETF2L team");
	RegConsoleCmd("sm_team", Command_Team, "sm_team: open the Team panel of this server's ETF2L team");
}

static GetoptSpec DeclareTeamCommand(GetoptSpec spec) {
	spec.Description(DESCRIPTION_TEAM);
	spec.Validate();
	return spec;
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
	ETF2L_RegisterCommand(SUBCOMMAND_TEAM, Subcommand_Team, DESCRIPTION_TEAM);
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "Team", Menu_OnSelect, MENU_ENTRY_ORDER, 0, Menu_OnDisplay);
}

static void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu entry", client);
}

static void Menu_OnSelect(int client, const char[] id) {
	OpenPanels(client, false);
}

// ------------------------------------------------------------- lifecycle

// The first run locks the cvars and reads them; every run refreshes the
// home team.
public void OnConfigsExecuted() {
	if (!Lock_IsEngaged()) {
		Lock_Engage();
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

static void NotifyChanged() {
	Call_StartForward(g_OnChanged);
	Call_Finish();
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

// --------------------------------------------------------------- commands

public Action Command_Team(int client, int args) {
	char command[32];
	GetCmdArg(0, command, sizeof(command));
	GetoptResult opt = Getopt_ParseCommand(StrEqual(command, "sm_team", false) ? g_ShortSpec : g_TeamSpec, client);
	if (opt != null) {
		delete opt;
		OpenPanels(client, true);
	}
	return Plugin_Handled;
}

static void Subcommand_Team(int client, int args) {
	GetoptResult opt = ETF2L_ParseCommand(g_SubSpec, client);
	if (opt != null) {
		delete opt;
		OpenPanels(client, true);
	}
}

// Opens the panels for a player; isReply answers in the command's place,
// else in chat. The server console and a client still connecting, whose
// commands the engine runs before it is in game, get no panel.
static void OpenPanels(int client, bool isReply) {
	if (client == 0 || !IsClientInGame(client)) {
		ETF2L_Reply(client, "%t", "In game only");
		return;
	}
	char phrase[32];
	switch (Panels_Open(client)) {
		case PanelsOutcome_NoHomeTeam: {
			strcopy(phrase, sizeof(phrase), "No home team");
		}
		case PanelsOutcome_UnknownTeam: {
			strcopy(phrase, sizeof(phrase), "Unknown team");
		}
		case PanelsOutcome_NotLoaded: {
			strcopy(phrase, sizeof(phrase), "Not loaded");
		}
		default: {
			return;
		}
	}
	if (isReply) {
		ETF2L_Reply(client, "{warning}%t", phrase);
	} else {
		ETF2L_PrintToChat(client, "{warning}%t", phrase);
	}
}

// ---------------------------------------------------------------- natives

public any Native_IsLoaded(Handle plugin, int numParams) {
	return HomeTeam_IsLoaded();
}

public any Native_GetId(Handle plugin, int numParams) {
	return HomeTeam_Id();
}

public any Native_GetName(Handle plugin, int numParams) {
	HomeTeamDetails details;
	HomeTeam_GetDetails(details);
	return ReturnNativeText(details.name, HomeTeam_IsLoaded());
}

public any Native_GetTag(Handle plugin, int numParams) {
	HomeTeamDetails details;
	HomeTeam_GetDetails(details);
	return ReturnNativeText(details.tag, details.tag[0] != '\0');
}

// Writes text into the buffer of parameters 1 and 2 and answers isKnown.
static bool ReturnNativeText(const char[] text, bool isKnown) {
	int maxlength = GetNativeCell(2);
	if (maxlength < 1) {
		ThrowNativeError(SP_ERROR_PARAM, "Buffer size %d is too small", maxlength);
	}
	SetNativeString(1, text, maxlength);
	return isKnown;
}

public any Native_GetType(Handle plugin, int numParams) {
	return HomeTeam_Type();
}

public any Native_GetRole(Handle plugin, int numParams) {
	char steamId64[STEAMID64_LENGTH];
	GetNativeString(1, steamId64, sizeof(steamId64));
	return Roster_RoleOf(steamId64);
}

// The rights the plugin gives, or would give, the SteamID in game. An
// explicit admin gets none, as in game.
public any Native_FindTeamAdmin(Handle plugin, int numParams) {
	int groupLength = GetNativeCell(4);
	if (groupLength < 1) {
		return ThrowNativeError(SP_ERROR_PARAM, "Group buffer size %d is too small", groupLength);
	}
	char steamId64[STEAMID64_LENGTH];
	GetNativeString(1, steamId64, sizeof(steamId64));
	int flags, immunity;
	char group[RIGHTS_GROUP_LENGTH];
	if (!TeamAdmin_FindRights(steamId64, flags, group, sizeof(group), immunity)) {
		return false;
	}
	SetNativeCellRef(2, flags);
	SetNativeString(3, group, groupLength);
	SetNativeCellRef(5, immunity);
	return true;
}

// SteamID64 -> ETF2L name of every member whose role grants rights, owned
// by the calling plugin; empty while the plugin grants nothing.
public any Native_ListTeamAdmins(Handle plugin, int numParams) {
	ArrayList granting = TeamAdmin_ListGrantingMembers();
	StringMap admins = new StringMap();
	for (int i = 0; i < granting.Length; i++) {
		RosterMember member;
		granting.GetArray(i, member);
		admins.SetString(member.steamId64, member.name);
	}
	delete granting;
	StringMap owned = view_as<StringMap>(CloneHandle(admins, plugin));
	delete admins;
	return owned;
}
