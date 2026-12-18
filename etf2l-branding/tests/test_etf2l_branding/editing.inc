/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the edit panels of a selected medal: move, rotate, height,
 * style, paint, duplicate and delete.
 */

// Checks medal 1 through medal list, as the arguments of medal add.
static void AssertMedal(const char[] arguments) {
	char line[256];
	FormatEx(line, sizeof(line), "#1: %s", arguments);
	AssertCommandSays("sm_etf2l_branding medal list", line);
}

public void Test_EditMoveFollowsTheView() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Move...");
	Assert.ClientMenu(admin, "ETF2L - Move medal #1");
	Assert.ClientMenu(admin, "Directions follow your view.");
	Runner.SelectMenuItem(admin, "Forward");
	Runner.SelectMenuItem(admin, "Left");
	Runner.SelectMenuItem(admin, "Up");
	AssertMedal("etf2l_sixs_placement_2012 --style bronze --paint 0 -- 16 16 116 0 0 0 50");
	float eyes[3] = {0.0, 0.0, 64.0};
	float angles[3] = {0.0, 90.0, 0.0};
	SetEyes(admin, eyes, angles);
	Runner.SelectMenuItem(admin, "Forward");
	AssertMedal("etf2l_sixs_placement_2012 --style bronze --paint 0 -- 16 32 116 0 0 0 50");
	Assert.ClientMenu(admin, "ETF2L - Move medal #1", "the panel stays");
}

public void Test_EditMoveStepCycles() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Move...");
	Assert.ClientMenu(admin, "->8. Step: 16 units");
	Runner.SelectMenu(admin, 8);
	Assert.ClientMenu(admin, "->8. Step: 64 units");
	Runner.SelectMenu(admin, 8);
	Assert.ClientMenu(admin, "->8. Step: 1 units");
	Runner.SelectMenuItem(admin, "Down");
	AssertMedal("etf2l_sixs_placement_2012 --style bronze --paint 0 -- 0 0 99 0 0 0 50");
}

public void Test_EditMoveToTheAim() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 0 0 100 0 45 0 50");
	SetAimAt(0.0, 300.0, 50.0, 0.0, -1.0, 0.0);
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Move...");
	Runner.SelectMenuItem(admin, "Move to my aim");
	// Its back 1 unit off the wall: depth 2 at five times the size.
	AssertMedal("etf2l_highlander_medal --style winner --paint 0 -- 0 289 50 0 -90 0 50");
}

public void Test_EditRotateTurnsByTheStep() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 170 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Rotate...");
	Assert.ClientMenu(admin, "ETF2L - Rotate medal #1");
	Assert.ClientMenu(admin, "Angles: 0 170 0");
	Runner.SelectMenuItem(admin, "Turn left");
	Runner.SelectMenuItem(admin, "Tilt forward");
	Runner.SelectMenuItem(admin, "Roll left");
	AssertMedal("etf2l_sixs_placement_2012 --style bronze --paint 0 -- 0 0 100 15 -175 -15 50");
	Runner.SelectMenuItem(admin, "Step: 15 degrees");
	Assert.ClientMenu(admin, "Step: 45 degrees");
	Runner.SelectMenuItem(admin, "Turn right");
	AssertMedal("etf2l_sixs_placement_2012 --style bronze --paint 0 -- 0 0 100 15 140 -15 50");
}

public void Test_EditRotateAlignsToTheAimedSurfaceWithoutMoving() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 10 20 30 0 0 0 50");
	SetAimAt(500.0, 0.0, 50.0, 0.0, 1.0, 0.0);
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Rotate...");
	Runner.SelectMenuItem(admin, "Align to the aimed surface");
	AssertMedal("etf2l_sixs_placement_2012 --style bronze --paint 0 -- 10 20 30 0 90 0 50");
}

public void Test_EditHeightByStepsAndPresets() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Height...");
	Assert.ClientMenu(admin, "ETF2L - Height of medal #1");
	Assert.ClientMenu(admin, "->1. Taller by 10 units\n->2. Shorter by 10 units\n->3. Step: 10 units\n"
	                  ... "->4. 25 units\n->5. 50 units\n->6. 100 units\n->7. 200 units\n");
	Runner.SelectMenu(admin, 1);
	Assert.ClientMenu(admin, "Height: 60 units");
	Runner.SelectMenu(admin, 7);
	Assert.ClientMenu(admin, "Height: 200 units");
	AssertScale(RequireMedalProp(1), SquareRoot(200.0 / 6.2));
}

