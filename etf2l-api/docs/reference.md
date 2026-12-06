# etf2l-api: reference

Every request, callback, object, query, enum and constant of `etf2l-api.inc`. For an
introduction, read [Getting started](getting-started.md) first.

Conventions on this page:

- Strings are read with methods `Get...(char[] buffer, int maxlength)` that return false, and
  leave the buffer empty, when the field is missing, null or not text. They are listed by name
  only, such as `GetName`.
- Numbers, booleans and nested objects are read-only properties; the properties of queries are
  write-only.
- Times are Unix timestamps; 0 means unknown or not scheduled.
- A missing or null field reads as 0, false, an empty string or a null object.

## Contents

- [Requests](#requests)
- [Callbacks](#callbacks)
- [Common arguments](#common-arguments)
- [Errors](#errors)
- [Statuses and constants](#statuses-and-constants)
- [Queries](#queries)
- [Base types](#base-types)
- [Players](#players)
- [Teams](#teams)
- [Transfers](#transfers)
- [Matches](#matches)
- [Competitions and tables](#competitions-and-tables)
- [Bans](#bans)
- [Demos](#demos)
- [Recruitment](#recruitment)
- [Whitelists](#whitelists)
- [Low-level natives](#low-level-natives)
- [The plugin's status](#the-plugins-status)
- [How answers differ from the API's JSON](#how-answers-differ-from-the-apis-json)

## Requests

| Fetch method | Callback gets | API request |
|---|---|---|
| `ETF2LPlayer.Fetch(id, ...)` | `ETF2LPlayer` | `GET /player/<id>` |
| `ETF2LPlayer.FetchClient(client, ...)` | `ETF2LPlayer` | `GET /player/<steamid64>` |
| `ETF2LPlayerList.Fetch(steamIds64, ...)` | `ETF2LPlayerList` | `POST /players`, 25 players per request |
| `ETF2LTransferList.FetchOfPlayer(id, ...)` | `ETF2LTransferList` | `GET /player/<id>/transfers` |
| `ETF2LMatchList.FetchResultsOfPlayer(id, ...)` | `ETF2LMatchList` | `GET /player/<id>/results` |
| `ETF2LTeam.Fetch(teamId, ...)` | `ETF2LTeam` | `GET /team/<id>` |
| `ETF2LTransferList.FetchOfTeam(teamId, ...)` | `ETF2LTransferList` | `GET /team/<id>/transfers` |
| `ETF2LMatchList.FetchOfTeam(teamId, ...)` | `ETF2LMatchList` | `GET /team/<id>/matches` |
| `ETF2LMatchList.FetchResultsOfTeam(teamId, ...)` | `ETF2LMatchList` | `GET /team/<id>/results` |
| `ETF2LMatchList.Fetch(...)` | `ETF2LMatchList` | `GET /matches` |
| `ETF2LMatch.Fetch(matchId, ...)` | `ETF2LMatch` with players, map results and demos | `GET /matches/<id>` |
| `ETF2LCompetitionList.Fetch(...)` | `ETF2LCompetitionList` | `GET /competition/list` |
| `ETF2LCompetition.Fetch(competitionId, ...)` | `ETF2LCompetition` with map pool and sign-ups | `GET /competition/<id>` |
| `ETF2LCompetitionTeamList.Fetch(competitionId, ...)` | `ETF2LCompetitionTeamList` | `GET /competition/<id>/teams` |
| `ETF2LMatchList.FetchOfCompetition(competitionId, ...)` | `ETF2LMatchList` | `GET /competition/<id>/matches` |
| `ETF2LMatchList.FetchResultsOfCompetition(competitionId, ...)` | `ETF2LMatchList` | `GET /competition/<id>/results` |
| `ETF2LTable.Fetch(competitionId, ...)` | `ETF2LTable` | `GET /competition/<id>/tables` |
| `ETF2LBanList.Fetch(...)` | `ETF2LBanList` | `GET /bans` |
| `ETF2LDemoList.Fetch(...)` | `ETF2LDemoList` | `GET /demos` |
| `ETF2LRecruitmentList.FetchPlayers(...)` | `ETF2LRecruitmentList` | `GET /recruitment/players` |
| `ETF2LRecruitmentList.FetchTeams(...)` | `ETF2LRecruitmentList` | `GET /recruitment/teams` |
| `ETF2LWhitelistList.Fetch(...)` | `ETF2LWhitelistList` | `GET /whitelists` |

The full signatures:

```sourcepawn
// players
static void ETF2LPlayer.Fetch(const char[] id, ETF2LPlayerCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT);
static bool ETF2LPlayer.FetchClient(int client, ETF2LPlayerCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LPlayerList.Fetch(ArrayList steamIds64, ETF2LPlayerListCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LTransferList.FetchOfPlayer(const char[] id, ETF2LTransferListCallback callback, any data = 0, ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LMatchList.FetchResultsOfPlayer(const char[] id, ETF2LMatchListCallback callback, any data = 0, ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);

// teams
static void ETF2LTeam.Fetch(int teamId, ETF2LTeamCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LTransferList.FetchOfTeam(int teamId, ETF2LTransferListCallback callback, any data = 0, ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LMatchList.FetchOfTeam(int teamId, ETF2LMatchListCallback callback, any data = 0, ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LMatchList.FetchResultsOfTeam(int teamId, ETF2LMatchListCallback callback, any data = 0, ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);

// matches
static void ETF2LMatchList.Fetch(ETF2LMatchListCallback callback, any data = 0, ETF2LMatchQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LMatch.Fetch(int matchId, ETF2LMatchCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT);

// competitions
static void ETF2LCompetitionList.Fetch(ETF2LCompetitionListCallback callback, any data = 0, ETF2LCompetitionQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LCompetition.Fetch(int competitionId, ETF2LCompetitionCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LCompetitionTeamList.Fetch(int competitionId, ETF2LCompetitionTeamListCallback callback, any data = 0, ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LMatchList.FetchOfCompetition(int competitionId, ETF2LMatchListCallback callback, any data = 0, ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LMatchList.FetchResultsOfCompetition(int competitionId, ETF2LMatchListCallback callback, any data = 0, ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LTable.Fetch(int competitionId, ETF2LTableCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT);

// everything else
static void ETF2LBanList.Fetch(ETF2LBanListCallback callback, any data = 0, ETF2LBanQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LDemoList.Fetch(ETF2LDemoListCallback callback, any data = 0, ETF2LDemoQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LRecruitmentList.FetchPlayers(ETF2LRecruitmentListCallback callback, any data = 0, ETF2LRecruitmentQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LRecruitmentList.FetchTeams(ETF2LRecruitmentListCallback callback, any data = 0, ETF2LRecruitmentQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT);
static void ETF2LWhitelistList.Fetch(ETF2LWhitelistListCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT);
```

`ETF2LPlayer.FetchClient` returns false when the client has no SteamID yet (not authorized, a
bot, a LAN server); it then asks nothing, and the callback never runs. It returns true when the
request was made.

The lists that take an `ETF2LQuery` also take any typed query, since every typed query is an
`ETF2LQuery`. A filter the endpoint does not know is sent all the same; what the API does with
it is up to the API.

## Callbacks

Every callback gets the status first, then the answer, then the `data` given to `Fetch`. The
answer is null unless the status is `ETF2LStatus_OK` or `ETF2LStatus_Stale`.

```sourcepawn
typedef ETF2LBanListCallback = function void (ETF2LStatus status, ETF2LBanList bans, any data);
typedef ETF2LCompetitionCallback = function void (ETF2LStatus status, ETF2LCompetition competition, any data);
typedef ETF2LCompetitionListCallback = function void (ETF2LStatus status, ETF2LCompetitionList competitions, any data);
typedef ETF2LCompetitionTeamListCallback = function void (ETF2LStatus status, ETF2LCompetitionTeamList teams, any data);
typedef ETF2LTableCallback = function void (ETF2LStatus status, ETF2LTable table, any data);
typedef ETF2LDemoListCallback = function void (ETF2LStatus status, ETF2LDemoList demos, any data);
typedef ETF2LMatchCallback = function void (ETF2LStatus status, ETF2LMatch match, any data);
typedef ETF2LMatchListCallback = function void (ETF2LStatus status, ETF2LMatchList matches, any data);
typedef ETF2LPlayerCallback = function void (ETF2LStatus status, ETF2LPlayer player, any data);
typedef ETF2LPlayerListCallback = function void (ETF2LStatus status, ETF2LPlayerList players, any data);
typedef ETF2LTransferListCallback = function void (ETF2LStatus status, ETF2LTransferList transfers, any data);
typedef ETF2LRecruitmentListCallback = function void (ETF2LStatus status, ETF2LRecruitmentList posts, any data);
typedef ETF2LTeamCallback = function void (ETF2LStatus status, ETF2LTeam team, any data);
typedef ETF2LWhitelistListCallback = function void (ETF2LStatus status, ETF2LWhitelistList whitelists, any data);
```

- A callback runs on a later frame, never inside the `Fetch` call, not even for a stored answer.
- The answer, and every object read out of it, is valid only until the callback returns. It is
  never deleted by your plugin.
- `ETF2LPlayerListCallback` never gets `ETF2LStatus_NotFound`, `ETF2LStatus_RateLimited` or
  `ETF2LStatus_Failed`: a failure gives `ETF2LStatus_Stale` with what is stored (see
  [Several players at once](getting-started.md#several-players-at-once)).
- When your plugin unloads before the answer arrives, its callback does not run.

## Common arguments

| Argument | Meaning |
|---|---|
| `id` of a player | An ETF2L player id or a SteamID in any form: `76561198014256258`, `STEAM_0:0:26995265`, `[U:1:53990530]`. Letters, digits, `_`, `:`, `[` and `]`, at most 47 characters. |
| `teamId`, `matchId`, `competitionId` | A positive ETF2L id. |
| `steamIds64` | An `ArrayList` of SteamID64 strings, 17 digits each. It stays yours: delete it yourself. |
| `callback` | Called on a later frame, never inside the `Fetch` call. |
| `data` | Passed to the callback unchanged. |
| `query` | Filters and page; `null` for none. Used up by the call. |
| `maxAge` | Seconds a stored answer may be old to be used instead of asking, 0 or more; or `ETF2L_MAXAGE_DEFAULT` (-1, use `sm_etf2l_api_maxage`); `ETF2L_MAXAGE_NONE` (0) always asks. When several plugins share a request, the smallest `maxAge` of them applies. |

## Errors

These are native errors in the calling plugin, thrown by the call itself:

| Call | Error when |
|---|---|
| Every request | the id is invalid for the request, `maxAge` is less than `ETF2L_MAXAGE_DEFAULT` (-1), there is no callback, or the query was already used up |
| Requests with a query | the request with its query string, once URL-encoded, is longer than 511 characters |
| `ETF2LPlayer.FetchClient` | the client index is invalid or the client is not connected |
| `ETF2LPlayerList.Fetch` | the list is null, or an entry is no SteamID64 of 17 digits |
| `ETF2LQuery` methods | the query is null or used up, the name is invalid, or a text value is longer than 127 characters |
| `ETF2LDemoQuery.SetTypes` | both arguments are false |
| `ETF2LObject` methods | the object is null or its callback has returned, a part of the path has more than 63 characters, or a buffer size is less than 1 |

A query is used up by a request even when the request throws.

## Statuses and constants

```sourcepawn
enum ETF2LStatus {
	ETF2LStatus_OK = 0,      // the API's answer, new or stored and young enough
	ETF2LStatus_Stale,       // the API failed; an older stored answer
	ETF2LStatus_NotFound,    // ETF2L knows no such player, team, competition or match
	ETF2LStatus_RateLimited, // the rate limit was hit twice in a row, nothing is stored
	ETF2LStatus_Failed       // no usable answer (network, timeout, server error), nothing is stored
}

enum ETF2LRole {             // a member's standing in a team, ordered by rank
	ETF2LRole_Unknown = 0,   // no role, or one this include does not know
	ETF2LRole_Inactive,
	ETF2LRole_Buddy,
	ETF2LRole_Coach,
	ETF2LRole_Member,
	ETF2LRole_Deputy,
	ETF2LRole_Leader
}
```

Because roles are ordered by rank, `member.Role >= ETF2LRole_Deputy` means "Deputy or Leader".
etf2l-team has its own `ETF2LTeamRole`, whose 0 means "not on the roster".

```sourcepawn
stock ETF2LRole ETF2L_ParseRole(const char[] role);
```

Turns the API's role name (`"Leader"`, `"Deputy"`, `"Member"`, `"Coach"`, `"Buddy"`,
`"Inactive"`, case-sensitive) into an `ETF2LRole`; any other text gives `ETF2LRole_Unknown`.

| Constant | Value | Meaning |
|---|---|---|
| `ETF2L_MAXAGE_DEFAULT` | -1 | Use `sm_etf2l_api_maxage`. |
| `ETF2L_MAXAGE_NONE` | 0 | Always ask; a stored answer still stands in as `Stale` when that fails. |
| `ETF2L_NAME_LENGTH` | 128 | Buffer size for names. |
| `ETF2L_STEAMID_LENGTH` | 24 | Buffer size for SteamIDs. |
| `ETF2L_URL_LENGTH` | 256 | Buffer size for URLs. |

## Queries

A query holds the filters and the page of a list request. It is used up by the `Fetch` it is
given to. A query belongs to etf2l-api and is never deleted by you: one never given to a
`Fetch` is deleted when your plugin unloads.

Create a query with `new`, such as `new ETF2LMatchQuery()`. The order in which filters are set
does not matter: the same filters make the same request and share its stored answer.

### ETF2LQuery

For lists without filters of their own (the matches and results of a team or a competition, the
results of a player, transfers and the teams of a competition). Every typed query below has
these members too.

| Member | Meaning |
|---|---|
| `ETF2LQuery()` | Creates an empty query. |
| `Page` | The page to fetch, from 1. |
| `Limit` | Items per page; the API sends 20 without it. |
| `SetString(name, value)`, `SetInt(name, value)` | Sets an API parameter by name, replacing its value. A name is a lower case letter, then lower case letters, digits and `_`, at most 31 characters; a text value has at most 127 characters. |
| `AddString(name, value)`, `AddInt(name, value)` | Adds a value to a list parameter, such as `class` or `players`; it is sent as `name[]=value`. The same value added twice is sent once. |

The natives, as the include declares them (`Page` and `Limit` are `int` properties with a setter
only):

```sourcepawn
methodmap ETF2LQuery __nullable__ {
	public native ETF2LQuery();
	public native void SetString(const char[] name, const char[] value);
	public native void SetInt(const char[] name, int value);
	public native void AddString(const char[] name, const char[] value);
	public native void AddInt(const char[] name, int value);
	// ... the properties Page and Limit
}
```

### ETF2LMatchQuery

For `ETF2LMatchList.Fetch`.

| Member | Only matches ... |
|---|---|
| `Team1`, `Team2` | with this team id as the first or the second team |
| `Team` | with this team id on either side |
| `Scheduled` | still to play (`true`) or already played (`false`) |
| `Competition` | of this competition id |
| `From`, `To` | after or before this time |
| `SetDivision(name)` | of the division with this name, such as `"Division 1"` |
| `SetTeamType(type)` | for this team type, as the API names it in this filter, such as `"6on6"` |
| `SetRound(round)` | of this round, such as `"Semi-Final"` |
| `AddPlayer(playerId)` | one of the added ETF2L player ids played in |

### ETF2LCompetitionQuery

For `ETF2LCompetitionList.Fetch`.

| Member | Only competitions ... |
|---|---|
| `Archived` | that are archived (`true`) or running (`false`) |
| `Id` | with this id |
| `SetName(text)`, `SetDescription(text)` | whose name or description contains the text |
| `SetCategory(category)` | of this kind, such as `"6v6 Season"` |
| `SetFormat(format)` | of this format, such as `"Swiss"` |
| `SetTeamType(type)` | for this team type, as the API names it in this filter, such as `"6on6"` (not `"6v6"` as `GetTeamType` returns it) |

### ETF2LBanQuery

For `ETF2LBanList.Fetch`.

| Member | Only bans ... |
|---|---|
| `Player` | of this ETF2L player id |
| `Active` | still running (`true`) or over (`false`) |
| `SetReason(reason)` | with this reason, such as `"VAC"` or `"Cheating"` |

### ETF2LDemoQuery

For `ETF2LDemoList.Fetch`.

| Member | Only demos ... |
|---|---|
| `Player` | uploaded by this ETF2L player id |
| `Pruned` | `false`: that can still be downloaded; `true`: that are pruned |
| `From`, `To` | uploaded after or before this time |
| `SetTypes(stv, firstPerson)` | of these kinds: SourceTV demos, first person demos, or both; at least one must be true |

### ETF2LRecruitmentQuery

For `ETF2LRecruitmentList.FetchPlayers` and `FetchTeams`.

| Member | Only posts ... |
|---|---|
| `Author` | written by this ETF2L player id |
| `SetCountry(country)` | from this country |
| `SetTeamType(type)` | for this team type, such as `"6v6"` |
| `AddClass(name)` | for one of the added classes, such as `"Medic"` |
| `AddSkill(skill)` | for one of the added skill levels, such as `"Mid"` |

## Base types

### ETF2LObject

Anything the API answered. Every typed object below is one. Use these methods for fields that
have no property yet. A path names a field, with dots into nested objects: `"steam.id64"`. Each
part of a path between the dots has at most 63 characters.

```sourcepawn
methodmap ETF2LObject __nullable__ {
	public native bool Has(const char[] path);
	public native int GetInt(const char[] path, int defaultValue = 0);
	public native bool GetBool(const char[] path);
	public native bool GetString(const char[] path, char[] buffer, int maxlength);
	public native int GetLength(const char[] path);
	public native ETF2LObject GetObject(const char[] path);
	public native ETF2LObject GetItem(const char[] path, int index);
	public native bool GetItemString(const char[] path, int index, char[] buffer, int maxlength);
}
```

| Method | Returns |
|---|---|
| `Has(path)` | true when the field is there and not null |
| `GetInt(path, defaultValue = 0)` | the field as a whole number; `defaultValue` when it is missing or null, 0 when it holds anything else (text, a fraction, a boolean) |
| `GetBool(path)` | true for `true` and for a whole number other than 0; false for everything else |
| `GetString(path, buffer, maxlength)` | the text, cut at 65535 bytes; false, with an empty buffer, when missing, null or not text |
| `GetLength(path)` | the number of items of a list field; 0 when missing or no list |
| `GetObject(path)` | a nested object, null when missing or no object |
| `GetItem(path, index)` | an object in a list field, null when the index is out of range or the item is no object |
| `GetItemString(path, index, buffer, maxlength)` | a text in a list field, cut at 65535 bytes; false, with an empty buffer, when the index is out of range or the item is no text |

Every method throws an error for an object whose callback has returned. Every object a method
returns is a new one, valid until the callback returns.

### ETF2LList

A list of objects. Each typed list adds `Get(index)`, which returns its item type, null when the
index is out of range.

| Property | Meaning |
|---|---|
| `Length` | items in this list (this page) |
| `Page` | the number of this page, from 1 |
| `PageCount` | how many pages there are |
| `PerPage` | how many items a page holds at most |
| `Total` | items over all pages |
| `HasNextPage` | true when a page follows this one |

A list without pages, such as `ETF2LPlayerList` or `ETF2LTable`, has `Page` and `PageCount` 1 and
`PerPage` and `Total` equal to `Length`.

## Players

### ETF2LPlayerInfo

What every mention of a player has: in a team, a transfer, a match.

| Member | Meaning |
|---|---|
| `Id` | the ETF2L player id |
| `GetName`, `GetCountry` | |
| `GetSteamId64` | such as `76561198014256258` |
| `GetSteamId2` | such as `STEAM_1:0:26995265` |
| `GetSteamId3` | such as `[U:1:53990530]` |
| `GetAvatar` | the URL of the Steam avatar |

### ETF2LPlayer < ETF2LPlayerInfo

A player with their details, from `ETF2LPlayer.Fetch`, `ETF2LPlayer.FetchClient` and
`ETF2LPlayerList.Fetch`.

| Member | Meaning |
|---|---|
| `Registered` | when they registered at ETF2L |
| `BanCount`, `GetBan(index)` | every ban they ever got, oldest first (`ETF2LBan`) |
| `Banned` | true while one of the bans is running: it has started and is not `Expired` |
| `ClassCount`, `GetClass(index, buffer, maxlength)` | the classes they say they play: `"Scout"`, `"Medic"`, ... |
| `TeamCount`, `GetTeam(index)` | their teams, one per team type (`ETF2LTeam` without members and name changes) |
| `FindTeam(teamType)` | their team of a type (`"6v6"`, `"Highlander"`, ...), whatever its case; null when none |
| `GetTitle` | their title on ETF2L, such as `"Player"` or `"League Admin"` |

### ETF2LPlayerList < ETF2LList

Several players in one list without pages, in no particular order.

| Member | Meaning |
|---|---|
| `Get(index)` | an `ETF2LPlayer` |
| `Find(steamId64)` | the player with this SteamID64, null when missing |

See [Several players at once](getting-started.md#several-players-at-once) for what a missing
player means.

### ETF2LMatchPlayer < ETF2LPlayerInfo

A player who played in a match.

| Member | Meaning |
|---|---|
| `TeamId` | the team they played for |

## Teams

### ETF2LTeamInfo

What every mention of a team has: in a match, a transfer, a competition's team list.

| Member | Meaning |
|---|---|
| `Id` | the team id |
| `Dropped` | true when dropped from the competition (in a match and a competition's team list) |
| `WasInTeam` | only in a player's results: whether the player was in this team then |
| `GetName`, `GetCountry` | (no country in a transfer) |
| `GetAvatar` | the URL of the avatar |
| `GetTeamType` | such as `"6v6"` or `"Highlander"`; in a transfer and in a player's teams, not from `ETF2LTeam.Fetch` |
| `GetSteamGroup` | the Steam group URL; false when there is none |

### ETF2LTeam < ETF2LTeamInfo

A team with its details, from `ETF2LTeam.Fetch`, or as one of a player's teams (then without
members and name changes).

| Member | Meaning |
|---|---|
| `CompetitionCount`, `GetCompetition(index)` | the competitions it played, in the API's order, oldest first (`ETF2LTeamCompetition`) |
| `GetNewestCompetition(bool seasonsOnly = false)` | the one with the highest id, or with `seasonsOnly` the newest season (`IsSeason`); null when it never played one |
| `MemberCount`, `GetMember(index)` | the roster (`ETF2LTeamMember`); only from `ETF2LTeam.Fetch` |
| `NameChangeCount`, `GetNameChange(index)` | earlier names (`ETF2LNameChange`); only from `ETF2LTeam.Fetch` |
| `GetTag`, `GetHomepage` | |
| `GetServer` | the address of the team's game server |
| `GetIrcChannel`, `GetIrcNetwork` | |

A team has no type of its own in `ETF2LTeam.Fetch`, and its competitions there carry no type
either. To learn it, take the id of its newest competition (`GetNewestCompetition().Id`), ask for
that competition with `ETF2LCompetition.Fetch` and read its `GetTeamType`, as etf2l-team does.

### ETF2LTeamMember < ETF2LPlayerInfo

A player on a team's roster.

| Member | Meaning |
|---|---|
| `Role` | an `ETF2LRole` |
| `GetRole` | the role as the API names it: `"Leader"`, `"Deputy"`, `"Member"`, `"Coach"`, `"Buddy"`, `"Inactive"` |

### ETF2LTeamCompetition < ETF2LCompetition

A competition a team played, in a team or in the teams of a player, with the division it played
in. It has the members of `ETF2LCompetition` that the API sends here: `Id`, `IsSeason`,
`GetName` and `GetCategory`.

| Member | Meaning |
|---|---|
| `Division` | an `ETF2LDivision`; never null, `Tier` -1 for a competition without divisions |

### ETF2LDivision

| Member | Meaning |
|---|---|
| `Id` | the division id; 0 in a team's or player's competitions, where the API does not send it |
| `Tier` | 0 is the highest; -1 without a division (cups) |
| `SkillContribution` | what a match in it adds to a player's skill; 0 without a division |
| `GetName` | such as `"Premiership"`; false without a division |

### ETF2LNameChange

| Member | Meaning |
|---|---|
| `Time` | when the name changed |
| `GetFrom`, `GetTo` | the old and the new name |

## Transfers

### ETF2LTransferList < ETF2LList

Newest first. `Get(index)` returns an `ETF2LTransfer`.

### ETF2LTransfer

A player joining or leaving a team.

| Member | Meaning |
|---|---|
| `Time` | when it happened |
| `Joined` | true for joining, false for leaving |
| `Team` | the team (`ETF2LTeamInfo`), never null |
| `Player` | the player (`ETF2LPlayerInfo`); only in a team's transfers, null in a player's own |
| `By` | who made the transfer (`ETF2LPlayerInfo`), null when the API names nobody |
| `GetType` | `"joined"` or `"left"` |

## Matches

### ETF2LMatchList < ETF2LList

Newest first. `Get(index)` returns an `ETF2LMatch`. The lists of `FetchResultsOfPlayer`,
`FetchResultsOfTeam` and `FetchResultsOfCompetition` hold only played matches; the others hold
played matches and matches still to play.

### ETF2LMatch

A match, played or still to play: in a list, or with its details from `ETF2LMatch.Fetch`.

| Member | Meaning |
|---|---|
| `Id` | the match id |
| `Time` | when it is or was scheduled; 0 when not scheduled |
| `Week`, `GetRound` | the week, and the round's name (`"Week 5"`, `"Semi-Final"`) |
| `Played` | true when it has a result |
| `Score1`, `Score2` | rounds or maps the first and second team won; 0 while not played |
| `DefaultWin` | true when not played and given to one team |
| `Merced` | only in a player's results: the player played as a merc |
| `Submitted` | when the result was submitted; 0 when the API does not tell |
| `Team1`, `Team2` | the teams (`ETF2LTeamInfo`); null for a side not decided yet |
| `Competition` | an `ETF2LCompetition`, never null |
| `Division` | an `ETF2LDivision`; null when the answer has none |
| `MapCount`, `GetMap(index, buffer, maxlength)` | the maps |
| `GetUrl` | the match page on etf2l.org; not in every list |

Only from `ETF2LMatch.Fetch`:

| Member | Meaning |
|---|---|
| `PlayerCount`, `GetPlayer(index)` | who played (`ETF2LMatchPlayer`) |
| `MapResultCount`, `GetMapResult(index)` | the result per map (`ETF2LMapResult`) |
| `DemoCount`, `GetDemo(index)` | the demos (`ETF2LDemo`, without id, match id, owner name and file) |
| `ByeWeek` | true for a bye week |

### ETF2LMapResult

| Member | Meaning |
|---|---|
| `Order` | the map's place in the match, from 1 |
| `Score1`, `Score2` | rounds of the first and second team |
| `GoldenCap` | true when decided by a golden cap |
| `LogCount`, `GetLog(index)` | the logs.tf logs (`ETF2LLog`) |
| `GetMap` | |

### ETF2LLog

| Member | Meaning |
|---|---|
| `Id` | the log id on logs.tf |
| `SubmittedBy` | the ETF2L player id of who submitted it |
| `GetUrl` | |

## Competitions and tables

### ETF2LCompetition

In the competition list, from `ETF2LCompetition.Fetch`, or as a match names its competition.

| Member | Meaning |
|---|---|
| `Id` | |
| `Archived` | true when over and archived; not in a match |
| `IsSeason` | true when the category contains `Season` (`"6v6 Season"`, `"Highlander Season"`); cups are not |
| `GetName` | |
| `GetCategory` | such as `"6v6 Season"` or `"Fun Cup"` |
| `GetTeamType` | such as `"6v6"` or `"Highlander"` |
| `GetDescription` | not in a match |
| `MapCount`, `GetMap(index, buffer, maxlength)` | the map pool; only from `ETF2LCompetition.Fetch` |
| `MaxTeams`, `SignedUpTeams` | the sign-ups; only from `ETF2LCompetition.Fetch` |

### ETF2LCompetitionList < ETF2LList

Newest first. `Get(index)` returns an `ETF2LCompetition`.

### ETF2LCompetitionTeamList < ETF2LList

The teams that take or took part in a competition. `Get(index)` returns an `ETF2LTeamInfo`.

### ETF2LTable < ETF2LList

The tables of a competition as one list without pages: the rows of one division after the other,
each division in the order of its table. `Get(index)` returns an `ETF2LTableRow`.

### ETF2LTableRow

| Member | Meaning |
|---|---|
| `TeamId`, `GetTeamName`, `GetCountry` | the team |
| `Position` | the place in its division's table, from 1 |
| `DivisionId`, `GetDivisionName` | the division |
| `Dropped` | true when the team was dropped |
| `MapsPlayed`, `MapsWon`, `MapsLost` | |
| `GoldenCapsWon`, `GoldenCapsLost` | |
| `PenaltyPoints`, `Score`, `Byes`, `SeededPoints` | |
| `Placement` | the final placement (1 to 3) once the season is over, else 0 |

## Bans

### ETF2LBanList < ETF2LList

Newest first. `Get(index)` returns an `ETF2LBan`.

### ETF2LBan

A ban, in the ban list or in a player's bans.

| Member | Meaning |
|---|---|
| `Start`, `End` | when it starts and ends |
| `Expired` | true when over: its end has passed (an end of 0 counts as passed), or ETF2L lifted it early |
| `GetReason` | |
| `GetName`, `GetSteamId64`, `GetSteamId3`, `GetProfileUrl` | the banned player and their Steam profile page; only in the ban list. `GetSteamId3` is without brackets: `U:1:896222182` |

A ban that has not started yet is not `Expired`; `ETF2LPlayer.Banned` checks `Start` too.

## Demos

### ETF2LDemoList < ETF2LList

Newest first. `Get(index)` returns an `ETF2LDemo`.

### ETF2LDemo

A demo uploaded to ETF2L: in the demo list, or as a match names its demos.

| Member | Meaning |
|---|---|
| `Id`, `MatchId` | the demo, and the match it shows |
| `Time` | when it was uploaded |
| `Stv`, `FirstPerson` | a SourceTV demo, a first person demo |
| `Downloads` | |
| `Pruned` | true when archived and no longer downloadable |
| `OwnerId`, `GetOwnerName` | the uploader's ETF2L player id and name |
| `GetDownloadUrl` | |
| `GetFile`, `GetExtension` | the file name without extension, and the extension |

## Recruitment

### ETF2LRecruitmentList < ETF2LList

Newest first. `Get(index)` returns an `ETF2LRecruitment`.

### ETF2LRecruitment

A player looking for a team, or a team looking for players.

| Member | Meaning |
|---|---|
| `Id` | |
| `PlayerId` | the player looking for a team; 0 in a team's post |
| `TeamId` | the team looking for players; 0 in a player's post |
| `ClassCount`, `GetClass(index, buffer, maxlength)` | the classes looked for or offered |
| `CommentCount` | |
| `GetName` | the player or team |
| `GetSkill` | such as `"Mid"` or `"High"` |
| `GetTeamType` | such as `"6v6"` |
| `GetSteamId64` | the author |
| `GetUrl` | the post on etf2l.org |

## Whitelists

### ETF2LWhitelistList < ETF2LList

One list without pages. `Get(index)` returns an `ETF2LWhitelist`.

### ETF2LWhitelist

| Member | Meaning |
|---|---|
| `LastChange` | when it last changed |
| `GetName` | its title, such as `"ETF2L Season 22"` |
| `GetFilename` | the file name without extension, such as `"etf2l_whitelist_6v6"` |

## Low-level natives

The `Fetch` methods call these. Call them yourself only with a callback type that fits the
endpoint: the callback gets the object the endpoint's `Fetch` method would get.

```sourcepawn
native void ETF2L_Request(ETF2LEndpoint endpoint, const char[] id, ETF2LQuery query, Function callback, any data = 0,
                          int maxAge = ETF2L_MAXAGE_DEFAULT);
native void ETF2L_RequestPlayers(ArrayList steamIds64, Function callback, any data = 0,
                                 int maxAge = ETF2L_MAXAGE_DEFAULT);
stock void ETF2L_RequestById(ETF2LEndpoint endpoint, int id, ETF2LQuery query, Function callback, any data,
                             int maxAge);
```

- `ETF2L_Request`: `id` is the id in the request's path: a positive number in digits only, for
  the player endpoints an ETF2L player id or a SteamID in any form, empty for requests without
  one.
- `ETF2L_RequestPlayers`: what `ETF2LPlayerList.Fetch` calls; `callback` is an
  `ETF2LPlayerListCallback`.
- `ETF2L_RequestById`: `ETF2L_Request` for the endpoints whose id is a number. It has no default
  arguments.

`ETF2LEndpoint` names each API request:

```sourcepawn
enum ETF2LEndpoint {
	ETF2LEndpoint_Bans = 0,           // GET /bans
	ETF2LEndpoint_Competitions,       // GET /competition/list
	ETF2LEndpoint_Competition,        // GET /competition/<id>
	ETF2LEndpoint_CompetitionTeams,   // GET /competition/<id>/teams
	ETF2LEndpoint_CompetitionResults, // GET /competition/<id>/results
	ETF2LEndpoint_CompetitionMatches, // GET /competition/<id>/matches
	ETF2LEndpoint_CompetitionTables,  // GET /competition/<id>/tables
	ETF2LEndpoint_Demos,              // GET /demos
	ETF2LEndpoint_Matches,            // GET /matches
	ETF2LEndpoint_Match,              // GET /matches/<id>
	ETF2LEndpoint_Player,             // GET /player/<id>
	ETF2LEndpoint_PlayerTransfers,    // GET /player/<id>/transfers
	ETF2LEndpoint_PlayerResults,      // GET /player/<id>/results
	ETF2LEndpoint_RecruitmentPlayers, // GET /recruitment/players
	ETF2LEndpoint_RecruitmentTeams,   // GET /recruitment/teams
	ETF2LEndpoint_Team,               // GET /team/<id>
	ETF2LEndpoint_TeamTransfers,      // GET /team/<id>/transfers
	ETF2LEndpoint_TeamResults,        // GET /team/<id>/results
	ETF2LEndpoint_TeamMatches,        // GET /team/<id>/matches
	ETF2LEndpoint_Whitelists,         // GET /whitelists
	ETF2LEndpoint_Count
}
```

`ETF2LEndpoint_Count` is the number of endpoints, not one; passing it is a native error.

The etf2l-api plugin registers the library `etf2l-api`, and the include declares the dependency
on it, required unless `REQUIRE_PLUGIN` is undefined. Included with `REQUIRE_PLUGIN` undefined, it marks
these natives optional: `ETF2L_Request`, `ETF2L_RequestPlayers`, `ETF2L_GetApiStatus`, the eight `ETF2LObject` methods,
and `ETF2LQuery`'s constructor, `SetString`, `SetInt`, `AddString` and `AddInt`. See
[As an optional dependency](getting-started.md#as-an-optional-dependency).

## The plugin's status

`ETF2L_GetApiStatus` tells what the plugin is doing, for diagnostics such as the report of
[etf2l-feedback](../../etf2l-feedback/). It answers at once, without a callback. It counts the
stored answers by reading their directory, so call it when someone asks, not every frame.

```sourcepawn
enum struct ETF2LApiStatus {
	int queued;        // requests waiting to be sent
	int inFlight;      // requests on their way to the API
	int rateLimitLeft; // requests left in the rate limit, as the API's last answer said; -1 when none said
	int waitSeconds;   // seconds until sending goes on after the rate limit was used up; 0 while sending
	bool isFailing;    // whether the last request failed
	int storedAnswers; // answers stored in data/etf2l-api/cache/
}

native void ETF2L_GetApiStatus(any[] status, int size = sizeof(ETF2LApiStatus));
```

A plugin compiled against an older include, with fewer fields, gets the fields it has. A size
below 1 is a native error.

```sourcepawn
ETF2LApiStatus status;
ETF2L_GetApiStatus(status, sizeof(status));
PrintToServer("%d queued, %d on their way, %d left in the rate limit", status.queued, status.inFlight,
              status.rateLimitLeft);
```

## How answers differ from the API's JSON

The objects read the same way whichever way the API sends a field:

- Lists are lists, however the API sends their pages.
- The competitions of a team and the whitelists are lists, not objects keyed by id or name; each
  competition has its id as `id` and its name as `name`, each whitelist its title as `name`.
- The tables of a competition are one list, division after division, each row with its
  `Position` in its division.
- A match in the matches of a competition has its score where every other match has it.
- A recruitment post has the id of its player or team.
- A missing or null field reads as 0, false, an empty string or a null object; a division's
  `Tier` as -1.
