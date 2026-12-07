# etf2l-feedback: the report

This page describes every section of the report and where its lines come from, so that whoever
reads a bug report knows what each line means and what it cannot show. The report is Markdown: a
heading per section and the section's lines in a fenced `text` block, `(none)` for an empty one.

## Contents

- [Header](#header)
- [Versions and platform](#versions-and-platform)
- [Game version](#game-version)
- [Plugins](#plugins)
- [Plugins that failed to load](#plugins-that-failed-to-load)
- [Extensions](#extensions)
- [sm exts list](#sm-exts-list)
- [ETF2L cvars](#etf2l-cvars)
- [ETF2L state](#etf2l-state)
- [Logs](#logs)
- [What is masked and what is not](#what-is-masked-and-what-is-not)

## Header

```
# etf2l-feedback report

Written 2026-12-06 20:41:07 by etf2l-feedback 1.1.0. Check it for anything private before you post it.
```

The time is the server's local time. The version is that of etf2l-feedback, which every plugin of
the same release shares.

## Versions and platform

```
ETF2L plugins:  1.1.0
SourceMod:      1.12.0.7165
Metamod:Source: 1.12.0-dev+1219
Platform:       32-bit
Map:            cp_sunshine
Tick rate:      66
Clients:        13 of 25
Server time:    2026-12-06 20:41:07 +0100
```

- `ETF2L plugins` is the release of etf2l-feedback. A plugin of another release shows its own
  version under [Plugins](#plugins).
- `SourceMod` and `Metamod:Source` are the cvars `sourcemod_version` and `metamod_version`;
  `(no such cvar)` when one is missing.
- `Platform` comes from `gamedata/etf2l-common.games.txt`. Without that file, or with one that
  does not know the platform, the line is `unknown:` with the reason.
- `Clients` counts every connected client, bots and SourceTV included, of `MaxClients`.

## Game version

The output of the engine's `version` command: the game's build and network patch version, which
tells whether the server is up to date.

## Plugins

One line per loaded plugin, in SourceMod's order:

```
etf2l-api.smx [running] "ETF2L API" (1.1.0) by ETF2L Contributors, davenonymous, sha256 4f0c...e91a
```

The status is SourceMod's: `running`, `paused`, `error`, `failed` and so on. The SHA-256 is that
of the file in `addons/sourcemod/plugins/`, from the smcrypto extension; `-` without smcrypto, with
`--no-hashes`, for a file that could not be read and for one not hashed within 15 seconds. Compare
it with `sha256sums.txt` of the release to see whether a plugin is the released one.

## Plugins that failed to load

A plugin that fails while it loads has no handle in SourceMod, so it is missing from
[Plugins](#plugins). Its error is here, as the lines after `Errors:` of `sm plugins list`:

```
etf2l-team.smx: Could not find required plugin "etf2l-api"
```

## Extensions

One line per running extension: its name, the file SourceMod loaded for it and its SHA-256, sorted
by name:

```
getopt.ext addons/sourcemod/extensions/getopt.ext.so, sha256 9b1e...07c2
sdktools.ext addons/sourcemod/extensions/sdktools.ext.2.tf2.so, sha256 c3d4...8a10
```

SourceMod gives plugins no list of its extensions. The plugin asks SourceMod about every extension
file in `extensions/` (32-bit) or `extensions/x64/` (64-bit), which the gamedata file tells, and
names the file SourceMod's lookup order picks for each running one. Without the gamedata file the
section says why it lists nothing.

## sm exts list

The output of `sm exts list`: every extension with its version and description, and the ones that
failed to load with their errors, which the [Extensions](#extensions) section cannot show.

## ETF2L cvars

Every cvar whose name starts with `sm_etf2l_`, sorted, with its value in quotes:

```
sm_etf2l_api_url "<set>"
sm_etf2l_log_level "info"
sm_etf2l_sourcetv_demostf_apikey "<set>"
sm_etf2l_team_id "8081"
```

A cvar is masked when it is protected (`FCVAR_PROTECTED`), as `sm_etf2l_api_url` is, or when its
name holds `password`, `passwd`, `key`, `token` or `secret` in any case, as the demos.tf API key's
does. A masked cvar shows `<set>` or `<empty>`.

## ETF2L state

```
etf2l:                  running
etf2l-tournament-state: match running, 3 rounds played, time left 412 seconds
etf2l-api:              0 queued, 1 on their way, rate limit left 54, wait 0 seconds, not failing, 312 stored answers
```

- `etf2l`: `running` or `not loaded`.
- `etf2l-tournament-state`: `not loaded`, `ready-up countdown`, `no match`, or a running match with
  its rounds played and the seconds left on the time limit (`-1` when there is none or the first
  round has not started).
- `etf2l-api`: `not loaded`, or its status from `ETF2L_GetApiStatus` (see
  [the plugin's status](../../etf2l-api/docs/reference.md#the-plugins-status)): the requests waiting
  and on their way, what the API's rate limit has left (`-1` before an answer said), the seconds
  until sending goes on after the limit was used up, whether the last request failed, and the
  answers stored on disk. An etf2l-api of an older release, without that native, shows
  `running, too old to tell its status`.

## Logs

The last 50 lines of today's shared ETF2L log, `addons/sourcemod/logs/etf2l_<date>.log`, and of
today's SourceMod error log, `addons/sourcemod/logs/errors_<date>.log`. A file that does not exist
shows `(no file <path>)`. Set `sm_etf2l_log_level debug` and reproduce the problem before you write
the report to get more of the ETF2L plugins' lines.

## What is masked and what is not

Masked: `sm_etf2l_*` cvars that are protected or have a secret word in their name, such as the
demos.tf API key. Not in the report at all: RCON and
server passwords and every other cvar of the server.

Not masked: the log lines. They can hold player names, SteamIDs and IP addresses. Read the report
before you post it, and cut what you do not want public.
