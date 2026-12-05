/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the team admins: the rights of each role, explicit admins, the cvar
 * lock of the role cvars, rights over roster changes and the natives that
 * tell them.
 */

public void Test_RolesGetTheirRights() {
	Runner.Frames(ANSWER_FRAMES);
	int leader = Runner.ConnectClient("leader", LEADER_ID);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	int inactive = Runner.ConnectClient("inactive", INACTIVE_ID);
	Assert.True((GetUserFlagBits(leader) & ADMFLAG_ROOT) != 0, "a Leader is root");
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_CHEATS, "a Member gets the n flag");
	Assert.Equal(GetUserFlagBits(inactive), 0, "Inactive gets nothing");
	Assert.ClientReceived(leader, RunnerMessage_Chat, "You have admin rights as Leader of Test Team.");
}

public void Test_GrantShowsTheCodesOfTheTeamNameAsText() {
	Runner.Frames(ANSWER_FRAMES);
	int leader = Runner.ConnectClient("leader", LEADER_ID);
	Assert.ClientReceived(leader, RunnerMessage_Chat, "You have admin rights as Leader of {red}Test :star: Team.");
}

public void Test_UnknownRoleIsLoggedWithItsCodes() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.ConsoleContains("ETF2L team role \"{admin}:smile:\" is unknown");
}

public void Test_DeputyGetsFlagsAndImmunity() {
	Runner.Frames(ANSWER_FRAMES);
	int deputy = Runner.ConnectClient("deputy", DEPUTY_ID);
	Assert.True((GetUserFlagBits(deputy) & ADMFLAG_ROOT) != 0, "a Deputy is root");
	Assert.Equal(GetUserAdmin(deputy).ImmunityLevel, 50);
	Assert.ClientReceived(deputy, RunnerMessage_Chat, "You have admin rights as Deputy of Test Team.");
}

// In the variant buddy-coach, Mem is a Coach and Zed a Buddy.
public void Test_CoachAndBuddyGetTheirRights() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(ETF2LHomeTeam.GetRole(MEMBER_ID), ETF2LTeamRole_Coach);
	Assert.Equal(ETF2LHomeTeam.GetRole(OFFLINE_MEMBER_ID), ETF2LTeamRole_Buddy);
	int coach = Runner.ConnectClient("coach", MEMBER_ID);
	int buddy = Runner.ConnectClient("buddy", OFFLINE_MEMBER_ID);
	Assert.Equal(GetUserFlagBits(coach), ADMFLAG_CHEATS, "a Coach gets the n flag");
	Assert.Equal(GetUserAdmin(coach).ImmunityLevel, 10);
	Assert.Equal(GetUserFlagBits(buddy), ADMFLAG_CHEATS, "a Buddy gets the n flag");
	Assert.Equal(GetUserAdmin(buddy).ImmunityLevel, 10);
	Assert.ClientReceived(coach, RunnerMessage_Chat, "You have admin rights as Coach of Test Team.");
	Assert.ClientReceived(buddy, RunnerMessage_Chat, "You have admin rights as Buddy of Test Team.");
}

public void Test_DisabledAdminsGrantNothing() {
	Runner.Frames(ANSWER_FRAMES);
	int leader = Runner.ConnectClient("leader", LEADER_ID);
	Assert.Equal(GetUserFlagBits(leader), 0);
	Assert.True(ETF2LHomeTeam.IsLoaded(), "the team is loaded all the same");
}

public void Test_RoleWithoutFlagsGrantsNothing() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.True(GetUserAdmin(member) == INVALID_ADMIN_ID, "a Member gets no admin");
	Assert.False(Runner.ClientReceived(member, RunnerMessage_Chat, GRANTED_ANY));
	int flags, immunity;
	char group[32];
	Assert.False(ETF2LHomeTeam.FindTeamAdmin(MEMBER_ID, flags, group, sizeof(group), immunity));
	StringMap admins = ETF2LHomeTeam.ListTeamAdmins();
	Assert.Equal(admins.Size, 2, "only the Leader and the Deputy");
	delete admins;
}

public void Test_GroupRightsAreMerged() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_CHEATS | ADMFLAG_CHAT, "the role's and the group's flags");
	int flags, immunity;
	char group[32];
	Assert.True(ETF2LHomeTeam.FindTeamAdmin(MEMBER_ID, flags, group, sizeof(group), immunity));
	Assert.Equal(flags, ADMFLAG_CHEATS | ADMFLAG_CHAT);
	Assert.StrEqual(group, HELPERS_GROUP);
	Assert.Equal(immunity, 60, "the higher immunity, the group's");
}

