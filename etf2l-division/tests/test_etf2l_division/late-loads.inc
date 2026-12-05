/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of enabling lookups at runtime and of late loads.
 */

// ------------------------------------------------- enabling and late loads

public void Test_DisabledPluginAsksForNobody() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.Equal(RunnerHttp.RequestCount(), 0);
	Assert.False(Runner.ClientReceived(watcher, RunnerMessage_Chat, "(kaiser)"));
}

public void Test_EnablingAtRuntimeLooksUpPresentPlayersWithoutAnnouncing() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("kaiser", KAISER_ID);
	Runner.Command("sm_etf2l_division_enable 1");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(PLAYERS_URL, k_EHTTPMethodPOST), 1, "asked for together");
	Assert.False(Runner.ClientReceived(watcher, RunnerMessage_Chat, "(kaiser)"), "not announced");
	AssertDivOutput("sm_div", KAISER_LINE);
}

public void Test_LookupSettlingWhileDisabledIsNeverAnnounced() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	RunnerHttp.RouteFile(k_EHTTPMethodGET, KAISER_URL, KAISER_FIXTURE, k_EHTTPStatusCode200OK, 20);
	Runner.ConnectClient("kaiser", KAISER_ID);
	Runner.Command("sm_etf2l_division_enable 0");
	Runner.Frames(ANSWER_FRAMES);
	Runner.Command("sm_etf2l_division_enable 1");
	Runner.Frames(ANSWER_FRAMES);
	Assert.False(Runner.ClientReceived(watcher, RunnerMessage_Chat, "(kaiser)"), "not announced");
	Assert.Equal(RunnerHttp.CountRequests(KAISER_URL), 1, "the answer is kept");
	AssertDivOutput("sm_div kaiser", KAISER_LINE);
}

public void Test_EnabledPluginAnnouncesLaterConnects() {
	Runner.Command("sm_etf2l_division_enable 0");
	Runner.Command("sm_etf2l_division_enable 1");
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.ClientReceived(watcher, RunnerMessage_Chat, KAISER_LINE);
}

public void Test_LateLoadAsksForPresentPlayersInOneRequest() {
	UnloadPlugin("etf2l-division");
	ConnectPlayer("kaiser", KAISER_ID);
	ConnectPlayer("mirai", MIRAI_ID);
	ConnectPlayer("stranger", STRANGER_ID);
	Runner.Command("sm plugins load etf2l-division");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(PLAYERS_URL, k_EHTTPMethodPOST), 1);
	Assert.Equal(RunnerHttp.CountRequests(PLAYER_URL ... "*"), 0, "nobody is asked for alone");
}

public void Test_LateLoadAnnouncesPresentPlayers() {
	UnloadPlugin("etf2l-division");
	ConnectPlayer("kaiser", KAISER_ID);
	ConnectPlayer("mirai", MIRAI_ID);
	int stranger = ConnectPlayer("stranger", STRANGER_ID);
	Runner.Command("sm plugins load etf2l-division");
	Runner.Frames(ANSWER_FRAMES);
	Assert.ClientReceived(stranger, RunnerMessage_Chat, KAISER_LINE);
	Assert.ClientReceived(stranger, RunnerMessage_Chat, MIRAI_LINE);
	Assert.ClientReceived(stranger, RunnerMessage_Chat, STRANGER_LINE);
}

public void Test_LateLoadUsesYoungStoredAnswersWithoutAsking() {
	ConnectPlayer("kaiser", KAISER_ID);
	int stranger = ConnectPlayer("stranger", STRANGER_ID);
	Runner.Command("sm plugins reload etf2l-division");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.RequestCount(), 2, "only the two lookups at the connects");
	Runner.ClientCommand(stranger, "sm_div");
	Assert.ClientReceived(stranger, RunnerMessage_Console, KAISER_LINE);
	Assert.ClientReceived(stranger, RunnerMessage_Console, STRANGER_LINE);
}

public void Test_LateLoadWhileTheApiIsDownKeepsStoredAnswers() {
	ConnectPlayer("kaiser", KAISER_ID);
	int stranger = ConnectPlayer("stranger", STRANGER_ID);
	UnloadPlugin("etf2l-division");
	AgeStoredAnswers(8);
	FailEveryRequest();
	Runner.Command("sm plugins load etf2l-division");
	Runner.Frames(ANSWER_FRAMES);
	Runner.ClientCommand(stranger, "sm_div");
	Assert.ClientReceived(stranger, RunnerMessage_Console, KAISER_LINE);
	Assert.ClientReceived(stranger, RunnerMessage_Console, STRANGER_LINE);
}

public void Test_LateLoadWhileTheApiIsDownLeavesNewPlayersUnknown() {
	UnloadPlugin("etf2l-division");
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	FailEveryRequest();
	Runner.Command("sm plugins load etf2l-division");
	Runner.Frames(ANSWER_FRAMES);
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Chat, "kaiser"), "not announced");
	Runner.ClientCommand(kaiser, "sm_div");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "kaiser, unknown");
}

// The answer for the players already there is not for a newcomer in a
// slot one of them left, whose own lookup is still running.
public void Test_LateLoadAnswerForPlayerWhoLeftIsDropped() {
	UnloadPlugin("etf2l-division");
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	RunnerHttp.RouteFile(k_EHTTPMethodPOST, PLAYERS_URL, "fixtures/players.json", k_EHTTPStatusCode200OK, 20);
	RunnerHttp.RouteFile(k_EHTTPMethodGET, PLAYER_URL ... MIRAI_ID, "fixtures/player/" ... MIRAI_ID ... ".json",
	                     k_EHTTPStatusCode200OK, 100);
	Runner.Command("sm plugins load etf2l-division");
	Runner.Disconnect(kaiser);
	int mirai = Runner.ConnectClient("mirai", MIRAI_ID);
	Assert.Equal(mirai, kaiser, "mirai takes kaiser's slot");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(PLAYERS_URL, k_EHTTPMethodPOST), 1, "kaiser was asked for");
	AssertDivOutput("sm_div mirai", PREFIX ... "mirai, pending");
}

public void Test_PlayerAuthorizedAfterLateLoadIsAnnounced() {
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	UnloadPlugin("etf2l-division");
	Runner.ConnectClient("kaiser", KAISER_ID, false);
	Runner.Command("sm plugins load etf2l-division");
	Runner.Seconds(1.0);
	Runner.Frames(ANSWER_FRAMES);
	Assert.ClientReceived(watcher, RunnerMessage_Chat, KAISER_LINE);
	Assert.Equal(RunnerHttp.CountRequests(KAISER_URL), 1, "asked for alone, once authorized");
}
