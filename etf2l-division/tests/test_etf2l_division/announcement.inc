/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the connect announcement: who is announced, to whom, once per
 * connection, and who is not.
 */

// ------------------------------------------------ the connect announcement

public void Test_RegisteredPlayerIsAnnouncedWithTeamAndDivision() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.ClientReceived(watcher, RunnerMessage_Chat, PREFIX ... KAISER_LINE);
}

public void Test_AnnouncementLeavesOutTheTitle() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("mirai", MIRAI_ID);
	Assert.ClientReceived(watcher, RunnerMessage_Chat, MIRAI_LINE);
	Assert.False(Runner.ClientReceived(watcher, RunnerMessage_Chat, "ETF2L Donator"), "no title in chat");
}

public void Test_AnnouncedPlayerSeesTheirOwnAnnouncement() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, KAISER_LINE);
}

public void Test_UnregisteredPlayerIsAnnouncedAsUnregistered() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("stranger", STRANGER_ID);
	Assert.ClientReceived(watcher, RunnerMessage_Chat, PREFIX ... STRANGER_LINE);
}

public void Test_PercentSignsOfEtf2lAreShownVerbatim() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("hostile", HOSTILE_ID);
	Assert.ClientReceived(watcher, RunnerMessage_Chat, HOSTILE_LINE);
}

public void Test_CodesInNamesAreAnnouncedAsText() {
	RunnerHttp.RouteFile(k_EHTTPMethodGET, PLAYER_URL ... HOSTILE_ID, "fixtures/variants/codes.json");
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer(CODES_NAME, HOSTILE_ID);
	Assert.ClientReceived(watcher, RunnerMessage_Chat,
	                      "\x03" ... CODES_NAME ... "\x01 (" ... CODES_NAME ... "), \x0799CCFF{red}Quiet :star: "
	                      ... "Thunder\x01, Season 24 \x0799CCFFPrem {blu}:sun:\x01 [T0]");
}

public void Test_EveryPlayerIsAnnouncedToEveryone() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	int mirai = ConnectPlayer("mirai", MIRAI_ID);
	int stranger = ConnectPlayer("stranger", STRANGER_ID);
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, MIRAI_LINE);
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, STRANGER_LINE);
	Assert.ClientReceived(mirai, RunnerMessage_Chat, STRANGER_LINE);
	Assert.ClientReceived(stranger, RunnerMessage_Chat, STRANGER_LINE);
	Assert.Equal(RunnerHttp.CountRequests(PLAYER_URL ... "*"), 3, "one request per player");
}

public void Test_PlayerIsAnnouncedOncePerConnection() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("kaiser", KAISER_ID);
	Runner.Seconds(10.0);
	Assert.Equal(CountReceived(watcher, RunnerMessage_Chat, "(kaiser)"), 1);
}

public void Test_ReconnectingPlayerIsAnnouncedAgain() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.Disconnect(kaiser);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.Equal(CountReceived(watcher, RunnerMessage_Chat, "(kaiser)"), 2);
}

public void Test_AnnouncementIsInTheSourceTVDemo() {
	ConnectSourceTV();
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.True(g_SourceTVChatCount > 0, "SourceTV gets the announcement");
}

public void Test_BotsAreNeitherLookedUpNorAnnounced() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	Runner.ConnectBot("Bot01");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(PLAYER_URL ... "*"), 1, "only the watcher is asked for");
	Assert.False(Runner.ClientReceived(watcher, RunnerMessage_Chat, "Bot01"));
}

public void Test_PlayerWithoutAnswerIsNotAnnounced() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, KAISER_URL, RunnerHttpFailure_Io);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.False(Runner.ClientReceived(watcher, RunnerMessage_Chat, "kaiser"));
}

public void Test_PlayerWithoutAnswerIsUnknown() {
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, KAISER_URL, RunnerHttpFailure_Timeout);
	ConnectPlayer("kaiser", KAISER_ID);
	Runner.Seconds(70.0);
	AssertDivOutput("sm_div kaiser", PREFIX ... "kaiser, unknown");
}

