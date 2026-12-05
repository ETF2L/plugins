/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the Team panel and its subpanels: who gets which, the header, the
 * members and the lists.
 */

public void Test_MemberGetsTeamPanel() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	Assert.ClientMenu(member, "Test Team [TT] - 6v6");
	Assert.ClientMenu(member, "https://tt.example");
	Assert.ClientMenu(member, "1.2.3.4:27015 - #tt @ QuakeNet");
	Assert.ClientMenu(member, "->1. Members");
	Assert.ClientMenu(member, "->2. Results");
	Assert.ClientMenu(member, "->3. Upcoming fixtures");
	Assert.ClientMenu(member, "->4. Player history");
	Assert.ClientMenu(member, "0. Exit");
}

public void Test_CoachAndBuddySeeTheTeamPanel() {
	Runner.Frames(ANSWER_FRAMES);
	int coach = Runner.ConnectClient("coach", MEMBER_ID);
	int buddy = Runner.ConnectClient("buddy", OFFLINE_MEMBER_ID);
	Runner.ClientCommand(coach, "sm_team");
	Assert.ClientMenu(coach, "->1. Members");
	Runner.ClientCommand(buddy, "sm_team");
	Assert.ClientMenu(buddy, "->1. Members");
	Runner.SelectMenuItem(buddy, "Members");
	char menu[MENU_LENGTH];
	Runner.GetClientMenu(buddy, menu, sizeof(menu));
	AssertInOrder(menu, "->1. coach - Coach - admin", "->2. buddy - Buddy - admin");
}

public void Test_OthersGetMembersPanel() {
	Runner.Frames(ANSWER_FRAMES);
	int inactive = Runner.ConnectClient("inactive", INACTIVE_ID);
	Runner.ClientCommand(inactive, "sm_team");
	Assert.ClientMenu(inactive, "Members of TT (1/5 online)");
	Runner.ConnectBot("bot");
	int stranger = Runner.ConnectClient("stranger", STRANGER_ID);
	Runner.ClientCommand(stranger, "sm_etf2l team");
	Assert.ClientMenu(stranger, "Members of TT (1/5 online)");
}

public void Test_MenuEntryLeadsToTheTeamPanelAndBack() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_etf2l");
	Runner.SelectMenuItem(member, "Team");
	Assert.ClientMenu(member, "Test Team [TT] - 6v6");
	Assert.ClientMenu(member, "0. Back", "Back to the ETF2L menu");
	Runner.SelectMenu(member, 10);
	Assert.ClientMenu(member, "Team", "the ETF2L menu again");
	char menu[MENU_LENGTH];
	Runner.GetClientMenu(member, menu, sizeof(menu));
	Assert.True(StrContains(menu, "Test Team [TT]") == -1, "not the Team panel:\n%s", menu);
}

public void Test_ConsoleRepliesAndHelp() {
	Runner.Frames(ANSWER_FRAMES);
	char output[2048];
	Runner.CommandOutput(output, sizeof(output), "sm_team");
	Assert.StrContains(output, "The Team panel opens in game only.");
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l_team --help");
	Assert.True(StrContains(output, "# sm_etf2l_team") == 0, "the help starts with its heading:\n%s", output);
	Assert.StrContains(output, "members, results, fixtures and player history");
}

public void Test_FunTeamHeaderLeavesOutWhatIsNotSet() {
	Runner.Frames(ANSWER_FRAMES);
	int leader = Runner.ConnectClient("leader", FUN_TEAM_LEADER_ID);
	Runner.ClientCommand(leader, "sm_etf2l_team");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(leader, menu, sizeof(menu)), "the Team panel is shown");
	Assert.StrContains(menu, "Nine Lives - Highlander\n", "the title has no tag");
	Assert.True(StrContains(menu, "@") == -1 && StrContains(menu, "http") == -1, "no contact lines:\n%s", menu);
}

public void Test_ServerWithoutIrc() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(member, menu, sizeof(menu)));
	Assert.StrContains(menu, "1.2.3.4:27015\n", "the server alone");
	Assert.True(StrContains(menu, "#tt") == -1, "no IRC:\n%s", menu);
}

