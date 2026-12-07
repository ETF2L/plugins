/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The commands: sm_div lists the division line of everyone or of a target,
 * sm_divdetail opens a player's ETF2L profile. Both are subcommands of
 * sm_etf2l too, div and divdetail, which the plugin registers while the
 * etf2l plugin runs. Their arguments are read with the getopt extension.
 */

#if defined _etf2l_division_commands_included
#endinput
#endif
#define _etf2l_division_commands_included

#include <getopt>
#include <etf2l-common/clientinfo>
#include <etf2l-division/lookup>
#include <etf2l-division/line>

#define PROFILE_URL "https://etf2l.org/forum/user/%d/"
#define COMMAND_DIVISIONS "sm_div"
#define COMMAND_PROFILE "sm_divdetail"
#define SUBCOMMAND_DIVISIONS "div"
#define SUBCOMMAND_PROFILE "divdetail"
#define DESCRIPTION_DIVISIONS "The ETF2L team and division of everyone or of a target"
#define DESCRIPTION_PROFILE "Opens a player's ETF2L profile"

static ConVar s_CvarEnabled;

// The specs of the commands and of the same subcommands of sm_etf2l.
static GetoptSpec s_DivisionsSpec;
static GetoptSpec s_ProfileSpec;
static GetoptSpec s_DivisionsSubSpec;
static GetoptSpec s_ProfileSubSpec;

/**
 * Declares and registers the commands; enabled is the cvar that turns the
 * plugin on.
 */
void Commands_Init(ConVar enabled) {
	s_CvarEnabled = enabled;
	s_DivisionsSpec = DeclareDivisions(new GetoptSpec(COMMAND_DIVISIONS));
	s_ProfileSpec = DeclareProfile(new GetoptSpec(COMMAND_PROFILE));
	s_DivisionsSubSpec = DeclareDivisions(ETF2L_CreateCommandSpec(SUBCOMMAND_DIVISIONS));
	s_ProfileSubSpec = DeclareProfile(ETF2L_CreateCommandSpec(SUBCOMMAND_PROFILE));

	RegConsoleCmd(COMMAND_DIVISIONS, Command_Divisions,
	              "sm_div [target]: show the ETF2L team and division of everyone or of the target");
	RegConsoleCmd(COMMAND_PROFILE, Command_Profile, "sm_divdetail <target>: open the target's ETF2L profile");
}

/**
 * The subcommand div of sm_etf2l.
 */
void Commands_OnDivisionsSubcommand(int client, int args) {
	RunDivisions(client, ETF2L_ParseCommand(s_DivisionsSubSpec, client));
}

/**
 * The subcommand divdetail of sm_etf2l.
 */
void Commands_OnProfileSubcommand(int client, int args) {
	RunProfile(client, ETF2L_ParseCommand(s_ProfileSubSpec, client));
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

static Action Command_Divisions(int client, int args) {
	RunDivisions(client, Getopt_ParseCommand(s_DivisionsSpec, client));
	return Plugin_Handled;
}

static Action Command_Profile(int client, int args) {
	RunProfile(client, Getopt_ParseCommand(s_ProfileSpec, client));
	return Plugin_Handled;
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
	if (!s_CvarEnabled.BoolValue) {
		ETF2L_Reply(client, "{warning}%t", "Disabled");
		return;
	}

	int targets[MAXPLAYERS];
	int count;
	if (pattern[0] == '\0') {
		count = ClientInfo_ListHumans(targets, ClientPresence_InGame);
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
	if (!s_CvarEnabled.BoolValue) {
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
	FormatEx(url, sizeof(url), PROFILE_URL, record.id);
	if (client == 0) {
		ReplyToCommand(client, "%s", url); // no critic (ProhibitRawOutput) - a URL to copy, without the prefix
		return;
	}
	char title[32];
	FormatEx(title, sizeof(title), "%T", "Profile title", client);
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
