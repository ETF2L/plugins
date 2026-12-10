/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Configs API for other plugins: the etf2l-configs plugin (library
 * "etf2l-configs") tells through a forward when a sync of the ETF2L configs
 * ends, whatever started it (the plugin's start, its timer, a waiting
 * deployment or sm_etf2l_configs update), and answers how the last sync
 * ended and whether the server runs with the values of the ETF2L config
 * executed last on the map.
 */

#if defined _etf2l_configs_included
#endinput
#endif
#define _etf2l_configs_included

/** How a sync of the ETF2L configs ended. */
enum ETF2LConfigsSync {
	ETF2LConfigsSync_Synced = 0, // the target revision is deployed: every managed file is ETF2L's
	ETF2LConfigsSync_Waiting,    // a match runs: the deployment waits for its end
	ETF2LConfigsSync_Failed      // fetching, picking the target or writing a file failed; the next sync tries again
};

/**
 * A sync of the ETF2L configs ended. For ETF2LConfigsSync_Synced the state
 * file already names the revision as deployed.
 *
 * @param result    How it ended.
 * @param revision  The commit it deployed or was to deploy, the full SHA;
 *                  empty when it failed before picking one.
 */
forward void ETF2LConfigs_OnSyncDone(ETF2LConfigsSync result, const char[] revision);

/**
 * How the last sync of the ETF2L configs ended, as ETF2LConfigs_OnSyncDone
 * told it.
 *
 * @param result    How it ended.
 * @param revision  The commit it deployed or was to deploy, the full SHA;
 *                  empty when it failed before picking one.
 * @return          False when no sync ended since the plugin loaded (result
 *                  and revision are untouched then).
 */
native bool ETF2LConfigs_GetLastSync(ETF2LConfigsSync &result, char[] revision, int maxlength);

/**
 * Compares the values the ETF2L config executed last on the map sets,
 * through every ETF2L config it executes, with the cvars of the server, as
 * sm_etf2l_configs check does. Cvars the server does not have are not
 * counted.
 *
 * @param config       The file name of that config, such as
 *                     "etf2l_6v6_5cp.cfg"; empty when no ETF2L config ran on
 *                     the map.
 * @param differences  The number of values that differ on the server.
 * @return             False when no ETF2L config ran on the map or the game
 *                     does not find its file (differences is untouched
 *                     then).
 */
native bool ETF2LConfigs_CompareLastConfig(char[] config, int maxlength, int &differences);

public SharedPlugin __pl_etf2l_configs = {
	name = "etf2l-configs",
	file = "etf2l-configs.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public void __pl_etf2l_configs_SetNTVOptional() {
	MarkNativeAsOptional("ETF2LConfigs_GetLastSync");
	MarkNativeAsOptional("ETF2LConfigs_CompareLastConfig");
}
#endif