public void Test_IrcWithoutNetwork() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(member, menu, sizeof(menu)));
	Assert.StrContains(menu, "1.2.3.4:27015 - #tt\n", "the channel without a network");
}

public void Test_MembersOnlineFirstWithLevels() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("memberInGame", MEMBER_ID);
	Runner.ConnectClient("deputyInGame", DEPUTY_ID);
	Runner.ClientCommand(member, "sm_team");
	Runner.SelectMenuItem(member, "Members");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(member, menu, sizeof(menu)), "the Members panel is shown");
	Assert.StrContains(menu, "Members of TT (2/5 online)");
	AssertInOrder(menu, "->1. deputyInGame - Deputy - root", "->2. memberInGame - Member - admin");
	AssertInOrder(menu, "->2. memberInGame - Member - admin", "3. Lea - Leader - root");
	AssertInOrder(menu, "3. Lea - Leader - root", "4. Zed - Member - admin");
	AssertInOrder(menu, "4. Zed - Member - admin", "5. Ina - Inactive - none");
	Assert.StrContains(menu, "0. Back");
	Assert.True(StrContains(menu, "Coachy") == -1, "the unknown role is left out:\n%s", menu);
}

public void Test_OnlineMembersSortedByTheNameShown() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("zz-mem", MEMBER_ID);
	Runner.ConnectClient("aa-zed", OFFLINE_MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	Runner.SelectMenuItem(member, "Members");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(member, menu, sizeof(menu)), "the Members panel is shown");
	AssertInOrder(menu, "->1. aa-zed - Member - admin", "->2. zz-mem - Member - admin");
}

public void Test_MoreThanEightMembersArePaged() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	Runner.SelectMenuItem(member, "Members");
	Assert.ClientMenu(member, "Members of TT (1/11 online)");
	Assert.ClientMenu(member, "9. Next");
	Runner.SelectMenu(member, 9);
	Assert.ClientMenu(member, "0. Previous");
	Assert.ClientMenu(member, "Extra5 - Member - admin", "the last member on the second page");
}

public void Test_NoMembersKnown() {
	Runner.Frames(ANSWER_FRAMES);
	int stranger = Runner.ConnectClient("stranger", STRANGER_ID);
	Runner.ClientCommand(stranger, "sm_team");
	Assert.ClientMenu(stranger, "Members of TT (0/0 online)");
	Assert.ClientMenu(stranger, "No members known");
}

public void Test_MemberDetails() {
	Runner.Frames(ANSWER_FRAMES);
	int deputy = Runner.ConnectClient("deputyInGame", DEPUTY_ID);
	Runner.ClientCommand(deputy, "sm_team");
	Runner.SelectMenuItem(deputy, "Members");
	Runner.SelectMenuItem(deputy, "deputyInGame");
	Assert.ClientMenu(deputy, "Dep");
	Assert.ClientMenu(deputy, "Role: Deputy");
	Assert.ClientMenu(deputy, "Rights: root");
	Assert.ClientMenu(deputy, "In game: deputyInGame");
	Assert.ClientMenu(deputy, "SteamID: " ... DEPUTY_ID);
	Runner.SelectMenu(deputy, 10);
	Assert.ClientMenu(deputy, "Members of TT");
}

// The held back roster drops a member the Members panel lists; selecting
// them redraws the panel as it is now.
public void Test_MemberWhoLeftTheRosterRedrawsTheMembersPanel() {
	Runner.Frames(ANSWER_FRAMES);
	char reset[16];
	IntToString(GetTime() + 30, reset, sizeof(reset));
	RunnerHttpRoute limited = RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/" ... HOME_TEAM_ID,
	                                           k_EHTTPStatusCode429TooManyRequests);
	limited.SetHeader("X-RateLimit-Reset", reset);
	Runner.ChangeMap("cp_badlands");
	int deputy = Runner.ConnectClient("deputy", DEPUTY_ID);
	Runner.ConnectClient("member", MEMBER_ID);
	Runner.Frames(ANSWER_FRAMES);
	Runner.ClientCommand(deputy, "sm_team");
	Runner.SelectMenuItem(deputy, "Members");
	Assert.ClientMenu(deputy, "member - Member - admin");
	limited.Remove();
	RouteTeam("member-left");
	Runner.Seconds(35.0);
	Assert.Equal(ETF2LHomeTeam.GetRole(MEMBER_ID), ETF2LTeamRole_None, "the member left");
	Runner.SelectMenuItem(deputy, "member - Member");
	Assert.ClientMenu(deputy, "Members of TT (1/4 online)", "the Members panel as it is now");
	char menu[MENU_LENGTH];
	Runner.GetClientMenu(deputy, menu, sizeof(menu));
	Assert.True(StrContains(menu, "member - Member") == -1, "without the member who left:\n%s", menu);
}

