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
 * type, announce.inc announces each connection once. This file wires them
 * to SourceMod's events and holds the commands.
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

#pragma semicolon 1
#pragma newdecls required

public Plugin myinfo = {
	name = "ETF2L Division",
	author = "ETF2L Contributors, davenonymous",
	description = "Shows each player's ETF2L team and division",
	version = PLUGIN_VERSION,
	url = ""
};

#define PROFILE_URL "https://etf2l.org/forum/user/%d/"
#define COMMAND_DIVISIONS "sm_div"
#define COMMAND_PROFILE "sm_divdetail"
#define SUBCOMMAND_DIVISIONS "div"
#define SUBCOMMAND_PROFILE "divdetail"
#define DESCRIPTION_DIVISIONS "The ETF2L team and division of everyone or of a target"
#define DESCRIPTION_PROFILE "Opens a player's ETF2L profile"

ConVar g_CvarEnabled;
bool g_LateLoadHandled;

// The specs of the commands and of the same subcommands of sm_etf2l.
GetoptSpec g_DivisionsSpec;
GetoptSpec g_ProfileSpec;
GetoptSpec g_DivisionsSubSpec;
GetoptSpec g_ProfileSubSpec;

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

	g_DivisionsSpec = DeclareDivisions(new GetoptSpec(COMMAND_DIVISIONS));
	g_ProfileSpec = DeclareProfile(new GetoptSpec(COMMAND_PROFILE));
	g_DivisionsSubSpec = DeclareDivisions(ETF2L_CreateCommandSpec(SUBCOMMAND_DIVISIONS));
	g_ProfileSubSpec = DeclareProfile(ETF2L_CreateCommandSpec(SUBCOMMAND_PROFILE));

	RegConsoleCmd(COMMAND_DIVISIONS, Command_Divisions,
	              "sm_div [target]: show the ETF2L team and division of everyone or of the target");
	RegConsoleCmd(COMMAND_PROFILE, Command_Profile, "sm_divdetail <target>: open the target's ETF2L profile");
}

static GetoptSpec DeclareDivisions(GetoptSpec spec) {
	spec.Description(DESCRIPTION_DIVISIONS);
	spec.Arg("target").Help("A player or a target such as @red; everyone without");
	spec.Example("The players of the red team", "@red");
	spec.Validate();
	return spec;
}

static GetoptSpec DeclareProfile(GetoptSpec spec) {
	spec.Description(DESCRIPTION_PROFILE);
	spec.Arg("target").Required().Help("The player whose profile to open; the URL in the server console");
	spec.Validate();
	return spec;
}

// The etf2l plugin forgets its subcommands when it is reloaded, and this
// plugin runs without it.
public void OnAllPluginsLoaded() {
	if (LibraryExists("etf2l")) {
		RegisterSubcommands();
	}
}

public void OnLibraryAdded(const char[] name) {
	if (StrEqual(name, "etf2l")) {
		RegisterSubcommands();
	}
}

