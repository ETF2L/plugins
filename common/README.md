# common

No plugin: the stocks several ETF2L plugins share, with the gamedata and the phrases some of them
need. A plugin compiles the stocks it includes into itself, so nothing of `common/` runs on its own.

## Includes

All in `scripting/include/etf2l-common/`, each with its own prefix:

| Include | Prefix | Holds |
|---|---|---|
| `clientinfo.inc` | `ClientInfo_` | The humans on the server (connected or in game), whether a client came through Steam Datagram Relay, a player's SteamID64 and the player of one |
| `cvarlock.inc` | `CvarLock_` | The lock of the cvars that grant power: guarded cvars keep their values from the first config execution; a change is reverted, logged and reported on the server console |
| `dates.inc` | `Dates_` | Dates in the player's language: a day, a day with weekday and time, a date, a long date, how long ago |
| `addresses.inc` | `Addresses_` | The address of a variable a gamedata file names, also where 64-bit Windows code holds only its displacement (the entry `<name>::displacement`) |
| `detours.inc` | `Detours_` | Detours by gamedata name with a callback before, after or both, required (the plugin fails to load without them) or tried (a missing feature is logged) |
| `directories.inc` | `Directories_` | A directory created with every missing parent, in the mode the plugin passes (`DIRECTORIES_MODE_PRIVATE` or `DIRECTORIES_MODE_SHARED`) |
| `duration.inc` | `Duration_` | Durations as `mm:ss`, from an hour on `h:mm:ss` |
| `game.inc` | `Game_` | `TEAM_RED` and `TEAM_BLU`, a team's opponent, whether the teams switched sides, the objective resource |
| `math.inc` | `Math_` | Minimum, maximum, absolute value |
| `secrets.inc` | `Secrets_` | Whether a cvar holds a secret: a secret word in its name or the protected flag |
| `serverinfo.inc` | `ServerInfo_` | The loaded plugins, the running extensions and their files, whether smcrypto can hash them |
| `strings.inc` | `Strings_` | Suffixes, lower case, line breaks, cutting UTF-8 text, a directory in one spelling, URL encoding |
| `tempfiles.inc` | `TempFiles_` | Temp files marked by plugin and server, and removing those an earlier run left behind |

The answers that arrive after their command (`ETF2LAsker`) are messages and live in etf2l.inc, in
`etf2l/scripting/include/etf2l/asker.inc`.

## What a plugin ships with them

| Using | Ships | Loads |
|---|---|---|
| `serverinfo.inc` | `gamedata/etf2l-common.games.txt` | - |
| `cvarlock.inc`, `dates.inc`, `ETF2L_AnswerLines` of etf2l.inc | `translations/etf2l-common.phrases.txt` | `LoadTranslations("etf2l-common.phrases")` |

The phrases are named `ETF2L common: ...`, so that they never clash with a plugin's own. CI packs
`common/`'s gamedata and translations into the release like a plugin's.

## Requirements

- `game.inc` includes SDKTools and `detours.inc` DHooks; the plugin needs those extensions.
- `cvarlock.inc`, `detours.inc` and `tempfiles.inc` log and print through etf2l.inc, with the etf2l
  plugin optional.

## Tests

`tests/test_etf2l_common.sp` runs on sm-runner with the etf2l plugin, one test file per include in
`tests/test_etf2l_common/`; CI runs it as the matrix entry `common` of its `smrunner` job. Not
tested: `detours.inc` (smrunner cannot load DHooks), the teams switched and objective resource of
`game.inc` (no game rules or entities), and the lists of `serverinfo.inc`, which etf2l-feedback's
tests cover.
