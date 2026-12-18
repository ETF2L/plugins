/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the map file: read at map start and on reload, its defaults and
 * errors, and changes written at once.
 */

public void Test_MapStartReadsTheMapFile() {
	int prop = RequireMedalProp(1);
	AssertModel(prop, MODEL_2012);
	Assert.Equal(GetProp(prop, "m_nSkin"), 2, "gold");
	RequireMedalProp(2);
}

public void Test_MapFileDefaultsStyleAnglesHeightAndPaint() {
	WriteMedalFile("\t\t\t\"look\"\t\"etf2l_sixs_placement_2012\"\n\t\t\t\"origin\"\t\"0 0 100\"");
	AssertCommandSays("sm_etf2l_branding reload", "Medals read from");
	AssertCommandSays("sm_etf2l_branding medal list",
	                  "#1: etf2l_sixs_placement_2012 --style bronze --paint 0 -- 0 0 100 0 0 0 50");
}

// Reads a file with one medal of the keys given and checks the error.
static void AssertFileError(const char[] keys, const char[] error) {
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	WriteMedalFile(keys);
	char output[CONSOLE_LENGTH];
	ServerOutput(output, sizeof(output), "sm_etf2l_branding reload");
	Assert.StrContains(output, "has an error, the medals stay as they were and editing is blocked");
	Assert.StrContains(output, error);
	RequireMedalProp(1);
}

public void Test_MapFileUnknownKeyIsAnError() {
	AssertFileError("\t\t\t\"look\"\t\"etf2l_sixs_placement_2012\"\n\t\t\t\"origin\"\t\"0 0 0\"\n\t\t\t\"size\"\t\"5\"",
	                "medal 1: unknown key \"size\"");
}

public void Test_MapFileRepeatedKeyIsAnError() {
	AssertFileError("\t\t\t\"look\"\t\"etf2l_sixs_placement_2012\"\n\t\t\t\"origin\"\t\"0 0 0\"\n"
	                ... "\t\t\t\"origin\"\t\"1 1 1\"",
	                "medal 1: key \"origin\" is given twice");
}

public void Test_MapFileUnknownLookIsAnError() {
	AssertFileError("\t\t\t\"look\"\t\"no_such_medal\"\n\t\t\t\"origin\"\t\"0 0 0\"",
	                "look \"no_such_medal\" is no medal");
}

public void Test_MapFileUnknownStyleIsAnError() {
	AssertFileError("\t\t\t\"look\"\t\"etf2l_sixs_placement_2012\"\n\t\t\t\"style\"\t\"platinum\"\n"
	                ... "\t\t\t\"origin\"\t\"0 0 0\"",
	                "has no style \"platinum\", it has bronze, silver, gold");
}

public void Test_MapFilePaintOnALookWithoutPaintIsAnError() {
	AssertFileError("\t\t\t\"look\"\t\"etf2l_highlander_medal\"\n\t\t\t\"origin\"\t\"0 0 0\"\n"
	                ... "\t\t\t\"paint\"\t\"5027\"",
	                "look \"etf2l_highlander_medal\" takes no paint");
}

public void Test_MapFileHeightOutOfRangeIsAnError() {
	AssertFileError("\t\t\t\"look\"\t\"etf2l_sixs_placement_2012\"\n\t\t\t\"origin\"\t\"0 0 0\"\n"
	                ... "\t\t\t\"height\"\t\"5000\"",
	                "height 5000.00 is not from 1 to 1000");
}

public void Test_MapFileMissingOriginIsAnError() {
	AssertFileError("\t\t\t\"look\"\t\"etf2l_sixs_placement_2012\"", "medal 1: \"origin\" is missing");
}

public void Test_MapFileMirrorWithOtherKeysIsAnError() {
	AssertFileError("\t\t\t\"mirror_of\"\t\"2\"\n\t\t\t\"origin\"\t\"0 0 0\"",
	                "a mirror has no keys besides \"mirror_of\"");
}

public void Test_MapFileMirrorOfNothingIsAnError() {
	AssertFileError("\t\t\t\"mirror_of\"\t\"7\"", "medal 1 mirrors medal 7, which does not exist");
}

public void Test_MapFileUnknownSectionIsAnError() {
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	WriteMapFile("\"Branding\"\n{\n\t\"banners\"\n\t{\n\t}\n}\n");
	AssertCommandSays("sm_etf2l_branding reload", "\"banners\" is unknown, given twice or no section");
}

public void Test_ChangesAreWrittenToTheMapFileAtOnce() {
	AddMedal("etf2l_2014_6v6_1st_place --style blu --paint 5046 -- 120 -340 260 0 90 0 64");
	AssertMapFileContains("\"medals\"");
	AssertMapFileContains("\"look\"\t\t\"etf2l_2014_6v6_1st_place\"");
	AssertMapFileContains("\"style\"\t\t\"blu\"");
	AssertMapFileContains("\"origin\"\t\t\"120 -340 260\"");
	AssertMapFileContains("\"angles\"\t\t\"0 90 0\"");
	AssertMapFileContains("\"height\"\t\t\"64\"");
	AssertMapFileContains("\"paint\"\t\t\"5046\"");
}

public void Test_BrokenMapFileBlocksChanges() {
	WriteMedalFile("\t\t\t\"look\"\t\"no_such_medal\"\n\t\t\t\"origin\"\t\"0 0 0\"");
	AssertCommandSays("sm_etf2l_branding reload", "has an error");
	AssertCommandSays("sm_etf2l_branding medal add etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50",
	                  "Not saved: ");
	AssertMapFileContains("no_such_medal");
}

public void Test_MapFileChangedByHandIsReadAgainBeforeASave() {
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	WriteMedalFile("\t\t\t\"look\"\t\"etf2l_highlander_medal\"\n\t\t\t\"origin\"\t\"500 500 500\"\n"
	               ... "\t\t\t\"height\"\t\"20\"");
	AssertCommandSays("sm_etf2l_branding medal add etf2l_sixs_placement_2012 -- 0 0 0 0 0 0 50",
	                  "was changed by hand and has been read again. Repeat your change.");
	AssertModel(RequireMedalProp(1), MODEL_HIGHLANDER);
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 0 0 0 0 50");
	AssertMapFileContains("etf2l_highlander_medal");
	RequireMedalProp(2);
}
