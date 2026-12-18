/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the checks every medal passes, read from the file or changed:
 * the entity origin's range, angles, finite numbers and sections; of
 * numbers never given twice and selections of deleted medals; and of long
 * keys and names, old item names and the catalog's load time.
 */

public void Test_EntityOriginOutOfRangeIsRefused() {
	// A tenth of the height of 1000 lies above the visual centre's 15900.
	AssertCommandSays("sm_etf2l_branding medal add etf2l_2014_6v6_1st_place -- 0 0 15900 0 0 0 1000",
	                  "Not saved: at this height and place, medal #1's model origin would lie outside the map's range.");
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medal");
	Assert.False(FileExists(MAP_FILE), "no map file");
}

public void Test_EntityOriginOutOfRangeInTheFileIsAnError() {
	WriteMedalFile("\t\t\t\"look\"\t\"etf2l_2014_6v6_1st_place\"\n\t\t\t\"origin\"\t\"0 0 15900\"\n"
	               ... "\t\t\t\"height\"\t\"1000\"");
	AssertCommandSays("sm_etf2l_branding reload",
	                  "medal 1: at this height and place its model's origin would lie at");
}

public void Test_MovingAMedalOutOfRangeIsRefused() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_2014_6v6_1st_place -- 0 0 15800 0 0 0 500");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Move...");
	Runner.SelectMenuItem(admin, "Step: 16 units");
	Runner.SelectMenuItem(admin, "Up");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "medal #1's model origin would lie outside the map's range");
	AssertMapFileContains("\"origin\"\t\t\"0 0 15800\"");
}

public void Test_AnglesBeyond360AreRefused() {
	AssertCommandSays("sm_etf2l_branding medal add etf2l_highlander_medal -- 0 0 0 -361 0 0 50",
	                  "Not added: angles -361 0 0 are not from -360 to 360 degrees each.");
}

public void Test_AnglesBeyond360InTheFileAreAnError() {
	WriteMedalFile("\t\t\t\"look\"\t\"etf2l_highlander_medal\"\n\t\t\t\"origin\"\t\"0 0 0\"\n"
	               ... "\t\t\t\"angles\"\t\"0 720 0\"");
	AssertCommandSays("sm_etf2l_branding reload", "angles 0 720 0 are not from -360 to 360 degrees each");
}

public void Test_NumbersTooLongToBeFiniteAreAnError() {
	WriteMedalFile("\t\t\t\"look\"\t\"etf2l_highlander_medal\"\n"
	               ... "\t\t\t\"origin\"\t\"1000000000000000000000000000000000000000000 0 0\"");
	AssertCommandSays("sm_etf2l_branding reload", "is not three numbers");
}

public void Test_MedalsAsAPlainValueIsAnError() {
	WriteMapFile("\"Branding\"\n{\n\t\"medals\"\t\"none\"\n}\n");
	AssertCommandSays("sm_etf2l_branding reload", "\"medals\" is unknown, given twice or no section");
}

public void Test_AMedalAsAPlainValueIsAnError() {
	WriteMapFile("\"Branding\"\n{\n\t\"medals\"\n\t{\n\t\t\"1\"\t\"etf2l_highlander_medal\"\n\t}\n}\n");
	AssertCommandSays("sm_etf2l_branding reload", "medals: \"1\" is a value, a medal is a section");
}

public void Test_SymmetryAsAPlainValueIsAnError() {
	WriteMapFile("\"Branding\"\n{\n\t\"symmetry\"\t\"point\"\n}\n");
	AssertCommandSays("sm_etf2l_branding reload", "\"symmetry\" is unknown, given twice or no section");
}

public void Test_NumbersAreNotGivenAgainOnAMap() {
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	AddMedal("etf2l_highlander_medal -- 0 0 100 0 0 0 50");
	AssertCommandSays("sm_etf2l_branding medal remove 2", "Deleted medal #2.");
	AssertCommandSays("sm_etf2l_branding medal add etf2l_highlander_medal -- 0 0 200 0 0 0 50", "Added medal #3.");
}

public void Test_DeletingASelectedMedalTellsItsEditor() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	OpenEdit(admin, 1);
	AssertCommandSays("sm_etf2l_branding medal remove 1", "Deleted medal #1.");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Medal #1, which you had selected, was deleted.");
}

public void Test_FileChangedToABrokenOneIsTold() {
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	WriteMedalFile("\t\t\t\"look\"\t\"nothing\"\n\t\t\t\"origin\"\t\"1 2 3\"");
	AssertCommandSays("sm_etf2l_branding medal add etf2l_highlander_medal -- 0 0 100 0 0 0 50",
	                  "was changed by hand and now has an error");
}

public void Test_LongStyleKeysAndLabelsAreKeptWhole() {
	int admin = ConnectEditor("tobi");
	AddMedal("weiner_bomb_medal --style participants_of_the_great_winter_cup_2013 -- 0 0 100 0 0 0 50");
	AssertCommandSays("sm_etf2l_branding medal list", "--style participants_of_the_great_winter_cup_2013 ");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Style...");
	Assert.ClientMenu(admin,
	                  "Participants of the Great Winter Cup (2013) (current)\n");
}

public void Test_LongUtf8PaintNamesAreKeptWhole() {
	int admin = ConnectEditor("tobi");
	SetClientLanguage(admin, GetLanguageByCode("ru"));
	AddMedal("etf2l_2014_6v6_1st_place -- 0 0 100 0 0 0 50");
	// Medals, the list, medal 1 and Paint, by their keys.
	Runner.ClientCommand(admin, "sm_etf2l_branding");
	Runner.SelectMenu(admin, 1);
	Runner.SelectMenu(admin, 3);
	Runner.SelectMenu(admin, 1);
	Runner.SelectMenu(admin, 5);
	Assert.ClientMenu(admin, "Очень длинное название краски длиннее шестидесяти четырёх байт");
}

public void Test_OldItemNamesGiveTheLeagueAfterTheirPrefix() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "Velvet");
	Runner.SelectMenuItem(admin, "Other");
	Assert.ClientMenu(admin, "->1. TournamentMedal - Velvet Cup Winners\n");
}

public void Test_CatalogLoadTimeIsLogged() {
	Assert.ConsoleContains("Catalog: read in ");
}
