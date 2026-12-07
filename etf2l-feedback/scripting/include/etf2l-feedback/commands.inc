/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The command sm_etf2l_feedback, for root admins, and the same subcommand
 * "feedback" of sm_etf2l, which the plugin registers while the etf2l plugin
 * runs. Its options are read with the getopt extension.
 */

#if defined _etf2l_feedback_commands_included
#endinput
#endif
#define _etf2l_feedback_commands_included

#include <getopt>
#include <etf2l-feedback/report>

#define COMMAND_NAME "sm_etf2l_feedback"
#define SUBCOMMAND_NAME "feedback"
#define COMMAND_DESCRIPTION "Writes a report about the server for bug reports"

static GetoptSpec s_Spec;
static GetoptSpec s_SubSpec;

/**
 * Declares and registers the command.
 */
void Commands_Init() {
	s_Spec = DeclareCommand(new GetoptSpec(COMMAND_NAME));
	s_SubSpec = DeclareCommand(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegAdminCmd(COMMAND_NAME, Command_Feedback, ADMFLAG_ROOT, "sm_etf2l_feedback - " ... COMMAND_DESCRIPTION);
}

/**
 * The subcommand "feedback" of sm_etf2l.
 */
void Commands_OnFeedbackSubcommand(int client, int args) {
	RunCommand(client, ETF2L_ParseCommand(s_SubSpec, client));
}

static GetoptSpec DeclareCommand(GetoptSpec spec) {
	spec.Description(COMMAND_DESCRIPTION);
	spec.Option("no-hashes|n").Help("Leave out the SHA-256 of the files, which smcrypto computes");
	spec.Validate();
	return spec;
}

static Action Command_Feedback(int client, int args) {
	RunCommand(client, Getopt_ParseCommand(s_Spec, client));
	return Plugin_Handled;
}

// Takes the result of a parse, null when getopt has answered already.
static void RunCommand(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	bool withHashes = !opt.IsSet("no-hashes");
	delete opt;
	Report_Start(client, withHashes);
}