public void Test_EditHeightCannotGoBelowOneUnit() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 5");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Height...");
	Assert.ClientMenu(admin, "\n2. Shorter by 10 units\n", "greyed out");
}

public void Test_EditStyleSwitchesTheSkin() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Style...");
	Assert.ClientMenu(admin, "ETF2L - Style of medal #1");
	Assert.ClientMenu(admin, "->1. Bronze (2012 design) (current)\n->2. Silver (2012 design)\n"
	                  ... "->3. Gold (2012 design)\n");
	Runner.SelectMenu(admin, 3);
	Assert.Equal(GetProp(RequireMedalProp(1), "m_nSkin"), 2, "gold");
	Assert.ClientMenu(admin, "->3. Gold (2012 design) (current)");
}

public void Test_EditStyleNamesTheTeamsOfAnEntry() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_2014_6v6_1st_place -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Style...");
	Assert.ClientMenu(admin, "->1. 1st place (2014 design), RED (current)\n->2. 1st place (2014 design), BLU\n");
}

public void Test_EditStyleIsGreyForALookWithOneStyle() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Assert.ClientMenu(admin, "\n4. Style...\n", "greyed out");
}

public void Test_EditPaintPaintsAndTakesItOff() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_2014_6v6_1st_place -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Paint...");
	Runner.SelectMenuItem(admin, "Team Spirit");
	Assert.ClientMenu(admin, "Height: 50 units, paint: Team Spirit");
	int paint = FindPaint(1);
	Assert.Equal(GetProp(paint, "m_iItemDefinitionIndex"), 5046, "the team paint");
	Assert.Equal(GetProp(paint, "m_iTeamNum"), TEAM_RED, "RED's half");
	Runner.SelectMenuItem(admin, "Paint...");
	Runner.SelectMenuItem(admin, "No paint");
	Assert.Equal(CountLive("tf_wearable"), 0, "the paint is gone");
	AssertMapFileContains("\"paint\"\t\t\"0\"");
}

public void Test_EditPaintIsGreyForALookWithoutPaint() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Assert.ClientMenu(admin, "\n5. Paint...\n", "greyed out");
}

public void Test_EditDuplicateAtAimCopiesTheMedal() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_2014_6v6_1st_place --style blu --paint 5027 -- 0 0 100 0 0 0 64");
	SetAimAt(500.0, 0.0, 128.0, -1.0, 0.0, 0.0);
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Duplicate at aim");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Copied as medal #2, it is selected.");
	Assert.ClientMenu(admin, "ETF2L - Medal #2");
	AssertCommandSays("sm_etf2l_branding medal list", "#2: etf2l_2014_6v6_1st_place --style blu --paint 5027 -- ");
	RequireMedalProp(1);
	Assert.Equal(GetProp(RequireMedalProp(2), "m_nSkin"), 1, "BLU");
}

public void Test_EditDeleteAsksFirst() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Delete...");
	Assert.ClientMenu(admin, "ETF2L - Delete medal #1?\nBronze (2012 design)\nThis cannot be undone.");
	Runner.SelectMenuItem(admin, "No, keep it");
	Assert.ClientMenu(admin, "ETF2L - Medal #1");
	RequireMedalProp(1);
	Runner.SelectMenuItem(admin, "Delete...");
	Runner.SelectMenuItem(admin, "Yes, delete it");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Deleted medal #1.");
	Assert.ClientMenu(admin, "ETF2L - Medals on cp_badlands: 0");
	Assert.Equal(FindMedalProp(1), -1, "gone");
}

public void Test_EditOfAMedalDeletedMeanwhile() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	AssertCommandSays("sm_etf2l_branding medal remove 1", "Deleted medal #1.");
	Runner.SelectMenuItem(admin, "Move...");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "The selected medal no longer exists.");
	Assert.ClientMenu(admin, "ETF2L - Medals on cp_badlands: 0");
}
