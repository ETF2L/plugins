# etf2l-feedback

The `etf2l-feedback` plugin writes a report about the server for bug reports. One command,
`sm_etf2l_feedback`, collects what a bug report about the ETF2L plugins needs: the versions and the
platform, every loaded plugin and running extension, the plugins that failed to load, the
`sm_etf2l_*` cvars with secrets masked, the state of the other ETF2L plugins and the last lines of
the logs. The report is Markdown, ready to paste into a
[bug report](https://github.com/ETF2L/plugins/issues/new/choose), which asks for it.

> Status: new. Tested with sm-runner; not yet run on a live server with smcrypto.

## Contents

- [Why it exists](#why-it-exists)
- [Examples](#examples)
- [Requirements](#requirements)
- [Installation](#installation)
- [The report](#the-report)
- [Commands](#commands)
- [Admin overrides](#admin-overrides)
- [More documentation](#more-documentation)

## Why it exists

Most bug reports start with questions back: which version, which SourceMod, which other plugins,
what does the log say. A missing extension or a plugin that failed to load explains many of them,
and both are easy to overlook. This plugin answers those questions in one go, the same way on every
server, so the report shows the problem instead of a guess about the setup.

## Examples

**From the server console.** The command answers at once; the report follows on the next frame,
printed to the console and written to a file:

~~~
sm_etf2l_feedback
[ETF2L|Feedback] Writing the report to addons/sourcemod/logs/etf2l_feedback_20261206-204107.txt, it follows in a moment.
# etf2l-feedback report

Written 2026-12-06 20:41:07 by etf2l-feedback 1.1.0. Check it for anything private before you post it.

## Versions and platform

```text
ETF2L plugins:  1.1.0
SourceMod:      1.12.0.7165
Metamod:Source: 1.12.0-dev+1219
Platform:       32-bit
Map:            cp_sunshine
Tick rate:      66
Clients:        13 of 25
Server time:    2026-12-06 20:41:07 +0100
```
...
[ETF2L|Feedback] Report written to addons/sourcemod/logs/etf2l_feedback_20261206-204107.txt. Paste it into your bug report.
~~~

**With smcrypto,** the report waits for the SHA-256 of every plugin and extension file, which takes
a moment longer. `sm_etf2l_feedback --no-hashes` skips them.

**Over RCON,** whose answer ends with the command, you get only the first line, with the file's
path. The report is written after the command ends, because the console output of `version`,
`sm plugins list` and `sm exts list`, which it includes, cannot be read while a command runs. Get
the file from the server, or run the command in the server console.

**From a player's console or chat,** a root admin gets the path at once and `Report written to
...` in chat once the file is there; the report itself is not sent to the player:

```
!etf2l feedback
[ETF2L|Feedback] Writing the report to addons/sourcemod/logs/etf2l_feedback_20261206-204107.txt, it follows in a moment.
[ETF2L|Feedback] Report written to addons/sourcemod/logs/etf2l_feedback_20261206-204107.txt. Paste it into your bug report.
```

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command lines of `sm_etf2l_feedback` and `sm_etf2l feedback`. |
| `gamedata/etf2l-common.games.txt` | no | Tells whether the server runs 32-bit or 64-bit, and with it where the extensions are. Without it the report says so and lists no extension files. |
| [smcrypto extension](https://github.com/ETF2L/sm-crypto) | no | The SHA-256 of every plugin and extension file. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l feedback`, and the shared prefix, colors and log level. |
| [etf2l-api](../etf2l-api/), [etf2l-tournament-state](../etf2l-tournament-state/) | no | Their state goes into the report when they run. |

## Installation

1. Install the getopt extension, and smcrypto for the SHA-256 of the files.
2. Copy from the [release archive](../README.md#quick-start) to `addons/sourcemod/`:

   ```
   addons/sourcemod/plugins/etf2l-feedback.smx
   addons/sourcemod/gamedata/etf2l-common.games.txt
   addons/sourcemod/translations/etf2l-feedback.phrases.txt
   ```

   The phrases have every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour)).
3. Load the plugin or change the map. It has no config file.

## The report

The report goes to `addons/sourcemod/logs/etf2l_feedback_<date>-<time>.txt`, a new file each time.
Asked from the server console or RCON, it is printed in the server console as well. It is written
on a later frame than the command: the next one, or once the files are hashed. It has a heading and a fenced
block per section:

| Section | What it holds |
|---|---|
| Versions and platform | The version of the ETF2L plugins, SourceMod and Metamod:Source, 32-bit or 64-bit, the map, the tick rate, the clients and the server's time. |
| Game version | The output of the `version` command. |
| Plugins | Every loaded plugin: file, status, name, version, author and SHA-256. |
| Plugins that failed to load | The errors of `sm plugins list`. |
| Extensions | Every running extension with the file SourceMod loaded and its SHA-256. |
| sm exts list | The output of `sm exts list`, with the extensions that failed to load. |
| ETF2L cvars | Every `sm_etf2l_*` cvar and its value. Protected cvars, and those with a secret word such as `key` or `password` in their name, show only `<set>` or `<empty>`. |
| ETF2L state | Whether the etf2l plugin runs; the state of the match from etf2l-tournament-state; the queue, rate limit and stored answers of etf2l-api. |
| Last 50 lines of the logs | The ends of today's shared ETF2L log and SourceMod error log. |

The logs can hold player names, SteamIDs and addresses. Read the report before you post it, and cut
what you do not want public. [docs/report.md](docs/report.md) describes every line.

One report is written at a time. Until it is written, the command answers
`A report is being written already, try again in a moment.` Hashing that takes longer than 15
seconds is given up: the files not hashed by then show `-`, and a warning goes to the log.

## Commands

```
# sm_etf2l_feedback [options]
# Writes a report about the server for bug reports

## Options
   -n, --no-hashes  Leave out the SHA-256 of the files, which smcrypto computes
```

| Command | Access | What it does |
|---|---|---|
| `sm_etf2l_feedback` | root | Writes the report. |
| `sm_etf2l feedback` (`!etf2l feedback`) | root | The same, with the etf2l plugin. |

## Admin overrides

| Override | Default | Decides |
|---|---|---|
| `sm_etf2l_feedback` | root | Who may run `sm_etf2l_feedback`. |
| `sm_etf2l_feedback` (subcommand) | root | With the etf2l plugin, who may run `!etf2l feedback`. |

Both have the same name: one override in `admin_overrides.cfg` changes both.

## More documentation

- [The report](docs/report.md): every section and line of the report, and what is masked.
