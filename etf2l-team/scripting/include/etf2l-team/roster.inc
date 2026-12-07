/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The roster: the members of the home team with their role, copied out of
 * the team the etf2l-api plugin answers with. Leader, Deputy, Member, Coach,
 * Buddy and Inactive are kept; roles ETF2L may add later are logged once and
 * dropped while reading, like players without a SteamID64.
 */

#if defined _etf2l_team_roster_included
#endinput
#endif
#define _etf2l_team_roster_included

#include <etf2l-api>
#include <etf2l-team>

#define STEAMID64_LENGTH ETF2L_STEAMID_LENGTH
#define ROSTER_NAME_LENGTH 64
#define ROLE_PHRASE_LENGTH 16
// A role as ETF2L names it.
#define ROSTER_ROLE_LENGTH 32

enum struct RosterMember {
	char steamId64[STEAMID64_LENGTH];
	char name[ROSTER_NAME_LENGTH];
	ETF2LTeamRole role;
}

// The members in the order of the API, and their index by SteamID64.
static ArrayList s_Members;
static StringMap s_Index;

/**
 * Before the natives can be called: other plugins may ask for a role in
 * their OnPluginStart, which can run before this plugin's.
 */
void Roster_Init() {
	s_Members = new ArrayList(sizeof(RosterMember));
	s_Index = new StringMap();
}

/**
 * Replaces the members with the roster of a team the etf2l-api plugin
 * answered with.
 */
void Roster_Replace(ETF2LTeam team) {
	Roster_Clear();
	int count = team.MemberCount;
	for (int i = 0; i < count; i++) {
		RosterMember member;
		if (ReadMember(team.GetMember(i), member) && !s_Index.ContainsKey(member.steamId64)) {
			s_Index.SetValue(member.steamId64, s_Members.PushArray(member));
		}
	}
}

/**
 * Forgets the members.
 */
void Roster_Clear() {
	s_Members.Clear();
	s_Index.Clear();
}

/**
 * The member with the SteamID64; false for none.
 */
bool Roster_Find(const char[] steamId64, RosterMember member) {
	int index;
	if (!s_Index.GetValue(steamId64, index)) {
		return false;
	}
	s_Members.GetArray(index, member);
	return true;
}

/**
 * The role of the SteamID64, ETF2LTeamRole_None when it is not on the
 * roster.
 */
ETF2LTeamRole Roster_RoleOf(const char[] steamId64) {
	RosterMember member;
	return Roster_Find(steamId64, member) ? member.role : ETF2LTeamRole_None;
}

/**
 * The number of members.
 */
int Roster_MemberCount() {
	return s_Members.Length;
}

/**
 * The member at the index, from 0 to Roster_MemberCount() - 1.
 */
void Roster_GetMember(int index, RosterMember member) {
	s_Members.GetArray(index, member);
}

/**
 * The phrase of the role's name, empty for ETF2LTeamRole_None.
 */
void Roster_GetRolePhrase(ETF2LTeamRole role, char[] phrase, int maxlength) {
	static const char phrases[ETF2LTeamRole][] = {
		"", "Role Inactive", "Role Buddy", "Role Coach", "Role Member", "Role Deputy", "Role Leader"
	};
	strcopy(phrase, maxlength, phrases[role]);
}

// Fills member from one player of a team's roster; false for a role this
// plugin does not know or a player without a SteamID64.
static bool ReadMember(ETF2LTeamMember player, RosterMember member) {
	member.role = ReadRole(player);
	if (member.role == ETF2LTeamRole_None) {
		return false;
	}
	player.GetName(member.name, sizeof(member.name));
	return player.GetSteamId64(member.steamId64, sizeof(member.steamId64)) && member.steamId64[0] != '\0';
}

static ETF2LTeamRole ReadRole(ETF2LTeamMember player) {
	switch (player.Role) {
		case ETF2LRole_Leader: {
			return ETF2LTeamRole_Leader;
		}
		case ETF2LRole_Deputy: {
			return ETF2LTeamRole_Deputy;
		}
		case ETF2LRole_Member: {
			return ETF2LTeamRole_Member;
		}
		case ETF2LRole_Coach: {
			return ETF2LTeamRole_Coach;
		}
		case ETF2LRole_Buddy: {
			return ETF2LTeamRole_Buddy;
		}
		case ETF2LRole_Inactive: {
			return ETF2LTeamRole_Inactive;
		}
	}
	char role[ROSTER_ROLE_LENGTH];
	player.GetRole(role, sizeof(role));
	LogUnknownRole(role);
	return ETF2LTeamRole_None;
}

static void LogUnknownRole(const char[] role) {
	static StringMap s_Logged;
	if (s_Logged == null) {
		s_Logged = new StringMap();
	}
	if (s_Logged.SetValue(role, true, false)) {
		char escapedRole[ROSTER_ROLE_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(role, escapedRole, sizeof(escapedRole));
		ETF2L_LogWarning("ETF2L team role \"%s\" is unknown; its members are left out of the roster", escapedRole);
	}
}
