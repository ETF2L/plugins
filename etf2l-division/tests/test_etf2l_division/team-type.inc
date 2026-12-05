/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the team type shown: the cvar, its warning, the home team of
 * etf2l-team and seasons-only.
 */

// ---------------------------------------------------------------- team type

public void Test_TeamTypeHighlanderShowsHighlanderTeams() {
	int hostile = ConnectPlayer("hostile", HOSTILE_ID);
	Runner.ClientCommand(hostile, "sm_div");
	Assert.ClientReceived(hostile, RunnerMessage_Console, HOSTILE_HIGHLANDER_LINE);
}

public void Test_TeamTypeIsReadInAnyCase() {
	int hostile = ConnectPlayer("hostile", HOSTILE_ID);
	Runner.ClientCommand(hostile, "sm_div");
	Assert.ClientReceived(hostile, RunnerMessage_Console, HOSTILE_HIGHLANDER_LINE);
}

public void Test_TeamTypeChangesAtRuntimeWithoutAskingAgain() {
	int hostile = ConnectPlayer("hostile", HOSTILE_ID);
	Runner.Command("sm_etf2l_division_teamtype Highlander");
	Runner.ClientCommand(hostile, "sm_div");
	Assert.ClientReceived(hostile, RunnerMessage_Console, HOSTILE_HIGHLANDER_LINE);
	Assert.Equal(RunnerHttp.CountRequests(PLAYER_URL ... "*"), 1);
}

public void Test_UnknownTeamTypeInTheConfigIsLoggedOnce() {
	Assert.Equal(CountInConsole("sm_etf2l_division_teamtype \"9v9\" does not start with 6v6, Highlander, 2v2 or 1v1"),
	             1);
}

public void Test_UnknownTeamTypeSetAtRuntimeIsLogged() {
	Runner.Command("sm_etf2l_division_teamtype 4v4");
	Assert.ConsoleContains("sm_etf2l_division_teamtype \"4v4\" does not start with 6v6, Highlander, 2v2 or 1v1");
}

public void Test_UnknownTeamTypeIsLoggedWithItsCodes() {
	Runner.Command("sm_etf2l_division_teamtype \"{red}:star:\"");
	Assert.ConsoleContains("sm_etf2l_division_teamtype \"{red}:star:\" does not start with");
}

public void Test_KnownTeamTypeInAnyCaseIsNotLogged() {
	Runner.Command("sm_etf2l_division_teamtype highlander");
	Assert.ConsoleNotContains("does not start with");
}

public void Test_FunTeamTypeIsNotLogged() {
	Runner.Command("sm_etf2l_division_teamtype \"6v6 Fun Team\"");
	Assert.ConsoleNotContains("does not start with");
}

// A fun team counts as its mode when the player has no team of that mode.
public void Test_FunTeamCountsAsItsMode() {
	RunnerHttp.RouteFile(k_EHTTPMethodGET, PLAYER_URL ... KAISER_ID, "fixtures/variants/fun-team-only.json");
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_div");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "kaiser (kaiser), Paper Rockets [KOTH], inactive");
}

public void Test_UnknownTeamTypeShowsNoTeam() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_div");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "kaiser (kaiser), no team - Player");
}

public void Test_PlayerWithoutTeamOfTheTypeHasNoTeam() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(kaiser, "sm_div");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, PREFIX ... "kaiser (kaiser), no team");
}

public void Test_TeamThatNeverPlayedIsInactive() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.Command("sm_etf2l_division_teamtype Highlander");
	Runner.ClientCommand(kaiser, "sm_div");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, KAISER_HIGHLANDER_LINE);
}

public void Test_TeamWithoutSeasonIsInactive() {
	int mirai = ConnectPlayer("mirai", MIRAI_ID);
	Runner.ClientCommand(mirai, "sm_div");
	Assert.ClientReceived(mirai, RunnerMessage_Console, "mirai (Mirai), Some No-Brain Duo, inactive");
}

public void Test_SeasonsOnlyOffShowsNewestCupWithoutDivision() {
	int mirai = ConnectPlayer("mirai", MIRAI_ID);
	Runner.ClientCommand(mirai, "sm_div");
	Assert.ClientReceived(mirai, RunnerMessage_Console,
	                      "Some No-Brain Duo, AVerMedia MGE Monthly Cup: Soldier April 2013 - Monthly Final"
	                      ... " - ETF2L Donator");
}

public void Test_SeasonsOnlyChangesAtRuntimeWithoutAskingAgain() {
	int mirai = ConnectPlayer("mirai", MIRAI_ID);
	Runner.Command("sm_etf2l_division_seasonsonly 0");
	Runner.ClientCommand(mirai, "sm_div");
	Assert.ClientReceived(mirai, RunnerMessage_Console,
	                      "AVerMedia MGE Monthly Cup: Soldier April 2013 - Monthly Final");
	Assert.Equal(RunnerHttp.CountRequests(PLAYER_URL ... "*"), 1);
}

// Only a season's name is shortened to "Season N".
public void Test_CupNamedAfterASeasonKeepsItsName() {
	RunnerHttp.RouteFile(k_EHTTPMethodGET, PLAYER_URL ... HOSTILE_ID, "fixtures/variants/season-named-cup.json");
	int hostile = ConnectPlayer("hostile", HOSTILE_ID);
	Runner.ClientCommand(hostile, "sm_div");
	Assert.ClientReceived(hostile, RunnerMessage_Console,
	                      "hostile (100%s %d), L4ZYM3D, Basketball 2on2 Cup: Season 25 Warm-up - %N %t %%");
}

public void Test_HighlanderHomeTeamWinsOverTheCvar() {
	Runner.Frames(ANSWER_FRAMES);
	int hostile = ConnectPlayer("hostile", HOSTILE_ID);
	Runner.ClientCommand(hostile, "sm_div");
	Assert.ClientReceived(hostile, RunnerMessage_Console, HOSTILE_HIGHLANDER_LINE);
}

public void Test_SixesHomeTeamWinsOverTheCvar() {
	Runner.Frames(ANSWER_FRAMES);
	int hostile = ConnectPlayer("hostile", HOSTILE_ID);
	Runner.ClientCommand(hostile, "sm_div");
	Assert.ClientReceived(hostile, RunnerMessage_Console, HOSTILE_LINE);
}

public void Test_TwoVsTwoHomeTeamLeavesTheCvar() {
	Runner.Frames(ANSWER_FRAMES);
	int hostile = ConnectPlayer("hostile", HOSTILE_ID);
	Runner.ClientCommand(hostile, "sm_div");
	Assert.ClientReceived(hostile, RunnerMessage_Console, HOSTILE_HIGHLANDER_LINE);
}

public void Test_WithoutEtf2lTeamTheCvarDecidesOverTheHomeTeam() {
	Runner.Frames(ANSWER_FRAMES);
	UnloadPlugin("etf2l-team");
	int hostile = ConnectPlayer("hostile", HOSTILE_ID);
	Runner.ClientCommand(hostile, "sm_div");
	Runner.Command("sm plugins load etf2l-team");
	Assert.ClientReceived(hostile, RunnerMessage_Console, HOSTILE_HIGHLANDER_LINE);
}