static void RegisterSubcommands() {
	ETF2L_RegisterCommand(SUBCOMMAND_DIVISIONS, Subcommand_Divisions, DESCRIPTION_DIVISIONS);
	ETF2L_RegisterCommand(SUBCOMMAND_PROFILE, Subcommand_Profile, DESCRIPTION_PROFILE);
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

// ---------------------------------------------------------------- commands

public Action Command_Divisions(int client, int args) {
	RunDivisions(client, Getopt_ParseCommand(g_DivisionsSpec, client));
	return Plugin_Handled;
}

public Action Command_Profile(int client, int args) {
	RunProfile(client, Getopt_ParseCommand(g_ProfileSpec, client));
	return Plugin_Handled;
}

static void Subcommand_Divisions(int client, int args) {
	RunDivisions(client, ETF2L_ParseCommand(g_DivisionsSubSpec, client));
}

static void Subcommand_Profile(int client, int args) {
	RunProfile(client, ETF2L_ParseCommand(g_ProfileSubSpec, client));
}

// Both take the result of a parse, null when getopt has answered already.
static void RunDivisions(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	char pattern[MAX_TARGET_LENGTH];
	opt.GetString("target", pattern, sizeof(pattern));
	delete opt;
	ReplyDivisions(client, pattern);
}

static void RunProfile(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	char pattern[MAX_TARGET_LENGTH];
	opt.GetString("target", pattern, sizeof(pattern));
	delete opt;
	ReplyProfile(client, pattern);
}

// One line per player in game, for everyone or, with a pattern, for its
// targets.
static void ReplyDivisions(int client, const char[] pattern) {
	if (!g_CvarEnabled.BoolValue) {
		ETF2L_Reply(client, "{warning}%t", "Disabled");
		return;
	}

	int targets[MAXPLAYERS];
	int count;
	if (pattern[0] == '\0') {
		count = HumanClients(targets);
	} else {
		count = FindTargets(client, pattern, COMMAND_FILTER_NO_BOTS, targets, sizeof(targets));
	}

	int language = client == 0 ? LANG_SERVER : client;
	for (int i = 0; i < count; i++) {
		int target = targets[i];
		char line[LINE_LENGTH];
		Line_Format(target, true, language, line, sizeof(line));
		ETF2L_ReplyEx(client, target, "%s", line);
	}
}

// Opens the ETF2L profile of the pattern's target.
static void ReplyProfile(int client, const char[] pattern) {
	if (!g_CvarEnabled.BoolValue) {
		ETF2L_Reply(client, "{warning}%t", "Disabled");
		return;
	}

	int targets[1];
	if (FindTargets(client, pattern, COMMAND_FILTER_NO_BOTS | COMMAND_FILTER_NO_MULTI, targets, sizeof(targets)) == 0) {
		return;
	}
	int target = targets[0];
	if (Lookup_State(target) != Player_Registered) {
		ReplyNoProfile(client, target);
		return;
	}

	PlayerRecord record;
	Lookup_Record(target, record);
	char url[128];
	Format(url, sizeof(url), PROFILE_URL, record.id);
	if (client == 0) {
		ReplyToCommand(client, "%s", url); // no critic (ProhibitRawOutput) - a URL to copy, without the prefix
		return;
	}
	char title[32];
	Format(title, sizeof(title), "%T", "Profile title", client);
	ShowMOTDPanel(client, title, url, MOTDPANEL_TYPE_URL);
}

// Tells why a player who is not registered has no profile to open.
static void ReplyNoProfile(int client, int target) {
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(target, name, sizeof(name));
	switch (Lookup_State(target)) {
		case Player_Pending: {
			ETF2L_Reply(client, "{warning}%t", "Profile pending", name);
		}
		case Player_Unknown: {
			ETF2L_Reply(client, "{error}%t", "Profile unknown", name);
		}
		default: {
			ETF2L_Reply(client, "{warning}%t", "No profile", name);
		}
	}
}

// The targets of a pattern, as ProcessTargetString finds them with the
// flags and without immunity: reading a player's division is no action on
// them. Without any, the client is told why and 0 is returned.
static int FindTargets(int client, const char[] pattern, int flags, int[] targets, int maxTargets) {
	char targetName[MAX_TARGET_LENGTH];
	bool translateName;
	int count = ProcessTargetString(pattern, client, targets, maxTargets, flags | COMMAND_FILTER_NO_IMMUNITY,
	                                targetName, sizeof(targetName), translateName);
	if (count > 0) {
		return count;
	}
	ETF2L_Reply(client, "{error}%t", TargetErrorPhrase(count));
	return 0;
}

// The phrase of common.phrases that SourceMod's ReplyToTargetError answers
// a ProcessTargetString failure with.
static char[] TargetErrorPhrase(int reason) {
	char phrase[32];
	switch (reason) {
		case COMMAND_TARGET_NOT_ALIVE: {
			phrase = "Target must be alive";
		}
		case COMMAND_TARGET_NOT_DEAD: {
			phrase = "Target must be dead";
		}
		case COMMAND_TARGET_NOT_IN_GAME: {
			phrase = "Target is not in game";
		}
		case COMMAND_TARGET_IMMUNE: {
			phrase = "Unable to target";
		}
		case COMMAND_TARGET_EMPTY_FILTER: {
			phrase = "No matching clients";
		}
		case COMMAND_TARGET_NOT_HUMAN: {
			phrase = "Cannot target bot";
		}
		case COMMAND_TARGET_AMBIGUOUS: {
			phrase = "More than one client matched";
		}
		default: {
			phrase = "No matching client";
		}
	}
	return phrase;
}

static int HumanClients(int[] clients) {
	int count = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client) && !IsFakeClient(client)) {
			clients[count++] = client;
		}
	}
	return count;
}
