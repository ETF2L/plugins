/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The configs check, answered by the etf2l-configs plugin: its last sync
 * left every ETF2L config as ETF2L's repository has it, an ETF2L config ran
 * on the map, and the server has every value that config sets. The
 * comparison with the repository is the one of the last sync, as it needs
 * git and cannot run while a player readies up.
 */

#if defined _etf2l_preflight_configs_included
#endinput
#endif
#define _etf2l_preflight_configs_included

#define CONFIGS_LIBRARY     "etf2l-configs"
#define CONFIGS_FILE_LENGTH 64
#define CONFIGS_SHA_LENGTH  48

/**
 * Whether the ETF2L configs are current and their values set.
 */
void Configs_Check(Verdict verdict) {
	if (!LibraryExists(CONFIGS_LIBRARY)) {
		Verdict_FailWithoutPlugin(verdict, CONFIGS_LIBRARY);
		return;
	}
	ETF2LConfigsSync sync;
	char revision[CONFIGS_SHA_LENGTH];
	if (!ETF2LConfigs_GetLastSync(sync, revision, sizeof(revision))) {
		Verdict_Fail(verdict, "Configs not synced");
		return;
	}
	if (sync != ETF2LConfigsSync_Synced) {
		Verdict_Fail(verdict, "Configs not current");
		return;
	}
	char file[CONFIGS_FILE_LENGTH];
	int differences;
	bool compared = ETF2LConfigs_CompareLastConfig(file, sizeof(file), differences);
	if (file[0] == '\0') {
		Verdict_Fail(verdict, "Configs none executed");
		return;
	}
	if (!compared) {
		Verdict_Fail(verdict, "Configs file missing", file);
		return;
	}
	if (differences > 0) {
		Verdict_Fail(verdict, "Configs values differ", file, differences);
		return;
	}
	Verdict_Pass(verdict);
}