public void Test_MissingGroupIsWarnedOncePerMap() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	int zed = Runner.ConnectClient("zed", OFFLINE_MEMBER_ID);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_CHEATS, "the role's flags without the group");
	Assert.Equal(GetUserFlagBits(zed), ADMFLAG_CHEATS);
	Assert.Equal(CountInLogs("etf2l_", "Admin group \"Nope\" does not exist"), 1, "warned once");
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(ANSWER_FRAMES);
	Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(CountInLogs("etf2l_", "Admin group \"Nope\" does not exist"), 2, "and once on the next map");
}

public void Test_MissingGroupIsLoggedWithItsCodes() {
	Runner.Frames(ANSWER_FRAMES);
	Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(CountInLogs("etf2l_", "Admin group \"{red}Nope:star:\" does not exist"), 1);
}

public void Test_RoleCvarsAndTheAdminsSwitchAreLocked() {
	Runner.Frames(ANSWER_FRAMES);
	FindConVar("sm_etf2l_team_member_flags").SetString("z");
	FindConVar("sm_etf2l_team_deputy_immunity").SetInt(1);
	FindConVar("sm_etf2l_team_leader_group").SetString("Full Admins");
	FindConVar("sm_etf2l_team_admins_enable").SetBool(false);
	char value[32];
	FindConVar("sm_etf2l_team_member_flags").GetString(value, sizeof(value));
	Assert.StrEqual(value, "n");
	Assert.Equal(FindConVar("sm_etf2l_team_deputy_immunity").IntValue, 50);
	FindConVar("sm_etf2l_team_leader_group").GetString(value, sizeof(value));
	Assert.StrEqual(value, "");
	Assert.True(FindConVar("sm_etf2l_team_admins_enable").BoolValue);
	Assert.ConsoleContains("sm_etf2l_team_admins_enable is locked to \"1\"");
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_CHEATS, "the locked flags are given");
}

public void Test_LockedCvarIsLoggedWithTheCodesOfTheValues() {
	Runner.Frames(ANSWER_FRAMES);
	FindConVar("sm_etf2l_team_leader_group").SetString("{red}:star:");
	Assert.ConsoleContains("Refused to change sm_etf2l_team_leader_group to \"{red}:star:\"");
}

public void Test_ExplicitAdminWins() {
	Runner.Frames(ANSWER_FRAMES);
	AdminId explicitAdmin = CreateAdmin("explicit leader");
	explicitAdmin.BindIdentity(AUTHMETHOD_STEAM, LEADER_ID);
	explicitAdmin.SetFlag(Admin_Kick, true);
	int leader = Runner.ConnectClient("leader", LEADER_ID);
	Assert.Equal(GetUserFlagBits(leader), ADMFLAG_KICK, "the explicit admin's flags, not the role's");
	int flags, immunity;
	char group[32];
	Assert.False(ETF2LHomeTeam.FindTeamAdmin(LEADER_ID, flags, group, sizeof(group), immunity));
}

public void Test_ExplicitAdminWithAPasswordNotGivenWins() {
	Runner.Frames(ANSWER_FRAMES);
	AdminId explicitAdmin = CreateAdmin("member with a password");
	explicitAdmin.BindIdentity(AUTHMETHOD_STEAM, MEMBER_ID);
	explicitAdmin.SetFlag(Admin_Kick, true);
	explicitAdmin.SetPassword("secret");
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(GetUserFlagBits(member), 0, "neither the explicit admin nor the role's rights");
	Assert.False(Runner.ClientReceived(member, RunnerMessage_Chat, GRANTED_ANY));
	int flags, immunity;
	char group[32];
	Assert.False(ETF2LHomeTeam.FindTeamAdmin(MEMBER_ID, flags, group, sizeof(group), immunity));
}

public void Test_ExplicitAdminBoundByNameHeldByThePlayerWins() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	AdminId named = CreateAdmin("member by name");
	named.BindIdentity(AUTHMETHOD_NAME, "member");
	named.SetPassword("secret");
	named.SetFlag(Admin_Kick, true);
	SetUserAdmin(member, named);
	int flags, immunity;
	char group[32];
	Assert.False(ETF2LHomeTeam.FindTeamAdmin(MEMBER_ID, flags, group, sizeof(group), immunity),
	             "the player holds an explicit admin");
	Runner.Frames(2);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_KICK, "the explicit admin is left alone");
}

