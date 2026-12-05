/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The Team panel and its subpanels, on the ETF2L plugins' panels of
 * etf2l/panel.inc. The Team panel shows the home team's name, tag, type,
 * homepage, game server and IRC channel and leads to Members, Results,
 * Upcoming fixtures and Player history; it is for the team's Leaders,
 * Deputies, Members, Coaches and Buddies. Everyone else, Inactive members
 * too, gets the Members panel directly. The lists are read from what the
 * plugin fetched at the map's start; rows that only inform are disabled
 * items, so that the panels page them.
 */

#if defined _etf2l_team_panels_included
#endinput
#endif
#define _etf2l_team_panels_included

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-team/roster>
#include <etf2l-team/rights>
#include <etf2l-team/team-admin>
#include <etf2l-team/clients>
#include <etf2l-team/home-team>
#include <etf2l-team/matches>
#include <etf2l-team/transfers>
#include <etf2l-team/labels>

#define PANEL_TEAM "team"
#define PANEL_MEMBERS "members"
#define PANEL_MEMBER "member"
#define PANEL_RESULTS "results"
#define PANEL_FIXTURES "fixtures"
#define PANEL_HISTORY "history"
#define PANEL_LINE_LENGTH ETF2L_PANEL_TEXT_LENGTH

// What opening the panels for a client came to.
enum PanelsOutcome {
	PanelsOutcome_Shown = 0,
	PanelsOutcome_NoHomeTeam,
	// ETF2L knows no team with the configured id.
	PanelsOutcome_UnknownTeam,
	PanelsOutcome_NotLoaded,
	// SourceMod refused to show it, or the client is a bot.
	PanelsOutcome_NotShown
};

// A member in the Members panel: online with their client and their name in
// game, or offline (client 0) with their ETF2L name.
enum struct ListedMember {
	RosterMember member;
	int client;
	char shownName[MAX_NAME_LENGTH];
}

// The phrases of the rights levels, by their value.
static const char s_LevelPhrases[RightsLevel][] = {"Level none", "Level admin", "Level root"};

/**
 * Opens the Team panel for a Leader, Deputy, Member, Coach or Buddy of the
 * home team and the Members panel for anyone else, as a new stack of panels.
 */
stock PanelsOutcome Panels_Open(int client) {
	if (HomeTeam_Id() == 0) {
		return PanelsOutcome_NoHomeTeam;
	}
	if (HomeTeam_IsUnknownToEtf2l()) {
		return PanelsOutcome_UnknownTeam;
	}
	if (!HomeTeam_IsLoaded()) {
		return PanelsOutcome_NotLoaded;
	}
	bool isShown = Panels_MaySeeTeam(client) ? Panels_ShowTeam(client) : Panels_ShowMembers(client);
	return isShown ? PanelsOutcome_Shown : PanelsOutcome_NotShown;
}

// Whether the client is on the home team's roster in any role but Inactive.
stock bool Panels_MaySeeTeam(int client) {
	char steamId64[STEAMID64_LENGTH];
	return Clients_GetSteamId64(client, steamId64, sizeof(steamId64))
		&& Roster_RoleOf(steamId64) >= ETF2LTeamRole_Buddy;
}

// --------------------------------------------------------------- the team

static bool Panels_ShowTeam(int client) {
	HomeTeamDetails details;
	HomeTeam_GetDetails(details);
	ETF2LPanel panel = new ETF2LPanel(PANEL_TEAM, Panels_OnTeamSelect);
	char title[PANEL_LINE_LENGTH];
	Panels_FormatTeamTitle(details, title, sizeof(title));
	panel.SetTitle("%s", title);
	if (details.homepage[0] != '\0') {
		panel.AddText("%s", details.homepage);
	}
	char contact[PANEL_LINE_LENGTH];
	Panels_FormatContact(details, contact, sizeof(contact));
	if (contact[0] != '\0') {
		panel.AddText("%s", contact);
	}

	char label[PANEL_LINE_LENGTH];
	FormatEx(label, sizeof(label), "%T", "Team members", client);
	panel.AddItem(PANEL_MEMBERS, label);
	FormatEx(label, sizeof(label), "%T", "Team results", client);
	panel.AddItem(PANEL_RESULTS, label);
	FormatEx(label, sizeof(label), "%T", "Team fixtures", client);
	panel.AddItem(PANEL_FIXTURES, label);
	FormatEx(label, sizeof(label), "%T", "Team history", client);
	panel.AddItem(PANEL_HISTORY, label);
	return panel.Show(client, ETF2LPanelPlace_Root);
}

