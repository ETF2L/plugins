/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Configs API for other plugins: the etf2l-configs plugin tells
 * through a forward when a sync of the ETF2L configs ends, whatever started
 * it (the plugin's start, its timer, a waiting deployment or
 * sm_etf2l_configs update).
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
