# etf2l-api

The `etf2l-api` plugin connects SourceMod plugins to the [ETF2L API](https://api.etf2l.org/). It
does nothing on its own: other plugins ask it for players, teams, matches, competitions and
everything else the API offers, and get the answers as typed objects.

Install it when another plugin needs it. In this repository those are
[etf2l-team](../etf2l-team/), [etf2l-division](../etf2l-division/) and
[etf2l-maps](../etf2l-maps/).

## Contents

- [Why it exists](#why-it-exists)
- [Requirements](#requirements)
- [Installation](#installation)
- [Features](#features)
- [The locked API URL](#the-locked-api-url)
- [Stored answers on disk](#stored-answers-on-disk)
- [When the API is down or busy](#when-the-api-is-down-or-busy)
- [Console variables](#console-variables)
- [Troubleshooting](#troubleshooting)
- [For plugin developers](#for-plugin-developers)
- [More documentation](#more-documentation)

## Why it exists

The ETF2L API allows **60 requests per minute**, and that limit is shared by everyone behind the
same IP address. On a game server host that runs several servers, the limit is often used up.
If every plugin talked to the API by itself, they would compete for those requests, ask for the
same team several times, and each would need its own HTTP and JSON code.

This plugin is the one place that talks to the API:

- It keeps every answer on disk and hands it out again while it is fresh enough.
- When two plugins ask for the same thing at the same time, it sends one request for both.
- It paces requests by the API's rate limit headers and waits out a refusal.
- When the API is down, it hands out the last answer it has, so team admins and menus keep
  working through an outage.

Plugins see none of this. They call a `Fetch` method and get a callback.

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| [SteamWorks](https://github.com/alliedmodders/SM-SteamWorks) 1.2.167 or later | yes | Sends the HTTP requests through Steam's HTTP client. |
| [SMJansson](https://github.com/davenonymous/SMJansson) | yes | Reads the JSON answers. |
| [etf2l](../etf2l/) plugin | no | Gives its log lines the shared ETF2L log level (`sm_etf2l_log_level`) and the `[ETF2L]` prefix. |

Requests go through Steam's HTTP client, so while the server is not connected to Steam every
request fails as if the network were down.

## Installation

1. Install the SteamWorks and SMJansson extensions.
2. Copy `addons/sourcemod/plugins/etf2l-api.smx` of the [release archive](../README.md#quick-start) to
   `addons/sourcemod/plugins/`.
3. Copy `translations/etf2l-common.phrases.txt`, shared with the other ETF2L plugins, to
   `addons/sourcemod/translations/`, for the message of the cvar lock.
4. Restart the server, or change the map.

On its first start the plugin writes `cfg/sourcemod/etf2l-api.cfg` with its cvars. It creates the
directory `addons/sourcemod/data/etf2l-api/` with two subdirectories: `cache/` for the stored
answers and `tmp/` for answers on their way from Steam's HTTP client to the plugin, whose leftovers
of this server are deleted at every plugin start.

The plugin has no commands, no menus and no admin overrides. Its only phrase is the cvar lock's
message on the server console, from `translations/etf2l-common.phrases.txt`, shared with the other
ETF2L plugins.

## Features

- Every endpoint of the ETF2L API v2: players (also several at once), teams, transfers, matches,
  results, competitions with their teams and tables, bans, demos, recruitment posts and
  whitelists.
- Typed objects with properties, such as `team.MemberCount` or `match.Score1`, so plugins need no
  JSON.
- Answers stored on disk per request, used again while they are young enough.
- Stale answers as a fallback when the API fails.
- One shared request for plugins that ask for the same thing.
- Pacing by `X-RateLimit-Remaining`, and a wait for the reset after a `429 Too Many Requests`.
- A locked API URL, so nobody can point the plugins at another server while the server runs.

## The locked API URL

Plugins trust the API's answers; etf2l-team even decides admin rights by them. Therefore
`sm_etf2l_api_url` keeps the value it has at the first config execution after the plugin loaded.
Any later change, from the console, RCON or an admin, is reverted and logged as an error:

```
] sm_etf2l_api_url "https://evil.example"
L 11/27/2026 - 20:15:03: [etf2l-api.smx] [ERROR] [ETF2L] Refused to change sm_etf2l_api_url to "https://evil.example": it is locked to "https://api.etf2l.org" until the plugin is reloaded or the server restarts
```

That is the line in the shared `etf2l_<date>.log`, with the etf2l plugin loaded (without it, the
line has no `[ETF2L]`). SourceMod's error log gets the same message.

To change the URL, edit `cfg/sourcemod/etf2l-api.cfg` and restart the server.

Reloading the plugin (`sm plugins reload etf2l-api`) starts the lock over: the plugin's config is
executed again, and the URL is locked at the value it then has. A plugin cannot keep a lock across
its own unload. Only admins who may reload plugins can start the lock over this way, and they can
replace plugins anyway.

## Stored answers on disk

Every answer, a "not found" included, is stored as a file in
`addons/sourcemod/data/etf2l-api/cache/`, one file per request.

- A request with a max age gets the stored answer as long as it is younger than that. The API is
  not asked.
- When the API fails, a stored answer stands in, however old it is.
- An answer that lacks what was asked for counts as a failure and is not stored, so it never
  replaces a good stored answer.
- A stored answer that is not what the API sends, such as a file edited by hand, is logged and
  ignored, and the API is asked again.
- Players asked for several at once are stored one by one, as if each had been asked for alone.
- At every map start, answers that were not fetched again for `sm_etf2l_api_cache_days` days are
  deleted.

Files are named after the request, with every character other than letters, digits, `-`, `.` and
`=` replaced by `_`: `team_8081.json` for `GET /team/8081`,
`team_8081_matches_limit=5.json` for `GET /team/8081/matches?limit=5` and
`player_76561198014256258.json` for a player. To force a fresh request, delete the file. To start
over, delete the whole `cache/` directory while the server is stopped.

The details, such as how the queue and the rate limit work, are in
[docs/caching.md](docs/caching.md).

## When the API is down or busy

| Situation | What plugins get |
|---|---|
| The API answers. | The fresh answer (`OK`). |
| The stored answer is young enough. | The stored answer (`OK`), without a request. |
| The API fails (timeout, error, no network, an answer that is not what it sends) and an answer is stored. | The stored answer, marked as stale (`Stale`). |
| The API fails and a "not found" is stored. | `NotFound`, however old it is. |
| The API fails and nothing is stored. | A failure (`Failed`). |
| The API refuses twice with its rate limit and nothing is stored. | `RateLimited`. |
| ETF2L does not know the player, team, competition or match. | `NotFound`. |

Requests for several players at once work a little differently; see
[Several players at once](docs/getting-started.md#several-players-at-once).

Failures to reach the API are logged when they start and when the API answers again, not once per
request, so an outage does not flood the log. An answer that is not what the API sends, and a
request given up after its second refusal, are logged one by one. Every log line is listed in
[docs/caching.md](docs/caching.md#failures-and-logging).

## Console variables

In `cfg/sourcemod/etf2l-api.cfg`, written on first start, except `sm_etf2l_api_version`.

| Cvar | Default | Range | Description |
|---|---|---|---|
| `sm_etf2l_api_url` | `https://api.etf2l.org` | | The base URL of the API; a trailing `/` is ignored. **Locked** after the first config execution, see [The locked API URL](#the-locked-api-url). |
| `sm_etf2l_api_timeout` | `10` | 1 to 120 | Seconds to wait for an answer. A change applies to the next request sent. |
| `sm_etf2l_api_maxage` | `3600` | 0 or more | Seconds a stored answer is used instead of asking again, for requests that do not say how fresh they need it. `0` always asks. A change applies to the next request made. |
| `sm_etf2l_api_cache_days` | `30` | 0 to 3650 | Days a stored answer is kept without being fetched again. `0` keeps everything. Applies at the next map start. |
| `sm_etf2l_api_version` | the version | | The plugin's version, set by the plugin when it loads; not written to the config file. |

The plugins that use the API decide how fresh their data must be. etf2l-division, for example,
uses a player's stored answer for up to 7 days (`sm_etf2l_division_maxage`), while etf2l-team
asks for its team at every map change. `sm_etf2l_api_maxage` only applies to requests that do not
say.

## Troubleshooting

**Every request fails.** Check that the server is connected to Steam (`status` shows a Steam ID
for the server) and that the SteamWorks extension is loaded (`sm exts list`). Requests go through
Steam's HTTP client, which also checks HTTPS certificates against Steam's own CA store. Without
Steam the log says:

```
The request team/8081 to the ETF2L API could not be created (is the server connected to Steam?). Further failures are not logged until the API answers again.
```

When the plugin cannot create `addons/sourcemod/data/etf2l-api/tmp/`, the log says so at the
plugin's start, and every answer of the API with content fails: plugins get stored answers, young
enough or as `Stale`, and "not found" still arrives as `NotFound`, but nothing new. Check the
permissions of `addons/sourcemod/data/`.

**Answers are old.** That is by design while the API fails: the log says so when the failures
start. Otherwise the plugin that asks chose a long max age; see its cvars.

**The log says the URL was refused.** Someone changed `sm_etf2l_api_url` after the start. Edit the
config file and restart the server instead.

**Rate limited.** Other servers behind the same IP address share the 60 requests per minute.
Raise the max age cvars of the plugins that ask (such as `sm_etf2l_maps_maxage`), so they ask
less often.

## For plugin developers

Plugins include `scripting/include/etf2l-api.inc` (library `etf2l-api`):

```sourcepawn
#include <sourcemod>
#include <etf2l-api>

void ShowRoster(int teamId)
{
	ETF2LTeam.Fetch(teamId, OnTeam);
}

void OnTeam(ETF2LStatus status, ETF2LTeam team, any data)
{
	if (status != ETF2LStatus_OK && status != ETF2LStatus_Stale)
	{
		return;
	}
	for (int i = 0; i < team.MemberCount; i++)
	{
		char name[ETF2L_NAME_LENGTH];
		team.GetMember(i).GetName(name, sizeof(name));
		PrintToServer("%s", name);
	}
}
```

## More documentation

- [Getting started](docs/getting-started.md): requests, statuses, object lifetime, queries,
  pages and worked examples.
- [Reference](docs/reference.md): every `Fetch` method, callback, object, query, enum and
  constant, and `ETF2L_GetApiStatus`, the plugin's queue, rate limit and stored answers.
- [Caching and the rate limit](docs/caching.md): what happens between `Fetch` and the callback,
  and every log line.
