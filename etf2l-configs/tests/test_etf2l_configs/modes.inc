/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the mode of a map and of sm_etf2l_configs_autoload.
 */

// ------------------------------------------------------------------ modes

/** Changes the map and loads its mode config in a format as an admin, who is returned. */
int LoadOnMap(const char[] map, const char[] format = "6v6") {
	Settle();
	Runner.ChangeMap(map);
	int admin = ConnectConfigAdmin("tobi");
	char command[64];
	FormatEx(command, sizeof(command), "sm_etf2l_configs load %s", format);
	Command(admin, command);
	return admin;
}

public void Test_ModeComesFromTheEntitiesBeforeThePrefix() {
	AddEntity("tf_logic_koth");
	LoadOnMap("cp_granary");
	Assert.Equal(ExecCount("etf2l_6v6_koth"), 1, "a koth map by its entity");
}

public void Test_PointsOfOneTeamAreStopwatch() {
	Runner.MockNative("GetEntProp", Mock_GetEntProp);
	AddEntity("team_control_point", 2);
	AddEntity("team_control_point", 2);
	LoadOnMap("cp_gravelpit");
	Assert.Equal(ExecCount("etf2l_6v6_stopwatch"), 1, "attack and defend");
}

public void Test_PointsOfBothTeamsAre5cp() {
	Runner.MockNative("GetEntProp", Mock_GetEntProp);
	AddEntity("team_control_point", 2);
	AddEntity("team_control_point", 3);
	LoadOnMap("pl_fivepoints");
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 1, "both teams own points");
}

public void Test_UltiduoByNameHasOneConfigForEveryFormat() {
	AddEntity("tf_logic_koth");
	LoadOnMap("koth_ultiduo_r_b7", "9v9");
	Assert.Equal(ExecCount("etf2l_ultiduo"), 1, "the ultiduo config");
}

public void Test_ModeByThePrefixOfTheName() {
	LoadOnMap("koth_product_final");
	Assert.Equal(ExecCount("etf2l_6v6_koth"), 1, "koth_ is koth");
}

public void Test_MapOfAnUnknownModeLoadsNothing() {
	int admin = LoadOnMap("mge_training_v8");
	Assert.Equal(Etf2lExecCount(), 0, "nothing executed");
	Assert.ClientReceived(admin, RunnerMessage_Console,
	                      "There is no 6v6 ETF2L config for the mode of mge_training_v8.");
}

// --------------------------------------------------------------- autoload

public void Test_Autoload6v6LoadsTheModeConfigAtEveryMapStart() {
	Settle();
	Runner.ChangeMap("cp_process_f12");
	Settle();
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 1, "on a 5cp map");
	Runner.ChangeMap("koth_product_final");
	Settle();
	Assert.Equal(ExecCount("etf2l_6v6_koth"), 1, "on a koth map");
}

public void Test_Autoload6v6LoadsNothingWhileTheGameDoesNotFindTheConfigs() {
	Settle();
	Runner.ChangeMap("cp_process_f12");
	Settle();
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 0, "nothing loaded");
	Assert.True(LogHas("Not loading etf2l_6v6_5cp (sm_etf2l_configs_autoload 6v6)"), "logged");
}

public void Test_Autoload6v6LoadsNothingThatIsNotDeployed() {
	Settle();
	Assert.Equal(Etf2lExecCount(), 0, "the first map started before the first deployment");
}

public void Test_Autoload6v6LoadsNothingOnALateLoad() {
	Settle();
	Runner.Command("sm plugins reload etf2l-configs");
	Runner.Frames(2);
	Settle();
	Assert.Equal(ExecCount("etf2l_6v6_5cp"), 0, "a late load is no map start");
}

public void Test_Autoload9v9LoadsTheModeConfigInItsFormatAndLogsIt() {
	Settle();
	Runner.ChangeMap("cp_process_f12");
	Settle();
	Assert.Equal(ExecCount("etf2l_9v9_5cp"), 1, "the 9v9 config of a 5cp map");
	Assert.True(LogHas("Loading etf2l_9v9_5cp (sm_etf2l_configs_autoload 9v9)"), "logged with the cvar");
}

public void Test_AutoloadOfAnotherValueIsWarnedOnceAndLoadsNothing() {
	Settle();
	Runner.ChangeMap("cp_process_f12");
	Settle();
	Assert.Equal(Etf2lExecCount(), 0, "nothing executed");
	Assert.Equal(LogCount("sm_etf2l_configs_autoload is \"7v7\""), 1, "warned once");
}
