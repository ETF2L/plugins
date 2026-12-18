/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the medals of "medal show": placed for the current map without
 * being saved, listed and numbered apart, edited like saved ones, and
 * saved through "Save to the map file".
 */

#define SHOWN_FIRST 1000001

// Opens the edit panel of a medal given by its number text, "3" or "s1".
static void OpenEditNumbered(int client, const char[] number) {
	OpenMedals(client);
	Runner.SelectMenuItem(client, "List medals");
	char label[16];
	FormatEx(label, sizeof(label), "#%s ", number);
	Runner.SelectMenuItem(client, label);
}

public void Test_ShowPlacesAMedalWithoutSavingIt() {
	AssertCommandSays("sm_etf2l_branding medal show etf2l_sixs_placement_2012 --style gold -- 0 0 100 0 0 0 62",
	                  PREFIX ... "Showing medal #s1, not saved to the map file.");
	Assert.Equal(GetProp(RequireMedalProp(SHOWN_FIRST), "m_nSkin"), 2, "gold");
	Assert.False(FileExists(MAP_FILE), "no map file");
}

public void Test_ShowAppliesTheChecksOfSavedMedals() {
	AssertCommandSays("sm_etf2l_branding medal show etf2l_sixs_placement_2012 --style red -- 0 0 0 0 0 0 50",
	                  "Not shown: look \"etf2l_sixs_placement_2012\" has no style \"red\"");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 0 0 0 0 400 0 50",
	                  "Not shown: angles 0 400 0 are not from -360 to 360 degrees each.");
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medal");
}

public void Test_ListShowsShownMedalsInASectionOfTheirOwn() {
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 5 5 5 0 0 0 30", "#s1");
	char output[CONSOLE_LENGTH];
	ServerOutput(output, sizeof(output), "sm_etf2l_branding medal list");
	Assert.StrContains(output, "Medals on cp_badlands: 1\n");
	Assert.StrContains(output, "#1: etf2l_sixs_placement_2012 --style bronze");
	Assert.StrContains(output, "Not saved, gone at the map's end: 1\n");
	Assert.StrContains(output, "#s1: etf2l_highlander_medal --style winner --paint 0 -- 5 5 5 0 0 0 30");
}

public void Test_RemoveTakesAShownMedalsNumber() {
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 5 5 5 0 0 0 30", "#s1");
	AssertCommandSays("sm_etf2l_branding medal remove s1", "Deleted medal #s1.");
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medal");
	AssertCommandSays("sm_etf2l_branding medal remove s9", "There is no medal #s9.");
}

public void Test_ShownMedalsStayWhenTheFileIsReadAgain() {
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 5 5 5 0 0 0 30", "#s1");
	AssertCommandSays("sm_etf2l_branding reload", "Medals read from");
	RequireMedalProp(SHOWN_FIRST);
}

public void Test_ShownMedalsAreGoneAtTheMapsEnd() {
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 5 5 5 0 0 0 30", "#s1");
	Runner.ChangeMap("cp_badlands");
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medal");
}

public void Test_ShownMedalsComeBackAfterARoundRestart() {
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 5 5 5 0 0 0 30", "#s1");
	int prop = RequireMedalProp(SHOWN_FIRST);
	g_Removed[prop] = true;
	FireRoundStart();
	Assert.NotEqual(RequireMedalProp(SHOWN_FIRST), prop, "a new medal");
}

public void Test_ShowWorksWhileTheMapFileIsBroken() {
	WriteMedalFile("\t\t\t\"look\"\t\"nothing\"\n\t\t\t\"origin\"\t\"1 2 3\"");
	AssertCommandSays("sm_etf2l_branding reload", "has an error");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 5 5 5 0 0 0 30",
	                  "Showing medal #s1");
}

public void Test_PanelsMarkShownMedalsNotSaved() {
	int admin = ConnectEditor("tobi");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_sixs_placement_2012 --style gold -- 100 0 64 0 0 0 50",
	                  "#s1");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "List medals");
	Assert.ClientMenu(admin, "->1. #s1 Gold (2012 design) (100 units) (not saved)\n");
	Runner.SelectMenu(admin, 1);
	Assert.ClientMenu(admin, "ETF2L - Medal #s1\nGold (2012 design)\nNot saved: gone at the map's end.\n");
	Assert.ClientMenu(admin, "->1. Save to the map file\n->2. Move...\n");
}

