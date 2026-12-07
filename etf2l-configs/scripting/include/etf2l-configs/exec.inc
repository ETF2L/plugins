/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The ETF2L config executed last on this map, which the settings check
 * compares when it is given none: the first one of the last tick that
 * executed any, the outermost of an exec chain.
 */

#if defined _etf2l_configs_exec_included
#endinput
#endif
#define _etf2l_configs_exec_included

/**
 * Listens to exec.
 */
void Exec_Init() {
	AddCommandListener(OnExec, "exec");
}

/**
 * Forgets the config executed last, at the end of a map.
 */
void Exec_OnMapEnd() {
	g_LastExec[0] = '\0';
	g_LastExecTick = -1;
}

static Action OnExec(int client, const char[] command, int argc) {
	if (client != 0 || argc < 1) {
		return Plugin_Continue;
	}
	char config[CONFIG_NAME_LENGTH];
	GetCmdArg(1, config, sizeof(config));
	if (!Names_IsEtf2lConfig(config)) {
		return Plugin_Continue;
	}

	int tick = GetGameTickCount();
	if (tick == g_LastExecTick) {
		return Plugin_Continue;
	}
	g_LastExecTick = tick;
	strcopy(g_LastExec, sizeof(g_LastExec), config);
	return Plugin_Continue;
}