// While another plugin delays a player's admin checks, the team answer
// gives them nothing, which would keep SourceMod from applying an admin
// bound by their IP afterwards. The team's answer is delayed until the
// player is in game (OnTestBoot).
public void Test_NoGrantWhileTheAdminChecksWait() {
	g_IsAdminCheckDelayed = true;
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.False(ETF2LHomeTeam.IsLoaded(), "the team is answered after the connect");
	Runner.Frames(DELAYED_TEAM_FRAMES);
	Assert.True(ETF2LHomeTeam.IsLoaded(), "the team was answered meanwhile");
	Assert.True(GetUserAdmin(member) == INVALID_ADMIN_ID, "no team admin while the admin checks wait");
	AdminId byIp = CreateAdmin("member by IP");
	byIp.BindIdentity(AUTHMETHOD_IP, "127.0.0.1");
	byIp.SetFlag(Admin_Kick, true);
	RunAdminCacheChecks(member);
	NotifyPostAdminCheck(member);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_KICK, "the admin bound by IP applies");
}

// An explicit admin made at run time is gone once sm_reloadadmins has
// rebuilt the admin cache, and with it what kept the role's rights away.
public void Test_RoleRightsAreBackOnceTheExplicitAdminIsReloadedAway() {
	Runner.Frames(ANSWER_FRAMES);
	AdminId explicitAdmin = CreateAdmin("leader with a password");
	explicitAdmin.BindIdentity(AUTHMETHOD_STEAM, LEADER_ID);
	explicitAdmin.SetFlag(Admin_Ban, true);
	explicitAdmin.SetPassword("secret");
	int flags, immunity;
	char group[32];
	Assert.False(ETF2LHomeTeam.FindTeamAdmin(LEADER_ID, flags, group, sizeof(group), immunity),
	             "no role rights while the explicit admin is there");
	// What sm_reloadadmins does.
	DumpAdminCache(AdminCache_Groups, true);
	DumpAdminCache(AdminCache_Overrides, true);
	Runner.Frames(2);
	AssertTeamAdmin(LEADER_ID, ADMFLAG_ROOT, 99);
}

public void Test_RoleChangeTakesEffectOnTheNextMap() {
	Runner.Frames(ANSWER_FRAMES);
	RouteTeam("member-deputy");
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.True((GetUserFlagBits(member) & ADMFLAG_ROOT) != 0, "the Member who became Deputy is root");
	Assert.ClientReceived(member, RunnerMessage_Chat, "You have admin rights as Deputy of Test Team.");
}

public void Test_LeavingTheTeamTakesTheRights() {
	Runner.Frames(ANSWER_FRAMES);
	RouteTeam("member-left");
	Runner.ChangeMap("cp_badlands");
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(GetUserFlagBits(member), 0);
	Assert.Equal(ETF2LHomeTeam.GetRole(MEMBER_ID), ETF2LTeamRole_None);
	Assert.False(Runner.ClientReceived(member, RunnerMessage_Chat, GRANTED_ANY), "not told any rights");
}

// The roster of the next map is held back by the rate limit: the rights of
// the last roster apply at once and are told after 60 seconds; when the
// held back answer comes, the Member who became Inactive loses them.
public void Test_RightsAreToldOnceTheRosterSettled() {
	Runner.Frames(ANSWER_FRAMES);
	char reset[16];
	IntToString(GetTime() + 100, reset, sizeof(reset));
	RunnerHttpRoute limited = RunnerHttp.Route(k_EHTTPMethodGET, API_URL ... "/team/" ... HOME_TEAM_ID,
	                                           k_EHTTPStatusCode429TooManyRequests);
	limited.SetHeader("X-RateLimit-Reset", reset);
	Runner.ChangeMap("cp_badlands");
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_CHEATS, "the last roster's rights at once");
	Assert.False(Runner.ClientReceived(member, RunnerMessage_Chat, GRANTED_ANY), "not told before the roster settled");
	Runner.Seconds(60.0);
	Assert.ClientReceived(member, RunnerMessage_Chat, GRANTED_MEMBER, "told 60 seconds after the request");
	Assert.Equal(CountInLogs("etf2l_", "unanswered after 60 seconds"), 1);

	limited.Remove();
	RouteTeam("member-inactive");
	Runner.Seconds(45.0);
	Assert.Equal(ETF2LHomeTeam.GetRole(MEMBER_ID), ETF2LTeamRole_Inactive, "the held back answer came");
	Assert.Equal(GetUserFlagBits(member), 0, "an Inactive member holds nothing");
	Assert.ClientReceived(member, RunnerMessage_Chat, REVOKED);
}

public void Test_RightsComeBackAfterTheAdminCacheIsRebuilt() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_CHEATS);
	// What sm_reloadadmins does.
	DumpAdminCache(AdminCache_Groups, true);
	DumpAdminCache(AdminCache_Overrides, true);
	Runner.Frames(2);
	Assert.Equal(GetUserFlagBits(member), ADMFLAG_CHEATS, "the team admin is back");
	Assert.Equal(Runner.ClientMessageCount(member, RunnerMessage_Chat), 1, "and not told again");
}

