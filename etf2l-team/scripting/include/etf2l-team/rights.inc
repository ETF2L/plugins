/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Role rights: what each role grants, read once from the role cvars
 * (sm_etf2l_team_<role>_flags, _group and _immunity), which this module
 * creates and puts under the cvar lock, and the temporary admins the plugin
 * gives team members. Such an admin is named "etf2l-team:<steamid64>",
 * which tells it apart from the admins of admins.cfg, admins_simple.ini,
 * SQL or other plugins that win over it, and is bound to the member's
 * SteamID.
 * Rights_Effective tells what it would have without creating it, for the
 * team admin decision (team-admin.inc).
 */

#if defined _etf2l_team_rights_included
#endinput
#endif
#define _etf2l_team_rights_included

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-team/roster>
#include <etf2l-common/cvarlock>

#define RIGHTS_ADMIN_PREFIX "etf2l-team:"
#define RIGHTS_GROUP_LENGTH 64

enum struct RoleRights {
	int flags;
	int immunity;
	char group[RIGHTS_GROUP_LENGTH];
}

static ConVar s_CvarFlags[ETF2LTeamRole];
static ConVar s_CvarGroup[ETF2LTeamRole];
static ConVar s_CvarImmunity[ETF2LTeamRole];
static RoleRights s_Rights[ETF2LTeamRole];
static bool s_MissingGroupLogged[ETF2LTeamRole];

/**
 * Creates the cvars of every role that can grant rights, under the lock.
 */
void Rights_Init() {
	CreateConVars(ETF2LTeamRole_Leader, "leader", "z", "99");
	CreateConVars(ETF2LTeamRole_Deputy, "deputy", "z", "50");
	CreateConVars(ETF2LTeamRole_Member, "member", "n", "10");
	CreateConVars(ETF2LTeamRole_Coach, "coach", "n", "10");
	CreateConVars(ETF2LTeamRole_Buddy, "buddy", "n", "10");
}

static void CreateConVars(ETF2LTeamRole role, const char[] roleName, const char[] defaultFlags,
                          const char[] defaultImmunity) {
	char name[64];
	FormatEx(name, sizeof(name), "sm_etf2l_team_%s_flags", roleName);
	char description[160];
	FormatEx(description, sizeof(description), "Admin flags a team %s gets; locked after server start", roleName);
	s_CvarFlags[role] = CreateConVar(name, defaultFlags, description, FCVAR_PROTECTED);
	CvarLock_Guard(s_CvarFlags[role]);

	FormatEx(name, sizeof(name), "sm_etf2l_team_%s_group", roleName);
	FormatEx(description, sizeof(description),
	         "Admin group from admin_groups.cfg a team %s inherits, empty for none; locked after server start",
	         roleName);
	s_CvarGroup[role] = CreateConVar(name, "", description, FCVAR_PROTECTED);
	CvarLock_Guard(s_CvarGroup[role]);

	FormatEx(name, sizeof(name), "sm_etf2l_team_%s_immunity", roleName);
	FormatEx(description, sizeof(description), "Immunity level of a team %s; locked after server start", roleName);
	s_CvarImmunity[role] = CreateConVar(name, defaultImmunity, description, FCVAR_PROTECTED, true, 0.0, true, 99.0);
	CvarLock_Guard(s_CvarImmunity[role]);
}

/**
 * Reads what each role grants from its locked cvars. Inactive and
 * ETF2LTeamRole_None grant nothing.
 */
void Rights_Load() {
	for (ETF2LTeamRole role = ETF2LTeamRole_Buddy; role <= ETF2LTeamRole_Leader; role++) {
		char flags[32];
		s_CvarFlags[role].GetString(flags, sizeof(flags));
		s_Rights[role].flags = ReadFlagString(flags);
		s_Rights[role].immunity = s_CvarImmunity[role].IntValue;
		s_CvarGroup[role].GetString(s_Rights[role].group, RIGHTS_GROUP_LENGTH);
		TrimString(s_Rights[role].group);
	}
}

/**
 * Whether the role gives any admin rights at all: flags or a group.
 */
bool Rights_Grants(ETF2LTeamRole role) {
	return role != ETF2LTeamRole_None && (s_Rights[role].flags != 0 || s_Rights[role].group[0] != '\0');
}

