/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * A player, asked for by any kind of id or for a client, their bans, and
 * several players at once.
 */

// ---------------------------------------------------------------- players

void OnPlayer(ETF2LStatus status, ETF2LPlayer player, any data) {
	Answered(status, data);
	Assert.Equal(player.Id, 5001);
	ExpectText(player.GetName(TEXT), "kaiser");
	ExpectText(player.GetCountry(TEXT), "Germany");
	ExpectText(player.GetTitle(TEXT), "Player");
	ExpectText(player.GetSteamId64(TEXT), KAISER);
	ExpectText(player.GetAvatar(TEXT), "https://avatars.example.org/kaiser_full.jpg");
	Assert.Equal(player.Registered, 1500000000);
	Assert.Equal(player.ClassCount, 2);
	ExpectText(player.GetClass(1, TEXT), "Medic");
	Assert.False(player.GetClass(2, TEXT), "no third class");
	Assert.Equal(player.BanCount, 0, "bans sent as null are none");
	Assert.False(player.Banned);
	Assert.Equal(player.TeamCount, 2);
}

public void Test_PlayerIsRead() {
	ETF2LPlayer.Fetch(KAISER, OnPlayer);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/player/" ... KAISER);
}

void OnPlayerTeams(ETF2LStatus status, ETF2LPlayer player, any data) {
	Answered(status, data);
	ETF2LTeam team = player.FindTeam("6v6");
	Assert.True(team != null, "kaiser has a 6v6 team");
	Assert.Equal(team.Id, 4242);
	ExpectText(team.GetTeamType(TEXT), "6v6");
	Assert.Equal(team.CompetitionCount, 3, "a player's teams carry their competitions as a list too");
	Assert.Equal(team.GetNewestCompetition(true).Id, 1053);
	Assert.Equal(team.MemberCount, 0, "a player's team has no roster");

	ETF2LTeam highlander = player.FindTeam("highlander");
	Assert.True(highlander != null, "the type is found whatever its case");
	Assert.Equal(highlander.Id, 4343);
	Assert.False(highlander.GetHomepage(TEXT), "null is no text");
	Assert.True(player.FindTeam("2v2") == null);
}

public void Test_PlayerTeamIsFoundByType() {
	ETF2LPlayer.Fetch(KAISER, OnPlayerTeams);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

public void Test_PlayerIsAskedForBySteamId3() {
	ETF2LPlayer.Fetch("[U:1:1]", OnPlayerStatus);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/player/%5BU%3A1%3A1%5D");
	Assert.StrEqual(g_Text, "kaiser");
}

public void Test_PlayerIsAskedForByEtf2lId() {
	ETF2LPlayer.Fetch("5001", OnPlayerStatus);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/player/5001");
}

public void Test_PlayerIdWithOtherCharactersIsAnError() {
	Runner.ExpectError("Invalid id \"5001/transfers\"");
	ETF2LPlayer.Fetch("5001/transfers", OnPlayerStatus);
}

public void Test_ClientIsAskedForByItsSteamId64() {
	int kaiser = Runner.ConnectClient("kaiser", "[U:1:1]");
	Assert.True(ETF2LPlayer.FetchClient(kaiser, OnPlayerStatus));
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/player/" ... KAISER);
}

public void Test_BotIsNotAskedFor() {
	int bot = Runner.ConnectBot("Bot01");
	Assert.False(ETF2LPlayer.FetchClient(bot, OnPlayerStatus));
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 0, "the callback never runs");
	Assert.Equal(RunnerHttp.RequestCount(), 0);
}

void OnBannedPlayer(ETF2LStatus status, ETF2LPlayer player, any data) {
	Answered(status, data);
	Assert.True(player.Banned, "the Cheating ban runs until 2037");
	Assert.Equal(player.BanCount, 2);
	ETF2LBan over = player.GetBan(0);
	Assert.True(over.Expired, "its end has passed");
	ExpectText(over.GetReason(TEXT), "Failure to provide 2 demo requests");
	ETF2LBan running = player.GetBan(1);
	Assert.False(running.Expired);
	Assert.Equal(running.Start, 1700000000);
	Assert.Equal(running.End, 2141679600);
	Assert.False(running.GetName(TEXT), "a player's own bans do not repeat the player");
}

