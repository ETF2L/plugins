/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The lists of bans, demos, recruitment posts and whitelists.
 */

// ------------------------------------------- bans, demos, recruitment, lists

void OnBans(ETF2LStatus status, ETF2LBanList bans, any data) {
	Answered(status, data);
	Assert.Equal(bans.Length, 2);
	ETF2LBan ban = bans.Get(0);
	Assert.False(ban.Expired);
	ExpectText(ban.GetReason(TEXT), "Cheating");
	ExpectText(ban.GetName(TEXT), "oldgreg");
	ExpectText(ban.GetSteamId64(TEXT), OLDGREG);
	ExpectText(ban.GetSteamId3(TEXT), "U:1:5");
	ExpectText(ban.GetProfileUrl(TEXT), "https://steamcommunity.com/profiles/[U:1:5]");
	Assert.True(bans.Get(1).Expired);
}

public void Test_BanListTakesItsFilters() {
	ETF2LBanQuery query = new ETF2LBanQuery();
	query.Player = 5005;
	query.Active = true;
	query.SetReason("Cheating");
	query.Limit = 50;
	ETF2LBanList.Fetch(OnBans, 0, query);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/bans?limit=50&player=5005&reason=Cheating&status=active");
}

void OnDemos(ETF2LStatus status, ETF2LDemoList demos, any data) {
	Answered(status, data);
	Assert.Equal(demos.Length, 2);
	ETF2LDemo demo = demos.Get(0);
	Assert.Equal(demo.Id, 7002);
	Assert.Equal(demo.Time, 1794790000);
	Assert.Equal(demo.MatchId, 9001);
	Assert.False(demo.Stv);
	Assert.True(demo.FirstPerson);
	Assert.Equal(demo.Downloads, 3);
	Assert.False(demo.Pruned);
	Assert.Equal(demo.OwnerId, 5001);
	ExpectText(demo.GetOwnerName(TEXT), "kaiser");
	ExpectText(demo.GetDownloadUrl(TEXT), "https://etf2l.org/demos/7002");
	ExpectText(demo.GetFile(TEXT), "6aef3b87c4681");
	ExpectText(demo.GetExtension(TEXT), "zip");
	Assert.True(demos.Get(1).Pruned);
}

public void Test_DemoListTakesItsFilters() {
	ETF2LDemoQuery query = new ETF2LDemoQuery();
	query.Player = 5001;
	query.Pruned = false;
	query.From = 1000;
	query.To = 2000000000;
	query.SetTypes(true, true);
	ETF2LDemoList.Fetch(OnDemos, 0, query);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/demos?from=1000&player=5001&pruned=0&to=2000000000&type=stv%2Cfirst_person");
}

public void Test_DemoQueryOfOneKind() {
	ETF2LDemoQuery query = new ETF2LDemoQuery();
	query.SetTypes(false, true);
	ETF2LDemoList.Fetch(OnDemos, 0, query);
	Runner.Frames(ANSWER_FRAMES);
	AssertRequestUrl(0, API_URL ... "/demos?type=first_person");
}

public void Test_DemoQueryNeedsAKindOfDemo() {
	Runner.ExpectError("ETF2LDemoQuery.SetTypes needs at least one kind of demo");
	ETF2LDemoQuery query = new ETF2LDemoQuery();
	query.SetTypes(false, false);
}

void OnPlayerPosts(ETF2LStatus status, ETF2LRecruitmentList posts, any data) {
	Answered(status, data);
	Assert.Equal(posts.Length, 1);
	ETF2LRecruitment post = posts.Get(0);
	Assert.Equal(post.Id, 6001);
	Assert.Equal(post.PlayerId, 5003, "taken from the URL of the player");
	Assert.Equal(post.TeamId, 0);
	Assert.Equal(post.ClassCount, 2);
	ExpectText(post.GetClass(0, TEXT), "Medic");
	Assert.Equal(post.CommentCount, 2);
	ExpectText(post.GetName(TEXT), "tobi");
	ExpectText(post.GetSkill(TEXT), "Mid");
	ExpectText(post.GetTeamType(TEXT), "6v6");
	ExpectText(post.GetSteamId64(TEXT), TOBI);
	ExpectText(post.GetUrl(TEXT), "https://etf2l.org/recruitment/6001");
}

public void Test_RecruitmentPostsOfPlayersNameTheirPlayer() {
	ETF2LRecruitmentQuery query = new ETF2LRecruitmentQuery();
	query.Author = 5003;
	query.SetCountry("Austria");
	query.SetTeamType("6v6");
	query.AddClass("Scout");
	query.AddClass("Medic");
	query.AddSkill("Mid");
	ETF2LRecruitmentList.FetchPlayers(OnPlayerPosts, 0, query);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/recruitment/players?class%5B%5D=Medic&class%5B%5D=Scout&country=Austria"
	                 ... "&skill%5B%5D=Mid&type=6v6&user=5003");
}

void OnTeamPosts(ETF2LStatus status, ETF2LRecruitmentList posts, any data) {
	Answered(status, data);
	ETF2LRecruitment post = posts.Get(0);
	Assert.Equal(post.TeamId, 4242, "taken from the URL of the team");
	Assert.Equal(post.PlayerId, 0);
	ExpectText(post.GetSkill(TEXT), "High");
}

public void Test_RecruitmentPostsOfTeamsNameTheirTeam() {
	ETF2LRecruitmentList.FetchTeams(OnTeamPosts);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/recruitment/teams");
}

void OnWhitelists(ETF2LStatus status, ETF2LWhitelistList whitelists, any data) {
	Answered(status, data);
	Assert.Equal(whitelists.Length, 2, "the whitelists keyed by title became a list");
	Assert.Equal(whitelists.PageCount, 1);
	bool isSixesFound = false;
	for (int i = 0; i < whitelists.Length; i++) {
		ETF2LWhitelist whitelist = whitelists.Get(i);
		whitelist.GetName(TEXT);
		if (!StrEqual(g_Text, "ETF2L Season 22")) {
			continue;
		}
		isSixesFound = true;
		ExpectText(whitelist.GetFilename(TEXT), "etf2l_whitelist_6v6");
		Assert.Equal(whitelist.LastChange, 1446076800);
	}
	Assert.True(isSixesFound, "the title is the name");
}

public void Test_WhitelistsBecomeAList() {
	ETF2LWhitelistList.Fetch(OnWhitelists);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	AssertRequestUrl(0, API_URL ... "/whitelists");
}

void OnNoWhitelists(ETF2LStatus status, ETF2LWhitelistList whitelists, any data) {
	Answered(status, data);
	Assert.Equal(whitelists.Length, 0);
}

public void Test_NoWhitelistsAreAnEmptyList() {
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/whitelists", k_EHTTPStatusCode200OK, "{\"whitelists\": []}");
	ETF2LWhitelistList.Fetch(OnNoWhitelists);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}
