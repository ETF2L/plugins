/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The team admin decision: whether a SteamID64 or a player is a team admin
 * and with which rights. Granting and the natives both ask here and nowhere
 * else. A SteamID64 is an explicit admin when SourceMod's cache binds an
 * admin to it, whether or not its player gave the password, or when the
 * player online with it holds any admin this plugin did not create, such as
 * one bound by name or IP or one another plugin gave them. SQL admins are in
 * the cache only while their player is connected. The decision is active
 * while sm_etf2l_team_admins_enable, which this module creates and puts
 * under the cvar lock, is on and the server has a home team.
 */

#if defined _etf2l_team_team_admin_included
#endinput
#endif
#define _etf2l_team_team_admin_included

#include <etf2l-team/roster>
#include <etf2l-team/rights>
#include <etf2l-common/clientinfo>
#include <etf2l-team/home-team>
#include <etf2l-common/cvarlock>

// What a player online is to the team admin decision.
enum TeamAdminStanding {
	// Not decided: the plugin is inactive, or a bot or not yet authorized.
	TeamAdminStanding_Undecided = 0,
	// Holds an explicit admin, which the plugin leaves alone.
	TeamAdminStanding_HoldsExplicitAdmin,
	// No team admin: no SteamID, not on the roster, a role that grants
	// nothing or an explicit admin bound to the SteamID they do not hold.
	TeamAdminStanding_None,
	TeamAdminStanding_TeamAdmin
}

static ConVar s_CvarEnabled;
static bool s_IsEnabled;

/**
 * Creates sm_etf2l_team_admins_enable under the lock.
 */
void TeamAdmin_Init() {
	s_CvarEnabled = CreateConVar("sm_etf2l_team_admins_enable", "1",
	                             "Give the members of the team admin rights by their role; locked after server start",
	                             _, true, 0.0, true, 1.0);
	CvarLock_Guard(s_CvarEnabled);
}

/**
 * Reads the locked sm_etf2l_team_admins_enable.
 */
void TeamAdmin_Load() {
	s_IsEnabled = s_CvarEnabled.BoolValue;
}

/**
 * Whether the plugin grants anything: enabled, with a home team.
 */
bool TeamAdmin_IsActive() {
	return s_IsEnabled && HomeTeam_Id() != 0;
}

/**
 * The level of the rights the role grants on this server, none while the
 * plugin grants nothing.
 */
RightsLevel TeamAdmin_LevelOf(ETF2LTeamRole role) {
	return TeamAdmin_IsActive() ? Rights_Level(role) : RightsLevel_None;
}

/**
 * The member the SteamID64 is a team admin as.
 */
static bool TeamAdmin_Find(const char[] steamId64, RosterMember member) {
	return TeamAdmin_IsActive() && Roster_Find(steamId64, member) && Rights_Grants(member.role)
		&& !IsExplicitAdmin(steamId64);
}

/**
 * The effective rights of the SteamID64 as a team admin, what the plugin
 * gives or would give that player in game.
 */
bool TeamAdmin_FindRights(const char[] steamId64, int &flags, char[] group, int maxlength, int &immunity) {
	RosterMember member;
	if (!TeamAdmin_Find(steamId64, member)) {
		return false;
	}
	Rights_Effective(member.role, flags, group, maxlength, immunity);
	return true;
}

/**
 * What the player is to the decision; member is filled for a team admin.
 */
TeamAdminStanding TeamAdmin_ResolveClient(int client, RosterMember member) {
	if (!TeamAdmin_IsActive() || IsFakeClient(client) || !IsClientAuthorized(client)) {
		return TeamAdminStanding_Undecided;
	}
	if (Rights_IsExplicitAdmin(GetUserAdmin(client))) {
		return TeamAdminStanding_HoldsExplicitAdmin;
	}
	char steamId64[STEAMID64_LENGTH];
	if (!ClientInfo_GetSteamId64(client, steamId64, sizeof(steamId64)) || !TeamAdmin_Find(steamId64, member)) {
		return TeamAdminStanding_None;
	}
	return TeamAdminStanding_TeamAdmin;
}

/**
 * Every member whose role grants rights, explicit admins included, as an
 * ArrayList of RosterMember owned by the caller; empty while the plugin is
 * inactive. ETF2LHomeTeam.ListTeamAdmins documents this list.
 */
ArrayList TeamAdmin_ListGrantingMembers() {
	ArrayList granting = new ArrayList(sizeof(RosterMember));
	int members = TeamAdmin_IsActive() ? Roster_MemberCount() : 0;
	for (int i = 0; i < members; i++) {
		RosterMember member;
		Roster_GetMember(i, member);
		if (Rights_Grants(member.role)) {
			granting.PushArray(member);
		}
	}
	return granting;
}

static bool IsExplicitAdmin(const char[] steamId64) {
	if (Rights_IsExplicitAdmin(FindAdminByIdentity(AUTHMETHOD_STEAM, steamId64))) {
		return true;
	}
	int client = ClientInfo_FindBySteamId64(steamId64);
	return client != 0 && Rights_IsExplicitAdmin(GetUserAdmin(client));
}
