/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-team plugin with the real etf2l and
 * etf2l-api plugins; the ETF2L API is answered by smrunner's SteamWorks
 * stand-in from the mapping file tests/fixtures/steamworks.json, and by the
 * routes of the tests that change its answers. Team 4242 is a 6v6 team with
 * a member of every role but Coach and Buddy (its variant buddy-coach has
 * them, its variant codes has codes and emotes in its name and that role)
 * and one of a role ETF2L does not have, 4343 a Highlander fun team
 * without homepage, server, IRC, results, fixtures and transfers, and a
 * team id without fixtures is one ETF2L does not know. Each test gets its
 * team id through OnTestBoot: 4343 for the tests named "FunTeam", else 4242
 * unless named below.
 *
 * This file sets the tests up and holds their shared helpers; the tests
 * themselves are in test_etf2l_team/, one file per topic.
 */

#include <sourcemod>
#include <SteamWorks>
#include <smrunner>
#include <smrunner-steamworks>
#include <etf2l-team>

#pragma semicolon 1
#pragma newdecls required

#define API_URL "http://etf2l.test"
#define HOME_TEAM_ID "4242"
#define LEADER_ID "76561197960265729"
#define DEPUTY_ID "76561197960265730"
#define MEMBER_ID "76561197960265731"
#define INACTIVE_ID "76561197960265732"
#define OFFLINE_MEMBER_ID "76561197960265733"
#define UNKNOWN_ROLE_ID "76561197960265734"
#define STRANGER_ID "76561197960265999"
#define FUN_TEAM_LEADER_ID "76561197960265739"
// Frames enough for every answer of a map to arrive.
#define ANSWER_FRAMES 30
// Frames a delayed team answer takes: longer than an authorized connect,
// which waits up to 0.7 seconds for SourceMod's authorization check.
#define DELAYED_TEAM_FRAMES 100
#define MENU_LENGTH 1024
#define HELPERS_GROUP "Helpers"
#define GRANTED_MEMBER "You have admin rights as Member of Test Team."
#define GRANTED_ANY "You have admin rights"
#define REVOKED "Your team admin rights were removed."

int g_ChangedCount;
// Whether the admin checks of connecting clients wait, as admin-sql-threaded
// makes them wait for its database.
bool g_IsAdminCheckDelayed;

// The configs of etf2l-api and etf2l-team, written before they load: the
// fake API, and the team and switches the test asks for by its name; tests
// of another roster from the start route the team to a variant here, before
// the first map asks for it.
public void OnTestBoot(const char[] test) {
	char api[256] = "sm_etf2l_api_url \"" ... API_URL ... "\"\n";
	if (StrContains(test, "KeepRosterAndLists") != -1 || StrContains(test, "StaleAnswer") != -1) {
		StrCat(api, sizeof(api), "sm_etf2l_api_maxage 0\n");
	}
	WriteConfig("cfg/sourcemod/etf2l-api.cfg", api);
	WriteTeamConfig(test);

	static const char variants[][][] = {
		{"Test_TeamWithoutCompetitionsIsUnknown", "no-competitions"},
		{"Test_TwoVsTwoTeamIsOtherWithItsType", "two-vs-two"},
		{"Test_MoreThanEightMembersArePaged", "many-members"},
		{"Test_NoMembersKnown", "no-members"},
		{"Test_ServerWithoutIrc", "no-irc"},
		{"Test_IrcWithoutNetwork", "irc-without-network"},
		{"Test_CoachAndBuddyGetTheirRights", "buddy-coach"},
		{"Test_CoachAndBuddySeeTheTeamPanel", "buddy-coach"},
		{"Test_GrantShowsTheCodesOfTheTeamNameAsText", "codes"},
		{"Test_UnknownRoleIsLoggedWithItsCodes", "codes"},
	};
	for (int i = 0; i < sizeof(variants); i++) {
		if (StrEqual(test, variants[i][0])) {
			RouteTeam(variants[i][1]);
		}
	}
	if (StrEqual(test, "Test_NoGrantWhileTheAdminChecksWait")) {
		RunnerHttp.RouteFile(k_EHTTPMethodGET, API_URL ... "/team/" ... HOME_TEAM_ID, "fixtures/team/4242.json",
		                     k_EHTTPStatusCode200OK, DELAYED_TEAM_FRAMES);
	}
}

