/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of symmetry and mirrors: detection, mirrors with the other team's
 * style following their original, mirror all, the mirror panel, maps
 * without symmetry and the override in the map file.
 */

// Creates medal 1 and its mirror, medal 2, through the edit panel.
static void CreateMirrorOfFirst(int admin) {
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Create mirror");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Mirrored as medal #2, it is selected.");
}

public void Test_SymmetryIsDetectedFromTheSpawnPoints() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Symmetry and mirrors");
	Assert.ClientMenu(admin, "ETF2L - Symmetry and mirrors\nDetected: point around 0 0\nIn use: point around 0 0\n");
	Assert.ClientMenu(admin, "->2. Symmetry: auto\n->3. Center: auto (select for your position)\n");
}

public void Test_FlipYSymmetryIsDetected() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Assert.ClientMenu(admin, "Symmetry: flip_y at y = 0");
}

public void Test_MirrorIsOnTheOtherHalfWithTheOtherTeamsStyleAndThePaint() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_2014_6v6_1st_place --paint 5046 -- 300 100 50 0 30 0 50");
	CreateMirrorOfFirst(admin);
	Assert.ClientMenu(admin, "ETF2L - Medal #2, mirror of #1\n1st place (2014 design), BLU\n"
	                  ... "It follows its original: edit that instead.");
	AssertMapFileContains("\"2\"\n\t\t{\n\t\t\t\"mirror_of\"\t\t\"1\"\n\t\t}");
	int mirror = RequireMedalProp(2);
	Assert.Equal(GetProp(mirror, "m_nSkin"), 1, "BLU");
	int paint = FindPaint(2);
	Assert.Equal(GetProp(paint, "m_iItemDefinitionIndex"), 5046, "the original's paint");
	Assert.Equal(GetProp(paint, "m_iTeamNum"), TEAM_BLU, "BLU's half of the team paint");
	// Turned around 0 0: yaw 30 + 180, the table's rotation added.
	AssertAngles(mirror, 13.4, -150.0 + 13.1, -1.2);
	int original = RequireMedalProp(1);
	AssertVector(g_TeleportOrigin[mirror], -g_TeleportOrigin[original][0], -g_TeleportOrigin[original][1],
	             g_TeleportOrigin[original][2], "the mirror's origin");
}

public void Test_FlipYMirrorFacesTheMirroredDirection() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 300 100 50 10 30 0 50");
	CreateMirrorOfFirst(admin);
	int mirror = RequireMedalProp(2);
	AssertOrigin(mirror, 300.0, -100.0, 50.0);
	// The table's rotation, a yaw of 90, comes on top: the original's 30
	// becomes 120, the mirror's -30 becomes 60.
	Assert.FloatEqual(g_TeleportAngles[RequireMedalProp(1)][1], 120.0, TOLERANCE, "the original's yaw");
	Assert.FloatEqual(g_TeleportAngles[mirror][1], 60.0, TOLERANCE, "the mirror's yaw");
	Assert.FloatEqual(g_TeleportAngles[mirror][2], g_TeleportAngles[RequireMedalProp(1)][2], TOLERANCE,
	                  "tilted forward as the original");
}

public void Test_MirrorFollowsItsOriginal() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 300 100 50 0 0 0 50");
	CreateMirrorOfFirst(admin);
	Runner.SelectMenuItem(admin, "Edit original #1");
	Runner.SelectMenuItem(admin, "Move...");
	Runner.SelectMenuItem(admin, "Forward");
	AssertOrigin(RequireMedalProp(2), -316.0, -100.0, 50.0);
}

public void Test_MirrorUnlinkedBecomesAMedalOfItsOwn() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_2014_6v6_1st_place -- 300 100 50 0 0 0 50");
	CreateMirrorOfFirst(admin);
	Runner.SelectMenuItem(admin, "Unlink");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Medal #2 no longer mirrors #1.");
	Assert.ClientMenu(admin, "ETF2L - Medal #2\n");
	AssertCommandSays("sm_etf2l_branding medal list",
	                  "#2: etf2l_2014_6v6_1st_place --style blu --paint 0 -- -300 -100 50 0 180 0 50");
}

