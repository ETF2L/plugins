/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The API of etf2l-team.inc: the library, the natives of ETF2LHomeTeam and
 * the forward OnETF2LHomeTeamChanged.
 */

#if defined _etf2l_team_api_included
#endinput
#endif
#define _etf2l_team_api_included

#include <etf2l-team/roster>
#include <etf2l-team/rights>
#include <etf2l-team/team-admin>
#include <etf2l-team/home-team>

static GlobalForward s_OnChanged;

/**
 * Registers the library, the natives and the forward.
 */
void Api_Init() {
	CreateNative("ETF2LHomeTeam.IsLoaded", Native_IsLoaded);
	CreateNative("ETF2LHomeTeam.GetId", Native_GetId);
	CreateNative("ETF2LHomeTeam.GetName", Native_GetName);
	CreateNative("ETF2LHomeTeam.GetTag", Native_GetTag);
	CreateNative("ETF2LHomeTeam.GetType", Native_GetType);
	CreateNative("ETF2LHomeTeam.GetRole", Native_GetRole);
	CreateNative("ETF2LHomeTeam.FindTeamAdmin", Native_FindTeamAdmin);
	CreateNative("ETF2LHomeTeam.ListTeamAdmins", Native_ListTeamAdmins);
	s_OnChanged = new GlobalForward("OnETF2LHomeTeamChanged", ET_Ignore);
	RegPluginLibrary("etf2l-team");
}

/**
 * Calls OnETF2LHomeTeamChanged.
 */
void Api_NotifyChanged() {
	Call_StartForward(s_OnChanged);
	Call_Finish();
}

static any Native_IsLoaded(Handle plugin, int numParams) {
	return HomeTeam_IsLoaded();
}

static any Native_GetId(Handle plugin, int numParams) {
	return HomeTeam_Id();
}

static any Native_GetName(Handle plugin, int numParams) {
	HomeTeamDetails details;
	HomeTeam_GetDetails(details);
	return ReturnNativeText(details.name, HomeTeam_IsLoaded());
}

static any Native_GetTag(Handle plugin, int numParams) {
	HomeTeamDetails details;
	HomeTeam_GetDetails(details);
	return ReturnNativeText(details.tag, details.tag[0] != '\0');
}

// Writes text into the buffer of parameters 1 and 2 and answers isKnown.
static bool ReturnNativeText(const char[] text, bool isKnown) {
	int maxlength = GetNativeCell(2);
	if (maxlength < 1) {
		ThrowNativeError(SP_ERROR_PARAM, "Buffer size %d is too small", maxlength);
	}
	SetNativeString(1, text, maxlength);
	return isKnown;
}

static any Native_GetType(Handle plugin, int numParams) {
	return HomeTeam_Type();
}

static any Native_GetRole(Handle plugin, int numParams) {
	char steamId64[STEAMID64_LENGTH];
	GetNativeString(1, steamId64, sizeof(steamId64));
	return Roster_RoleOf(steamId64);
}

// The rights the plugin gives, or would give, the SteamID in game. An
// explicit admin gets none, as in game.
static any Native_FindTeamAdmin(Handle plugin, int numParams) {
	int groupLength = GetNativeCell(4);
	if (groupLength < 1) {
		return ThrowNativeError(SP_ERROR_PARAM, "Group buffer size %d is too small", groupLength);
	}
	char steamId64[STEAMID64_LENGTH];
	GetNativeString(1, steamId64, sizeof(steamId64));
	int flags, immunity;
	char group[RIGHTS_GROUP_LENGTH];
	if (!TeamAdmin_FindRights(steamId64, flags, group, sizeof(group), immunity)) {
		return false;
	}
	SetNativeCellRef(2, flags);
	SetNativeString(3, group, groupLength);
	SetNativeCellRef(5, immunity);
	return true;
}

// SteamID64 -> ETF2L name of every member whose role grants rights, owned
// by the calling plugin; empty while the plugin grants nothing.
static any Native_ListTeamAdmins(Handle plugin, int numParams) {
	ArrayList granting = TeamAdmin_ListGrantingMembers();
	StringMap admins = new StringMap();
	for (int i = 0; i < granting.Length; i++) {
		RosterMember member;
		granting.GetArray(i, member);
		admins.SetString(member.steamId64, member.name);
	}
	delete granting;
	StringMap owned = view_as<StringMap>(CloneHandle(admins, plugin));
	delete admins;
	return owned;
}
