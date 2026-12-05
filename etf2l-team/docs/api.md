# etf2l-team: API for other plugins

Other plugins read the server's home team, its type, its members' roles and its team admins
through the static methods of `ETF2LHomeTeam` in `scripting/include/etf2l-team.inc` (library
`etf2l-team`).

The answers come from memory. Unlike etf2l-api, nothing here is asynchronous.

## Contents

- [Depend on the plugin optionally](#depend-on-the-plugin-optionally)
- [The home team and its type](#the-home-team-and-its-type)
- [Roles](#roles)
- [Team admins](#team-admins)
- [Being told about changes](#being-told-about-changes)
- [Reference](#reference)

## Depend on the plugin optionally

Most plugins only adapt to the home team, so they include the file without `REQUIRE_PLUGIN` and
check that the library exists:

```sourcepawn
#undef REQUIRE_PLUGIN
#include <etf2l-team>
#define REQUIRE_PLUGIN

bool HasHomeTeam()
{
	return LibraryExists("etf2l-team") && ETF2LHomeTeam.IsLoaded();
}
```

`HasHomeTeam()` also checks that the team has loaded. etf2l-maps and etf2l-division only check that
the native exists, with
`GetFeatureStatus(FeatureType_Native, "ETF2LHomeTeam.GetType") == FeatureStatus_Available`, and
rely on `GetType()` returning `ETF2LTeamType_Unknown` while nothing is loaded.

A plugin that cannot work without a home team includes the file with `REQUIRE_PLUGIN` defined, as
it is by default. SourceMod then refuses to load it while etf2l-team is missing.

## The home team and its type

```sourcepawn
void DescribeHomeTeam()
{
	if (!HasHomeTeam())
	{
		PrintToServer("No home team");
		return;
	}
	char name[128], tag[32];
	ETF2LHomeTeam.GetName(name, sizeof(name));
	ETF2LHomeTeam.GetTag(tag, sizeof(tag));
	PrintToServer("Team %d: %s [%s]", ETF2LHomeTeam.GetId(), name, tag);
}
```

A team has no type of its own on ETF2L. `GetType()` takes the team type of the team's **newest
competition**:

| `ETF2LTeamType` | When |
|---|---|
| `ETF2LTeamType_6v6` | the type starts with "6v6", such as "6v6" or "6v6 Fun Team" |
| `ETF2LTeamType_Highlander` | the type starts with "Highlander", such as "Highlander Fun Team" |
| `ETF2LTeamType_Other` | any other type, such as "2v2" or "1v1" |
| `ETF2LTeamType_Unknown` | no home team, no answer about the competition yet, a team without competitions, or a team ETF2L does not know |

The type is known a moment after the team: the competition is asked for once the team's answer
has arrived. [`OnETF2LHomeTeamChanged`](#being-told-about-changes) tells you when it has.

etf2l-maps shows only the home team's maps with a check like this one:

```sourcepawn
switch (ETF2LHomeTeam.GetType())
{
	case ETF2LTeamType_6v6:        ShowGroup(client, Group_6v6);
	case ETF2LTeamType_Highlander: ShowGroup(client, Group_9v9);
	default:                       ShowAllGroups(client);
}
```

## Roles

`GetRole(steamId64)` returns a player's role in the home team, whether or not they are on the
server. Roles are ordered by rank, so comparisons work:

```sourcepawn
bool IsTeamLeadership(int client)
{
	char id[24];
	if (!GetClientAuthId(client, AuthId_SteamID64, id, sizeof(id)))
	{
		return false;
	}
	return ETF2LHomeTeam.GetRole(id) >= ETF2LTeamRole_Deputy;
}
```

```sourcepawn
enum ETF2LTeamRole {
	ETF2LTeamRole_None = 0, // not on the roster
	ETF2LTeamRole_Inactive,
	ETF2LTeamRole_Buddy,
	ETF2LTeamRole_Coach,
	ETF2LTeamRole_Member,
	ETF2LTeamRole_Deputy,
	ETF2LTeamRole_Leader
};
```

## Team admins

`FindTeamAdmin` answers which rights a SteamID64 has as a team admin, decided exactly as in game,
whether or not the player is connected. A web panel can use it to let team admins sign in:

```sourcepawn
bool MaySignIn(const char[] steamId64)
{
	int flags, immunity;
	char group[64];
	if (!ETF2LHomeTeam.FindTeamAdmin(steamId64, flags, group, sizeof(group), immunity))
	{
		return false;
	}
	return (flags & (ADMFLAG_ROOT | ADMFLAG_GENERIC)) != 0;
}
```

It returns:

- `flags`: the role's flags with the flags of its group included;
- `group`: the role's group, empty when none is set or it does not exist;
- `immunity`: the higher of the role's and the group's immunity.

It returns **false** for a member whose role grants nothing, for anyone not on the roster, and
while `sm_etf2l_team_admins_enable` is 0. It also returns false for an **explicit admin**: a
SteamID that SourceMod's admin cache has an admin for (with or without a password), or an online
player who holds any admin this plugin did not create, such as one bound by name or IP or one
another plugin gave them. Explicit admins are SourceMod's business, not the team's.

SQL admins of admin-sql-threaded are in the cache only while their player is connected. For an
offline player, such an entry is not seen and the role's rights are answered.

`ListTeamAdmins()` returns every member whose role grants rights, online or not, as a `StringMap`
of SteamID64 to ETF2L name. **You must delete it.** It is empty while `sm_etf2l_team_admins_enable`
is 0 or the server has no home team. Explicit admins are listed too, though `FindTeamAdmin` gives
them nothing:

```sourcepawn
StringMap admins = ETF2LHomeTeam.ListTeamAdmins();
StringMapSnapshot ids = admins.Snapshot();
for (int i = 0; i < ids.Length; i++)
{
	char id[24], name[128];
	ids.GetKey(i, id, sizeof(id));
	admins.GetString(id, name, sizeof(name));
	PrintToServer("%s %s", id, name);
}
delete ids;
delete admins;
```

## Being told about changes

```sourcepawn
public void OnETF2LHomeTeamChanged()
{
	RebuildMyMenu();
}
```

The forward is called after every answer about the team that replaced it (new or stored), and
again after the answer about its newest competition, which sets the type. It is also called when
ETF2L does not know the team id (404): the team is then emptied, unloaded and of an unknown type. It
does not check whether anything changed: compare with your own copy if that matters. It is not
called while the server has no home team, nor for an answer that failed.

## Reference

| Method | Returns |
|---|---|
| `ETF2LHomeTeam.IsLoaded()` | whether the team's details have arrived, from the API or a stored answer; false again after ETF2L answered that it knows no such team |
| `ETF2LHomeTeam.GetId()` | `sm_etf2l_team_id` as read at the first config execution after the plugin loaded; 0 before then, and when it is empty or not a valid team id |
| `ETF2LHomeTeam.GetName(buffer, maxlength)` | the name; false and an empty buffer while not loaded; a `maxlength` below 1 is an error |
| `ETF2LHomeTeam.GetTag(buffer, maxlength)` | the tag; false and an empty buffer while not loaded or without a tag; a `maxlength` below 1 is an error |
| `ETF2LHomeTeam.GetType()` | an `ETF2LTeamType` |
| `ETF2LHomeTeam.GetRole(steamId64)` | an `ETF2LTeamRole`; `None` when not on the roster |
| `ETF2LHomeTeam.FindTeamAdmin(steamId64, &flags, group, maxlength, &immunity)` | true with the rights of a team admin; false leaves the arguments as they were; a `maxlength` below 1 is an error |
| `ETF2LHomeTeam.ListTeamAdmins()` | a `StringMap` of SteamID64 to ETF2L name, to delete |
| `forward void OnETF2LHomeTeamChanged()` | called after an answer updated the team |
