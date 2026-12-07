/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The command sm_etf2l_tournament_state, short sm_tournament, and the same
 * subcommand "tournament" of sm_etf2l, which the plugin registers while the
 * etf2l plugin runs: they tell whoever runs them the state of the match.
 * They are read with the getopt extension.
 */

#if defined _etf2l_tournament_state_commands_included
#endinput
#endif
#define _etf2l_tournament_state_commands_included

#include <getopt>
#include <etf2l-tournament-state/summary>

#define COMMAND_STATE "sm_etf2l_tournament_state"
#define COMMAND_STATE_SHORT "sm_tournament"
#define SUBCOMMAND_STATE "tournament"
#define DESCRIPTION_STATE "The state of the tournament match"

static GetoptSpec s_StateSpec;
static GetoptSpec s_StateShortSpec;
static GetoptSpec s_StateSubSpec;

/**
 * Declares and registers the commands.
 */
void Commands_Init() {
	s_StateSpec = DeclareState(new GetoptSpec(COMMAND_STATE));
	s_StateShortSpec = DeclareState(new GetoptSpec(COMMAND_STATE_SHORT));
	s_StateSubSpec = DeclareState(ETF2L_CreateCommandSpec(SUBCOMMAND_STATE));
	RegConsoleCmd(COMMAND_STATE, Command_State, "sm_etf2l_tournament_state: the state of the tournament match");
	RegConsoleCmd(COMMAND_STATE_SHORT, Command_StateShort, "sm_tournament: the state of the tournament match");
}

/**
 * The subcommand "tournament" of sm_etf2l.
 */
void Commands_OnStateSubcommand(int client, int args) {
	RunState(client, ETF2L_ParseCommand(s_StateSubSpec, client));
}

static GetoptSpec DeclareState(GetoptSpec spec) {
	spec.Description(DESCRIPTION_STATE);
	spec.Validate();
	return spec;
}

static Action Command_State(int client, int args) {
	RunState(client, Getopt_ParseCommand(s_StateSpec, client));
	return Plugin_Handled;
}

static Action Command_StateShort(int client, int args) {
	RunState(client, Getopt_ParseCommand(s_StateShortSpec, client));
	return Plugin_Handled;
}

// Takes the result of a parse, null when getopt has answered already.
static void RunState(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	delete opt;
	Summary_Tell(client);
}
