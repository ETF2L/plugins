/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The demo check.
 */

public void Test_DsEnableOffBlocks() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED, "0");
	ChooseClass(kaiser);
	Assert.False(ReadyUp(kaiser), "blocked");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "Player demos: ds_enable must be 2 or 3 for kaiser");
}

public void Test_DsEnableTwoAndThreeRecord() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED, "2");
	int mike = ConnectPlayer("mike", TEAM_RED, "3");
	ChooseClass(kaiser);
	ChooseClass(mike);
	RequestFullUpdate(kaiser);
	RequestFullUpdate(mike);
	Assert.True(ReadyUp(kaiser), "not blocked");
}

public void Test_RecordingMustBeSeenToStart() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	ChooseClass(kaiser);
	Assert.False(ReadyUp(kaiser), "blocked without a full update");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "Player demos: no demo recording was seen to start for kaiser");
	RequestFullUpdate(kaiser);
	Assert.True(ReadyUp(kaiser), "not blocked after it");
}

public void Test_WithoutTheOffsetsDsEnableIsEnoughWhenTheFullUpdateIsNotChecked() {
	PrepareServer();
	Runner.Command("sm_etf2l_preflight_demo_full_update 0");
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	int mike = ConnectPlayer("mike", TEAM_RED, "0");
	ChooseClass(kaiser);
	ChooseClass(mike);
	Assert.False(ReadyUp(kaiser), "blocked by mike's ds_enable");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "Player demos: ds_enable must be 2 or 3 for mike");

	strcopy(g_DsEnable[mike], sizeof(g_DsEnable[]), "3");
	Assert.True(ReadyUp(kaiser), "not blocked without a full update");
}

public void Test_FullUpdateBeforeTheClassChoiceDoesNotCount() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	RequestFullUpdate(kaiser);
	ChooseClass(kaiser);
	Assert.False(ReadyUp(kaiser), "blocked");
}

public void Test_FullUpdateAfterTheWindowDoesNotCount() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	ChooseClass(kaiser);
	Runner.Seconds(31.0);
	RequestFullUpdate(kaiser);
	Assert.False(ReadyUp(kaiser), "blocked");
}

public void Test_RecordingStartedInSpectatorCountsAfterTheClassChoice() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_SPECTATOR);
	JoinTeam(kaiser, TEAM_SPECTATOR);
	RequestFullUpdate(kaiser);
	Runner.Seconds(60.0);
	JoinTeam(kaiser, TEAM_RED);
	ChooseClass(kaiser);
	Assert.True(ReadyUp(kaiser), "not blocked");
}

public void Test_FullUpdateAfterTournamentModeTurnsOnCounts() {
	PrepareServer();
	Runner.Command("mp_tournament 0");
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	ChooseClass(kaiser);
	Runner.Seconds(60.0);
	Runner.Command("mp_tournament 1");
	RequestFullUpdate(kaiser);
	Assert.True(ReadyUp(kaiser), "not blocked");
}

public void Test_TurningDsEnableOnLaterStartsARecordingThatCounts() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED, "0");
	ChooseClass(kaiser);
	Runner.Seconds(60.0);
	Assert.False(ReadyUp(kaiser), "blocked with ds_enable 0");

	strcopy(g_DsEnable[kaiser], sizeof(g_DsEnable[]), "2");
	RequestFullUpdate(kaiser);
	Runner.Seconds(6.0);
	Assert.True(ReadyUp(kaiser), "not blocked once the plugin has asked again");
}

public void Test_SourceTVViewersFullUpdateDoesNotCount() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	ChooseClass(kaiser);
	// A viewer in the slot of SourceTV's server that kaiser has on the game server.
	RequestFullUpdateOf(kaiser - 1, g_SourceTV);
	Assert.False(ReadyUp(kaiser), "blocked");
}

public void Test_BotsAreNotChecked() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int bot = Runner.ConnectBot("bot");
	Runner.SetClientTeam(bot, TEAM_RED);
	Assert.True(ReadyUp(kaiser), "not blocked");
}

public void Test_WithoutTheDetoursTheDemoAndWhitelistChecksFail() {
	g_SourceTV = Runner.ConnectBot("SourceTV");
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	Assert.False(ReadyUp(kaiser), "blocked");
	AssertChecklistContains("Player demos: this server cannot see whether demos are recorded");
	AssertChecklistContains("Item whitelist: this server cannot see the game load its whitelist");
}

public void Test_WithoutTheOffsetsTheDemoCheckFails() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	ChooseClass(kaiser);
	Assert.False(ReadyUp(kaiser), "blocked");
	AssertChecklistContains("Player demos: this server cannot see whether demos are recorded");
}

public void Test_PlayersAreNotAskedAgainDuringAMatch() {
	PrepareServer();
	int kaiser = ConnectPlayer("kaiser", TEAM_RED, "0");
	g_InMatch = true;
	g_DsEnableQueries[kaiser] = 0;
	Runner.Seconds(11.0);
	Assert.Equal(g_DsEnableQueries[kaiser], 0, "not asked during the match");
	g_InMatch = false;
	Runner.Seconds(6.0);
	Assert.True(g_DsEnableQueries[kaiser] > 0, "asked again after it");
}

public void Test_NewMapForgetsTheRecordings() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	Assert.True(ReadyUp(kaiser), "not blocked on the first map");
	StartMapKeepingClients();
	Assert.False(ReadyUp(kaiser), "blocked on the new map");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "Player demos: no demo recording was seen to start for kaiser");
	ChooseClass(kaiser);
	RequestFullUpdate(kaiser);
	Assert.True(ReadyUp(kaiser), "not blocked once it records on the new map");
}
