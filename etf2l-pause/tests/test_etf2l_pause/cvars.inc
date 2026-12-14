/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The cvars with their defaults and the config file.
 */

public void Test_CvarsHaveTheirDefaults() {
	static const char defaults[][][] = {
		{"sm_etf2l_pause_freeze", "1"},
		{"sm_etf2l_pause_countdown", "5"},
		{"sm_etf2l_pause_join", "1"},
		{"sm_etf2l_pause_manual_limit", "-1"},
		{"sm_etf2l_pause_auto_limit", "-1"},
		{"sm_etf2l_pause_limit", "-1"},
		{"sm_etf2l_pause_length", "0"},
		{"sm_etf2l_pause_length_total", "0"},
		{"sm_etf2l_pause_agree", "0"},
		{"sm_etf2l_pause_agree_min", "3"},
		{"sm_etf2l_pause_auto", "0"},
		{"sm_etf2l_pause_auto_cooldown", "60"},
		{"sm_etf2l_pause_ready", "0"},
		{"sm_etf2l_pause_extra", "0"},
		{"sm_etf2l_pause_extra_after", "2700"},
		{"sm_etf2l_pause_extra_length", "300"},
	};
	for (int i = 0; i < sizeof(defaults); i++) {
		ConVar cvar = FindConVar(defaults[i][0]);
		Assert.True(cvar != null, "%s exists", defaults[i][0]);
		char value[16];
		cvar.GetDefault(value, sizeof(value));
		Assert.StrEqual(value, defaults[i][1], "the default of %s", defaults[i][0]);
	}
}

public void Test_ConfigFileIsWritten() {
	Assert.True(FileExists("cfg/sourcemod/etf2l-pause.cfg"), "cfg/sourcemod/etf2l-pause.cfg");
}
