/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Stored answers: fresh, old, standing in, not found, broken, of another
 * request, and pruning.
 */

// ---------------------------------------------------------- stored answers

public void Test_AnswerIsStoredAsTheApiSentIt() {
	int before = GetTime();
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	Handle envelope = LoadStored("team/4242");
	Assert.True(envelope != null, "team_4242.json is stored");
	char request[64];
	json_object_get_string(envelope, "request", request, sizeof(request));
	Assert.StrEqual(request, "team/4242");
	Assert.Equal(json_object_get_int(envelope, "status"), 200);
	Assert.True(json_object_get_int(envelope, "fetched") >= before);
	Handle body = json_object_get(envelope, "body");
	Handle team = json_object_get(body, "team");
	Assert.Equal(json_typeof(json_object_get(team, "competitions")), JSON_OBJECT,
	             "stored as the API sent it, not normalized");
	delete team;
	delete body;
	delete envelope;
}

public void Test_QueryIsPartOfTheStoredRequest() {
	ETF2LQuery query = new ETF2LQuery();
	query.Limit = 5;
	ETF2LMatchList.FetchOfTeam(4242, OnMatchListStatus, 0, query);
	Runner.Frames(ANSWER_FRAMES);
	Handle envelope = LoadStored("team/4242/matches?limit=5");
	Assert.True(envelope != null, "team_4242_matches_limit=5.json is stored");
	char request[64];
	json_object_get_string(envelope, "request", request, sizeof(request));
	Assert.StrEqual(request, "team/4242/matches?limit=5");
	delete envelope;
}

public void Test_FreshStoredAnswerIsUsedWithoutRequest() {
	StoreAnswer("team/4242", "team/4242.json", AN_HOUR - 60);
	ETF2LTeam.Fetch(4242, OnTeamName);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.StrEqual(g_Text, "Eight Bit Heroes");
	Assert.Equal(RunnerHttp.RequestCount(), 0);
}

public void Test_OldStoredAnswerIsAskedForAgain() {
	StoreAnswer("team/4242", "team/4242.json", AN_HOUR + 60);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.Equal(RunnerHttp.RequestCount(), 1);
	Handle envelope = LoadStored("team/4242");
	Assert.True(json_object_get_int(envelope, "fetched") >= GetTime() - 5, "the new answer is stored");
	delete envelope;
}

public void Test_MaxAgeOfTheRequestIsUsed() {
	StoreAnswer("team/4242", "team/4242.json", 600);
	ETF2LTeam.Fetch(4242, OnStatusOnly, 0, 900);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.RequestCount(), 0, "600 seconds are young enough for 900");
	ETF2LTeam.Fetch(4242, OnStatusOnly, 0, 300);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.RequestCount(), 1, "but too old for 300");
	Assert.Equal(g_Calls, 2);
}

public void Test_MaxAgeCvarIsTheDefault() {
	FindConVar("sm_etf2l_api_maxage").IntValue = 60;
	StoreAnswer("team/4242", "team/4242.json", 120);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.Equal(RunnerHttp.RequestCount(), 1);
}

public void Test_NoMaxAgeAlwaysAsks() {
	StoreAnswer("team/4242", "team/4242.json", 0);
	ETF2LTeam.Fetch(4242, OnStatusOnly, 0, ETF2L_MAXAGE_NONE);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.Equal(RunnerHttp.RequestCount(), 1);
}

public void Test_StoredAnswerStandsInWhenTheApiFails() {
	StoreAnswer("team/4242", "team/4242.json", 30 * 86400);
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/4242", k_EHTTPStatusCode500InternalServerError);
	ETF2LTeam.Fetch(4242, OnTeamName);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Stale);
	Assert.StrEqual(g_Text, "Eight Bit Heroes", "however old it is");
}

public void Test_StoredAnswerStandsInAlsoWithoutMaxAge() {
	StoreAnswer("team/4242", "team/4242.json", 0);
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, API_URL ... "/team/4242", RunnerHttpFailure_Io);
	ETF2LTeam.Fetch(4242, OnTeamName, 0, ETF2L_MAXAGE_NONE);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Stale);
	Assert.StrEqual(g_Text, "Eight Bit Heroes");
}

public void Test_StoredNotFoundIsUsedWithoutRequest() {
	StoreNotFound("team/4343", 60);
	ETF2LTeam.Fetch(4343, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_NotFound);
	Assert.Equal(RunnerHttp.RequestCount(), 0);
}

public void Test_OldStoredNotFoundStandsInWhenTheApiFails() {
	StoreNotFound("team/4343", 2 * AN_HOUR);
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/4343", k_EHTTPStatusCode503ServiceUnavailable);
	ETF2LTeam.Fetch(4343, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_NotFound);
	Assert.Equal(RunnerHttp.RequestCount(), 1);
}

