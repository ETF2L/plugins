/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Competitions, their matches, results, teams and tables.
 */

// ----------------------------------------------------------- competitions

void OnCompetitionMatches(ETF2LStatus status, ETF2LMatchList matches, any data) {
	Answered(status, data);
	Assert.Equal(matches.Length, 2);
	ETF2LMatch played = matches.Get(0);
	Assert.True(played.Played, "the score inside \"result\" moved to r1 and r2");
	Assert.Equal(played.Score1, 4);
	Assert.Equal(played.Score2, 1);
	Assert.False(played.Has("result"));
	Assert.False(matches.Get(1).Played, "a result of nulls is no score");
}

public void Test_CompetitionMatchesCarryTheirScore() {
	ETF2LMatchList.FetchOfCompetition(1053, OnCompetitionMatches);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/competition/1053/matches");
}

void OnCompetitionResults(ETF2LStatus status, ETF2LMatchList matches, any data) {
	Answered(status, data);
	Assert.Equal(matches.Length, 1);
	Assert.Equal(matches.Get(0).Id, 9004);
	Assert.True(matches.Get(0).Team2.Dropped);
	Assert.Equal(matches.Get(0).Score1, 6);
}

public void Test_CompetitionResultsAreRead() {
	ETF2LMatchList.FetchResultsOfCompetition(1053, OnCompetitionResults);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/competition/1053/results");
}

void OnCompetition(ETF2LStatus status, ETF2LCompetition competition, any data) {
	Answered(status, data);
	Assert.Equal(competition.Id, 1053);
	Assert.True(competition.IsSeason);
	Assert.False(competition.Archived);
	ExpectText(competition.GetName(TEXT), "6v6 Season 53");
	ExpectText(competition.GetDescription(TEXT), "6v6 Season 53 (Autumn 2026)");
	ExpectText(competition.GetTeamType(TEXT), "6v6");
	Assert.Equal(competition.MapCount, 3);
	ExpectText(competition.GetMap(2, TEXT), "koth_product_final");
	Assert.False(competition.GetMap(3, TEXT));
	Assert.Equal(competition.MaxTeams, 64);
	Assert.Equal(competition.SignedUpTeams, 56);
}

public void Test_CompetitionIsRead() {
	ETF2LCompetition.Fetch(1053, OnCompetition);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/competition/1053");
}

void OnCompetitions(ETF2LStatus status, ETF2LCompetitionList competitions, any data) {
	Answered(status, data);
	Assert.Equal(competitions.Length, 2);
	Assert.Equal(competitions.Get(0).Id, 1053);
	ETF2LCompetition cup = competitions.Get(1);
	Assert.False(cup.IsSeason);
	Assert.True(cup.Archived);
	Assert.Equal(cup.MapCount, 0, "a list has no map pools");
}

public void Test_CompetitionListTakesItsFilters() {
	ETF2LCompetitionQuery query = new ETF2LCompetitionQuery();
	query.Archived = false;
	query.Id = 1053;
	query.SetName("Season");
	query.SetDescription("Autumn");
	query.SetCategory("6v6 Season");
	query.SetFormat("Swiss");
	query.SetTeamType("6on6");
	ETF2LCompetitionList.Fetch(OnCompetitions, 0, query);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/competition/list?archived=0&category=6v6%20Season&comp_type=Swiss"
	                 ... "&competition=1053&description=Autumn&name=Season&team_type=6on6");
}

void OnCompetitionTeams(ETF2LStatus status, ETF2LCompetitionTeamList teams, any data) {
	Answered(status, data);
	Assert.Equal(teams.Length, 2);
	Assert.False(teams.Get(0).Dropped);
	ExpectText(teams.Get(0).GetSteamGroup(TEXT), "https://steamcommunity.com/groups/8bh");
	Assert.True(teams.Get(1).Dropped, "\"dropped\": 1 counts");
	Assert.False(teams.Get(1).GetSteamGroup(TEXT));
}

public void Test_CompetitionTeamsAreRead() {
	ETF2LCompetitionTeamList.Fetch(1053, OnCompetitionTeams);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/competition/1053/teams");
}

void OnTable(ETF2LStatus status, ETF2LTable table, any data) {
	Answered(status, data);
	Assert.Equal(table.Length, 3, "the rows of every division in one list");
	Assert.False(table.HasNextPage);
	int previousDivision = 0;
	int divisionChanges = 0;
	for (int i = 0; i < table.Length; i++) {
		ETF2LTableRow row = table.Get(i);
		if (row.DivisionId != previousDivision) {
			divisionChanges++;
			previousDivision = row.DivisionId;
		}
		switch (row.TeamId) {
			case 4242: {
				Assert.Equal(row.Position, 1);
				ExpectText(row.GetTeamName(TEXT), "Eight Bit Heroes");
				ExpectText(row.GetCountry(TEXT), "Germany");
				ExpectText(row.GetDivisionName(TEXT), "Division 1");
				Assert.Equal(row.DivisionId, 3001);
				Assert.False(row.Dropped);
				Assert.Equal(row.MapsPlayed, 10);
				Assert.Equal(row.MapsWon, 9);
				Assert.Equal(row.MapsLost, 1);
				Assert.Equal(row.GoldenCapsWon, 1);
				Assert.Equal(row.GoldenCapsLost, 0);
				Assert.Equal(row.PenaltyPoints, 0);
				Assert.Equal(row.Score, 19);
				Assert.Equal(row.Byes, 0);
				Assert.Equal(row.SeededPoints, 2);
				Assert.Equal(row.Placement, 1);
			}
			case 4444: {
				Assert.Equal(row.Position, 2);
				Assert.True(row.Dropped);
				Assert.Equal(row.PenaltyPoints, 3);
				Assert.Equal(row.Placement, 0, "null until the season is over");
			}
			case 4646: {
				Assert.Equal(row.Position, 1, "counted within its division");
			}
			default: {
				Assert.Fail("unknown team %d in the table", row.TeamId);
			}
		}
	}
	Assert.Equal(divisionChanges, 2, "one division after the other");
}

public void Test_TablesAreOneListByDivision() {
	ETF2LTable.Fetch(1053, OnTable);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/competition/1053/tables");
}
