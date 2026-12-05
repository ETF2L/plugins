/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Shared requests, and requests the API fails to answer.
 */

// ------------------------------------------------------- shared requests

public void Test_SameRequestIsShared() {
	ETF2LTeam.Fetch(4242, OnStatusOnly, 1);
	ETF2LTeam.Fetch(4242, OnStatusOnly, 2);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 2);
	Assert.Equal(g_DataSum, 3, "each callback with its own data");
	Assert.Equal(RunnerHttp.RequestCount(), 1);
}

public void Test_RequestOnItsWayIsShared() {
	RunnerHttp.RouteFile(k_EHTTPMethodGET, API_URL ... "/team/4242", "fixtures/team/4242.json",
	                     k_EHTTPStatusCode200OK, 10);
	ETF2LTeam.Fetch(4242, OnStatusOnly, 1);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.PendingRequests(), 1, "on its way");
	ETF2LTeam.Fetch(4242, OnStatusOnly, 2);
	Runner.Frames(15);
	Assert.Equal(g_Calls, 2);
	Assert.Equal(RunnerHttp.RequestCount(), 1);
}

public void Test_SharedRequestIsFreshEnoughForEveryWaiter() {
	StoreAnswer("team/4242", "team/4242.json", 60);
	ETF2LTeam.Fetch(4242, OnStatusOnly, 1, AN_HOUR);
	ETF2LTeam.Fetch(4242, OnStatusOnly, 2, ETF2L_MAXAGE_NONE);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 2);
	Assert.Equal(RunnerHttp.RequestCount(), 1, "the stored answer is too old for the second");
}

public void Test_DifferentQueriesAreDifferentRequests() {
	ETF2LQuery first = new ETF2LQuery();
	first.Limit = 5;
	ETF2LMatchList.FetchOfTeam(4242, OnMatchListStatus, 0, first);
	ETF2LMatchList.FetchOfTeam(4242, OnMatchListStatus, 0, null);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 2);
	Assert.Equal(RunnerHttp.RequestCount(), 2);
}

// ----------------------------------------------------------------- errors

public void Test_ServerErrorFailsAndStoresNothing() {
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/4242", k_EHTTPStatusCode500InternalServerError);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Failed);
	Assert.True(LoadStored("team/4242") == null);
	Assert.True(SharedLogContains("The ETF2L API answered team/4242 with status 500"));
}

public void Test_AnswerThatIsNoJsonFails() {
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/4242", k_EHTTPStatusCode200OK,
	                 "<html>not what you asked for</html>");
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Failed);
	Assert.True(LoadStored("team/4242") == null);
	Assert.True(SharedLogContains("The ETF2L API answered team/4242 with something that is no JSON object"));
}

public void Test_AnswerWithoutWhatWasAskedForFails() {
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/4242/transfers", k_EHTTPStatusCode200OK,
	                 "{\"data\": \"malformed\", \"meta\": {}}");
	ETF2LTransferList.FetchOfTeam(4242, OnTransferListStatus);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Failed);
	Assert.True(LoadStored("team/4242/transfers") == null);
	Assert.True(SharedLogContains("The ETF2L API's answer to team/4242/transfers is not what it sends for it"));
}

public void Test_NetworkFailureFails() {
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, API_URL ... "/team/4242", RunnerHttpFailure_Io);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Failed);
	Assert.True(SharedLogContains("The request team/4242 to the ETF2L API failed: no answer"));
}

public void Test_AnswerTooLateFails() {
	// sm_etf2l_api_timeout is 1 second here; the answer would come after 3.
	RunnerHttp.RouteFile(k_EHTTPMethodGET, API_URL ... "/team/4242", "fixtures/team/4242.json",
	                     k_EHTTPStatusCode200OK, 200);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Seconds(2.0);
	AssertAnsweredOnce(ETF2LStatus_Failed);
	Assert.True(SharedLogContains("failed: no answer in time"));
}

public void Test_AnswerWithinTheTimeoutArrives() {
	RunnerHttp.RouteFile(k_EHTTPMethodGET, API_URL ... "/team/4242", "fixtures/team/4242.json",
	                     k_EHTTPStatusCode200OK, 200);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Seconds(4.0);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

public void Test_FailuresAreLoggedOnceUntilTheApiAnswers() {
	RunnerHttpRoute route = RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/*",
	                                         k_EHTTPStatusCode500InternalServerError);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	ETF2LTeam.Fetch(4343, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	ETF2LTeam.Fetch(4444, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 3);
	Assert.Equal(CountSharedLogLines("with status 500"), 1, "the first failure only");
	Assert.True(SharedLogContains("Further failures are not logged until the API answers again"));
	Assert.False(SharedLogContains("The ETF2L API answers again"));

	route.Remove();
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	Assert.True(SharedLogContains("The ETF2L API answers again"));
}

any Mock_OpenFileWithoutBodies(RunnerCall call) {
	char path[PLATFORM_MAX_PATH];
	call.GetArgString(1, path, sizeof(path));
	if (StrContains(path, ".body") != -1) {
		return 0;
	}
	return call.CallOriginal();
}

public void Test_AnswerThatCannotBeWrittenFailsAndEndsItsRequest() {
	Runner.MockNative("OpenFile", Mock_OpenFileWithoutBodies);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Failed);
	Assert.True(SharedLogContains("The answer of the ETF2L API to team/4242 cannot be written into"));

	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 2, "the next request for the key is a new one and ends too");
}

public void Test_UnloadedWaiterIsLeftOutOfItsSharedRequest() {
	Runner.Command("etf2l_api_test_fetch");
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Command("sm plugins unload other_plugin");
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.Equal(RunnerHttp.RequestCount(), 1, "one shared request");
	Assert.False(Runner.ConsoleContains("answered"), "the unloaded plugin's callback did not run");
}
