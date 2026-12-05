/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Transfers, matches and results of teams, players and the match list with
 * its filters.
 */

// -------------------------------------------------------------- transfers

void OnTeamTransfers(ETF2LStatus status, ETF2LTransferList transfers, any data) {
	Answered(status, data);
	Assert.Equal(transfers.Length, 2);
	Assert.Equal(transfers.Page, 1);
	Assert.Equal(transfers.PageCount, 3, "the page numbers in \"meta\"");
	Assert.Equal(transfers.PerPage, 2);
	Assert.Equal(transfers.Total, 6);
	Assert.True(transfers.HasNextPage);

	ETF2LTransfer joined = transfers.Get(0);
	Assert.True(joined.Joined);
	ExpectText(joined.GetType(TEXT), "joined");
	Assert.Equal(joined.Time, 1790000000);
	Assert.Equal(joined.Team.Id, 4242);
	ExpectText(joined.Team.GetTeamType(TEXT), "6v6");
	Assert.Equal(joined.Player.Id, 5003);
	ExpectText(joined.Player.GetName(TEXT), "tobi");
	Assert.Equal(joined.By.Id, 5001);

	ETF2LTransfer left = transfers.Get(1);
	Assert.False(left.Joined);
	Assert.True(left.By == null, "the API names nobody who made it");
}

public void Test_TeamTransfersAreRead() {
	ETF2LQuery query = new ETF2LQuery();
	query.Limit = 2;
	ETF2LTransferList.FetchOfTeam(4242, OnTeamTransfers, 0, query);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/team/4242/transfers?limit=2");
}

void OnPlayerTransfers(ETF2LStatus status, ETF2LTransferList transfers, any data) {
	Answered(status, data);
	Assert.Equal(transfers.Length, 1);
	Assert.True(transfers.Get(0).Player == null, "a player's own transfers do not repeat them");
	ExpectText(transfers.Get(0).Team.GetName(TEXT), "Eight Bit Heroes");
	Assert.False(transfers.HasNextPage);
}

public void Test_PlayerTransfersHaveNoPlayer() {
	ETF2LTransferList.FetchOfPlayer("5001", OnPlayerTransfers);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/player/5001/transfers");
}

// ---------------------------------------------------------------- matches

void OnTeamMatches(ETF2LStatus status, ETF2LMatchList matches, any data) {
	Answered(status, data);
	Assert.Equal(matches.Length, 2);
	Assert.Equal(matches.Total, 2);

	ETF2LMatch upcoming = matches.Get(0);
	Assert.Equal(upcoming.Id, 9002);
	Assert.False(upcoming.Played);
	Assert.Equal(upcoming.Score1, 0, "0 while not played");
	Assert.Equal(upcoming.Time, 0, "not scheduled");
	Assert.Equal(upcoming.Team1.Id, 4242);
	Assert.True(upcoming.Team2 == null, "a side not decided yet");
	Assert.Equal(upcoming.Week, 8);
	ExpectText(upcoming.GetRound(TEXT), "Playoffs");
	Assert.Equal(upcoming.MapCount, 2);
	ExpectText(upcoming.GetMap(1, TEXT), "cp_sunshine");

	ETF2LMatch played = matches.Get(1);
	Assert.True(played.Played);
	Assert.Equal(played.Score1, 4);
	Assert.Equal(played.Score2, 1);
	Assert.False(played.DefaultWin);
	Assert.True(played.Team2.Dropped);
	ExpectText(played.Team2.GetCountry(TEXT), "France");
	ExpectText(played.Team2.GetSteamGroup(TEXT), "https://steamcommunity.com/groups/pp");
	Assert.Equal(played.Competition.Id, 1053);
	ExpectText(played.Competition.GetTeamType(TEXT), "6v6");
	Assert.Equal(played.Division.Id, 3001);
	ExpectText(played.Division.GetName(TEXT), "Division 1");
}

public void Test_TeamMatchesAreRead() {
	ETF2LMatchList.FetchOfTeam(4242, OnTeamMatches);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/team/4242/matches");
}

void OnTeamResults(ETF2LStatus status, ETF2LMatchList matches, any data) {
	Answered(status, data);
	Assert.Equal(matches.Page, 2, "the numbers next to \"data\" in the answer itself");
	Assert.Equal(matches.PageCount, 2);
	Assert.Equal(matches.PerPage, 1);
	Assert.False(matches.HasNextPage);
	ETF2LMatch result = matches.Get(0);
	Assert.Equal(result.Id, 8001, "a result names its id \"result\"");
	Assert.True(result.DefaultWin);
	Assert.Equal(result.Score1, 6);
	Assert.Equal(result.MapCount, 0);
}

