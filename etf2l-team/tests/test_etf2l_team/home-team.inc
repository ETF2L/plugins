/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the home team: its id, details and type, what is asked from the API on
 * every map, and what each status of an answer does.
 */

public void Test_TeamLoadsWithTypeOfNewestCompetition() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.True(ETF2LHomeTeam.IsLoaded(), "the team is loaded");
	Assert.Equal(ETF2LHomeTeam.GetId(), 4242);
	char text[64];
	Assert.True(ETF2LHomeTeam.GetName(text, sizeof(text)), "the name is known");
	Assert.StrEqual(text, "Test Team");
	Assert.True(ETF2LHomeTeam.GetTag(text, sizeof(text)), "the tag is known");
	Assert.StrEqual(text, "TT");
	Assert.Equal(ETF2LHomeTeam.GetType(), ETF2LTeamType_6v6);
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/competition/1053*"), 1,
	             "only the newest competition is asked for");
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/competition/1001*"), 0);
}

public void Test_FunTeamIsHighlander() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(ETF2LHomeTeam.GetType(), ETF2LTeamType_Highlander);
	char tag[16];
	Assert.False(ETF2LHomeTeam.GetTag(tag, sizeof(tag)), "a team without a tag has none");
}

public void Test_ServerWithoutTeam() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(ETF2LHomeTeam.GetId(), 0);
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/team/0*"), 0, "nothing is asked for");
	int stranger = Runner.ConnectClient("stranger", STRANGER_ID);
	Runner.ClientCommand(stranger, "sm_team");
	Assert.ClientReceived(stranger, RunnerMessage_Any, "This server has no ETF2L team.");
}

