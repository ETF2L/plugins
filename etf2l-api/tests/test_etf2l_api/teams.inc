/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * A team with its competitions, roster and earlier names.
 */

// ------------------------------------------------------------------ teams

void OnTeam(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	Assert.Equal(team.Id, 4242);
	ExpectText(team.GetName(TEXT), "Eight Bit Heroes");
	ExpectText(team.GetTag(TEXT), "8BH");
	ExpectText(team.GetCountry(TEXT), "Germany");
	ExpectText(team.GetHomepage(TEXT), "https://8bh.example.org");
	ExpectText(team.GetServer(TEXT), "play.8bh.example.org:27015");
	ExpectText(team.GetIrcChannel(TEXT), "#8bh");
	ExpectText(team.GetIrcNetwork(TEXT), "QuakeNet");
	ExpectText(team.GetAvatar(TEXT), "https://avatars.example.org/8bh.png");
	ExpectText(team.GetSteamGroup(TEXT), "https://steamcommunity.com/groups/8bh");

	Assert.Equal(team.MemberCount, 4);
	ETF2LTeamMember leader = team.GetMember(0);
	Assert.Equal(leader.Id, 5001);
	Assert.Equal(leader.Role, ETF2LRole_Leader);
	ExpectText(leader.GetRole(TEXT), "Leader");
	ExpectText(leader.GetName(TEXT), "kaiser");
	ExpectText(leader.GetSteamId64(TEXT), KAISER);
	ExpectText(leader.GetSteamId2(TEXT), "STEAM_1:1:0");
	ExpectText(leader.GetSteamId3(TEXT), "[U:1:1]");
	Assert.Equal(team.GetMember(1).Role, ETF2LRole_Deputy);
	Assert.Equal(team.GetMember(2).Role, ETF2LRole_Member);
	Assert.Equal(team.GetMember(3).Role, ETF2LRole_Inactive);
	Assert.True(team.GetMember(4) == null, "no fifth member");

	Assert.Equal(team.NameChangeCount, 1);
	ETF2LNameChange change = team.GetNameChange(0);
	Assert.Equal(change.Time, 1700000000);
	ExpectText(change.GetFrom(TEXT), "8 Bit Heroes");
	ExpectText(change.GetTo(TEXT), "Eight Bit Heroes");
}

public void Test_TeamIsRead() {
	ETF2LTeam.Fetch(4242, OnTeam);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/team/4242");
}

void OnTeamCompetitions(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	Assert.Equal(team.CompetitionCount, 3, "the competitions keyed by id became a list");

	ETF2LTeamCompetition newest = team.GetNewestCompetition();
	Assert.Equal(newest.Id, 1060);
	ExpectText(newest.GetName(TEXT), "6v6 Fun Cup");
	Assert.False(newest.IsSeason);
	Assert.Equal(newest.Division.Tier, -1, "a cup has no division");
	Assert.False(newest.Division.GetName(TEXT));

	ETF2LTeamCompetition season = team.GetNewestCompetition(true);
	Assert.Equal(season.Id, 1053);
	Assert.True(season.IsSeason);
	ExpectText(season.GetCategory(TEXT), "6v6 Season");
	ExpectText(season.Division.GetName(TEXT), "Division 1");
	Assert.Equal(season.Division.Tier, 1);
	Assert.Equal(season.Division.SkillContribution, 20);
	Assert.Equal(season.Division.Id, 0, "the API does not send it here");
}

public void Test_TeamCompetitionsBecomeAList() {
	ETF2LTeam.Fetch(4242, OnTeamCompetitions);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

void OnTeamWithoutCompetitions(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	Assert.Equal(team.CompetitionCount, 0);
	Assert.True(team.GetNewestCompetition() == null);
}

public void Test_TeamWithoutCompetitionsHasNoNewest() {
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/4343", k_EHTTPStatusCode200OK,
	                 "{\"team\": {\"id\": 4343, \"name\": \"Nine Bit Heroes\", \"competitions\": []}}");
	ETF2LTeam.Fetch(4343, OnTeamWithoutCompetitions);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}
