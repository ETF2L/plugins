/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Pacing by the rate limit headers and the wait after a 429.
 */

// ------------------------------------------------- pacing and rate limit

static void FetchSixDifferentRequests() {
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	ETF2LCompetition.Fetch(1053, OnCompetition);
	ETF2LMatch.Fetch(9001, OnMatchDetails);
	ETF2LWhitelistList.Fetch(OnWhitelists);
	ETF2LTable.Fetch(1053, OnTable);
	ETF2LPlayer.Fetch(KAISER, OnPlayer);
}

public void Test_AtMostFourRequestsAreOnTheirWay() {
	FetchSixDifferentRequests();
	Runner.Frames(1);
	Assert.Equal(RunnerHttp.RequestCount(), 4);
	Runner.Frames(1);
	Assert.Equal(RunnerHttp.RequestCount(), 6, "the others go when answers came");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 6);
}

public void Test_RequestsGoOutInTheOrderTheyWereMade() {
	FetchSixDifferentRequests();
	Runner.Frames(ANSWER_FRAMES);
	AssertRequestUrl(0, API_URL ... "/team/4242");
	AssertRequestUrl(1, API_URL ... "/competition/1053");
	AssertRequestUrl(2, API_URL ... "/matches/9001");
	AssertRequestUrl(3, API_URL ... "/whitelists");
	AssertRequestUrl(4, API_URL ... "/competition/1053/tables");
	AssertRequestUrl(5, API_URL ... "/player/" ... KAISER);
}

// Answers the URL with the fixture file, delayFrames late, saying that this
// many requests are left.
static RunnerHttpRoute RouteWithRemaining(const char[] url, const char[] file, const char[] remaining,
                                          int delayFrames = 0) {
	RunnerHttpRoute route = RunnerHttp.RouteFile(k_EHTTPMethodGET, url, file, k_EHTTPStatusCode200OK, delayFrames);
	route.SetHeader("X-RateLimit-Limit", "60");
	route.SetHeader("X-RateLimit-Remaining", remaining);
	return route;
}

// Answers team 4242 saying that this many requests are left.
static RunnerHttpRoute RouteTeamWithRemaining(const char[] remaining) {
	return RouteWithRemaining(API_URL ... "/team/4242", "fixtures/team/4242.json", remaining);
}

public void Test_NoRequestLeftSendsOneAtATime() {
	RouteTeamWithRemaining("0");
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	ETF2LCompetition.Fetch(1053, OnCompetition);
	ETF2LMatch.Fetch(9001, OnMatchDetails);
	ETF2LWhitelistList.Fetch(OnWhitelists);
	Runner.Frames(1);
	Assert.Equal(RunnerHttp.RequestCount(), 2, "one at a time");
	Runner.Frames(1);
	Assert.Equal(RunnerHttp.RequestCount(), 4, "its answer said nothing of a limit");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 4);
}

public void Test_FewRequestsLeftLimitTheRequestsOnTheirWay() {
	RouteTeamWithRemaining("2");
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	ETF2LCompetition.Fetch(1053, OnCompetition);
	ETF2LMatch.Fetch(9001, OnMatchDetails);
	ETF2LWhitelistList.Fetch(OnWhitelists);
	Runner.Frames(1);
	Assert.Equal(RunnerHttp.RequestCount(), 3, "two at once");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 4);
}

// Refuses the URL pattern with the API's 429, delayFrames late; reset is the
// X-RateLimit-Reset header, none when 0.
static RunnerHttpRoute RouteRefused(const char[] url, int reset = 0, int delayFrames = 0) {
	RunnerHttpRoute route = RunnerHttp.Route(k_EHTTPMethodGET, url, k_EHTTPStatusCode429TooManyRequests,
	                                         "{\"message\": \"Too Many Attempts.\"}", delayFrames);
	route.SetHeader("X-RateLimit-Remaining", "0");
	if (reset > 0) {
		char value[16];
		IntToString(reset, value, sizeof(value));
		route.SetHeader("X-RateLimit-Reset", value);
	}
	return route;
}

// Refuses team 4242 with the API's 429; reset as for RouteRefused.
static RunnerHttpRoute RouteTeamRefused(int reset = 0) {
	return RouteRefused(API_URL ... "/team/4242", reset);
}

