/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The commands sm_etf2l_team and sm_team, and the same subcommand "team" of
 * sm_etf2l, which the plugin registers while the etf2l plugin runs: they
 * open the Team panels. They are read with the getopt extension.
 */

#if defined _etf2l_team_commands_included
#endinput
#endif
#define _etf2l_team_commands_included

#include <getopt>
#include <etf2l-team/panels>

#define SUBCOMMAND_TEAM "team"
#define DESCRIPTION_TEAM "The ETF2L team of this server: members, results, fixtures and player history"

// The specs of sm_etf2l_team, sm_team and the subcommand of sm_etf2l.
static GetoptSpec s_TeamSpec;
static GetoptSpec s_ShortSpec;
static GetoptSpec s_SubSpec;

/**
 * Declares and registers the commands.
 */
void Commands_Init() {
	s_TeamSpec = DeclareTeamCommand(new GetoptSpec("sm_etf2l_team"));
	s_ShortSpec = DeclareTeamCommand(new GetoptSpec("sm_team"));
	s_SubSpec = DeclareTeamCommand(ETF2L_CreateCommandSpec(SUBCOMMAND_TEAM));
	RegConsoleCmd("sm_etf2l_team", Command_Team, "sm_etf2l_team: open the Team panel of this server's ETF2L team");
	RegConsoleCmd("sm_team", Command_Team, "sm_team: open the Team panel of this server's ETF2L team");
}

/**
 * The subcommand "team" of sm_etf2l.
 */
void Commands_OnTeamSubcommand(int client, int args) {
	GetoptResult opt = ETF2L_ParseCommand(s_SubSpec, client);
	if (opt != null) {
		delete opt;
		Commands_OpenPanels(client, true);
	}
}

/**
 * Opens the panels for a player; isReply answers in the command's place,
 * else in chat. The server console and a client still connecting, whose
 * commands the engine runs before it is in game, get no panel.
 */
void Commands_OpenPanels(int client, bool isReply) {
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

static GetoptSpec DeclareTeamCommand(GetoptSpec spec) {
	spec.Description(DESCRIPTION_TEAM);
	spec.Validate();
	return spec;
}

static Action Command_Team(int client, int args) {
	char command[32];
	GetCmdArg(0, command, sizeof(command));
	GetoptResult opt = Getopt_ParseCommand(StrEqual(command, "sm_team", false) ? s_ShortSpec : s_TeamSpec, client);
	if (opt != null) {
		delete opt;
		Commands_OpenPanels(client, true);
	}
	return Plugin_Handled;
}
