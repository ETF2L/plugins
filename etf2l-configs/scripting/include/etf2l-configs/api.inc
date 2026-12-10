/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The library and natives of include/etf2l-configs.inc: how the last sync
 * ended, and the settings comparison of the ETF2L config executed last on
 * the map.
 */

#if defined _etf2l_configs_api_included
#endinput
#endif
#define _etf2l_configs_api_included

static bool s_HasSyncEnded;
static ETF2LConfigsSync s_LastResult;
static char s_LastRevision[SHA_LENGTH];

/**
 * Registers the library and its natives.
 */
void Api_Init() {
	RegPluginLibrary("etf2l-configs");
	CreateNative("ETF2LConfigs_GetLastSync", Native_GetLastSync);
	CreateNative("ETF2LConfigs_CompareLastConfig", Native_CompareLastConfig);
}

/**
 * Keeps how a sync ended for ETF2LConfigs_GetLastSync.
 */
void Api_RecordSync(ETF2LConfigsSync result, const char[] revision) {
	s_HasSyncEnded = true;
	s_LastResult = result;
	strcopy(s_LastRevision, sizeof(s_LastRevision), revision);
}

static any Native_GetLastSync(Handle plugin, int numParams) {
	if (!s_HasSyncEnded) {
		return false;
	}
	SetNativeCellRef(1, s_LastResult);
	SetNativeString(2, s_LastRevision, GetNativeCell(3));
	return true;
}

static any Native_CompareLastConfig(Handle plugin, int numParams) {
	int maxlength = GetNativeCell(2);
	if (g_LastExec[0] == '\0') {
		SetNativeString(1, "", maxlength);
		return false;
	}
	char file[CONFIG_NAME_LENGTH];
	Settings_ConfigFile(g_LastExec, file, sizeof(file));
	SetNativeString(1, file, maxlength);

	SettingsReading reading;
	Settings_Begin(reading);
	if (!Settings_Read(g_LastExec, reading, Names_IsEtf2lConfig)) {
		Settings_End(reading);
		return false;
	}
	ArrayList differences = new ArrayList(sizeof(SettingDifference));
	ArrayList unknown = new ArrayList(ByteCountToCells(SETTING_NAME_LENGTH));
	Settings_Compare(reading, differences, unknown);
	SetNativeCellRef(3, differences.Length);
	Settings_End(reading);
	delete differences;
	delete unknown;
	return true;
}