// The team and switches the test asks for by its name.
static void WriteTeamConfig(const char[] test) {
	char team[512];
	if (StrContains(test, "FunTeam") != -1) {
		strcopy(team, sizeof(team), "sm_etf2l_team_id 4343\n");
	} else if (StrEqual(test, "Test_ServerWithoutTeam")) {
		strcopy(team, sizeof(team), "sm_etf2l_team_id \"\"\n");
	} else if (StrEqual(test, "Test_InvalidTeamIdMeansNoTeam") || StrEqual(test, "Test_ReloadReadsTheTeamIdAgain")) {
		strcopy(team, sizeof(team), "sm_etf2l_team_id \"12ab\"\n");
	} else if (StrEqual(test, "Test_TeamUnknownToEtf2lIsNotLoaded")) {
		strcopy(team, sizeof(team), "sm_etf2l_team_id 9999\n");
	} else if (StrEqual(test, "Test_InvalidTeamIdIsLoggedWithItsCodes")) {
		strcopy(team, sizeof(team), "sm_etf2l_team_id \"{red}:star:\"\n");
	} else {
		strcopy(team, sizeof(team), "sm_etf2l_team_id " ... HOME_TEAM_ID ... "\n");
	}
	if (StrContains(test, "DisabledAdmins") != -1) {
		StrCat(team, sizeof(team), "sm_etf2l_team_admins_enable 0\n");
	} else if (StrEqual(test, "Test_GroupRightsAreMerged")) {
		StrCat(team, sizeof(team), "sm_etf2l_team_member_group \"" ... HELPERS_GROUP ... "\"\n");
	} else if (StrEqual(test, "Test_MissingGroupIsWarnedOncePerMap")) {
		StrCat(team, sizeof(team), "sm_etf2l_team_member_group \"Nope\"\n");
	} else if (StrEqual(test, "Test_MissingGroupIsLoggedWithItsCodes")) {
		StrCat(team, sizeof(team), "sm_etf2l_team_member_group \"{red}Nope:star:\"\n");
	} else if (StrEqual(test, "Test_RoleWithoutFlagsGrantsNothing")) {
		StrCat(team, sizeof(team), "sm_etf2l_team_member_flags \"\"\n");
	}
	WriteConfig("cfg/sourcemod/etf2l-team.cfg", team);
}

// Answers the home team's requests with a variant of its roster from now on
// (tests/fixtures/variants/), later by delayFrames.
RunnerHttpRoute RouteTeam(const char[] variantName, int delayFrames = 0) {
	char file[PLATFORM_MAX_PATH];
	FormatEx(file, sizeof(file), "fixtures/variants/%s.json", variantName);
	return RunnerHttp.RouteFile(k_EHTTPMethodGET, API_URL ... "/team/" ... HOME_TEAM_ID, file,
	                            k_EHTTPStatusCode200OK, delayFrames);
}

// The group of Test_GroupRightsAreMerged, made at every rebuild of the
// admin cache's groups, as admin_groups.cfg would be read.
public void OnRebuildAdminCache(AdminCachePart part) {
	if (part != AdminCache_Groups) {
		return;
	}
	GroupId group = CreateAdmGroup(HELPERS_GROUP);
	if (group == INVALID_GROUP_ID) {
		return;
	}
	group.SetFlag(Admin_Chat, true);
	group.ImmunityLevel = 60;
}

public Action OnClientPreAdminCheck(int client) {
	return g_IsAdminCheckDelayed ? Plugin_Handled : Plugin_Continue;
}

void WriteConfig(const char[] path, const char[] content) {
	CreateDirectory("cfg/sourcemod", 0o755);
	File file = OpenFile(path, "w");
	file.WriteString(content, false);
	delete file;
}

public void OnETF2LHomeTeamChanged() {
	g_ChangedCount++;
}

// text is found in menu, first before second.
void AssertInOrder(const char[] menu, const char[] first, const char[] second) {
	int firstAt = StrContains(menu, first);
	int secondAt = StrContains(menu, second);
	Assert.True(firstAt != -1, "\"%s\" is in the panel:\n%s", first, menu);
	Assert.True(secondAt != -1, "\"%s\" is in the panel:\n%s", second, menu);
	Assert.True(firstAt < secondAt, "\"%s\" comes before \"%s\":\n%s", first, second, menu);
}

// How often text is in the files of SourceMod's logs/ whose name starts
// with prefix.
int CountInLogs(const char[] prefix, const char[] text) {
	char folder[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, folder, sizeof(folder), "logs");
	DirectoryListing listing = OpenDirectory(folder);
	Assert.True(listing != null, "SourceMod's logs/ can be read");
	int count = 0;
	char name[PLATFORM_MAX_PATH];
	FileType type;
	while (listing.GetNext(name, sizeof(name), type)) {
		if (type != FileType_File || StrContains(name, prefix) != 0) {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		FormatEx(path, sizeof(path), "%s/%s", folder, name);
		File file = OpenFile(path, "r");
		char line[1024];
		while (file.ReadLine(line, sizeof(line))) {
			count += StrContains(line, text) != -1 ? 1 : 0;
		}
		delete file;
	}
	delete listing;
	return count;
}

// FindTeamAdmin finds the SteamID with the flags and the immunity, without
// a group.
void AssertTeamAdmin(const char[] steamId64, int expectedFlags, int expectedImmunity) {
	int flags, immunity;
	char group[32] = "unchanged";
	Assert.True(ETF2LHomeTeam.FindTeamAdmin(steamId64, flags, group, sizeof(group), immunity), "%s is found",
	            steamId64);
	Assert.Equal(flags, expectedFlags, "the flags of %s", steamId64);
	Assert.StrEqual(group, "", "no group for %s", steamId64);
	Assert.Equal(immunity, expectedImmunity, "the immunity of %s", steamId64);
}

#include "test_etf2l_team/home-team.inc"
#include "test_etf2l_team/rights.inc"
#include "test_etf2l_team/panels.inc"
