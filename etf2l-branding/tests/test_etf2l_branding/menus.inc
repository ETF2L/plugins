/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the branding panels: kinds, medals, the picker, creating and
 * selecting at aim, the list, reload and the marker.
 */

static void AimAtWall() {
	SetAimAt(500.0, 0.0, 128.0, -1.0, 0.0, 0.0);
}

public void Test_MenuOpensOnTheKindsOfBranding() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	Runner.ClientCommand(admin, "sm_etf2l_branding");
	Assert.ClientMenu(admin, "ETF2L - Branding on cp_badlands\n \n->1. Medals (1)\n");
}

public void Test_MedalsPanelHasTheActions() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Assert.ClientMenu(admin, "ETF2L - Medals on cp_badlands: 0");
	Assert.ClientMenu(admin, "Symmetry: point around 0 0");
	Assert.ClientMenu(admin, "->1. Create medal at aim\n->2. Select medal at aim\n->3. List medals (nearest first)\n"
	                  ... "->4. Symmetry and mirrors...\n->5. Reload the map file\n");
	Runner.SelectMenu(admin, 10);
	Assert.ClientMenu(admin, "ETF2L - Branding on cp_badlands", "0 goes back to the kinds");
}

public void Test_PickerEntriesSayWhatTheyWereAwardedFor() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "ETF2L");
	Runner.SelectMenuItem(admin, "6v6");
	Assert.ClientMenu(admin, "ETF2L - New medal: ETF2L, 6v6");
	Assert.ClientMenu(admin, "->1. Bronze (2012 design)\n    Premier Division Bronze, Seasons 8-17\n");
	Assert.ClientMenu(admin, "->3. Gold (2012 design)\n    Premier Division Gold, Seasons 8-17\n");
	Assert.ClientMenu(admin, "->4. 1st place (2014 design)\n    Premier Division Gold, Season 18\n");
}

public void Test_PickerCreatesAMedalOnTheAimedWall() {
	int admin = ConnectEditor("tobi");
	AimAtWall();
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "ETF2L");
	Runner.SelectMenuItem(admin, "6v6");
	Runner.SelectMenuItem(admin, "Gold (2012 design)");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Created medal #1, it is selected.");
	Assert.ClientMenu(admin, "ETF2L - Medal #1\nGold (2012 design)\nHeight: 50 units, paint: No paint\n");
	int prop = RequireMedalProp(1);
	Assert.Equal(GetProp(prop, "m_nSkin"), 2, "gold");
	// Flat against the wall, facing out of it: its back 1 unit off the wall.
	float depth = 0.3 * 50.0 / 6.2 + 1.0;
	AssertMapFileContains("\"angles\"\t\t\"0 180 0\"");
	float visible = 50.0 / 6.2;
	AssertOrigin(prop, 500.0 - depth, 0.0, 128.0 + 1.95 * visible);
	AssertAngles(prop, 0.0, 180.0, 0.0);
}

public void Test_PickerAsksForTheStyleOfAnEntryWithSeveral() {
	int admin = ConnectEditor("tobi");
	AimAtWall();
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "ETF2L");
	Runner.SelectMenuItem(admin, "6v6");
	Runner.SelectMenuItem(admin, "1st place (2014 design)");
	Assert.ClientMenu(admin, "ETF2L - New medal: 1st place (2014 design)");
	Assert.ClientMenu(admin, "->1. RED\n->2. BLU\n");
	Runner.SelectMenuItem(admin, "BLU");
	Assert.ClientMenu(admin, "1st place (2014 design), BLU");
	Assert.Equal(GetProp(RequireMedalProp(1), "m_nSkin"), 1, "BLU");
}