public void Test_ResultsWithCompetitionLabels() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	Runner.SelectMenuItem(member, "Results");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(member, menu, sizeof(menu)), "the Results panel is shown");
	AssertInOrder(menu, "1. 24.11. S53 Div2 vs Full Tilt 3:1", "2. 23.11. S53 Prem vs Prem Guys 0:2");
	AssertInOrder(menu, "2. 23.11. S53 Prem vs Prem Guys 0:2", "3. 22.11. Cup vs Cuppers 1:1");
	AssertInOrder(menu, "3. 22.11. Cup vs Cuppers 1:1", "4. 21.11. Special Season F vs Finalists 2:0");
	Assert.StrContains(menu, "S53 Div6B vs Filler 0 1:0");
	Assert.StrContains(menu, "9. Next", "eleven results take two pages");
	Runner.SelectMenu(member, 9);
	Assert.ClientMenu(member, "S53 Div6B vs Filler 5 1:0");
	Assert.ClientMenu(member, "Winter Ladder Kö vs Laddered 1:0",
	                  "another competition by its name, cut to 16 characters, not bytes");
	Assert.ClientMenu(member, "0. Previous");
}

public void Test_FixturesShowTheNextMatchFirst() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	Runner.SelectMenuItem(member, "Upcoming fixtures");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(member, menu, sizeof(menu)), "the Fixtures panel is shown");
	AssertInOrder(menu, "Next: vs Next Team", "Sun 29.11. 00:00");
	AssertInOrder(menu, "Sun 29.11. 00:00", "Maps: cp_process_f12, koth_product_final");
	AssertInOrder(menu, "Maps: cp_process_f12, koth_product_final", "1. 05.12. vs Later Team");
	Assert.StrContains(menu, "2. not scheduled vs TBA", "a match without a date comes last");
}

public void Test_FixturesLeaveOutPlayedMatches() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	Runner.SelectMenuItem(member, "Upcoming fixtures");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(member, menu, sizeof(menu)), "the Fixtures panel is shown");
	Assert.StrContains(menu, "Next: vs Next Team", "the played match is not the next one");
	Assert.Equal(StrContains(menu, "Played Team"), -1, "a played match in the answer is left out");
}

public void Test_PlayerHistory() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.ClientCommand(member, "sm_team");
	Runner.SelectMenuItem(member, "Player history");
	char menu[MENU_LENGTH];
	Assert.True(Runner.GetClientMenu(member, menu, sizeof(menu)), "the history panel is shown");
	AssertInOrder(menu, "1. 24.11. Zed joined", "2. 23.11. Gone left");
}

public void Test_FunTeamEmptyListsSaySo() {
	Runner.Frames(ANSWER_FRAMES);
	int leader = Runner.ConnectClient("leader", FUN_TEAM_LEADER_ID);
	Runner.ClientCommand(leader, "sm_team");
	Runner.SelectMenuItem(leader, "Results");
	Assert.ClientMenu(leader, "No results yet");
	Runner.SelectMenu(leader, 10);
	Runner.SelectMenuItem(leader, "Upcoming fixtures");
	Assert.ClientMenu(leader, "No upcoming matches");
	Runner.SelectMenu(leader, 10);
	Runner.SelectMenuItem(leader, "Player history");
	Assert.ClientMenu(leader, "No transfers yet");
}