public void Test_EditingAShownMedalKeepsItOutOfTheFile() {
	int admin = ConnectEditor("tobi");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50", "#s1");
	OpenEditNumbered(admin, "s1");
	Runner.SelectMenuItem(admin, "Move...");
	Runner.SelectMenuItem(admin, "Up");
	AssertCommandSays("sm_etf2l_branding medal list",
	                  "#s1: etf2l_sixs_placement_2012 --style bronze --paint 0 -- 0 0 116");
	Assert.False(FileExists(MAP_FILE), "no map file");
}

public void Test_SaveToFileSavesAShownMedalWithItsMirror() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_sixs_placement_2012 -- 0 500 100 0 0 0 50");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 300 100 50 0 0 0 50", "#s1");
	OpenEditNumbered(admin, "s1");
	Runner.SelectMenuItem(admin, "Create mirror");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Mirrored as medal #s2, it is selected.");
	Assert.ClientMenu(admin, "ETF2L - Medal #s2, mirror of #s1");
	Runner.SelectMenuItem(admin, "Save to the map file");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Medal #s1 is saved to the map file as #2.");
	Assert.ClientMenu(admin, "ETF2L - Medal #3, mirror of #2", "the saved mirror stays selected");
	AssertMapFileContains("\"2\"\n\t\t{\n\t\t\t\"look\"\t\t\"etf2l_highlander_medal\"");
	AssertMapFileContains("\"3\"\n\t\t{\n\t\t\t\"mirror_of\"\t\t\"2\"\n\t\t}");
	char output[CONSOLE_LENGTH];
	ServerOutput(output, sizeof(output), "sm_etf2l_branding medal list");
	Assert.False(StrContains(output, "Not saved") != -1, "no shown medal left");
	RequireMedalProp(2);
	RequireMedalProp(3);
}

public void Test_DuplicateOfAShownMedalIsShown() {
	int admin = ConnectEditor("tobi");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 300 100 50 0 0 0 50", "#s1");
	SetAimAt(500.0, 0.0, 128.0, -1.0, 0.0, 0.0);
	OpenEditNumbered(admin, "s1");
	Runner.SelectMenuItem(admin, "Duplicate at aim");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Copied as medal #s2, it is selected.");
	Assert.False(FileExists(MAP_FILE), "no map file");
}

public void Test_SelectAtAimFindsShownMedals() {
	int admin = ConnectEditor("tobi");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 500 0 64 0 180 0 50", "#s1");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Select medal at aim");
	Assert.ClientMenu(admin, "ETF2L - Medal #s1");
}

public void Test_SavingAShownMedalMovesOtherEditorsSelections() {
	int admin = ConnectEditor("tobi");
	int other = ConnectEditor("anna");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 300 100 50 0 0 0 50", "#s1");
	OpenEditNumbered(other, "s1");
	OpenEditNumbered(admin, "s1");
	Runner.SelectMenuItem(admin, "Save to the map file");
	Assert.ClientReceived(other, RunnerMessage_Chat, "Medal #s1 is now saved as #1.");
	Assert.False(Runner.ClientReceived(other, RunnerMessage_Chat, "was deleted"), "no deleted message");
	Runner.SelectMenuItem(other, "Move...");
	Assert.ClientMenu(other, "ETF2L - Move medal #1", "the selection follows the saved medal");
}

public void Test_RefusedShowSaysNotShown() {
	AssertCommandSays("sm_etf2l_branding medal show etf2l_2014_6v6_1st_place -- 0 0 15900 0 0 0 1000",
	                  "Not shown: at this height and place, medal #s1's model origin would lie outside the map's range.");
}

public void Test_RefusedChangeOfAShownMedalSaysNotChanged() {
	int admin = ConnectEditor("tobi");
	AssertCommandSays("sm_etf2l_branding medal show etf2l_2014_6v6_1st_place -- 0 0 15800 0 0 0 500", "#s1");
	OpenEditNumbered(admin, "s1");
	Runner.SelectMenuItem(admin, "Move...");
	Runner.SelectMenuItem(admin, "Step: 16 units");
	Runner.SelectMenuItem(admin, "Up");
	Assert.ClientReceived(admin, RunnerMessage_Chat,
	                      "Not changed: at this height and place, medal #s1's model origin would lie outside");
}
