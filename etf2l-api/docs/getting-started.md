# etf2l-api: getting started

This guide shows how a plugin asks the ETF2L API through the `etf2l-api` plugin. It starts with
one request and ends with paging and batch requests. Every type and method is listed in the
[reference](reference.md).

## Contents

- [Setup](#setup)
- [The first request](#the-first-request)
- [Statuses](#statuses)
- [Objects live until the callback returns](#objects-live-until-the-callback-returns)
- [Passing data to the callback](#passing-data-to-the-callback)
- [How fresh the answer must be: maxAge](#how-fresh-the-answer-must-be-maxage)
- [Lists, queries and pages](#lists-queries-and-pages)
- [Several players at once](#several-players-at-once)
- [Fields without a property](#fields-without-a-property)
- [Examples](#examples)

## Setup

Include the file and require the plugin. A plugin that asks the API cannot do its job without it,
so the dependency is normally required. Including `<etf2l-api>` without `#undef REQUIRE_PLUGIN`
makes it one:

```sourcepawn
#include <sourcemod>
#include <etf2l-api>
```

Compile against `etf2l-api/scripting/include/`. On the server, `etf2l-api.smx` must be loaded; it
needs the SteamWorks and SMJansson extensions. Your plugin needs neither.

### As an optional dependency

A plugin that can work without ETF2L data includes the file with `REQUIRE_PLUGIN` undefined. Its
natives are then marked optional, and the plugin loads without etf2l-api. Check the library
before each request: a `Fetch`, or a new query, while etf2l-api is not loaded is a native error.

```sourcepawn
#include <sourcemod>
#undef REQUIRE_PLUGIN
#include <etf2l-api>
#define REQUIRE_PLUGIN

bool g_HasApi;

public void OnAllPluginsLoaded()
{
	g_HasApi = LibraryExists("etf2l-api");
}

public void OnLibraryAdded(const char[] name)
{
	if (StrEqual(name, "etf2l-api"))
	{
		g_HasApi = true;
	}
}

public void OnLibraryRemoved(const char[] name)
{
	if (StrEqual(name, "etf2l-api"))
	{
		g_HasApi = false;
	}
}
```

Requests still on their way when etf2l-api unloads are never answered. When your own plugin
unloads, its callbacks that are still waiting are dropped.

## The first request

Ask for a team by its id. The answer arrives in a callback on a later frame:

```sourcepawn
public void OnMapStart()
{
	ETF2LTeam.Fetch(8081, OnTeam);
}

void OnTeam(ETF2LStatus status, ETF2LTeam team, any data)
{
	if (status != ETF2LStatus_OK && status != ETF2LStatus_Stale)
	{
		LogMessage("The team could not be loaded (status %d)", status);
		return;
	}

	char name[ETF2L_NAME_LENGTH], tag[32];
	team.GetName(name, sizeof(name));
	team.GetTag(tag, sizeof(tag));
	PrintToServer("%s [%s] has %d members", name, tag, team.MemberCount);
}
```

- The callback never runs inside the `Fetch` call, not even for a stored answer.
- Strings are read with `Get...(buffer, maxlength)` methods. They return false, and leave the
  buffer empty, when the field is missing, null or no text.
- Numbers and booleans are properties.
- `ETF2L_NAME_LENGTH` (128), `ETF2L_STEAMID_LENGTH` (24) and `ETF2L_URL_LENGTH` (256) are buffer
  sizes that hold what the API sends.

## Statuses

Every callback gets an `ETF2LStatus` first. The object is valid only for `OK` and `Stale`; for
the others it is `null`.

| Status | Object | Meaning |
|---|---|---|
| `ETF2LStatus_OK` | yes | The API's answer, fresh or stored and young enough. |
| `ETF2LStatus_Stale` | yes | The API failed; this is an older stored answer. |
| `ETF2LStatus_NotFound` | no | ETF2L knows no such player, team, competition or match. |
| `ETF2LStatus_RateLimited` | no | The API refused twice with its rate limit and nothing is stored. |
| `ETF2LStatus_Failed` | no | No usable answer (network, timeout, server error, an answer that is not what the API sends) and nothing is stored. |

Treat `Stale` like `OK` unless being out of date matters. For a team roster, an answer from an
hour ago is far better than none.

## Objects live until the callback returns

**Every object, and everything read out of it, is valid only until your callback returns.** That
includes `team.GetMember(i)`, `match.Team1`, `player.FindTeam("6v6")` and so on. Copy what you
need into your own variables:

```sourcepawn
char g_TeamName[ETF2L_NAME_LENGTH];

void OnTeam(ETF2LStatus status, ETF2LTeam team, any data)
{
	if (status == ETF2LStatus_OK || status == ETF2LStatus_Stale)
	{
		team.GetName(g_TeamName, sizeof(g_TeamName)); // keep the text, not the object
	}
}
```

In return, you never delete an object, and nothing can leak. Using an object after its callback
returned throws an error in your plugin.

Every call that returns an object, such as `list.Get(i)` or `match.Team1`, makes a new handle
that lives until the callback returns. In a loop, read an object once into a variable instead of
calling the same getter again and again.

## Passing data to the callback

Each `Fetch` takes an `any data` that is handed to the callback. For a player, pass the **user
id**, not the client index: the player may have left before the answer arrives, and the index may
belong to someone else by then.

```sourcepawn
public void OnClientPostAdminCheck(int client)
{
	ETF2LPlayer.FetchClient(client, OnPlayer, GetClientUserId(client));
}

void OnPlayer(ETF2LStatus status, ETF2LPlayer player, any userId)
{
	int client = GetClientOfUserId(userId);
	if (client == 0)
	{
		return; // left meanwhile
	}
	if (status == ETF2LStatus_NotFound)
	{
		PrintToChat(client, "You are not registered at ETF2L.");
		return;
	}
	if (status != ETF2LStatus_OK && status != ETF2LStatus_Stale)
	{
		return;
	}
	char name[ETF2L_NAME_LENGTH];
	player.GetName(name, sizeof(name));
	PrintToChat(client, "Welcome, %s (ETF2L #%d)", name, player.Id);
}
```

`FetchClient` returns false when the client has no SteamID yet: before it is authorized, for bots,
and on LAN servers. It then asks nothing, and the callback is never called.

## How fresh the answer must be: maxAge

Every `Fetch` takes a `maxAge` in seconds as its last argument. A stored answer younger than that
is used without asking the API.

| `maxAge` | Means |
|---|---|
| a number of seconds | Use a stored answer younger than this. |
| `ETF2L_MAXAGE_DEFAULT` (the default) | The server's `sm_etf2l_api_maxage`, 3600 unless changed. |
| `ETF2L_MAXAGE_NONE` | Always ask the API. A stored answer still stands in, as `Stale`, when that fails. |

The API's limit of 60 requests per minute is shared by every server behind the same address.
**Ask with the highest max age that will do.** A player's division rarely changes within a week;
a team's roster should be current at every map change:

```sourcepawn
// a week is fine for a division
ETF2LPlayer.Fetch(steamId64, OnPlayer, userId, 7 * 86400);

// the roster decides admin rights: always ask, fall back to the stored roster
ETF2LTeam.Fetch(teamId, OnTeam, 0, ETF2L_MAXAGE_NONE);
```

## Lists, queries and pages

List requests take a **query** with filters and the page. Each list has a typed query with its
filters; lists without filters take a plain `ETF2LQuery` for `Page` and `Limit`.

```sourcepawn
void ShowUpcomingMatches(int teamId)
{
	ETF2LMatchQuery query = new ETF2LMatchQuery();
	query.Team = teamId;
	query.Scheduled = true; // only matches still to play
	query.Limit = 5;
	ETF2LMatchList.Fetch(OnUpcomingMatches, teamId, query);
	// do not touch query again: the request used it up
}
```

- A query is **used up** by the `Fetch` it is given to. Do not use it afterwards.
- A query belongs to etf2l-api, so never delete one yourself. One never given to a `Fetch` is
  deleted when your plugin unloads; until then it takes memory, so create a query right before
  the `Fetch` it is for.
- A filter you do not set does not limit the list.
- The order in which you set filters does not matter: the same filters make the same request,
  and share its stored answer.

Every list has `Length` and `Get(index)`. The API sends most lists in pages of 20; such a list
holds one page and knows `Page`, `PageCount`, `PerPage`, `Total` and `HasNextPage`. To read every
page, ask for the next one from the callback:

```sourcepawn
void FetchRunningCompetitions(int page)
{
	ETF2LCompetitionQuery query = new ETF2LCompetitionQuery();
	query.Archived = false;
	query.Limit = 100;
	query.Page = page;
	ETF2LCompetitionList.Fetch(OnCompetitionPage, page, query, 6 * 3600);
}

void OnCompetitionPage(ETF2LStatus status, ETF2LCompetitionList list, any page)
{
	if (status != ETF2LStatus_OK && status != ETF2LStatus_Stale)
	{
		return;
	}
	for (int i = 0; i < list.Length; i++)
	{
		ETF2LCompetition competition = list.Get(i);
		char name[ETF2L_NAME_LENGTH];
		competition.GetName(name, sizeof(name));
		PrintToServer("%d: %s", competition.Id, name);
	}
	if (list.HasNextPage)
	{
		FetchRunningCompetitions(page + 1);
	}
}
```

## Several players at once

`ETF2LPlayerList.Fetch` takes an `ArrayList` of SteamID64 strings. It costs one request per 25
players that are not stored young enough, so it is the cheap way to look up everyone on the
server, for example after a late load:

```sourcepawn
void LookUpEveryone()
{
	ArrayList ids = new ArrayList(ByteCountToCells(ETF2L_STEAMID_LENGTH));
	for (int client = 1; client <= MaxClients; client++)
	{
		char id[ETF2L_STEAMID_LENGTH];
		if (IsClientInGame(client) && GetClientAuthId(client, AuthId_SteamID64, id, sizeof(id)))
		{
			ids.PushString(id);
		}
	}
	ETF2LPlayerList.Fetch(ids, OnEveryone);
	delete ids; // the list stays yours
}

void OnEveryone(ETF2LStatus status, ETF2LPlayerList players, any data)
{
	// a batch request always gets a list, OK or Stale, so players is never null here
	for (int client = 1; client <= MaxClients; client++)
	{
		char id[ETF2L_STEAMID_LENGTH];
		if (!IsClientInGame(client) || !GetClientAuthId(client, AuthId_SteamID64, id, sizeof(id)))
		{
			continue;
		}
		ETF2LPlayer player = players.Find(id);
		if (player != null)
		{
			PrintToServer("%N is ETF2L player #%d", client, player.Id);
		}
	}
}
```

Batch requests behave differently from single ones:

- The list holds only registered players. With `OK`, a player missing from it is not registered.
- With `Stale`, a request failed and the list holds what is stored. A missing player may be
  registered all the same.
- There is no `NotFound`, and a failure always gives `Stale` with a list, which may be empty.
- Every entry must be a SteamID64 of 17 digits; anything else is a native error. An entry given
  twice is asked for once. An empty list gets `OK` with an empty list.
- Unlike a query, the `ArrayList` you pass stays yours: delete it yourself.

## Fields without a property

When the API has a field the include has no property for, read it by its path. Dots go into
nested objects:

```sourcepawn
// fields of the API's player answer that have no property (example paths)
int someNumber = player.GetInt("some_new_field");
char text[128];
player.GetString("steam.some_new_text", text, sizeof(text));
bool present = player.Has("some_new_object.inner");
```

A missing or null field reads as 0, false, an empty string, a length of 0 or a null object.
`GetInt` reads only whole numbers: a field that holds text or a fraction reads as 0. Each part of
a path between the dots may have at most 63 characters; a longer one is a native error.

## Examples

### Warn admins when a banned player joins

```sourcepawn
#include <sourcemod>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-api>

public void OnClientPostAdminCheck(int client)
{
	ETF2LPlayer.FetchClient(client, OnJoiningPlayer, GetClientUserId(client), 3600);
}

void OnJoiningPlayer(ETF2LStatus status, ETF2LPlayer player, any userId)
{
	int client = GetClientOfUserId(userId);
	if (client == 0 || (status != ETF2LStatus_OK && status != ETF2LStatus_Stale) || !player.Banned)
	{
		return;
	}
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	int now = GetTime();
	for (int i = 0; i < player.BanCount; i++)
	{
		ETF2LBan ban = player.GetBan(i);
		if (ban.Expired || ban.Start > now)
		{
			continue; // over, or not started yet
		}
		char reason[128], escapedReason[128 + ETF2L_ESCAPE_BYTES], until[32];
		ban.GetReason(reason, sizeof(reason));
		ETF2L_Escape(reason, escapedReason, sizeof(escapedReason));
		FormatTime(until, sizeof(until), "%d.%m.%Y", ban.End);
		ETF2L_PrintToAdmins(ADMFLAG_GENERIC, "{warning}%s is banned at ETF2L until %s: %s", name, until,
		                    escapedReason);
	}
}
```

`ETF2L_PrintToAdmins`, `ETF2L_GetEscapedName` and `ETF2L_Escape` come from the etf2l include
(see [etf2l's messages page](../../etf2l/docs/messages.md)). The player's name and the ban's
reason are text from outside the plugin, so they are escaped: a reason such as `{admin}x` stays
that text instead of becoming a color (see
[Outside text](../../etf2l/docs/messages.md#outside-text)). Plugins outside this repository can
use their own way to reach admins.

### A player's 6v6 team and division

```sourcepawn
void ShowDivision(int client)
{
	ETF2LPlayer.FetchClient(client, OnPlayerForDivision, GetClientUserId(client), 7 * 86400);
}

void OnPlayerForDivision(ETF2LStatus status, ETF2LPlayer player, any userId)
{
	if (status != ETF2LStatus_OK && status != ETF2LStatus_Stale)
	{
		return;
	}
	ETF2LTeam team = player.FindTeam("6v6");
	if (team == null)
	{
		PrintToServer("no 6v6 team");
		return;
	}
	ETF2LTeamCompetition season = team.GetNewestCompetition(true); // seasons only
	if (season == null)
	{
		PrintToServer("the team never played a season");
		return;
	}
	char teamName[ETF2L_NAME_LENGTH], division[64];
	team.GetName(teamName, sizeof(teamName));
	season.Division.GetName(division, sizeof(division));
	PrintToServer("%s, %s (tier %d)", teamName, division, season.Division.Tier);
}
```

`Tier` is 0 for the highest division and -1 for a competition without divisions, such as a cup.

### The next match of a team

The callback of `ShowUpcomingMatches` from [Lists, queries and pages](#lists-queries-and-pages).
Match lists come newest first, so for matches still to play the next one is not necessarily the
first item. Look for the earliest scheduled match:

```sourcepawn
void OnUpcomingMatches(ETF2LStatus status, ETF2LMatchList matches, any teamId)
{
	if (status != ETF2LStatus_OK && status != ETF2LStatus_Stale)
	{
		return;
	}
	ETF2LMatch next = null;
	for (int i = 0; i < matches.Length; i++)
	{
		ETF2LMatch match = matches.Get(i);
		if (match.Time != 0 && (next == null || match.Time < next.Time))
		{
			next = match;
		}
	}
	if (next == null)
	{
		return; // nothing scheduled yet
	}
	ETF2LTeamInfo team1 = next.Team1;
	ETF2LTeamInfo opponent = team1 != null && team1.Id == teamId ? next.Team2 : team1;

	char name[ETF2L_NAME_LENGTH] = "TBA";
	if (opponent != null)
	{
		opponent.GetName(name, sizeof(name));
	}
	char when[64];
	FormatTime(when, sizeof(when), "%a %d.%m. %H:%M", next.Time);
	PrintToServer("Next: vs %s, %s, %d maps", name, when, next.MapCount);
}
```

`Team1` or `Team2` is null for a side that is not decided yet. A match without a date has `Time` 0.

### The result of one match, map by map

```sourcepawn
void ShowMatchDetails(int matchId)
{
	ETF2LMatch.Fetch(matchId, OnMatchDetails, 0, 86400);
}

void OnMatchDetails(ETF2LStatus status, ETF2LMatch match, any data)
{
	if ((status != ETF2LStatus_OK && status != ETF2LStatus_Stale) || !match.Played)
	{
		return;
	}
	for (int i = 0; i < match.MapResultCount; i++)
	{
		ETF2LMapResult result = match.GetMapResult(i);
		char map[64], log[ETF2L_URL_LENGTH] = "no log";
		result.GetMap(map, sizeof(map));
		if (result.LogCount > 0)
		{
			result.GetLog(0).GetUrl(log, sizeof(log));
		}
		PrintToServer("%d. %s %d:%d%s (%s)", result.Order, map, result.Score1, result.Score2,
		              result.GoldenCap ? " golden cap" : "", log);
	}
}
```

### Active VAC bans, with a filtered list

```sourcepawn
void ShowVacBans()
{
	ETF2LBanQuery query = new ETF2LBanQuery();
	query.Active = true;
	query.SetReason("VAC");
	query.Limit = 50;
	ETF2LBanList.Fetch(OnVacBans, 0, query, 3600);
}

void OnVacBans(ETF2LStatus status, ETF2LBanList bans, any data)
{
	if (status != ETF2LStatus_OK && status != ETF2LStatus_Stale)
	{
		return;
	}
	PrintToServer("%d active VAC bans, page %d of %d", bans.Total, bans.Page, bans.PageCount);
	for (int i = 0; i < bans.Length; i++)
	{
		ETF2LBan ban = bans.Get(i);
		char name[ETF2L_NAME_LENGTH], steamId64[ETF2L_STEAMID_LENGTH];
		ban.GetName(name, sizeof(name));
		ban.GetSteamId64(steamId64, sizeof(steamId64));
		PrintToServer("%s (%s)", name, steamId64);
	}
}
```

The banned player's name and SteamIDs are only in the ban list; a player's own bans
(`player.GetBan(i)`) do not repeat them.

### The table of a competition

```sourcepawn
void ShowTable(int competitionId)
{
	ETF2LTable.Fetch(competitionId, OnTable, 0, 3600);
}

void OnTable(ETF2LStatus status, ETF2LTable table, any data)
{
	if (status != ETF2LStatus_OK && status != ETF2LStatus_Stale)
	{
		return;
	}
	for (int i = 0; i < table.Length; i++)
	{
		ETF2LTableRow row = table.Get(i);
		char team[ETF2L_NAME_LENGTH], division[64];
		row.GetTeamName(team, sizeof(team));
		row.GetDivisionName(division, sizeof(division));
		PrintToServer("%s #%d %s: %d points", division, row.Position, team, row.Score);
	}
}
```

The table is one list without pages: the rows of one division after the other, each `Position`
counted within its division.

### The map pool of a competition

```sourcepawn
void ShowMapPool(int competitionId)
{
	ETF2LCompetition.Fetch(competitionId, OnCompetition, 0, 6 * 3600);
}

void OnCompetition(ETF2LStatus status, ETF2LCompetition competition, any data)
{
	if (status != ETF2LStatus_OK && status != ETF2LStatus_Stale)
	{
		return;
	}
	for (int i = 0; i < competition.MapCount; i++)
	{
		char map[PLATFORM_MAX_PATH];
		competition.GetMap(i, map, sizeof(map));
		PrintToServer("%s", map);
	}
}
```

`MapCount` and the sign-ups are only filled by `ETF2LCompetition.Fetch`, not in the competition
list.
