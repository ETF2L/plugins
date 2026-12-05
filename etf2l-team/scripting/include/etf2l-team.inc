/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Team API for other plugins: the home team, the one ETF2L team the
 * server is for, with its type, its members' roles and the rights its team
 * admins hold, whether they are on the server or not. Everything is read
 * from the etf2l-team plugin (library "etf2l-team") through the static
 * methods of ETF2LHomeTeam.
 */

#if defined _etf2l_team_included
#endinput
#endif
#define _etf2l_team_included

// The kind of team, as the type of the team's newest competition names it.
enum ETF2LTeamType {
	// No home team, no answer of the API yet, or a team without
	// competitions.
	ETF2LTeamType_Unknown = 0,
	// "6v6", "6v6 Fun Team", ...
	ETF2LTeamType_6v6,
	// "Highlander", "Highlander Fun Team", ...: 9v9.
	ETF2LTeamType_Highlander,
	// Every other type, such as "2v2" or "1v1".
	ETF2LTeamType_Other
};

// A player's standing in the home team, ordered by rank.
enum ETF2LTeamRole {
	// Not on the roster.
	ETF2LTeamRole_None = 0,
	ETF2LTeamRole_Inactive,
	ETF2LTeamRole_Buddy,
	ETF2LTeamRole_Coach,
	ETF2LTeamRole_Member,
	ETF2LTeamRole_Deputy,
	ETF2LTeamRole_Leader
};

/**
 * Called after each answer of the API that updated the home team: its name,
 * tag, type or roster may have changed, or it was emptied because ETF2L
 * does not know its id. Not called while the plugin has no home team, nor
 * for an answer that failed.
 */
forward void OnETF2LHomeTeamChanged();

methodmap ETF2LHomeTeam {
	/**
	 * Whether the home team's details have arrived, from the API or as its
	 * stored answer. Name, tag and roster are empty until then.
	 */
	public static native bool IsLoaded();

	/**
	 * The home team's ETF2L team id, sm_etf2l_team_id; 0 when the server has
	 * none.
	 */
	public static native int GetId();

	/**
	 * The home team's name.
	 *
	 * @param buffer        Buffer for the name, empty while it is not known.
	 * @param maxlength     Size of the buffer.
	 * @return              False while it is not loaded.
	 * @error               A buffer size below 1.
	 */
	public static native bool GetName(char[] buffer, int maxlength);

	/**
	 * The home team's tag.
	 *
	 * @param buffer        Buffer for the tag, empty while it is not known.
	 * @param maxlength     Size of the buffer.
	 * @return              False while it is not loaded or has no tag.
	 * @error               A buffer size below 1.
	 */
	public static native bool GetTag(char[] buffer, int maxlength);

	/**
	 * The home team's type, from its newest competition.
	 */
	public static native ETF2LTeamType GetType();

	/**
	 * The role a SteamID64 has in the home team.
	 *
	 * @return              ETF2LTeamRole_None when it is not on the roster.
	 */
	public static native ETF2LTeamRole GetRole(const char[] steamId64);

	/**
	 * The rights a SteamID64 has as a team admin, the same ones the plugin
	 * gives that player in game: the role's flags with its group's flags
	 * included, the role's group (empty when it is not set or does not
	 * exist) and the higher of the role's and the group's immunity.
	 *
	 * An explicit admin is a SteamID that SourceMod's admin cache binds an
	 * admin to, whether or not its password was given, or whose player is
	 * online and holds any admin this plugin did not create, such as one
	 * bound by name or IP or one another plugin gave them. SQL admins
	 * (admin-sql-threaded) are in the cache only while their player is
	 * connected, so for an offline player such an entry is not seen and the
	 * role's rights are answered.
	 *
	 * @param steamId64     SteamID64 of the player.
	 * @param flags         Admin flag bits (ADMFLAG_*).
	 * @param group         Buffer for the admin group's name.
	 * @param maxlength     Size of the group buffer.
	 * @param immunity      Immunity level.
	 *
	 * @return              True for a member whose role grants rights,
	 *                      false for anyone else, for an explicit admin and
	 *                      while the plugin grants nothing.
	 * @error               A group buffer size below 1.
	 */
	public static native bool FindTeamAdmin(const char[] steamId64, int &flags, char[] group, int maxlength,
	                                        int &immunity);

	/**
	 * Every member whose role grants rights, the ones FindTeamAdmin answers
	 * for, online or not. An explicit admin of the cache is listed too;
	 * FindTeamAdmin gives them nothing.
	 *
	 * @return              StringMap of SteamID64 -> ETF2L name, owned by the
	 *                      caller, who must delete it. Empty while the
	 *                      plugin grants nothing.
	 */
	public static native StringMap ListTeamAdmins();
}

public SharedPlugin __pl_etf2l_team = {
	name = "etf2l-team",
	file = "etf2l-team.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public void __pl_etf2l_team_SetNTVOptional() {
	MarkNativeAsOptional("ETF2LHomeTeam.IsLoaded");
	MarkNativeAsOptional("ETF2LHomeTeam.GetId");
	MarkNativeAsOptional("ETF2LHomeTeam.GetName");
	MarkNativeAsOptional("ETF2LHomeTeam.GetTag");
	MarkNativeAsOptional("ETF2LHomeTeam.GetType");
	MarkNativeAsOptional("ETF2LHomeTeam.GetRole");
	MarkNativeAsOptional("ETF2LHomeTeam.FindTeamAdmin");
	MarkNativeAsOptional("ETF2LHomeTeam.ListTeamAdmins");
}
#endif
