/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of sm_etf2l_branding and the etf2l plugin's subcommand and menu
 * entry.
 */

public void Test_CommandAddPlacesAMedalInItsFirstStyle() {
	AssertCommandSays("sm_etf2l_branding medal add etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 62",
	                  PREFIX ... "Added medal #1.");
	int prop = RequireMedalProp(1);
	Assert.Equal(GetProp(prop, "m_nSkin"), 0, "bronze, the first style");
}

public void Test_CommandAddTakesStyleAndPaint() {
	AddMedal("etf2l_2014_6v6_1st_place -s blu -p 5027 -- 0 0 100 0 0 0 50");
	Assert.Equal(GetProp(RequireMedalProp(1), "m_nSkin"), 1, "BLU");
	Assert.Equal(GetProp(FindPaint(1), "m_iItemDefinitionIndex"), 5027, "the paint");
}

public void Test_CommandAddNumbersMedalsOneAfterTheOther() {
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	AssertCommandSays("sm_etf2l_branding medal add etf2l_sixs_placement_2012 -- 0 0 200 0 0 0 50",
	                  "Added medal #2.");
}

public void Test_CommandAddRefusesAnUnknownStyle() {
	AssertCommandSays("sm_etf2l_branding medal add etf2l_sixs_placement_2012 --style red -- 0 0 0 0 0 0 50",
	                  "Not added: look \"etf2l_sixs_placement_2012\" has no style \"red\", it has bronze, silver, gold.");
}

public void Test_CommandAddRefusesPaintOnALookWithoutPaint() {
	AssertCommandSays("sm_etf2l_branding medal add etf2l_highlander_medal --paint 5027 -- 0 0 0 0 0 0 50",
	                  "takes no paint");
}

public void Test_CommandAddRefusesAPaintThatIsNoPaintCan() {
	AssertCommandSays("sm_etf2l_branding medal add etf2l_2014_6v6_1st_place --paint 5000 -- 0 0 0 0 0 0 50",
	                  "paint 5000 is no paint can of the item list");
}

public void Test_CommandAddRefusesAnOriginOutsideTheMap() {
	AssertCommandSays("sm_etf2l_branding medal add etf2l_sixs_placement_2012 -- 0 0 20000 0 0 0 50",
	                  "is outside the map's");
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medal");
}

public void Test_CommandAddChecksTheHeightWithGetopt() {
	AssertCommandSays("sm_etf2l_branding medal add etf2l_sixs_placement_2012 -- 0 0 0 0 0 0 5000", "height");
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medal");
}

public void Test_CommandListShowsTheArgumentsOfAdd() {
	AddMedal("etf2l_2014_6v6_1st_place --style blu --paint 5046 -- 120 -340 260.5 0 90 0 64");
	char output[CONSOLE_LENGTH];
	ServerOutput(output, sizeof(output), "sm_etf2l_branding medal list");
	Assert.StrContains(output, "Medals on cp_badlands: 1");
	Assert.StrContains(output, "#1: etf2l_2014_6v6_1st_place --style blu --paint 5046 -- 120 -340 260.5 0 90 0 64");
}

public void Test_CommandWithoutArgumentsListsInTheConsole() {
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	AssertCommandSays("sm_etf2l_branding", "#1: etf2l_sixs_placement_2012 --style bronze");
}

public void Test_CommandRemoveRemovesTheMedal() {
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 200 0 0 0 50");
	AssertCommandSays("sm_etf2l_branding medal remove 1", "Deleted medal #1.");
	Assert.Equal(FindMedalProp(1), -1, "medal 1 is gone");
	RequireMedalProp(2);
	char content[FILE_LENGTH];
	ReadMapFile(content, sizeof(content));
	Assert.False(StrContains(content, "\"1\"") != -1, "medal 1 is no longer in the file");
}

public void Test_CommandRemoveOfAnUnknownNumber() {
	AssertCommandSays("sm_etf2l_branding medal remove 4", "There is no medal #4.");
}

public void Test_CommandReloadReadsTheMapFile() {
	WriteMedalFile("\t\t\t\"look\"\t\"etf2l_highlander_medal\"\n\t\t\t\"origin\"\t\"1 2 3\"");
	AssertCommandSays("sm_etf2l_branding reload",
	                  "Medals read from addons/sourcemod/configs/etf2l-branding/cp_badlands.cfg: 1.");
	AssertModel(RequireMedalProp(1), MODEL_HIGHLANDER);
}

public void Test_CommandNeedsTheConfigFlag() {
	int player = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(player, "sm_etf2l_branding medal list");
	Assert.ClientReceived(player, RunnerMessage_Console, "You do not have access to this command");
}

public void Test_CommandFollowsItsOverride() {
	AddCommandOverride("sm_etf2l_branding", Override_Command, ADMFLAG_GENERIC);
	int admin = Runner.ConnectClient("anna");
	SetUserFlagBits(admin, ADMFLAG_GENERIC);
	Runner.ClientCommand(admin, "sm_etf2l_branding medal list");
	Assert.ClientReceived(admin, RunnerMessage_Console, "Medals on cp_badlands: 0");
}

public void Test_CommandOpensTheMenuInGame() {
	int admin = ConnectEditor("tobi");
	Runner.ClientCommand(admin, "sm_etf2l_branding");
	Assert.ClientMenu(admin, "ETF2L - Branding on cp_badlands");
	Assert.ClientMenu(admin, "->0. Exit");
}

public void Test_Etf2lSubcommandRunsTheSameCommands() {
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 50");
	AssertCommandSays("sm_etf2l branding medal list", "#1: etf2l_sixs_placement_2012");
	AssertCommandSays("sm_etf2l branding medal add etf2l_highlander_medal -- 5 5 5 0 0 0 30", "Added medal #2.");
}

public void Test_Etf2lMenuEntryOpensTheKindsAndLeadsBack() {
	int admin = ConnectEditor("tobi");
	Runner.ClientCommand(admin, "sm_etf2l");
	Runner.SelectMenuItem(admin, "Branding");
	Assert.ClientMenu(admin, "ETF2L - Branding on cp_badlands");
	Assert.ClientMenu(admin, "->0. Back");
	Runner.SelectMenu(admin, 10);
	Assert.ClientMenu(admin, "Branding");
	Assert.False(HasMenu(admin, "ETF2L - Branding on"), "back in the ETF2L menu");
}

public void Test_Etf2lMenuEntryIsHiddenFromPlayers() {
	int player = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(player, "sm_etf2l");
	Assert.False(HasMenu(player, "Branding"), "no entry");
}