public void Test_RunningBanMakesAPlayerBanned() {
	ETF2LPlayer.Fetch(OLDGREG, OnBannedPlayer);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

void OnPardonedPlayer(ETF2LStatus status, ETF2LPlayer player, any data) {
	Answered(status, data);
	Assert.Equal(player.BanCount, 1);
	Assert.True(player.GetBan(0).Expired, "the API says it was lifted early");
	Assert.False(player.Banned);
}

public void Test_LiftedBanIsExpired() {
	ETF2LPlayer.Fetch(ZED, OnPardonedPlayer);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

// ------------------------------------------------------- several players

ArrayList NewSteamIds(const char[] first, const char[] second = "", const char[] third = "") {
	ArrayList ids = new ArrayList(ByteCountToCells(ETF2L_STEAMID_LENGTH));
	ids.PushString(first);
	if (second[0] != '\0') {
		ids.PushString(second);
	}
	if (third[0] != '\0') {
		ids.PushString(third);
	}
	return ids;
}

void FetchPlayers(ArrayList ids, int maxAge = ETF2L_MAXAGE_DEFAULT, any data = 0) {
	ETF2LPlayerList.Fetch(ids, OnPlayerListStatus, data, maxAge);
	delete ids;
}

static void GetPostBody(int index, char[] body, int maxlength) {
	int request = RunnerHttp.FindRequest(API_URL ... "/players", k_EHTTPMethodPOST);
	for (int i = 0; i < index; i++) {
		request = RunnerHttp.FindRequest(API_URL ... "/players", k_EHTTPMethodPOST, request + 1);
	}
	Assert.NotEqual(request, -1, "POST %d was not sent", index);
	RunnerHttp.GetRequest(request).GetBody(body, maxlength);
}

void OnFoundPlayers(ETF2LStatus status, ETF2LPlayerList players, any data) {
	Answered(status, data);
	Assert.Equal(players.Length, 2, "only the registered players");
	Assert.Equal(players.Total, 2);
	Assert.Equal(players.PageCount, 1);
	Assert.False(players.HasNextPage);
	Assert.Equal(players.Find(MIRAI).Id, 5002);
	Assert.Equal(players.Find(KAISER).Id, 5001);
	Assert.Equal(players.Find(KAISER).FindTeam("6v6").CompetitionCount, 3, "batch players are normalized too");
	Assert.True(players.Find(TOBI) == null, "tobi is not registered");
}

public void Test_SeveralPlayersAreAskedForInOnePost() {
	ArrayList ids = NewSteamIds(TOBI, MIRAI, KAISER);
	ETF2LPlayerList.Fetch(ids, OnFoundPlayers);
	delete ids;
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.Equal(RunnerHttp.CountRequests("*", k_EHTTPMethodPOST), 1);
	char body[256];
	GetPostBody(0, body, sizeof(body));
	Assert.StrContains(body, "\"steam_id\"");
	Assert.StrContains(body, KAISER ... "," ... MIRAI ... "," ... TOBI, "sorted, joined by commas");
}

public void Test_PlayersOfABatchAreStoredOneByOne() {
	FetchPlayers(NewSteamIds(KAISER, TOBI));
	Runner.Frames(ANSWER_FRAMES);
	RunnerHttp.ClearRequests();

	ETF2LPlayer.Fetch(KAISER, OnPlayerStatus);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Status, ETF2LStatus_OK);
	Assert.StrEqual(g_Text, "kaiser");
	ETF2LPlayer.Fetch(TOBI, OnPlayerStatus);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Status, ETF2LStatus_NotFound, "a player the batch did not find is stored as not found");
	Assert.Equal(RunnerHttp.RequestCount(), 0, "both come from the stored answers");
}

public void Test_StoredPlayersAreNotAskedForAgain() {
	StoreAnswer("player/" ... KAISER, "player/5001.json", 60);
	FetchPlayers(NewSteamIds(KAISER, MIRAI));
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	char body[256];
	GetPostBody(0, body, sizeof(body));
	Assert.False(StrContains(body, KAISER) != -1, "kaiser is stored young enough");
	Assert.StrContains(body, MIRAI);
	Assert.StrContains(g_Text, "kaiser", "the stored player is in the list");
	Assert.StrContains(g_Text, "mirai");
}

