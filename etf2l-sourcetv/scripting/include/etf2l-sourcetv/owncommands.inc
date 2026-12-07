/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The plugin's own server commands. The plugin hooks tv_record,
 * tv_stoprecord and changelevel to see those of others, and runs them itself
 * through the command buffer, where its hooks see them too. Each command it
 * runs is counted until its hook takes it, so the hook lets exactly the
 * plugin's own through; the counts start afresh with every map, as the
 * command buffer does.
 */

#if defined _etf2l_sourcetv_owncommands_included
#endinput
#endif
#define _etf2l_sourcetv_owncommands_included

#define OWN_COMMAND_ARGUMENTS_LENGTH (PLATFORM_MAX_PATH + 8)

// The plugin's own commands still in the command buffer, by command name.
static StringMap s_PendingOwnCommands = null;

/**
 * Creates the list of the plugin's own commands.
 */
void OwnCommands_Init() {
	s_PendingOwnCommands = new StringMap();
}

/**
 * Forgets own commands the last map did not run.
 */
void OwnCommands_OnMapStart() {
	s_PendingOwnCommands.Clear();
}

/**
 * Runs the command with its arguments, formatted, as the plugin's own.
 */
void OwnCommands_Run(const char[] command, const char[] format, any ...) {
	char arguments[OWN_COMMAND_ARGUMENTS_LENGTH];
	VFormat(arguments, sizeof(arguments), format, 3);
	int pending = 0;
	s_PendingOwnCommands.GetValue(command, pending);
	s_PendingOwnCommands.SetValue(command, pending + 1);
	ServerCommand("%s %s", command, arguments);
}

/**
 * For the command's hook: whether the command it sees is one the plugin ran,
 * which it then no longer waits for.
 */
bool OwnCommands_Take(const char[] command) {
	int pending = 0;
	if (!s_PendingOwnCommands.GetValue(command, pending) || pending == 0) {
		return false;
	}
	s_PendingOwnCommands.SetValue(command, pending - 1);
	return true;
}