public void Test_NewMedalOnTheFloorStandsOnItFacingTheAdmin() {
	int admin = ConnectEditor("tobi");
	SetAimAt(100.0, 100.0, 0.0, 0.0, 0.0, 1.0);
	float eyes[3] = {100.0, 0.0, 64.0};
	SetEyes(admin, eyes, NULL_VECTOR);
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "ETF2L");
	Runner.SelectMenuItem(admin, "Highlander");
	Runner.SelectMenuItem(admin, "Highlander winner");
	AssertMapFileContains("\"origin\"\t\t\"100 100 26\"");
	AssertMapFileContains("\"angles\"\t\t\"0 -90 0\"");
}

public void Test_CreatingWithoutAnAimTellsTheAdmin() {
	int admin = ConnectEditor("tobi");
	AimAtNothing();
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "GWJ");
	Runner.SelectMenuItem(admin, "Cup");
	Runner.SelectMenuItem(admin, "Winners");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Aim at a wall, floor or ceiling to place the medal there.");
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medal");
	Assert.ClientMenu(admin, "ETF2L - New medal: GWJ, Cup", "the entries again");
}

public void Test_SelectAtAimSelectsTheMedalNearestTheCrosshair() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 500 100 64 0 180 0 50");
	AddMedal("etf2l_sixs_placement_2012 -- 500 -10 64 0 180 0 50");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Select medal at aim");
	Assert.ClientMenu(admin, "ETF2L - Medal #2");
}

public void Test_SelectAtAimWithoutAMedalThereTellsTheAdmin() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- -500 0 64 0 0 0 50");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Select medal at aim");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "No medal near your crosshair.");
	Assert.ClientMenu(admin, "ETF2L - Medals on cp_badlands");
}

public void Test_ListShowsTheMedalsNearestFirst() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 --style gold -- 900 0 64 0 0 0 50");
	AddMedal("etf2l_highlander_medal -- 100 0 64 0 0 0 50");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "List medals");
	Assert.ClientMenu(admin, "ETF2L - Medals, nearest first");
	Assert.ClientMenu(admin, "->1. #2 Highlander winner (100 units)\n->2. #1 Gold (2012 design) (900 units)\n");
	Runner.SelectMenu(admin, 2);
	Assert.ClientMenu(admin, "ETF2L - Medal #1");
}

public void Test_ListOfAMapWithoutMedals() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "List medals");
	Assert.ClientMenu(admin, "No medals on this map yet.");
}

public void Test_ReloadInThePanelReadsTheMapFile() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	WriteMedalFile("\t\t\t\"look\"\t\"etf2l_highlander_medal\"\n\t\t\t\"origin\"\t\"1 2 3\"");
	Runner.SelectMenuItem(admin, "Reload the map file");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Medals read from");
	Assert.ClientMenu(admin, "ETF2L - Medals on cp_badlands: 1");
	RequireMedalProp(1);
}

public void Test_ThePanelsShowABrokenMapFile() {
	int admin = ConnectEditor("tobi");
	WriteMedalFile("\t\t\t\"look\"\t\"nothing\"\n\t\t\t\"origin\"\t\"1 2 3\"");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Reload the map file");
	Assert.ClientMenu(admin, "The map file has an error, editing is blocked.");
}

public void Test_MarkerIsSentToTheEditorWhileAPanelIsOpen() {
	int admin = ConnectEditor("tobi");
	ConnectEditor("anna");
	AddMedal("etf2l_sixs_placement_2012 -- 500 0 64 0 180 0 50");
	OpenEdit(admin, 1);
	g_BeamCount = 0;
	Runner.Seconds(1.0);
	Assert.True(g_BeamCount >= 5, "a cross and two lines, %d beams", g_BeamCount);
	Assert.Equal(g_BeamClient, admin, "only to the editor");
	// Back to the medals panel, the kinds, and Exit.
	Runner.SelectMenu(admin, 10);
	Runner.SelectMenu(admin, 10);
	Runner.SelectMenu(admin, 10);
	Assert.False(HasMenu(admin, "ETF2L"), "the panels are closed");
	g_BeamCount = 0;
	Runner.Seconds(1.0);
	Assert.Equal(g_BeamCount, 0, "no marker without a panel");
}