public void Test_InvalidTeamIdMeansNoTeam() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(ETF2LHomeTeam.GetId(), 0);
	Assert.Equal(ETF2LHomeTeam.GetType(), ETF2LTeamType_Unknown);
	Assert.Equal(CountInLogs("errors_", "sm_etf2l_team_id \"12ab\" is no ETF2L team id"), 1, "the id is logged");
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/team/*"), 0, "nothing is asked for");
}

public void Test_InvalidTeamIdIsLoggedWithItsCodes() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(CountInLogs("errors_", "sm_etf2l_team_id \"{red}:star:\" is no ETF2L team id"), 1);
}

// The cvars lock only for the plugin's lifetime: reloaded, it reads its
// config again.
public void Test_ReloadReadsTheTeamIdAgain() {
	Runner.Frames(ANSWER_FRAMES);
	WriteConfig("cfg/sourcemod/etf2l-team.cfg", "sm_etf2l_team_id " ... HOME_TEAM_ID ... "\n");
	Runner.Command("sm plugins reload etf2l-team");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(ETF2LHomeTeam.GetId(), 4242);
	Assert.True(ETF2LHomeTeam.IsLoaded(), "the roster is there");
	StringMap admins = ETF2LHomeTeam.ListTeamAdmins();
	Assert.Equal(admins.Size, 4, "Leader, Deputy and both Members");
	delete admins;
}

public void Test_TeamUnknownToEtf2lIsNotLoaded() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(ETF2LHomeTeam.GetId(), 9999);
	Assert.False(ETF2LHomeTeam.IsLoaded(), "ETF2L knows no such team");
	Assert.Equal(g_ChangedCount, 1, "the emptied team is told");
	int stranger = Runner.ConnectClient("stranger", STRANGER_ID);
	Runner.ClientCommand(stranger, "sm_team");
	Assert.ClientReceived(stranger, RunnerMessage_Any, "ETF2L does not know this server's team.");
}

public void Test_NotLoadedBeforeTheAnswer() {
	Assert.False(ETF2LHomeTeam.IsLoaded(), "the answer comes on the next frame");
	char name[64] = "unchanged";
	Assert.False(ETF2LHomeTeam.GetName(name, sizeof(name)));
	Assert.StrEqual(name, "");
	Runner.Frames(ANSWER_FRAMES);
	Assert.True(ETF2LHomeTeam.IsLoaded());
}

public void Test_TeamWithoutCompetitionsIsUnknown() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.True(ETF2LHomeTeam.IsLoaded());
	Assert.Equal(ETF2LHomeTeam.GetType(), ETF2LTeamType_Unknown);
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/competition/*"), 0, "no competition is asked for");
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(member, menu, sizeof(menu)));
	Assert.StrContains(menu, "Test Team [TT]\n", "no type in the title");
}

public void Test_TwoVsTwoTeamIsOtherWithItsType() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(ETF2LHomeTeam.GetType(), ETF2LTeamType_Other);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	Assert.ClientMenu(member, "Test Team [TT] - 2v2", "the type as ETF2L names it");
}

public void Test_ChangedForwardFiresForTeamAndType() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_ChangedCount, 2, "once for the team, once for its type");
}

public void Test_ChangedForwardFiresOnEveryMap() {
	Runner.Frames(ANSWER_FRAMES);
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_ChangedCount, 4, "twice on each map");
}

public void Test_RosterIsAskedForOnEveryMap() {
	Runner.Frames(ANSWER_FRAMES);
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/team/4242"), 2);
}

public void Test_ListsAreAskedForWithTheirQueries() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/team/" ... HOME_TEAM_ID ... "/results?*limit=40*"), 1);
	Assert.Equal(RunnerHttp.CountRequests(API_URL ... "/team/" ... HOME_TEAM_ID ... "/transfers?*limit=40*"), 1);
	int fixtures = RunnerHttp.FindRequest(API_URL ... "/team/" ... HOME_TEAM_ID ... "/matches?*");
	Assert.True(fixtures != -1, "the fixtures are asked for");
	char url[256];
	RunnerHttp.GetRequest(fixtures).GetUrl(url, sizeof(url));
	Assert.StrContains(url, "limit=40");
	Assert.StrContains(url, "scheduled=1");
}

public void Test_CvarsAreLocked() {
	Runner.Frames(ANSWER_FRAMES);
	FindConVar("sm_etf2l_team_id").SetString("1");
	char value[16];
	FindConVar("sm_etf2l_team_id").GetString(value, sizeof(value));
	Assert.StrEqual(value, HOME_TEAM_ID);
}

// The second map's answers fail; the roster and the lists of the first stay.
public void Test_FailedAnswersKeepRosterAndLists() {
	Runner.Frames(ANSWER_FRAMES);
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, API_URL ... "/*", RunnerHttpFailure_Io);
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(ANSWER_FRAMES);
	AssertRosterAndListsKept();
}

public void Test_RateLimitedAnswersKeepRosterAndLists() {
	Runner.Frames(ANSWER_FRAMES);
	RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/*", k_EHTTPStatusCode429TooManyRequests);
	Runner.ChangeMap("cp_badlands");
	Runner.Seconds(15.0);
	Assert.True(RunnerHttp.CountRequests(API_URL ... "/team/" ... HOME_TEAM_ID) >= 3, "asked again after the 429");
	AssertRosterAndListsKept();
}

static void AssertRosterAndListsKept() {
	Assert.Equal(RunnerHttp.PendingRequests(), 0, "every request ended");
	Assert.True(ETF2LHomeTeam.IsLoaded());
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_CHEATS, "the roster is kept");
	Runner.ClientCommand(member, "sm_team");
	Runner.SelectMenuItem(member, "Results");
	Assert.ClientMenu(member, "S53 Div2 vs Full Tilt 3:1", "the results are kept");
	Runner.SelectMenu(member, 10);
	Runner.SelectMenuItem(member, "Player history");
	Assert.ClientMenu(member, "Zed joined", "the transfers are kept");
}

// A stored answer standing in for a failed one counts like a new one: the
// team is read again and the forward fires for it and its type.
public void Test_StaleAnswerCountsLikeANewOne() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_ChangedCount, 2);
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, API_URL ... "/*", RunnerHttpFailure_Timeout);
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_ChangedCount, 4, "the stored team and its stored competition");
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.ClientReceived(member, RunnerMessage_Chat, GRANTED_MEMBER, "the stored roster settles the map");
}

// The second map's answer comes only after the change to the third map,
// whose request for the team waits for it: the member is told once.
public void Test_LateAnswerOfAnOlderMap() {
	Runner.Frames(ANSWER_FRAMES);
	RouteTeam("member-deputy", 100);
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(ANSWER_FRAMES);
	Runner.ChangeMap("cp_badlands");
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_CHEATS, "the roster before the late answer");
	Runner.Frames(100);
	Assert.Equal(ETF2LHomeTeam.GetRole(MEMBER_ID), ETF2LTeamRole_Deputy, "the late answer is read");
	Assert.True((GetUserFlagBits(member) & ADMFLAG_ROOT) != 0);
	Assert.Equal(Runner.ClientMessageCount(member, RunnerMessage_Chat), 1, "told once");
	Assert.ClientReceived(member, RunnerMessage_Chat, "You have admin rights as Deputy of Test Team.");
}

// The newest competition's answer comes late, after the team of the next
// map names a newer one: the late answer does not set the type. The route
// is there before the first team's answer asks for the competition.
public void Test_AnswerOfACompetitionNoLongerTheNewestIsDropped() {
	RunnerHttp.RouteFile(k_EHTTPMethodGET, API_URL ... "/competition/1053", "fixtures/competition/1053.json",
	                     k_EHTTPStatusCode200OK, 200);
	Runner.Frames(ANSWER_FRAMES);
	RouteTeam("newer-competition");
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(ETF2LHomeTeam.GetType(), ETF2LTeamType_Highlander, "the type of competition 1064");
	Runner.Frames(200);
	Assert.Equal(RunnerHttp.PendingRequests(), 0, "the answer for 1053 came");
	Assert.Equal(ETF2LHomeTeam.GetType(), ETF2LTeamType_Highlander, "and was dropped");
}
