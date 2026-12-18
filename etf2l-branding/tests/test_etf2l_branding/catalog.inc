/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the catalog: the medal table, the medals of the item list newer
 * than it, and the paint cans.
 */

public void Test_CatalogLeaguesAreTheTablesAndTheItemLists() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Assert.ClientMenu(admin, "ETF2L - New medal: league");
	Assert.ClientMenu(admin, "->1. ETF2L\n->2. GWJ\n->3. Nova\n->4. QEL\n->5. Velvet\n");
}

public void Test_CatalogCompetitionsOfALeague() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "ETF2L");
	Assert.ClientMenu(admin, "ETF2L - New medal: ETF2L");
	Assert.ClientMenu(admin, "->1. 6v6\n->2. Highlander\n");
}

public void Test_CatalogLeavesOutABrokenLookOfTheTable() {
	Assert.True(ErrorLogContains("look \"broken_medal\" is left out"), "the broken look is logged");
	AssertCommandSays("sm_etf2l_branding medal add broken_medal -- 0 0 0 0 0 0 50",
	                  "look \"broken_medal\" is no medal of the table or the item list");
}

public void Test_CatalogPutsNewerMedalsUnderOther() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "QEL");
	Assert.ClientMenu(admin, "->1. Other (newer than the medal table)");
	Runner.SelectMenuItem(admin, "Other");
	Assert.ClientMenu(admin, "ETF2L - New medal: QEL, Other (newer than the medal table)");
	Assert.ClientMenu(admin, "->1. QEL MGE 2v2 EU Invite First Place 2027\n");
	Assert.ClientMenu(admin, "->2. QEL MGE 2v2 EU Invite Second Place 2027\n");
	Assert.False(HasMenu(admin, "Staff"), "a second medal of the same skin is no entry of its own");
}

public void Test_CatalogNewerLookTakesBonesAndHeightFromItsModel() {
	AddMedal("qel_mge_2v2_2027 --style skin1 -- 10 20 30 0 0 0 50");
	int prop = RequireMedalProp(1);
	AssertModel(prop, MODEL_QEL);
	Assert.Equal(GetProp(prop, "m_nSkin"), 1, "the skin of the second place");
	AssertScale(prop, SquareRoot(10.0));
	AssertOrigin(prop, 10.0, 20.0, 30.0);
	AssertAngles(prop, 0.0, 0.0, 0.0);
}

public void Test_CatalogNewerPerClassLookUsesTheScoutModel() {
	AddMedal("nova_cup_2027 -- 0 0 0 0 0 0 40");
	int prop = RequireMedalProp(1);
	AssertModel(prop, MODEL_NOVA);
	AssertScale(prop, 5.0);
}

public void Test_CatalogLeavesOutNewerMedalsWhoseModelIsMissing() {
	AssertCommandSays("sm_etf2l_branding medal add ghost_cup_2027 -- 0 0 0 0 0 0 50", "is no medal of the table");
}

public void Test_CatalogReadsThePaintCans() {
	int admin = ConnectEditor("tobi");
	AddMedal("etf2l_2014_6v6_1st_place -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	Runner.SelectMenuItem(admin, "Paint...");
	Assert.ClientMenu(admin, "ETF2L - Paint of medal #1");
	Assert.ClientMenu(admin, "->1. No paint (current)\n->2. Indubitably Green\n->3. Paint Can 2\n->4. Team Spirit\n");
}

public void Test_CatalogNamesPaintsInTheClientsLanguage() {
	int admin = ConnectEditor("tobi");
	// smrunner does not apply a changed cl_language; SourceMod's own native does the same.
	SetClientLanguage(admin, GetLanguageByCode("de"));
	AddMedal("etf2l_2014_6v6_1st_place -- 0 0 100 0 0 0 50");
	// Medals, the list, medal 1 and Paint, by their keys.
	Runner.ClientCommand(admin, "sm_etf2l_branding");
	Runner.SelectMenu(admin, 1);
	Runner.SelectMenu(admin, 3);
	Runner.SelectMenu(admin, 1);
	Runner.SelectMenu(admin, 5);
	// German where the table has it, else English, else the item list's name.
	Assert.ClientMenu(admin, "->2. Zweifellos Grün\n->3. Paint Can 2\n->4. Team Spirit\n");
}

public void Test_CatalogListsALookUnderEachOfItsCategories() {
	int admin = ConnectEditor("tobi");
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "GWJ");
	Runner.SelectMenuItem(admin, "Cup");
	Assert.ClientMenu(admin, "->1. Highlander winner\n    Highlander Premiership winners, Seasons 1-3\n->2. Winners\n");
}

public void Test_CatalogPlacesTheSameMedalFromEveryCategory() {
	int admin = ConnectEditor("tobi");
	SetAimAt(500.0, 0.0, 128.0, -1.0, 0.0, 0.0);
	OpenMedals(admin);
	Runner.SelectMenuItem(admin, "Create medal at aim");
	Runner.SelectMenuItem(admin, "GWJ");
	Runner.SelectMenuItem(admin, "Cup");
	Runner.SelectMenuItem(admin, "Highlander winner");
	AssertModel(RequireMedalProp(1), MODEL_HIGHLANDER);
	AssertMapFileContains("\"look\"\t\t\"etf2l_highlander_medal\"");
}