public void Test_TeamResultsAreRead() {
	ETF2LQuery query = new ETF2LQuery();
	query.Page = 2;
	query.Limit = 1;
	ETF2LMatchList.FetchResultsOfTeam(4242, OnTeamResults, 0, query);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/team/4242/results?limit=1&page=2");
}

void OnPlayerResults(ETF2LStatus status, ETF2LMatchList matches, any data) {
	Answered(status, data);
	ETF2LMatch result = matches.Get(0);
	Assert.True(result.Merced);
	Assert.False(result.Team1.WasInTeam);
	Assert.True(result.Team2.WasInTeam);
	Assert.Equal(result.Division.Tier, 1);
}

public void Test_PlayerResultsTellMercsAndTeams() {
	ETF2LMatchList.FetchResultsOfPlayer("5001", OnPlayerResults);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/player/5001/results");
}

void OnMatches(ETF2LStatus status, ETF2LMatchList matches, any data) {
	Answered(status, data);
	Assert.Equal(matches.Page, 2);
	Assert.Equal(matches.PageCount, 5);
	Assert.Equal(matches.PerPage, 3);
	Assert.Equal(matches.Total, 13);
	Assert.True(matches.HasNextPage);
	ETF2LMatch match = matches.Get(0);
	Assert.Equal(match.Id, 9005);
	ExpectText(match.GetUrl(TEXT), "https://etf2l.org/matches/9005");
	Assert.Equal(match.Submitted, 0, "null when the API does not tell");
	Assert.False(match.Played);
}

public void Test_MatchListTakesItsFilters() {
	ETF2LMatchQuery query = new ETF2LMatchQuery();
	query.Team1 = 4242;
	query.Team2 = 4343;
	query.Team = 4242;
	query.Scheduled = false;
	query.Competition = 1053;
	query.From = 1000;
	query.To = 2000000000;
	query.SetDivision("Division 1");
	query.SetTeamType("6on6");
	query.SetRound("Week 5");
	query.AddPlayer(5002);
	query.AddPlayer(5001);
	query.Page = 2;
	query.Limit = 3;
	ETF2LMatchList.Fetch(OnMatches, 0, query);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/matches?clan1=4242&clan2=4343&competition=1053&division=Division%201&from=1000"
	                 ... "&limit=3&page=2&players%5B%5D=5001&players%5B%5D=5002&round=Week%205&scheduled=0"
	                 ... "&team_type=6on6&to=2000000000&vs=4242");
}

void OnMatchDetails(ETF2LStatus status, ETF2LMatch match, any data) {
	Answered(status, data);
	Assert.Equal(match.Id, 9001);
	Assert.True(match.Played);
	Assert.False(match.ByeWeek);
	Assert.Equal(match.Submitted, 1794790000);
	ExpectText(match.Competition.GetCategory(TEXT), "6v6 Season");

	Assert.Equal(match.PlayerCount, 2);
	ETF2LMatchPlayer corsair = match.GetPlayer(1);
	Assert.Equal(corsair.TeamId, 4444);
	ExpectText(corsair.GetName(TEXT), "corsair");

	Assert.Equal(match.MapResultCount, 2);
	ETF2LMapResult first = match.GetMapResult(0);
	Assert.Equal(first.Order, 1);
	Assert.Equal(first.Score1, 3);
	Assert.Equal(first.Score2, 0);
	Assert.False(first.GoldenCap);
	ExpectText(first.GetMap(TEXT), "cp_process_f12");
	Assert.Equal(first.LogCount, 1);
	Assert.Equal(first.GetLog(0).Id, 4000001);
	Assert.Equal(first.GetLog(0).SubmittedBy, 5001);
	ExpectText(first.GetLog(0).GetUrl(TEXT), "https://logs.tf/4000001");
	Assert.True(match.GetMapResult(1).GoldenCap);
	Assert.Equal(match.GetMapResult(1).LogCount, 0);

	Assert.Equal(match.DemoCount, 1);
	ETF2LDemo demo = match.GetDemo(0);
	Assert.True(demo.Stv);
	Assert.False(demo.FirstPerson);
	Assert.Equal(demo.Downloads, 12);
	Assert.Equal(demo.Id, 0, "a match's demos have no id");
	ExpectText(demo.GetDownloadUrl(TEXT), "https://etf2l.org/demos/7001");
}

public void Test_MatchDetailsAreRead() {
	ETF2LMatch.Fetch(9001, OnMatchDetails);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/matches/9001");
}
