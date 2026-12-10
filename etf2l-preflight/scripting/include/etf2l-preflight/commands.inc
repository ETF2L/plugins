/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The command sm_etf2l_preflight, short sm_preflight, and the same
 * subcommand "preflight" of sm_etf2l, which the plugin registers while the
 * etf2l plugin runs: they run the checks once for whoever asks. A player
 * gets the checklist panel, and the checklist with every reason in their
 * console, both from that run; the server console gets the checklist as
 * text. A client that is connected but not in game yet gets nothing, as
 * SourceMod can send it neither console text nor a panel before. They are
 * read with the getopt extension.
 */

#if defined _etf2l_preflight_commands_included
#endinput
#endif
#define _etf2l_preflight_commands_included

#include <getopt>

#define COMMAND_PREFLIGHT       "sm_etf2l_preflight"
#define COMMAND_PREFLIGHT_SHORT "sm_preflight"
#define SUBCOMMAND_PREFLIGHT    "preflight"
#define DESCRIPTION_PREFLIGHT   "The checks a team must pass before it can ready up"

static GetoptSpec s_Spec;
static GetoptSpec s_ShortSpec;
static GetoptSpec s_SubSpec;

/**
 * Declares and registers the commands.
 */
void Commands_Init() {
	s_Spec = Declare(new GetoptSpec(COMMAND_PREFLIGHT));
	s_ShortSpec = Declare(new GetoptSpec(COMMAND_PREFLIGHT_SHORT));
	s_SubSpec = Declare(ETF2L_CreateCommandSpec(SUBCOMMAND_PREFLIGHT));
	RegConsoleCmd(COMMAND_PREFLIGHT, Command_Preflight, "sm_etf2l_preflight: " ... DESCRIPTION_PREFLIGHT);
	RegConsoleCmd(COMMAND_PREFLIGHT_SHORT, Command_Preflight, "sm_preflight: " ... DESCRIPTION_PREFLIGHT);
}

/**
 * The subcommand "preflight" of sm_etf2l.
 */
void Commands_OnPreflightSubcommand(int client, int args) {
	if (!CanAnswer(client)) {
		return;
	}
	Run(client, ETF2L_ParseCommand(s_SubSpec, client));
}

static GetoptSpec Declare(GetoptSpec spec) {
	spec.Description(DESCRIPTION_PREFLIGHT);
	spec.Validate();
	return spec;
}

// Whether the client can be shown anything: the server console, or a
// client in game.
static bool CanAnswer(int client) {
	return client == 0 || IsClientInGame(client);
}

// sm_etf2l_preflight and sm_preflight, each read with its own spec.
static Action Command_Preflight(int client, int args) {
	if (!CanAnswer(client)) {
		return Plugin_Handled;
	}
	char command[sizeof(COMMAND_PREFLIGHT)];
	GetCmdArg(0, command, sizeof(command));
	GetoptSpec spec = StrEqual(command, COMMAND_PREFLIGHT_SHORT, false) ? s_ShortSpec : s_Spec;
	Run(client, Getopt_ParseCommand(spec, client));
	return Plugin_Handled;
}

// Takes the result of a parse, null when getopt has answered already.
static void Run(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	delete opt;
	Checklist checklist;
	Checklist_RunForViewer(client, checklist);
	if (client == 0) {
		Report_Print(checklist, client, ReportTo_Reply);
		return;
	}
	Report_Print(checklist, client, ReportTo_Console);
	Panel_Show(client, checklist);
}