// "Name [TAG] - 6v6", leaving out what is not known.
static void Panels_FormatTeamTitle(HomeTeamDetails details, char[] title, int maxlength) {
	strcopy(title, maxlength, details.name);
	if (details.tag[0] != '\0') {
		Format(title, maxlength, "%s [%s]", title, details.tag);
	}
	char type[HOME_TEAM_TYPE_LENGTH];
	HomeTeam_GetTypeLabel(type, sizeof(type));
	if (type[0] != '\0') {
		Format(title, maxlength, "%s - %s", title, type);
	}
}

// "server - #channel @ network", leaving out what the team has not set.
static void Panels_FormatContact(HomeTeamDetails details, char[] contact, int maxlength) {
	char irc[PANEL_LINE_LENGTH];
	if (details.ircChannel[0] != '\0') {
		strcopy(irc, sizeof(irc), details.ircChannel);
		if (details.ircNetwork[0] != '\0') {
			Format(irc, sizeof(irc), "%s @ %s", irc, details.ircNetwork);
		}
	}
	bool hasBoth = details.server[0] != '\0' && irc[0] != '\0';
	FormatEx(contact, maxlength, "%s%s%s", details.server, hasBoth ? " - " : "", irc);
}

static void Panels_OnTeamSelect(int client, const char[] panelId, const char[] itemId) {
	if (StrEqual(itemId, PANEL_MEMBERS)) {
		Panels_ShowMembers(client);
	} else if (StrEqual(itemId, PANEL_RESULTS)) {
		Panels_ShowResults(client);
	} else if (StrEqual(itemId, PANEL_FIXTURES)) {
		Panels_ShowFixtures(client);
	} else if (StrEqual(itemId, PANEL_HISTORY)) {
		Panels_ShowHistory(client);
	}
}

// ------------------------------------------------------------ the members

// The members online first, each part by role and then by the name shown;
// an online member is an item that leads to their details.
static bool Panels_ShowMembers(int client) {
	return Panels_BuildMembers(client).Show(client);
}

static ETF2LPanel Panels_BuildMembers(int client) {
	ArrayList members = Panels_ListMembers();
	int online = 0;
	for (int i = 0; i < members.Length; i++) {
		online += members.Get(i, ListedMember::client) != 0 ? 1 : 0;
	}

	ETF2LPanel panel = new ETF2LPanel(PANEL_MEMBERS, Panels_OnMemberSelect);
	char team[HOME_TEAM_TEXT_LENGTH];
	Panels_GetTeamShortName(team, sizeof(team));
	panel.SetTitle("%T", "Members title", client, team, online, members.Length);
	if (members.Length == 0) {
		panel.AddText("%T", "No members", client);
	}
	for (int i = 0; i < members.Length; i++) {
		ListedMember listed;
		members.GetArray(i, listed);
		char line[PANEL_LINE_LENGTH];
		Panels_FormatMemberLine(client, listed, line, sizeof(line));
		panel.AddItem(listed.member.steamId64, line, listed.client == 0);
	}
	delete members;
	return panel;
}

