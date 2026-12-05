/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Queries: encoding, replacing and adding values, their lifetime and the
 * errors of bad names and values.
 */

// ---------------------------------------------------------------- queries

public void Test_QueryValuesAreUrlEncoded() {
	ETF2LCompetitionQuery query = new ETF2LCompetitionQuery();
	query.SetName("Bits & Bytes/2");
	ETF2LCompetitionList.Fetch(OnCompetitions, 0, query);
	Runner.Frames(1);
	AssertRequestUrl(0, API_URL ... "/competition/list?name=Bits%20%26%20Bytes%2F2");
}

public void Test_SetReplacesAValueAndAddCollectsThem() {
	ETF2LMatchQuery query = new ETF2LMatchQuery();
	query.Page = 1;
	query.Page = 3;
	query.AddPlayer(5001);
	query.AddPlayer(5001);
	query.AddPlayer(5002);
	ETF2LMatchList.Fetch(OnMatchListStatus, 0, query);
	Runner.Frames(1);
	AssertRequestUrl(0, API_URL ... "/matches?page=3&players%5B%5D=5001&players%5B%5D=5002");
}

public void Test_QueryIsUsedUpByItsRequest() {
	Runner.ExpectError("was already used by a request");
	ETF2LQuery query = new ETF2LQuery();
	query.Limit = 5;
	ETF2LMatchList.FetchOfTeam(4242, OnMatchListStatus, 0, query);
	ETF2LMatchList.FetchOfTeam(4242, OnMatchListStatus, 0, query);
}

public void Test_UnusedQueryGoesWithThePluginThatMadeIt() {
	char output[32];
	Runner.CommandOutput(output, sizeof(output), "etf2l_api_test_query");
	ETF2LQuery query = view_as<ETF2LQuery>(StringToInt(output));
	Assert.True(query != null, "the other plugin printed its query");
	Runner.Command("sm plugins unload other_plugin");
	Runner.Frames(1);

	Runner.ExpectError("was already used by a request");
	query.Limit = 5;
}

public void Test_QueryNameIsLowerCaseLetters() {
	Runner.ExpectError("\"Limit\" is no query parameter name");
	ETF2LQuery query = new ETF2LQuery();
	query.SetInt("Limit", 5);
}

public void Test_QueryNameMayNotStartWithADigit() {
	Runner.ExpectError("\"1st\" is no query parameter name");
	ETF2LQuery query = new ETF2LQuery();
	query.SetInt("1st", 5);
}

public void Test_QueryNameOfMoreThan31CharactersIsAnError() {
	Runner.ExpectError("Query parameter name of 32 characters is too long (at most 31)");
	ETF2LQuery query = new ETF2LQuery();
	query.SetInt("a_query_parameter_name_of_32_cha", 1);
}

public void Test_QueryValueOfMoreThan127CharactersIsAnError() {
	Runner.ExpectError("Query value of 128 characters is too long (at most 127)");
	char value[129];
	for (int i = 0; i < 128; i++) {
		value[i] = 'a';
	}
	ETF2LQuery query = new ETF2LQuery();
	query.SetString("name", value);
}

public void Test_RequestWhoseKeyDoesNotFitIsAnError() {
	Runner.ExpectError("The query of the request is too long");
	ETF2LMatchQuery query = new ETF2LMatchQuery();
	// "players%5B%5D=" and the values: 500 characters fit the query string
	// of at most 511, but not the key with "team/4242/matches?" in front.
	AddPlayersValue(query, 'a', 127);
	AddPlayersValue(query, 'b', 127);
	AddPlayersValue(query, 'c', 127);
	AddPlayersValue(query, 'd', 60);
	ETF2LMatchList.FetchOfTeam(4242, OnMatchListStatus, 0, query);
}

static void AddPlayersValue(ETF2LQuery query, char letter, int length) {
	char value[128];
	for (int i = 0; i < length; i++) {
		value[i] = letter;
	}
	query.AddString("players", value);
}
