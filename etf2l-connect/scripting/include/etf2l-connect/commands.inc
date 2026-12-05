/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The commands: sm_connect and sm_sdr (!connect, !sdr) run the action
 * address, sm_sdr_me (!sdr_me) the action sdr, sm_stv (!stv) the action stv.
 * sm_etf2l_connect and the subcommand "connect" of sm_etf2l, read with the
 * getopt extension, run the action their command names; without a command
 * a player gets the Connect menu, the server console the info. What the
 * actions do and when they are refused is in actions.inc.
 */

#if defined _etf2l_connect_commands_included
#endinput
#endif
#define _etf2l_connect_commands_included

#define COMMAND_NAME "sm_etf2l_connect"
#define SUBCOMMAND_NAME "connect"
#define COMMAND_DESCRIPTION "The connect commands, direct and through SDR, the reconnect through SDR and the server's state"
#define SUBCOMMAND_LENGTH 16

static GetoptSpec s_Spec;
static GetoptSpec s_SubSpec;

void Commands_Init() {
	RegConsoleCmd("sm_connect", Command_Connect, "Shows the server's connect commands, direct and through SDR");
	RegConsoleCmd("sm_sdr", Command_Connect,
	              "Shows the server's connect commands, direct and through SDR, as !connect");
	RegConsoleCmd("sm_sdr_me", Command_SdrMe, "Offers to reconnect to the server through SDR");
	RegConsoleCmd("sm_stv", Command_Stv, "Shows the SourceTV connect commands through SDR and direct");
	s_Spec = DeclareCommands(new GetoptSpec(COMMAND_NAME));
	s_SubSpec = DeclareCommands(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegConsoleCmd(COMMAND_NAME, Command_Etf2lConnect,
	              "sm_etf2l_connect [info|address|sdr|stv] - " ... COMMAND_DESCRIPTION);
}

// The subcommand "connect" of sm_etf2l; the etf2l plugin forgets it when it
// is reloaded.
void Commands_RegisterWithEtf2l() {
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Subcommand_Connect, COMMAND_DESCRIPTION);
}

static GetoptSpec DeclareCommands(GetoptSpec spec) {
	spec.Description(COMMAND_DESCRIPTION);
	Actions_DeclareCommands(spec);
	spec.CommandRequired(false);
	spec.Validate();
	return spec;
}

static Action Command_Connect(int client, int args) {
	Actions_Perform(client, ConnectAction_Address);
	return Plugin_Handled;
}

static Action Command_Stv(int client, int args) {
	Actions_Perform(client, ConnectAction_Stv);
	return Plugin_Handled;
}

static Action Command_SdrMe(int client, int args) {
	Actions_Perform(client, ConnectAction_Sdr);
	return Plugin_Handled;
}

static Action Command_Etf2lConnect(int client, int args) {
	RunCommand(client, Getopt_ParseCommand(s_Spec, client));
	return Plugin_Handled;
}

static void Subcommand_Connect(int client, int args) {
	RunCommand(client, ETF2L_ParseCommand(s_SubSpec, client));
}

// Runs what a parsed command line asks for; null when getopt has answered
// already.
static void RunCommand(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	char command[SUBCOMMAND_LENGTH];
	opt.GetCommand(command, sizeof(command));
	delete opt;

	if (command[0] == '\0') {
		if (client == 0) {
			Actions_Perform(client, ConnectAction_Info);
		} else {
			Menu_ShowConnect(client);
		}
		return;
	}
	ConnectAction action;
	if (!Actions_FromName(command, action)) {
		ThrowError("getopt accepted the command \"%s\", which is no action", command);
	}
	Actions_Perform(client, action);
}