// Every member of the roster with their client, sorted for the panel.
static ArrayList Panels_ListMembers() {
	ArrayList members = new ArrayList(sizeof(ListedMember));
	for (int i = 0; i < Roster_MemberCount(); i++) {
		ListedMember listed;
		Roster_GetMember(i, listed.member);
		listed.client = Clients_FindBySteamId64(listed.member.steamId64);
		if (listed.client != 0) {
			GetClientName(listed.client, listed.shownName, sizeof(listed.shownName));
		} else {
			strcopy(listed.shownName, sizeof(listed.shownName), listed.member.name);
		}
		members.PushArray(listed);
	}
	members.SortCustom(Panels_CompareMembers);
	return members;
}

static int Panels_CompareMembers(int index1, int index2, Handle array, Handle hndl) {
	ArrayList members = view_as<ArrayList>(array);
	ListedMember first;
	members.GetArray(index1, first);
	ListedMember second;
	members.GetArray(index2, second);
	bool isFirstOnline = first.client != 0;
	if (isFirstOnline != (second.client != 0)) {
		return isFirstOnline ? -1 : 1;
	}
	if (first.member.role != second.member.role) {
		return first.member.role > second.member.role ? -1 : 1;
	}
	return strcmp(first.shownName, second.shownName, false);
}

// "name - Leader - root".
static void Panels_FormatMemberLine(int viewer, ListedMember listed, char[] line, int maxlength) {
	char rolePhrase[ROLE_PHRASE_LENGTH];
	Roster_GetRolePhrase(listed.member.role, rolePhrase, sizeof(rolePhrase));
	FormatEx(line, maxlength, "%s - %T - %T", listed.shownName, rolePhrase, viewer,
	         s_LevelPhrases[TeamAdmin_LevelOf(listed.member.role)], viewer);
}

// The tag, or the name of a team without one.
static void Panels_GetTeamShortName(char[] team, int maxlength) {
	HomeTeamDetails details;
	HomeTeam_GetDetails(details);
	strcopy(team, maxlength, details.tag[0] != '\0' ? details.tag : details.name);
}

static void Panels_OnMemberSelect(int client, const char[] panelId, const char[] steamId64) {
	Panels_ShowMember(client, steamId64);
}

// One member's details; for a member who left the roster since, the client
// gets the Members panel as it is now in its place.
static void Panels_ShowMember(int client, const char[] steamId64) {
	RosterMember member;
	if (!Roster_Find(steamId64, member)) {
		Panels_BuildMembers(client).Redraw(client);
		return;
	}
	ETF2LPanel panel = new ETF2LPanel(PANEL_MEMBER);
	panel.SetTitle("%s", member.name);
	char rolePhrase[ROLE_PHRASE_LENGTH];
	Roster_GetRolePhrase(member.role, rolePhrase, sizeof(rolePhrase));
	char role[PANEL_LINE_LENGTH];
	FormatEx(role, sizeof(role), "%T", rolePhrase, client);
	panel.AddText("%T", "Member role", client, role);
	char level[PANEL_LINE_LENGTH];
	FormatEx(level, sizeof(level), "%T", s_LevelPhrases[TeamAdmin_LevelOf(member.role)], client);
	panel.AddText("%T", "Member rights", client, level);
	int memberClient = Clients_FindBySteamId64(steamId64);
	if (memberClient != 0) {
		panel.AddText("%T", "Member in game", client, memberClient);
	} else {
		panel.AddText("%T", "Member offline", client);
	}
	panel.AddText("%T", "Member SteamID", client, steamId64);
	panel.Show(client);
}

// ------------------------------------------------------------- the lists

