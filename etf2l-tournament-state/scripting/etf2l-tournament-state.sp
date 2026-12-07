/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Tournament State: a library for other plugins that follows the
 * tournament mode and calls forwards when a match starts, is reset, is about
 * to end and ends and when its rounds start, are won or end in a stalemate,
 * and answers the match's state, its teams, score and stopwatch pair through
 * the static methods of ETF2LTournament
 * (include/etf2l-tournament-state.inc). Other plugins can also block a team
 * or a player from readying up. Based on match.inc by F2
 * (https://github.com/F2/F2s-sourcemod-plugins). The match's transitions go
 * into the ETF2L log. sm_etf2l_tournament_state (short sm_tournament), read
 * with the getopt extension, tells whoever runs it the state of the match;
 * when the etf2l plugin runs, which this plugin does not need, the same is
 * its subcommand "tournament".
 *
 * SDKTools is included as optional only so that sm-runner, which cannot
 * load it, runs the tests with stand-ins of its natives; a game server
 * always has it.
 */

#include <sourcemod>
#undef REQUIRE_EXTENSIONS
#include <sdktools>
#define REQUIRE_EXTENSIONS
#include <getopt>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-tournament-state>

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

public Plugin myinfo = {
	name = "ETF2L Tournament State",
	author = "ETF2L Contributors, davenonymous",
	description = "Tells other plugins when a tournament match starts, is reset, is about to end and ends",
	version = PLUGIN_VERSION,
	url = ""
};

#include <etf2l-tournament-state/match>
#include <etf2l-tournament-state/conditions>
#include <etf2l-tournament-state/teams>
#include <etf2l-tournament-state/result>
#include <etf2l-tournament-state/stopwatch>
#include <etf2l-tournament-state/ready>
#include <etf2l-tournament-state/adopt>
#include <etf2l-tournament-state/events>
#include <etf2l-tournament-state/api>
#include <etf2l-tournament-state/summary>
#include <etf2l-tournament-state/commands>

bool g_LateLoad;

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	Api_Init();
	g_LateLoad = late;
	return APLRes_Success;
}

public void OnPluginStart() {
	CreateConVar("sm_etf2l_tournament_state_version", PLUGIN_VERSION, "ETF2L Tournament State version",
	             FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	LoadTranslations("etf2l-tournament-state.phrases");
	ETF2L_SetTag("Tournament");

	Match_ForgetMap();
	Stopwatch_Forget();
	Conditions_Init();
	Result_Init();
	Events_Init();
	Ready_Init();
	AutoExecConfig(true, "etf2l-tournament-state");
	Commands_Init();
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
	ETF2L_RegisterCommand(SUBCOMMAND_STATE, Commands_OnStateSubcommand, DESCRIPTION_STATE);
}

public void OnMapStart() {
	Match_Stop();
	Match_ForgetMap();

	// SourceMod calls OnMapStart after OnPluginStart on a late load too: a
	// match already running is taken over once, here.
	if (g_LateLoad) {
		g_LateLoad = false;
		Adopt_RunningMatch();
	}
}

public void OnMapEnd() {
	Match_Stop();
}