/**
 * Lets the next missing group be logged again, once per role.
 */
void Rights_ResetGroupWarnings() {
	for (ETF2LTeamRole role = ETF2LTeamRole_None; role <= ETF2LTeamRole_Leader; role++) {
		s_MissingGroupLogged[role] = false;
	}
}

/**
 * An admin of admins.cfg, admins_simple.ini, SQL or another plugin: any
 * admin not ours.
 */
bool Rights_IsExplicitAdmin(AdminId admin) {
	return admin != INVALID_ADMIN_ID && !Rights_IsOwnAdmin(admin);
}

/**
 * An admin this plugin created for a member of the home team.
 */
bool Rights_IsOwnAdmin(AdminId admin) {
	if (admin == INVALID_ADMIN_ID) {
		return false;
	}
	char name[64];
	admin.GetUsername(name, sizeof(name));
	return StrContains(name, RIGHTS_ADMIN_PREFIX) == 0;
}

/**
 * A new admin with the member's role rights, for SetUserAdmin as temporary.
 * A group that does not exist is logged and left out; flags and immunity
 * still apply.
 */
AdminId Rights_CreateAdmin(RosterMember member) {
	char name[64];
	FormatEx(name, sizeof(name), "%s%s", RIGHTS_ADMIN_PREFIX, member.steamId64);
	AdminId admin = CreateAdmin(name);
	// Bound to the SteamID so FindAdminByIdentity finds it, as other plugins
	// look admins up; SourceMod drops the binding with the temporary admin.
	// The identity must be free: the member's previous admin dropped first.
	if (!admin.BindIdentity(AUTHMETHOD_STEAM, member.steamId64)) {
		char steamId64[STEAMID64_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(member.steamId64, steamId64, sizeof(steamId64));
		ETF2L_LogError("Could not bind the team admin of %s to their SteamID; FindAdminByIdentity does not find it",
		               steamId64);
	}
	admin.SetBitFlags(s_Rights[member.role].flags, true);
	admin.ImmunityLevel = s_Rights[member.role].immunity;
	InheritGroup(admin, member.role);
	return admin;
}

static void InheritGroup(AdminId admin, ETF2LTeamRole role) {
	if (s_Rights[role].group[0] == '\0') {
		return;
	}
	GroupId group = FindAdmGroup(s_Rights[role].group);
	if (group != INVALID_GROUP_ID) {
		admin.InheritGroup(group);
		return;
	}
	if (!s_MissingGroupLogged[role]) {
		s_MissingGroupLogged[role] = true;
		char groupName[RIGHTS_GROUP_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(s_Rights[role].group, groupName, sizeof(groupName));
		ETF2L_LogWarning("Admin group \"%s\" does not exist; granting its role's flags and immunity only", groupName);
	}
}

/**
 * The rights the role's admin would have, without creating it: the role's
 * flags and immunity merged with its group's, and the group's name (empty
 * when the role has none or it does not exist).
 */
void Rights_Effective(ETF2LTeamRole role, int &flags, char[] group, int maxlength, int &immunity) {
	flags = s_Rights[role].flags;
	immunity = s_Rights[role].immunity;
	group[0] = '\0';
	GroupId groupId = s_Rights[role].group[0] == '\0' ? INVALID_GROUP_ID : FindAdmGroup(s_Rights[role].group);
	if (groupId == INVALID_GROUP_ID) {
		return;
	}
	flags |= groupId.GetFlags();
	if (groupId.ImmunityLevel > immunity) {
		immunity = groupId.ImmunityLevel;
	}
	strcopy(group, maxlength, s_Rights[role].group);
}

// How much a role's rights amount to, in a word: root with the root flag,
// admin with any other flag, none without flags.
enum RightsLevel {
	RightsLevel_None = 0,
	RightsLevel_Admin,
	RightsLevel_Root
}

/**
 * How much the role's effective rights amount to.
 */
RightsLevel Rights_Level(ETF2LTeamRole role) {
	int flags, immunity;
	char group[RIGHTS_GROUP_LENGTH];
	Rights_Effective(role, flags, group, sizeof(group), immunity);
	if (flags & ADMFLAG_ROOT) {
		return RightsLevel_Root;
	}
	return flags != 0 ? RightsLevel_Admin : RightsLevel_None;
}