// "24.11. S53 Div2 vs Full Tilt 3:1"
static void Panels_ShowResults(int client) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_RESULTS, Panels_OnInformingSelect);
	panel.SetTitle("%T", "Results title", client);
	int count = Matches_ResultCount();
	if (count == 0) {
		panel.AddText("%T", "No results", client);
	}
	for (int i = 0; i < count; i++) {
		MatchEntry entry;
		Matches_GetResult(i, entry);
		char date[LABEL_DATE_LENGTH];
		Labels_Date(entry.time, date, sizeof(date));
		char opponent[MATCH_OPPONENT_LENGTH];
		Panels_GetOpponent(client, entry, opponent, sizeof(opponent));
		char line[PANEL_LINE_LENGTH];
		FormatEx(line, sizeof(line), "%T", "Result line", client, date, entry.competition, opponent, entry.ownScore,
		         entry.opponentScore);
		Panels_AddInformingRow(panel, i, line);
	}
	panel.Show(client);
}

// The next match with its date and maps, then every later one as
// "08.12. vs Some Team".
static void Panels_ShowFixtures(int client) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_FIXTURES, Panels_OnInformingSelect);
	panel.SetTitle("%T", "Fixtures title", client);
	int count = Matches_FixtureCount();
	if (count == 0) {
		panel.AddText("%T", "No fixtures", client);
		panel.Show(client);
		return;
	}

	MatchEntry next;
	Matches_GetFixture(0, next);
	char opponent[MATCH_OPPONENT_LENGTH];
	Panels_GetOpponent(client, next, opponent, sizeof(opponent));
	panel.AddText("%T", "Next match", client, opponent);
	char when[LABEL_DATE_LENGTH];
	Panels_FormatSchedule(client, next.time, when, sizeof(when), true);
	panel.AddText("%s", when);
	if (next.maps[0] != '\0') {
		panel.AddText("%T", "Next match maps", client, next.maps);
	}
	for (int i = 1; i < count; i++) {
		MatchEntry entry;
		Matches_GetFixture(i, entry);
		Panels_FormatSchedule(client, entry.time, when, sizeof(when), false);
		Panels_GetOpponent(client, entry, opponent, sizeof(opponent));
		char line[PANEL_LINE_LENGTH];
		FormatEx(line, sizeof(line), "%T", "Fixture line", client, when, opponent);
		Panels_AddInformingRow(panel, i, line);
	}
	panel.Show(client);
}

// "24.11. dave joined"
static void Panels_ShowHistory(int client) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_HISTORY, Panels_OnInformingSelect);
	panel.SetTitle("%T", "History title", client);
	int count = Transfers_Count();
	if (count == 0) {
		panel.AddText("%T", "No transfers", client);
	}
	for (int i = 0; i < count; i++) {
		TransferEntry entry;
		Transfers_Get(i, entry);
		char date[LABEL_DATE_LENGTH];
		Labels_Date(entry.time, date, sizeof(date));
		char line[PANEL_LINE_LENGTH];
		FormatEx(line, sizeof(line), "%T", entry.joined ? "Transfer joined" : "Transfer left", client, date,
		         entry.player);
		Panels_AddInformingRow(panel, i, line);
	}
	panel.Show(client);
}

// A row that only informs: a disabled item, so that the panel pages it.
static void Panels_AddInformingRow(ETF2LPanel panel, int index, const char[] line) {
	char id[16];
	IntToString(index, id, sizeof(id));
	panel.AddItem(id, line, true);
}

// Disabled items are never selected; the panel needs a callback all the same.
static void Panels_OnInformingSelect(int client, const char[] panelId, const char[] itemId) {
}

static void Panels_GetOpponent(int client, MatchEntry entry, char[] opponent, int maxlength) {
	if (entry.opponent[0] != '\0') {
		strcopy(opponent, maxlength, entry.opponent);
		return;
	}
	FormatEx(opponent, maxlength, "%T", "Opponent undecided", client);
}

// The match's date, with its weekday and time when detailed; a phrase for a
// match that is not scheduled.
static void Panels_FormatSchedule(int client, int time, char[] when, int maxlength, bool isDetailed) {
	if (time == 0) {
		FormatEx(when, maxlength, "%T", "Not scheduled", client);
	} else if (isDetailed) {
		Labels_DateTime(time, when, maxlength);
	} else {
		Labels_Date(time, when, maxlength);
	}
}