public void Test_YoungStoredPlayerThatIsBrokenIsAskedForAgain() {
	WriteEnvelope("player/" ... KAISER, 200, "{\"player\": \"malformed\"}", 60);
	FetchPlayers(NewSteamIds(KAISER));
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.StrEqual(g_Text, "1 kaiser");
	char body[256];
	GetPostBody(0, body, sizeof(body));
	Assert.StrContains(body, KAISER);
}

public void Test_StoredNotFoundPlayerIsLeftOut() {
	StoreNotFound("player/" ... TOBI, 60);
	FetchPlayers(NewSteamIds(TOBI));
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.StrEqual(g_Text, "0");
	Assert.Equal(RunnerHttp.RequestCount(), 0);
}

public void Test_EmptyListOfPlayersAsksNothing() {
	FetchPlayers(new ArrayList(ByteCountToCells(ETF2L_STEAMID_LENGTH)));
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.StrEqual(g_Text, "0");
	Assert.Equal(RunnerHttp.RequestCount(), 0);
}

public void Test_DuplicatePlayersAreAskedForOnce() {
	FetchPlayers(NewSteamIds(MIRAI, MIRAI));
	Runner.Frames(ANSWER_FRAMES);
	char body[256];
	GetPostBody(0, body, sizeof(body));
	Assert.StrContains(body, "\"" ... MIRAI ... "\"", "mirai alone");
}

public void Test_MoreThanTwentyFivePlayersTakeTwoRequests() {
	ArrayList ids = new ArrayList(ByteCountToCells(ETF2L_STEAMID_LENGTH));
	for (int i = 0; i < 30; i++) {
		char id[ETF2L_STEAMID_LENGTH];
		FormatEx(id, sizeof(id), "765611979602%05d", 70000 + i);
		ids.PushString(id);
	}
	FetchPlayers(ids);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Assert.Equal(RunnerHttp.CountRequests("*", k_EHTTPMethodPOST), 2);
	char body[1024];
	GetPostBody(0, body, sizeof(body));
	Assert.Equal(ReplaceString(body, sizeof(body), ",", ","), 24, "the first holds 25 players");
	GetPostBody(1, body, sizeof(body));
	Assert.Equal(ReplaceString(body, sizeof(body), ",", ","), 4, "the second the other 5");
}

public void Test_SameSetOfPlayersSharesOneRequest() {
	FetchPlayers(NewSteamIds(KAISER, MIRAI), ETF2L_MAXAGE_DEFAULT, 1);
	FetchPlayers(NewSteamIds(MIRAI, KAISER), ETF2L_MAXAGE_DEFAULT, 2);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 2);
	Assert.Equal(g_DataSum, 3, "each callback with its own data");
	Assert.Equal(RunnerHttp.CountRequests("*", k_EHTTPMethodPOST), 1);
}

public void Test_FailedBatchGivesTheStoredPlayersAsStale() {
	StoreAnswer("player/" ... KAISER, "player/5001.json", 2 * AN_HOUR);
	RunnerHttp.Route(k_EHTTPMethodPOST, API_URL ... "/players", k_EHTTPStatusCode500InternalServerError);
	FetchPlayers(NewSteamIds(KAISER, MIRAI));
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Stale);
	Assert.StrEqual(g_Text, "1 kaiser", "what is stored, however old");
}

public void Test_BatchAnswerWithoutPlayersGivesTheStoredPlayersAsStale() {
	StoreAnswer("player/" ... KAISER, "player/5001.json", 2 * AN_HOUR);
	RunnerHttp.Route(k_EHTTPMethodPOST, API_URL ... "/players", k_EHTTPStatusCode200OK, "{\"players\": {}}");
	FetchPlayers(NewSteamIds(KAISER, MIRAI));
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_Stale);
	Assert.StrEqual(g_Text, "1 kaiser", "what is stored, however old");
	Assert.True(SharedLogContains("The ETF2L API's answer to players:" ... KAISER ... "," ... MIRAI
	                              ... " is not what it sends for it"));
}

public void Test_EntryThatIsNoSteamId64IsAnError() {
	Runner.ExpectError("Entry 1 of the list, \"[U:1:2]\", is no SteamID64");
	ArrayList ids = NewSteamIds(KAISER, "[U:1:2]");
	ETF2LPlayerList.Fetch(ids, OnPlayerListStatus);
}