// What a player was told belongs to their user id, which a map change
// keeps (smrunner cannot reconnect a player that way); a player who joins
// anew in the slot has a new one and is told again.
public void Test_PlayerWhoJoinsAnewIsToldAgain() {
	Runner.Frames(ANSWER_FRAMES);
	int member = Runner.ConnectClient("member", MEMBER_ID);
	int userId = GetClientUserId(member);
	Assert.ClientReceived(member, RunnerMessage_Chat, GRANTED_MEMBER);
	Runner.Disconnect(member);
	int again = Runner.ConnectClient("member", MEMBER_ID);
	Assert.Equal(again, member, "the same slot");
	Assert.True(GetClientUserId(again) != userId, "a new user id");
	Assert.ClientReceived(again, RunnerMessage_Chat, GRANTED_MEMBER, "told again");
}

public void Test_UnloadTakesTheRights() {
	Runner.Frames(ANSWER_FRAMES);
	int leader = Runner.ConnectClient("leader", LEADER_ID);
	Assert.True((GetUserFlagBits(leader) & ADMFLAG_ROOT) != 0);
	Runner.Command("sm plugins unload etf2l-team");
	Runner.Frames(1);
	Assert.True(GetUserAdmin(leader) == INVALID_ADMIN_ID, "the team admin is gone with the plugin");
}

// A reload reads the cvars again; with role rights turned off, nothing of
// the plugin's last load is left.
public void Test_ReloadWithAdminsTurnedOffTakesTheRights() {
	Runner.Frames(ANSWER_FRAMES);
	int leader = Runner.ConnectClient("leader", LEADER_ID);
	Assert.True((GetUserFlagBits(leader) & ADMFLAG_ROOT) != 0);
	WriteConfig("cfg/sourcemod/etf2l-team.cfg",
	            "sm_etf2l_team_id " ... HOME_TEAM_ID ... "\nsm_etf2l_team_admins_enable 0\n");
	Runner.Command("sm plugins reload etf2l-team");
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(GetUserFlagBits(leader), 0);
}

// The players online when the plugin loads late get their rights once the
// team is answered.
public void Test_ReloadGivesThePlayersOnlineTheirRights() {
	Runner.Frames(ANSWER_FRAMES);
	int leader = Runner.ConnectClient("leader", LEADER_ID);
	Runner.Command("sm plugins reload etf2l-team");
	Runner.Frames(ANSWER_FRAMES);
	Assert.True((GetUserFlagBits(leader) & ADMFLAG_ROOT) != 0, "the Leader is root again");
}

public void Test_NativesTellRolesAndTeamAdmins() {
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(ETF2LHomeTeam.GetRole(LEADER_ID), ETF2LTeamRole_Leader);
	Assert.Equal(ETF2LHomeTeam.GetRole(INACTIVE_ID), ETF2LTeamRole_Inactive);
	Assert.Equal(ETF2LHomeTeam.GetRole(UNKNOWN_ROLE_ID), ETF2LTeamRole_None, "an unknown role is left out");
	Assert.Equal(ETF2LHomeTeam.GetRole(STRANGER_ID), ETF2LTeamRole_None);

	int flags, immunity;
	char group[32];
	Assert.True(ETF2LHomeTeam.FindTeamAdmin(DEPUTY_ID, flags, group, sizeof(group), immunity));
	Assert.Equal(flags, ADMFLAG_ROOT);
	Assert.Equal(immunity, 50);

	StringMap admins = ETF2LHomeTeam.ListTeamAdmins();
	Assert.Equal(admins.Size, 4, "Leader, Deputy and both Members");
	char name[32];
	Assert.True(admins.GetString(OFFLINE_MEMBER_ID, name, sizeof(name)));
	Assert.StrEqual(name, "Zed");
	delete admins;
}

public void Test_FindTeamAdminTellsTheRightsOfEachRole() {
	Runner.Frames(ANSWER_FRAMES);
	AssertTeamAdmin(LEADER_ID, ADMFLAG_ROOT, 99);
	AssertTeamAdmin(DEPUTY_ID, ADMFLAG_ROOT, 50);
	AssertTeamAdmin(MEMBER_ID, ADMFLAG_CHEATS, 10);
}

public void Test_FindTeamAdminNeedsAGroupBuffer() {
	Runner.Frames(ANSWER_FRAMES);
	Runner.ExpectError("Group buffer size 0 is too small");
	int flags, immunity;
	char group[1];
	ETF2LHomeTeam.FindTeamAdmin(LEADER_ID, flags, group, 0, immunity);
}

public void Test_ListTeamAdminsIsEmptyWhileDisabledAdmins() {
	Runner.Frames(ANSWER_FRAMES);
	StringMap admins = ETF2LHomeTeam.ListTeamAdmins();
	Assert.Equal(admins.Size, 0);
	delete admins;
}
