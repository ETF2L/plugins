/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The cvars, the lock of the API URL, what every request sends and the
 * errors of a bad request.
 */

// -------------------------------------------------------------- the cvars

public void Test_CvarsHaveTheirDefaults() {
	Assert.Equal(FindConVar("sm_etf2l_api_timeout").IntValue, 10);
	Assert.Equal(FindConVar("sm_etf2l_api_maxage").IntValue, 3600);
	Assert.Equal(FindConVar("sm_etf2l_api_cache_days").IntValue, 30);
	char version[32];
	FindConVar("sm_etf2l_api_version").GetString(version, sizeof(version));
	Assert.StrEqual(version, PLUGIN_VERSION);
}

public void Test_CacheDaysAreAtMostTenYears() {
	ConVar days = FindConVar("sm_etf2l_api_cache_days");
	days.IntValue = 50000;
	Assert.Equal(days.IntValue, 3650);
}

public void Test_ApiUrlIsLockedAfterTheConfigs() {
	FindConVar("sm_etf2l_api_url").SetString("http://evil.test");
	char url[64];
	FindConVar("sm_etf2l_api_url").GetString(url, sizeof(url));
	Assert.StrEqual(url, API_URL);
	Assert.True(SharedLogContains("Refused to change sm_etf2l_api_url to \"http://evil.test\": it is locked to \""
	                              ... API_URL ... "\""));

	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/team/4242"), 1, "requests still go to the locked URL");
}

public void Test_RefusedValueIsLoggedWithItsCodes() {
	FindConVar("sm_etf2l_api_url").SetString("{red}:star:");
	Assert.True(SharedLogContains("Refused to change sm_etf2l_api_url to \"{red}:star:\""));
}

public void Test_MaxAgeCvarCanChange() {
	FindConVar("sm_etf2l_api_maxage").IntValue = 60;
	Assert.Equal(FindConVar("sm_etf2l_api_maxage").IntValue, 60);
}

public void Test_TrailingSlashOfTheUrlIsDropped() {
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertRequestUrl(0, API_URL ... "/team/4242");
	AssertAnsweredOnce(ETF2LStatus_OK);
}

public void Test_RequestsSayWhoAndWhatTheyAccept() {
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	RunnerHttpRequest request = RunnerHttp.GetRequest(0);
	Assert.Equal(request.Method, k_EHTTPMethodGET);
	char value[64];
	Assert.True(request.GetHeader("Accept", value, sizeof(value)));
	Assert.StrEqual(value, "application/json");
	Assert.True(request.GetHeader("User-Agent", value, sizeof(value)));
	Assert.StrContains(value, "tf2-etf2l-api/" ... PLUGIN_VERSION);
}

public void Test_LeftoverTransferFilesAreDeletedAtStart() {
	char leftOver[PLATFORM_MAX_PATH];
	LeftoverTransferFile(leftOver, sizeof(leftOver));
	Assert.False(FileExists(leftOver));
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "data/etf2l-api/tmp");
	Assert.True(DirExists(path), "the directory itself stays");
}

// --------------------------------------------------------------- requests

public void Test_CallbackRunsOnALaterFrame() {
	StoreAnswer("team/4242", "team/4242.json", 0);
	ETF2LTeam.Fetch(4242, OnStatusOnly);
	Assert.Equal(g_Calls, 0, "not inside the Fetch call, not even for a stored answer");
	Runner.Frames(1);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

public void Test_DataReachesTheCallback() {
	ETF2LTeam.Fetch(4242, OnStatusOnly, 1234);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_DataSum, 1234);
}

public void Test_UnknownTeamIsNotFound() {
	ETF2LTeam.Fetch(9999, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_NotFound);
}

public void Test_NotFoundIsStoredAndUsedAgain() {
	ETF2LTeam.Fetch(9999, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	ETF2LTeam.Fetch(9999, OnStatusOnly);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 2);
	Assert.Equal(g_Status, ETF2LStatus_NotFound);
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/team/9999"), 1, "the stored 404 answers the second request");
}

public void Test_InvalidIdIsAnError() {
	Runner.ExpectError("Invalid id \"12ab\"");
	ETF2L_Request(ETF2LEndpoint_Team, "12ab", null, OnStatusOnly);
}

public void Test_IdZeroIsAnError() {
	Runner.ExpectError("Invalid id \"0\"");
	ETF2LTeam.Fetch(0, OnStatusOnly);
}

public void Test_IdOfAnEndpointWithoutIdIsAnError() {
	Runner.ExpectError("Invalid id \"1\"");
	ETF2L_Request(ETF2LEndpoint_Bans, "1", null, OnStatusOnly);
}

public void Test_InvalidEndpointIsAnError() {
	Runner.ExpectError("Invalid ETF2L endpoint 99");
	ETF2L_Request(view_as<ETF2LEndpoint>(99), "", null, OnStatusOnly);
}

public void Test_InvalidMaxAgeIsAnError() {
	Runner.ExpectError("Invalid maxAge -2");
	ETF2LTeam.Fetch(4242, OnStatusOnly, 0, -2);
}

public void Test_RequestNeedsACallback() {
	Runner.ExpectError("A request needs a callback");
	ETF2L_Request(ETF2LEndpoint_Team, "4242", null, INVALID_FUNCTION);
}
