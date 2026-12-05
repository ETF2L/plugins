/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Grants: the admins the plugin gives the players online, by the team
 * admin decision (team-admin.inc). A reconcile brings a player's admin in
 * line with it at once: an explicit admin is left alone, a team admin gets
 * or keeps ours, anyone else loses ours. A player is told in chat when what
 * they hold changes, once the home team's roster has settled
 * (home-team.inc); until then changes take effect without being told. What
 * a player was told outlasts the reconnect of a map change.
 */

#if defined _etf2l_team_grants_included
#endinput
#endif
#define _etf2l_team_grants_included

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-team/roster>
#include <etf2l-team/rights>
#include <etf2l-team/team-admin>
#include <etf2l-team/home-team>

// A role's name in the player's language.
#define GRANTS_ROLE_LENGTH 64
// What "{highlight}" and "{default}" add around a text, so that cutting a
// long text never cuts them.
#define GRANTS_HIGHLIGHT_BYTES 20

// The role a client was last told they have rights for, so a reconcile
// only tells them about changes. ETF2LTeamRole_None means none.
static ETF2LTeamRole s_ToldRole[MAXPLAYERS + 1];
// The user id of the player s_ToldRole belongs to. A map change
// disconnects and reconnects every player, but the engine keeps their
// user id; a new player in the slot has a new one.
static int s_ToldUserId[MAXPLAYERS + 1];
// Whether SourceMod has run the client's admin checks on this connection.
// Until then an admin of ours would keep it from applying an explicit
// admin bound by name or IP, as it skips a player who holds one: while a
// plugin such as admin-sql-threaded delays the checks, for example.
static bool s_IsAdminChecked[MAXPLAYERS + 1];

// For a late load: the players in game whose Steam ID is authorized have
// had their admin checks.
stock void Grants_Init() {
	for (int client = 1; client <= MaxClients; client++) {
		s_IsAdminChecked[client] = IsClientInGame(client) && IsClientAuthorized(client);
	}
}

// For every connection: a player who reconnects at a map change keeps
// what they were told, a new player in the slot starts with nothing.
// Either waits for their admin checks.
stock void Grants_OnClientConnected(int client) {
	s_IsAdminChecked[client] = false;
	int userId = GetClientUserId(client);
	if (userId == s_ToldUserId[client]) {
		return;
	}
	s_ToldUserId[client] = userId;
	s_ToldRole[client] = ETF2LTeamRole_None;
}

// Takes back every admin the plugin gave, without telling anyone, for its
// unload: SourceMod keeps a plugin's temporary admins after it is gone, and
// a reload that grants nothing would never reconcile them.
stock void Grants_DropAll() {
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientConnected(client) && Rights_IsOwnAdmin(GetUserAdmin(client))) {
			SetUserAdmin(client, INVALID_ADMIN_ID);
		}
	}
}

// After SourceMod's admin checks have given the client their explicit
// admin, if any.
stock void Grants_OnClientAdminChecked(int client) {
	s_IsAdminChecked[client] = true;
	Grants_Reconcile(client);
}

// Every player in game whose admin checks have run.
stock void Grants_ReconcileAll() {
	for (int client = 1; client <= MaxClients; client++) {
		if (s_IsAdminChecked[client] && IsClientInGame(client)) {
			Grants_Reconcile(client);
		}
	}
}

// For a rebuild of the admin cache, which throws away every admin, ours
// included, and sets the explicit ones again after its forward: ours
// follow on the next frame.
stock void Grants_ReconcileAllNextFrame() {
	if (TeamAdmin_IsActive()) {
		RequestFrame(Grants_Frame_ReconcileAll);
	}
}

static void Grants_Frame_ReconcileAll() {
	Grants_ReconcileAll();
}

static void Grants_Reconcile(int client) {
	RosterMember member;
	TeamAdminStanding standing = TeamAdmin_ResolveClient(client, member);
	if (standing == TeamAdminStanding_Undecided) {
		return;
	}
	if (standing == TeamAdminStanding_HoldsExplicitAdmin) {
		s_ToldRole[client] = ETF2LTeamRole_None;
		return;
	}
	AdminId current = GetUserAdmin(client);
	if (standing == TeamAdminStanding_None) {
		Grants_Revoke(client, current);
		return;
	}
	bool isUnchanged = s_ToldRole[client] == member.role;
	if (current != INVALID_ADMIN_ID && isUnchanged) {
		return;
	}

	// The old admin holds the SteamID's identity until it is dropped, and the
	// new one could not be bound to it.
	if (current != INVALID_ADMIN_ID) {
		SetUserAdmin(client, INVALID_ADMIN_ID);
	}
	SetUserAdmin(client, Rights_CreateAdmin(member), true);
	if (!HomeTeam_IsRosterSettled()) {
		return;
	}
	if (!isUnchanged) {
		Grants_AnnounceGrant(client, member);
	}
	s_ToldRole[client] = member.role;
}

static void Grants_Revoke(int client, AdminId current) {
	if (current != INVALID_ADMIN_ID) {
		SetUserAdmin(client, INVALID_ADMIN_ID);
	}
	if (!HomeTeam_IsRosterSettled()) {
		return;
	}
	if (s_ToldRole[client] != ETF2LTeamRole_None) {
		ETF2L_PrintToChat(client, "{warning}%t", "Revoked");
	}
	s_ToldRole[client] = ETF2LTeamRole_None;
}

static void Grants_AnnounceGrant(int client, RosterMember member) {
	char rolePhrase[ROLE_PHRASE_LENGTH];
	Roster_GetRolePhrase(member.role, rolePhrase, sizeof(rolePhrase));
	char roleName[GRANTS_ROLE_LENGTH];
	FormatEx(roleName, sizeof(roleName), "%T", rolePhrase, client);
	char role[GRANTS_ROLE_LENGTH + GRANTS_HIGHLIGHT_BYTES];
	FormatEx(role, sizeof(role), "{highlight}%s{default}", roleName);
	HomeTeamDetails details;
	HomeTeam_GetDetails(details);
	char teamName[HOME_TEAM_TEXT_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(details.name, teamName, sizeof(teamName));
	char team[sizeof(teamName) + GRANTS_HIGHLIGHT_BYTES];
	FormatEx(team, sizeof(team), "{highlight}%s{default}", teamName);
	ETF2L_PrintToChat(client, "{success}%t", "Granted", role, team);
}
