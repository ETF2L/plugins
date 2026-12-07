/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The commands: sm_etf2l_configs, and the same subcommand "config" of
 * sm_etf2l, read with the getopt extension, and sm_config, which opens the
 * panel.
 */

#if defined _etf2l_configs_commands_included
#endinput
#endif
#define _etf2l_configs_commands_included

// The specs of sm_etf2l_configs and of the subcommand "config" of sm_etf2l:
// the same declarations under two names.
static GetoptSpec s_Spec;
static GetoptSpec s_SubSpec;

/**
 * Declares and registers sm_etf2l_configs and sm_config.
 */
void Commands_Init() {
	s_Spec = DeclareCommands(new GetoptSpec(COMMAND_NAME));
	s_SubSpec = DeclareCommands(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegConsoleCmd(COMMAND_NAME, Command_Configs,
	              "sm_etf2l_configs [status|changelog|check|update|load] - the ETF2L configs: current?, changes, "
	              ... "settings, update now, load");
	RegConsoleCmd(PANEL_COMMAND_NAME, Command_Panel, "sm_config - opens the panel of the ETF2L configs");
}

/**
 * Declares the command line of sm_etf2l_configs on a spec: a command per
 * action, none for the panel in game and the status in the console.
 */
static GetoptSpec DeclareCommands(GetoptSpec spec) {
	spec.Description("The ETF2L configs: whether they are current, changes, settings and loading");
	spec.Command("status").Description("Whether the files are those of the repository; the default in the console");
	spec.Command("update").Description("Fetches the ETF2L configs and deploys them now (config flag)");

	GetoptLevel changelog = spec.Command("changelog");
	changelog.Description("The newest changes of the ETF2L configs on this server");
	GetoptOption count = changelog.Option("count|n", "int");
	char countDefault[4];
	IntToString(CHANGELOG_DEFAULT, countDefault, sizeof(countDefault));
	count.Default(countDefault).Min(1).Max(CHANGELOG_MOST).Help("Changes to list");
	changelog.Example("The ten newest changes", "-n 10");

	GetoptLevel check = spec.Command("check").Description("Compares the values an ETF2L config sets with the server's");
	check.Arg("config").Help("The ETF2L config, such as etf2l_6v6_5cp; without, the one executed last on this map");
	check.Example("The settings of 6v6 on 5CP maps", "etf2l_6v6_5cp");

	GetoptLevel load = spec.Command("load").Description("Loads an ETF2L config (config flag); refused during a match");
	load.Arg("config").Required().Help(
		"The ETF2L config, such as etf2l_6v6_5cp, or 6v6 or 9v9 for the one of the map's mode");
	load.Example("6v6 in the mode of the current map", "6v6");
	load.Example("Ultiduo", "etf2l_ultiduo");

	spec.CommandRequired(false);
	spec.Validate();
	return spec;
}

static Action Command_Configs(int client, int args) {
	RunCommand(client, Getopt_ParseCommand(s_Spec, client), false);
	return Plugin_Handled;
}

/**
 * The subcommand "config" of sm_etf2l.
 */
void Commands_OnConfigSubcommand(int client, int args) {
	RunCommand(client, ETF2L_ParseCommand(s_SubSpec, client), true);
}

static Action Command_Panel(int client, int args) {
	if (client == 0) {
		ETF2L_Reply(client, "{warning}%t", "Panel in game only");
		return Plugin_Handled;
	}
	Panel_Show(client, false);
	return Plugin_Handled;
}

/**
 * Runs what a parsed command line asks for; null when getopt has answered
 * already. No command opens the panel in game, its 0 going back to the menu
 * of sm_etf2l when the command was its subcommand, and is the status in the
 * server console.
 */
static void RunCommand(int client, GetoptResult opt, bool viaEtf2l) {
	if (opt == null) {
		return;
	}
	ETF2LAsker asker;
	ETF2L_AskerOfCommand(client, asker);

	char command[16];
	opt.GetCommand(command, sizeof(command));
	GetoptResult level = opt.Subcommand;
	delete opt;

	char config[CONFIG_NAME_LENGTH];
	if (StrEqual(command, "changelog")) {
		Answers_AskChangelog(asker, level.GetInt("count"));
	} else if (StrEqual(command, "check")) {
		level.GetString("config", config, sizeof(config));
		Answers_CheckSettings(asker, config);
	} else if (StrEqual(command, "load")) {
		level.GetString("config", config, sizeof(config));
		Load_Config(client, asker, config);
	} else if (StrEqual(command, "update")) {
		Commands_Update(client, asker);
	} else if (command[0] == '\0' && client != 0) {
		Panel_Show(client, viaEtf2l);
	} else {
		Answers_AskStatus(asker);
	}
	delete level;
}

/**
 * Starts an update for the client (0: the server console), whose answers
 * go to the asker; refused without the config flag, during a match,
 * without the repository or while a sync runs.
 */
void Commands_Update(int client, ETF2LAsker asker) {
	if (!Load_MayUpdate(client)) {
		ETF2L_Answer(asker, "{error}%t", "No Access");
		return;
	}
	if (ETF2LTournament.IsInMatch()) {
		ETF2L_Answer(asker, "{warning}%t", "Update refused");
		return;
	}
	if (g_Repo == null) {
		ETF2L_Answer(asker, "{error}%t", "Repository unavailable");
		return;
	}
	if (!Sync_Start(Sync_Command)) {
		ETF2L_Answer(asker, "{warning}%t", "Update busy");
		return;
	}
	g_SyncAsker = asker;
	ETF2L_Answer(asker, "{muted}%t", "Update started");
}