public void Test_RefusedRequestIsSentAgainWhenTheLimitResets() {
	RunnerHttpRoute route = RouteTeamRefused(GetTime() + 20);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(route.Hits, 1);
	route.Remove();
	Runner.Seconds(18.0);
	Assert.Equal(RunnerHttp.RequestCount(), 1, "waits for the reset");
	Assert.Equal(g_Calls, 0);
	Runner.Seconds(5.0);
	Assert.Equal(RunnerHttp.RequestCount(), 2);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.True(SharedLogContains("The ETF2L API's rate limit is used up, requests wait"));
}

public void Test_RetryAfterOfTheRefusalIsTheWait() {
	RunnerHttpRoute route = RouteTeamRefused(GetTime() + 100);
	route.SetHeader("Retry-After", "20");
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	route.Remove();
	Runner.Seconds(18.0);
	Assert.Equal(RunnerHttp.RequestCount(), 1, "waits as Retry-After says, not until the reset time");
	Runner.Seconds(5.0);
	Assert.Equal(RunnerHttp.RequestCount(), 2);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

public void Test_RefusalWithoutResetWaitsFiveSeconds() {
	RunnerHttpRoute route = RouteTeamRefused();
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	route.Remove();
	Runner.Seconds(4.5);
	Assert.Equal(RunnerHttp.RequestCount(), 1);
	Runner.Seconds(1.0);
	Assert.Equal(RunnerHttp.RequestCount(), 2);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

public void Test_WaitForTheResetIsAtMostTwoMinutes() {
	RunnerHttpRoute route = RouteTeamRefused(GetTime() + 1000);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	route.Remove();
	Runner.Seconds(118.0);
	Assert.Equal(RunnerHttp.RequestCount(), 1);
	Runner.Seconds(4.0);
	Assert.Equal(RunnerHttp.RequestCount(), 2);
}

public void Test_OtherRequestsWaitForTheReset() {
	RunnerHttpRoute route = RouteTeamRefused();
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	route.Remove();
	ETF2LCompetition.Fetch(1053, OnCompetition);
	ETF2LWhitelistList.Fetch(OnWhitelists);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.RequestCount(), 1, "nothing is sent while the limit is used up");

	Runner.Seconds(4.9);
	Assert.Equal(RunnerHttp.RequestCount(), 1);
	for (int frame = 0; frame < 30 && RunnerHttp.RequestCount() == 1; frame++) {
		Runner.Frames(1);
	}
	Assert.Equal(RunnerHttp.RequestCount(), 2, "the refused request goes first, alone");
	AssertRequestUrl(1, API_URL ... "/team/4242");
	Runner.Frames(ANSWER_FRAMES);
	AssertRequestUrl(2, API_URL ... "/competition/1053");
	AssertRequestUrl(3, API_URL ... "/whitelists");
	Assert.Equal(g_Calls, 3);
}

public void Test_AnswersOnTheirWayHoldBackTheRestByWhatIsLeft() {
	// The answers come one frame after the other, each with fewer left.
	RouteWithRemaining(API_URL ... "/team/4242", "fixtures/team/4242.json", "2", 0);
	RouteWithRemaining(API_URL ... "/competition/1053", "fixtures/competition/1053.json", "1", 1);
	RouteWithRemaining(API_URL ... "/matches/9001", "fixtures/matches/9001.json", "0", 2);
	RunnerHttpRoute refusal = RouteRefused(API_URL ... "/whitelists", 0, 3);
	FetchSixDifferentRequests();
	Runner.Frames(1);
	Assert.Equal(RunnerHttp.RequestCount(), 4, "four at once");
	Runner.Frames(ANSWER_FRAMES + 3);
	Assert.Equal(refusal.Hits, 1);
	Assert.Equal(RunnerHttp.RequestCount(), 4, "the answers left no room for the other two");

	refusal.Remove();
	Runner.Seconds(6.0);
	Assert.Equal(RunnerHttp.RequestCount(), 7);
	AssertRequestUrl(4, API_URL ... "/whitelists");
	AssertRequestUrl(5, API_URL ... "/competition/1053/tables");
	AssertRequestUrl(6, API_URL ... "/player/" ... KAISER);
	Assert.Equal(g_Calls, 6);
}

public void Test_RefusedRequestsGoOutAgainInTheirOrderOneAtATime() {
	RunnerHttpRoute refusal = RouteRefused(API_URL ... "/team/*");
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	ETF2LTeam.Fetch(4343, OnStatusOnly);
	ETF2LTeam.Fetch(4444, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(refusal.Hits, 3, "all three were on their way");
	refusal.Remove();
	RouteWithRemaining(API_URL ... "/team/*", "fixtures/team/4242.json", "0", 5);

	int mostOnTheirWay = 0;
	for (int frame = 0; frame < 1000 && g_Calls < 3; frame++) {
		Runner.Frames(1);
		int onTheirWay = RunnerHttp.PendingRequests();
		mostOnTheirWay = onTheirWay > mostOnTheirWay ? onTheirWay : mostOnTheirWay;
	}
	Assert.Equal(g_Calls, 3);
	Assert.Equal(mostOnTheirWay, 1, "one at a time while the API says none is left");
	AssertRequestUrl(3, API_URL ... "/team/4242");
	AssertRequestUrl(4, API_URL ... "/team/4343");
	AssertRequestUrl(5, API_URL ... "/team/4444");
}

public void Test_SecondRefusalGivesUp() {
	RouteTeamRefused();
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Seconds(6.0);
	Assert.Equal(RunnerHttp.RequestCount(), 2, "sent once more, not a third time");
	AssertAnsweredOnce(ETF2LStatus_RateLimited);
	Assert.True(SharedLogContains("The ETF2L API's rate limit was hit twice for team/4242, giving up"));
	Runner.Seconds(10.0);
	Assert.Equal(RunnerHttp.RequestCount(), 2);
}

public void Test_RequestAfterGivingUpIsSent() {
	RunnerHttpRoute route = RouteTeamRefused();
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Seconds(6.0);
	AssertAnsweredOnce(ETF2LStatus_RateLimited);
	route.Remove();
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Seconds(6.0);
	Assert.Equal(RunnerHttp.RequestCount(), 3, "sent once the wait after the second 429 is over");
	Assert.Equal(g_Calls, 2);
	Assert.Equal(g_Status, ETF2LStatus_OK);
}

public void Test_SecondRefusalWithStoredAnswerIsStale() {
	StoreAnswer("team/4242", "team/4242.json", 2 * AN_HOUR);
	RouteTeamRefused();
	ETF2LTeam.Fetch(4242, OnTeamName);
	Runner.Seconds(6.0);
	AssertAnsweredOnce(ETF2LStatus_Stale);
	Assert.StrEqual(g_Text, "Eight Bit Heroes");
}

// ------------------------------------------------------------ the status

public void Test_StatusOfAnIdlePlugin() {
	ETF2LApiStatus status;
	ETF2L_GetApiStatus(status, sizeof(status));
	Assert.Equal(status.queued, 0);
	Assert.Equal(status.inFlight, 0);
	Assert.Equal(status.rateLimitLeft, -1, "no answer told the limit yet");
	Assert.Equal(status.waitSeconds, 0);
	Assert.False(status.isFailing);
	Assert.Equal(status.storedAnswers, 0);
}

public void Test_StatusCountsQueuedAndInFlightRequests() {
	FetchSixDifferentRequests();
	Runner.Frames(1);
	ETF2LApiStatus status;
	ETF2L_GetApiStatus(status, sizeof(status));
	Assert.Equal(status.inFlight, 4);
	Assert.Equal(status.queued, 2);
}

public void Test_StatusTellsTheRateLimitLeft() {
	RouteTeamWithRemaining("17");
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	ETF2LApiStatus status;
	ETF2L_GetApiStatus(status, sizeof(status));
	Assert.Equal(status.rateLimitLeft, 17);
	Assert.Equal(status.storedAnswers, 1, "the answer was stored");
}

public void Test_StatusTellsTheWaitForTheReset() {
	RunnerHttpRoute route = RouteTeamRefused(GetTime() + 20);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	route.Remove();
	ETF2LApiStatus status;
	ETF2L_GetApiStatus(status, sizeof(status));
	Assert.Equal(status.rateLimitLeft, 0);
	Assert.Equal(status.queued, 1, "the refused request waits");
	Assert.True(status.waitSeconds >= 19 && status.waitSeconds <= 22, "waits %d seconds", status.waitSeconds);
	Runner.Seconds(23.0);
	ETF2L_GetApiStatus(status, sizeof(status));
	Assert.Equal(status.waitSeconds, 0);
}

public void Test_StatusTellsAFailingApi() {
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/4242", k_EHTTPStatusCode500InternalServerError);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	ETF2LApiStatus status;
	ETF2L_GetApiStatus(status, sizeof(status));
	Assert.True(status.isFailing);
}

public void Test_StatusOfASmallerSizeGetsItsFields() {
	int fields[2] = {-5, -5};
	ETF2L_GetApiStatus(fields, sizeof(fields));
	Assert.Equal(fields[0], 0, "queued");
	Assert.Equal(fields[1], 0, "inFlight");
}