public void Test_ServerErrorLeavesThePlayerUnknown() {
	RunnerHttp.Route(k_EHTTPMethodGET, KAISER_URL, k_EHTTPStatusCode500InternalServerError);
	ConnectPlayer("kaiser", KAISER_ID);
	AssertDivOutput("sm_div kaiser", "kaiser, unknown");
}

public void Test_RateLimitedPlayerIsUnknown() {
	RunnerHttp.Route(k_EHTTPMethodGET, KAISER_URL, k_EHTTPStatusCode429TooManyRequests);
	ConnectPlayer("kaiser", KAISER_ID);
	Runner.Seconds(130.0);
	AssertDivOutput("sm_div kaiser", "kaiser, unknown");
	Assert.Equal(RunnerHttp.CountRequests(KAISER_URL), 2, "asked once more after the reset");
}

public void Test_AnswerWithoutPlayerIdIsUnknown() {
	ConnectPlayer("ghost", GHOST_ID);
	Assert.ConsoleContains("Player data for ghost (" ... GHOST_ID ... ") carries no player id");
	AssertDivOutput("sm_div ghost", "ghost, unknown");
}

public void Test_UnknownPlayerIsLoggedWithTheCodesOfTheirName() {
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, KAISER_URL, RunnerHttpFailure_Io);
	ConnectPlayer(CODES_NAME, KAISER_ID);
	Assert.ConsoleContains("No ETF2L data for " ... CODES_NAME ... " (" ... KAISER_ID ... ")");
}

public void Test_PlayerWithoutSteamIdIsUnknownAndNotAskedFor() {
	Runner.MockNative("GetClientAuthId", Mock_GetClientAuthId);
	int lan = ConnectPlayer("lan", "");
	Assert.Equal(RunnerHttp.CountRequests(PLAYER_URL ... "*"), 0);
	Assert.False(Runner.ClientReceived(lan, RunnerMessage_Chat, "lan"), "not announced");
	AssertDivOutput("sm_div lan", "lan, unknown");
}

public void Test_AnswerForPlayerWhoLeftIsDropped() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	RunnerHttp.RouteFile(k_EHTTPMethodGET, KAISER_URL, KAISER_FIXTURE, k_EHTTPStatusCode200OK, 20);
	int kaiser = Runner.ConnectClient("kaiser", KAISER_ID);
	Runner.Disconnect(kaiser);
	int stranger = ConnectPlayer("stranger", STRANGER_ID);
	Assert.Equal(stranger, kaiser, "the stranger takes kaiser's slot");
	Assert.ClientReceived(watcher, RunnerMessage_Chat, STRANGER_LINE);
	Assert.False(Runner.ClientReceived(watcher, RunnerMessage_Chat, "(kaiser)"));
}

public void Test_AnnounceOffAnnouncesNobody() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.False(Runner.ClientReceived(watcher, RunnerMessage_Chat, "(kaiser)"));
}

public void Test_AnnounceOffStillShowsDiv() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("kaiser", KAISER_ID);
	Runner.ClientCommand(watcher, "sm_div");
	Assert.ClientReceived(watcher, RunnerMessage_Console, KAISER_LINE);
}

public void Test_AdminsOnlyAnnouncementReachesAdmins() {
	int admin = ConnectPlayer("admin", WATCHER_ID);
	SetUserFlagBits(admin, ADMFLAG_GENERIC);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.ClientReceived(admin, RunnerMessage_Chat, KAISER_LINE);
}

public void Test_AdminsOnlyAnnouncementSkipsOtherPlayers() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectSourceTV();
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.False(Runner.ClientReceived(watcher, RunnerMessage_Chat, "(kaiser)"));
	Assert.Equal(g_SourceTVChatCount, 0, "not in the demo");
}