public void Test_DeletingAnOriginalDeletesItsMirror() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 300 100 50 0 0 0 50");
	CreateMirrorOfFirst(admin);
	AssertCommandSays("sm_etf2l_branding medal remove 1", "Deleted medal #1 and its mirror #2.");
	Assert.Equal(CountLive("prop_dynamic"), 0, "both are gone");
}

public void Test_MirrorOnTheCentreLineIsRefused() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 5 0 50 0 0 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Create mirror");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Not mirrored: its mirror would cover it.");
	Assert.Equal(CountLive("prop_dynamic"), 1, "no mirror");
}

public void Test_MirrorAllCreatesTheMissingMirrors() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 300 100 50 0 0 0 50");
	AddMedal("etf2l_highlander_medal -- 5 0 50 0 0 0 50");
	AddMedal("etf2l_sixs_placement_2012 -- 0 500 50 0 0 0 50");
	AddMedal("etf2l_sixs_placement_2012 -- 0 -500 50 0 0 0 50");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Symmetry and mirrors");
	Runner.SelectMenuItem(admin, "Mirror all medals");
	Assert.ClientMenu(admin, "ETF2L - Mirror all medals (point around 0 0)?\nNew mirrors: 1\n"
	                  ... "Skipped: on the centre line 1, already there 2\n");
	Runner.SelectMenuItem(admin, "Yes, create the mirrors");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Mirrors created: 1.");
	Assert.ClientMenu(admin, "ETF2L - Symmetry and mirrors");
	AssertOrigin(RequireMedalProp(5), -300.0, -100.0, 50.0);
	Assert.Equal(CountLive("prop_dynamic"), 5, "one mirror more");
}

public void Test_NoSymmetryLeavesMirrorsInTheFileButNotShown() {
	int admin = ConnectEditor("tobi");
	RequireMedalProp(1);
	Assert.Equal(FindMedalProp(2), -1, "the mirror is not shown");
	OpenMedals(admin);
	Assert.ClientMenu(admin, "Symmetry: none, mirrors are not shown\nMirrors not shown (no symmetry): 1\n");
	Runner.SelectMenuItem(admin, "List medals");
	Assert.ClientMenu(admin, "#2 mirror of #1, not shown");
	Runner.SelectMenuItem(admin, "#1 ");
	Runner.SelectMenuItem(admin, "Select mirror #2");
	Assert.ClientMenu(admin, "Not shown: the map has no symmetry.");
	Assert.ClientMenu(admin, "\n2. Unlink (make it a medal of its own)\n", "greyed out");
}

public void Test_NoSymmetryRefusesNewMirrors() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 300 100 50 0 0 0 50");
	OpenEdit(admin, 3);
	Runner.SelectMenuItem(admin, "Create mirror");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "The map has no symmetry: set one in Symmetry and mirrors.");
}

public void Test_SymmetryOverrideIsSavedInTheMapFile() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 300 100 50 0 0 0 50");
	CreateMirrorOfFirst(admin);
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Symmetry and mirrors");
	Runner.SelectMenuItem(admin, "Symmetry: auto");
	Assert.ClientMenu(admin, "->2. Symmetry: point");
	Runner.SelectMenuItem(admin, "Symmetry: point");
	Assert.ClientMenu(admin, "In use: flip_x at x = 0");
	AssertMapFileContains("\"symmetry\"\n\t{\n\t\t\"type\"\t\t\"flip_x\"\n\t}");
	AssertOrigin(RequireMedalProp(2), -300.0, 100.0, 50.0);
	float eyes[3] = {40.0, 0.0, 64.0};
	SetEyes(admin, eyes, NULL_VECTOR);
	Runner.SelectMenuItem(admin, "Center: auto");
	Assert.ClientMenu(admin, "->3. Center: 40 0 (select for auto)");
	AssertMapFileContains("\"center\"\t\t\"40 0\"");
	AssertOrigin(RequireMedalProp(2), -220.0, 100.0, 50.0);
}