public void Test_BrokenAnswerDoesNotReplaceTheStoredOne() {
	StoreAnswer("team/4242", "team/4242.json", 2 * AN_HOUR);
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/4242", k_EHTTPStatusCode200OK,
	                 "{\"team\": \"malformed\", \"status\": {\"code\": 200}}");
	ETF2LTeam.Fetch(4242, OnTeamName);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Stale);
	Assert.StrEqual(g_Text, "Eight Bit Heroes");
	Handle envelope = LoadStored("team/4242");
	Assert.True(json_object_get_int(envelope, "fetched") <= GetTime() - 2 * AN_HOUR, "the old answer stays");
	delete envelope;
}

public void Test_YoungStoredAnswerThatIsBrokenIsAskedForAgain() {
	WriteEnvelope("team/4242", 200, "{\"team\": \"malformed\"}", 60);
	ETF2LTeam.Fetch(4242, OnTeamName);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.StrEqual(g_Text, "Eight Bit Heroes");
	Assert.Equal(RunnerHttp.RequestCount(), 1);
	Assert.True(SharedLogContains("The stored answer to team/4242 is not what the ETF2L API sends for it"));
}

// Answers the whitelists with the body; the stored ones are two hours old.
static void FetchWhitelistsAnsweredWith(const char[] body) {
	StoreAnswer("whitelists", "whitelists.json", 2 * AN_HOUR);
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/whitelists", k_EHTTPStatusCode200OK, body);
	ETF2LWhitelistList.Fetch(OnWhitelists);
	Runner.Frames(ANSWER_FRAMES);
}

public void Test_KeyedAnswerWhoseFieldIsNoObjectIsBroken() {
	FetchWhitelistsAnsweredWith("{\"whitelists\": \"malformed\", \"status\": {\"code\": 200}}");
	AssertAnsweredOnce(ETF2LStatus_Stale);
	Assert.True(SharedLogContains("The ETF2L API's answer to whitelists is not what it sends for it"));
}

public void Test_KeyedAnswerWithAListOfItemsIsBroken() {
	FetchWhitelistsAnsweredWith("{\"whitelists\": [{}], \"status\": {\"code\": 200}}");
	AssertAnsweredOnce(ETF2LStatus_Stale);
	Assert.True(SharedLogContains("The ETF2L API's answer to whitelists is not what it sends for it"),
	            "only an empty list means none");
}

public void Test_StoredAnswerOfAnotherRequestIsIgnored() {
	// The request team_4242 would be stored in the file of team/4242.
	char body[FIXTURE_LENGTH];
	ReadFixture("team/4242.json", body, sizeof(body));
	WriteEnvelope("team_4242", 200, body, 0);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.Equal(RunnerHttp.RequestCount(), 1, "nothing is stored for team/4242");
}

public void Test_UnreadableStoredAnswerIsIgnored() {
	CreateDataDirectory("cache");
	char path[PLATFORM_MAX_PATH];
	StoredPath("team/4242", path, sizeof(path));
	WriteText(path, "{ not json");
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.Equal(RunnerHttp.RequestCount(), 1);
	Assert.True(SharedLogContains("cannot be read, ignoring it"));
}

public void Test_OldStoredAnswersArePrunedAtMapStart() {
	char path[PLATFORM_MAX_PATH];
	StoredPath("team/4242", path, sizeof(path));
	Assert.False(FileExists(path), "not fetched again for a year");
	StoredPath("player/5001", path, sizeof(path));
	Assert.True(FileExists(path), "fetched just now");
	Assert.True(SharedLogContains("Deleted 1 stored answers of the ETF2L API that were older than 30 days"));
}

public void Test_ZeroCacheDaysKeepsEveryStoredAnswer() {
	char path[PLATFORM_MAX_PATH];
	StoredPath("team/4242", path, sizeof(path));
	Assert.True(FileExists(path));
}

public void Test_ReloadDeletesOldStoredAnswersAndKeepsTheOthers() {
	StoreAnswer("team/4242", "team/4242.json", 0);
	StoreAnswer("player/5001", "player/5001.json", 0);
	Runner.MockNative("GetFileTime", Mock_GetFileTime);
	// The reload runs on the next frame, the plugin's config and
	// OnConfigsExecuted from the command buffer after it.
	Runner.Command("sm plugins reload etf2l-api");
	Runner.Frames(3);

	char path[PLATFORM_MAX_PATH];
	StoredPath("team/4242", path, sizeof(path));
	Assert.False(FileExists(path), "not fetched again for a year");
	Assert.True(SharedLogContains("Deleted 1 stored answers of the ETF2L API that were older than 30 days"));
	ETF2LPlayer.Fetch("5001", OnPlayerStatus);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.Equal(RunnerHttp.RequestCount(), 0, "the other one is kept and used");
}
