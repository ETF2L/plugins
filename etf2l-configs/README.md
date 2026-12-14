# etf2l-configs

The `etf2l-configs` plugin keeps a server's ETF2L config files the same as in ETF2L's repository,
[ETF2L/gameserver-configs](https://github.com/ETF2L/gameserver-configs). It fetches the repository
regularly, writes the files that changed, replaces files someone changed on the server, and tells
the admins what ETF2L changed. It never touches a file while a match runs.

## Contents

- [Why it exists](#why-it-exists)
- [Examples](#examples)
- [Requirements](#requirements)
- [Installation](#installation)
- [Seeding a fresh server](#seeding-a-fresh-server)
- [What it does, in short](#what-it-does-in-short)
- [Loading configs](#loading-configs)
  - [The map's mode](#the-maps-mode)
  - [Autoload](#autoload)
- [Commands](#commands)
  - [status](#status)
  - [changelog](#changelog)
  - [check](#check)
  - [update](#update)
  - [load](#load)
- [The configs panel](#the-configs-panel)
  - [Load custom](#load-custom)
- [Console variables](#console-variables)
  - [The locked repository URL](#the-locked-repository-url)
- [Admin overrides](#admin-overrides)
- [For other plugins](#for-other-plugins)
- [Files](#files)
- [More documentation](#more-documentation)

## Why it exists

ETF2L publishes its match configs (`etf2l_6v6_5cp.cfg` and friends) and whitelists in a git
repository and updates them during a season. A server owner has to notice each release, download
it and copy the files. Servers that miss an update play an official match with old settings, and
nobody notices until a player complains about a whitelisted weapon.

This plugin follows the repository by itself. Everyone on the server can check that the configs
are current, and compare the values a config sets with the values the server actually has.

## Examples

**ETF2L releases a new config version.** Within an hour (the default interval), the plugin fetches
it and writes the changed files to `tf/custom/etf2l/cfg/`. An admin who is online, or who joins
later, reads once (here an admin last told about release 1.0.27, after release 1.0.30):

```
[ETF2L|Configs] The ETF2L configs were updated on 30 Oct. Changes:
[ETF2L|Configs] 30 Oct: fixed issue with bumper cart spells
[ETF2L|Configs] 11 Oct: whitelists
[ETF2L|Configs] 11 Oct: added sm_class_ordered_spawnpoints 1 for 6s only & sv_wallbug 1 for everyone pending community vote on it
[ETF2L|Configs] 30 Sep: version update
[ETF2L|Configs] 27 Sep: Added halloween cup configs
[ETF2L|Configs] ... and 1 more, see your console.
```

If players are on the server and an ETF2L config ran on the map, that config is executed again so
its new values apply.

**An update arrives during a match.** Nothing is written. `!etf2l_configs status` ends with:

```
[ETF2L|Configs] An update of the ETF2L configs waits for the end of the match.
```

The files are written once the match is over (see
[when a waiting sync runs](docs/syncing.md#matches)).

**A player doubts the settings.** Before an official match, a player types
`!etf2l_configs check etf2l_6v6_5cp`. The server has tf2-comp-fixes and the other plugins ETF2L's
configs set cvars of, but not TFTrue:

```
[ETF2L|Configs] etf2l_6v6_5cp.cfg: 2 of the 106 values it sets differ on the server:
[ETF2L|Configs] mp_timelimit is "20", the config sets "30"
[ETF2L|Configs] sv_alltalk is "1", the config sets "0"
[ETF2L|Configs] Cvars it sets that the server does not have, maybe of a missing plugin (1): tftrue_whitelist_id
```

An admin loads the config of the current map with `!config` and key 4 (Load: 6v6 - 5cp).

**A 6v6 team's server that should always be ready.** Load the map's 6v6 config at every map start:

```
sm_etf2l_configs_autoload "6v6"
```

On cp_process_f12 the plugin then executes `etf2l_6v6_5cp`, on koth_product_final
`etf2l_6v6_koth`.

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| [git extension](https://github.com/ETF2L/sm-git) | yes | Clones and fetches the repository and writes its files. |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command lines of `sm_etf2l_configs` and `sm_etf2l config`. |
| [etf2l-tournament-state](../etf2l-tournament-state/) plugin | yes | Tells when a match runs, so nothing is written during one. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l config`, the menu entry "Configs", and the shared prefix, colors and log level. Without it, messages start with `[Configs]` instead of `[ETF2L\|Configs]`. |

## Installation

1. Install the git and getopt extensions and the etf2l-tournament-state plugin.
2. Copy `addons/sourcemod/plugins/etf2l-configs.smx` of the [release archive](../README.md#quick-start) to
   `addons/sourcemod/plugins/`.
3. Copy `translations/etf2l-configs.phrases.txt` and `translations/etf2l-common.phrases.txt`, shared
   with other ETF2L plugins, to `addons/sourcemod/translations/`. Both have
   every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour)).
4. **Create the directory `tf/custom/etf2l/`** before the server starts. The game only searches
   the `custom/` directories it found at its start. When the directory is missing, the first
   deployment creates it, but the game does not see it: the plugin logs an error, and the status
   says "The server must be restarted once before the game finds the ETF2L configs." Until the
   restart, no ETF2L config is loaded, autoloaded or executed again.
5. Start the server. The plugin clones the repository and writes the configs to
   `tf/custom/etf2l/cfg/`.

The game searches `tf/custom/` before `tf/cfg/`, so the plugin's files win over old copies in
`tf/cfg/`. Nothing in `tf/cfg/` is ever touched.

## Seeding a fresh server

Servers that start from scratch every time, such as Docker containers or CI test servers, can be
seeded before they start with `seed-configs.sh` of the release, which needs only bash and git:

```
bash seed-configs.sh /srv/tf2/tf
```

It writes what the plugin's first sync would: the configs to `tf/custom/etf2l/cfg/`, the state file
and the git extension's clone. The game then finds the configs on the first map, and the plugin's
first sync only fetches. See [docs/seeding.md](docs/seeding.md).

## What it does, in short

- **Sync:** when the repository is open after the plugin's start, and then every
  `sm_etf2l_configs_interval` seconds (3600), it fetches the repository and picks the **target
  revision**: the newest release tag (such as `1.0.30`), or the default branch with
  `sm_etf2l_configs_release_only 0`.
- **Deploy:** unless a match runs, it writes every **managed file** of the repository's `configs/`
  directory that differs on the server, and deletes managed files the repository dropped.
- **Managed files** are ETF2L's own: `etf2l.cfg` and everything named `etf2l_*`, whitelists
  included (31 files at release 1.0.30). Map configs (`cp_badlands.cfg`, ...) only with
  `sm_etf2l_configs_maps 1`: files named `<map>.cfg` with a `_` in the map's name. The game's own
  configs are never managed, so a `server.cfg` or `config_default.cfg` in the repository never
  replaces the server's. Directories below `configs/` are not managed.
- **`etf2l_custom.cfg` is never touched.** It is the server owner's. Keep it in `tf/cfg/` or in
  `tf/custom/etf2l/cfg/`.
- **Apply:** after a deployment that changed a file, and when an ETF2L config ran on the map, that
  config is executed again while human players are on the server; an empty server reloads its map
  instead.
- **Tell:** admins get a notice once each: for an update, the commits since the one they were last
  told about; for a repair, the files that were replaced.

```mermaid
flowchart TD
    T[Timer, plugin start, or sm_etf2l_configs update] --> F[Fetch the repository]
    F --> R[Target revision: newest release tag, or the default branch]
    R --> M{Match running?}
    M -- yes --> W[Wait until the match is over]
    W --> D
    M -- no --> D[Write changed managed files, delete dropped ones]
    D --> S{Same revision, and no file changed?}
    S -- yes --> E[Done]
    S -- no --> G[Log the deployment and the files written and deleted]
    G --> C{A file changed?}
    C -- no --> E
    C -- yes --> K{An update or a repair?}
    K -- yes --> N[Notify admins]
    K -- "no: the first deployment, or the map configs switched" --> Q
    N --> Q{An ETF2L config ran on this map, and the game finds the configs?}
    Q -- no --> E
    Q -- yes --> P{Human players on the server, or started by update?}
    P -- yes --> X[Execute that config again]
    P -- no --> L[Reload the map]
```

The details, such as how a match interrupts a deployment and what happens when a file cannot be
written, are in [docs/syncing.md](docs/syncing.md).

## Loading configs

`sm_etf2l_configs load etf2l_6v6_5cp` loads a config, named with or without `.cfg`, in any case.
`load 6v6` (or `load 9v9`) loads the config of the current map's mode in that format. The panel
loads configs too (see [The configs panel](#the-configs-panel)).

- **Loadable configs** are the ETF2L configs deployed to `tf/custom/etf2l/cfg/`, except the base
  configs that other configs execute (`etf2l`, `etf2l_6v6`, `etf2l_9v9`, `etf2l_pt_base`) and
  `etf2l_custom.cfg`. Copies in `tf/cfg/` are not offered.
- Loading is refused during a match ("A match is running: no ETF2L config is loaded now."), and
  while the game does not find the deployed configs (`tf/custom/etf2l/` did not exist at the
  server's start): "The server must be restarted once before the game finds the ETF2L configs."
- A name that is not a loadable config is answered with `"etf2l_6v6_bball" is no ETF2L config that
  can be loaded.`, a format whose mode config is not deployed with "There is no 6v6 ETF2L config
  for the mode of plr_bananabay."
- It is announced to everyone as an admin action (following `sm_show_activity`) and written to
  SourceMod's log with `LogAction`:

```
[ETF2L|Configs] ADMIN: loaded the ETF2L config 6v6 - 5cp.
```

### The map's mode

The mode of the current map is found once per map, the first time it is needed, in three steps:

1. **By name**, for modes the entities cannot tell: ultiduo (`ultiduo_`, `koth_ultiduo`), bball
   (`bball_`, `ctf_bball`, `ctf_ballin`), tug of war (`tow_`).
2. **By the map's entities:** `passtime_logic` passtime, `tf_logic_koth` koth, `item_teamflag`
   ctf, `tf_logic_multiple_escort` payload race, `team_train_watcher` stopwatch, control points
   owned by both teams at the start 5cp, by one team stopwatch.
3. **By the name's prefix:**

   | Prefix | Mode |
   |---|---|
   | `cp_` | 5cp |
   | `koth_` | koth |
   | `ctf_` | ctf |
   | `pl_` | stopwatch |
   | `plr_` | payload race |

Names and prefixes are compared in any case. The **mode config** in a format is
`etf2l_<format>_<mode>`, such as `etf2l_6v6_5cp`, with the modes `5cp`, `koth`, `ctf`,
`stopwatch`, `plr` and `tow`. Ultiduo, bball and passtime have one config for every format:
`etf2l_ultiduo`, `etf2l_bball`, `etf2l_passtime`.

### Autoload

`sm_etf2l_configs_autoload 6v6` (or `9v9`) executes the mode config in that format at every map
start, after `server.cfg` and the map's own config, when it is deployed. The log says
`Loading etf2l_6v6_5cp (sm_etf2l_configs_autoload 6v6)`. Nothing is loaded:

- right after the plugin was loaded late: the first config execution after a late load is no map
  start, so autoload begins with the next map;
- while the game does not find the deployed configs (a warning in the log says so).

## Commands

`sm_etf2l_configs` (`!etf2l_configs`), or `sm_etf2l config` (`!etf2l config`) with the etf2l
plugin. `--help` after any subcommand, such as `sm_etf2l_configs check --help`, prints the help of
that subcommand; it works in the server console too. A wrong command line, such as
`sm_etf2l_configs load` without a config, is answered with getopt's error and that help. Typed in
chat, the error and `See console for output.` go to chat, and the error and the help go to the
console.

| Command | Who | Does |
|---|---|---|
| `sm_etf2l_configs` | everyone | In game the panel, in the server console the status. |
| `sm_etf2l_configs status` | everyone | Compares the managed files with the repository. |
| `sm_etf2l_configs changelog [-n N]` | everyone | Lists the newest changes, 5 or N (1 to 50). |
| `sm_etf2l_configs check [config]` | everyone | Compares an ETF2L config's settings with the server's cvars. |
| `sm_etf2l_configs update` | config flag (`i`) | Fetches the repository and deploys the target revision now. Refused while a match runs. |
| `sm_etf2l_configs load <config>` | config flag (`i`) | Loads an ETF2L config. Refused while a match runs. |
| `sm_config` (`!config`) | everyone | Opens the panel. In the server console: "The configs panel opens only in the game." |

`sm_etf2l config` takes the same subcommands, such as `sm_etf2l config check etf2l_6v6_5cp`.
Without one, it opens the panel in game, whose 0 then goes back to the ETF2L menu, and tells the
status in the server console.

Every answer goes where the command was typed: to chat for a command typed in chat, otherwise to
the console. A list in chat shows at most five lines and points to the console, which gets all of
them. Players without the config flag who run `update` or `load` read "You do not have access to
this command".

### status

Fetches nothing and replaces nothing; the answer comes a moment later:

```
[ETF2L|Configs] The ETF2L configs are current: changes up to 30 Oct, all 31 files match (last checked for updates 12 min ago).
[ETF2L|Configs] The ETF2L configs are NOT current: 2 of 31 files differ from the repository: etf2l_6v6.cfg, etf2l_whitelist_6v6.txt.
[ETF2L|Configs] An update of the ETF2L configs waits for the end of the match.
```

- "changes up to" is the day of the newest change of the deployed revision, "last checked for
  updates" the last fetch that worked.
- At most five differing files are named, then `, ...`.
- A waiting update is told below the answer. While the game does not find the configs, "The server
  must be restarted once before the game finds the ETF2L configs." follows.
- Before the first deployment: "The ETF2L configs have not been fetched yet." While the repository
  is not open: "The repository of the ETF2L configs is not available yet." When the comparison
  fails: "The ETF2L configs could not be compared with the repository, see the server's error
  log."

A file that differs is replaced at the next sync (see
[docs/syncing.md](docs/syncing.md#the-deployment)).

### changelog

Lists the newest commits that changed `configs/` in the deployed revision, newest first. `-n 10`
(`--count 10`) lists ten. A waiting update is told below it. In the console:

```
[ETF2L|Configs] Changes of the ETF2L configs on this server, newest first:
[ETF2L|Configs]   30 Oct 2026: fixed issue with bumper cart spells
[ETF2L|Configs]   11 Oct 2026: whitelists
```

In chat the lines are not indented, and with `-n 10` chat shows five of them and "... and 5 more,
see your console." Other answers: "The ETF2L configs on this server have no changes." and "The
changes of the ETF2L configs could not be read, see the server's error log.", and the two of
`status` before the first deployment and while the repository is not open.

### check

`sm_etf2l_configs check etf2l_6v6_5cp` takes the name as `load` does, with or without `.cfg`, in
any case. It reads the config as the game finds it, and every ETF2L config it executes, and
compares the values they set with the server's. Nothing is executed. Without a config, the last
ETF2L config of the map is compared. See
[docs/settings-check.md](docs/settings-check.md) for what is compared and what is never shown.

### update

Deploys like any sync. When that changed a file and an ETF2L config ran on the map, it executes
that config again, whoever is on the server; it never reloads the map.

It first answers "Fetching the ETF2L configs...", and when the sync is done one of:

```
[ETF2L|Configs] The ETF2L configs were updated: 8 files written, 0 deleted.
[ETF2L|Configs] The ETF2L configs are current, nothing changed.
[ETF2L|Configs] A match started: the update of the ETF2L configs waits for its end.
```

A sync that fails is answered with "The ETF2L configs could not be updated: " and the reason, such
as a file that could not be written.

Instead of "Fetching the ETF2L configs...", `update` is answered with one of these, and nothing
is fetched:

- "A match is running: the ETF2L configs are not updated now."
- "The ETF2L configs are being fetched already.", while another sync runs.
- "The repository of the ETF2L configs is not available yet."

### load

See [Loading configs](#loading-configs).

## The configs panel

`!config`, `!etf2l_configs` and `!etf2l config` in game, and the entry "Configs" of the ETF2L menu
open the panel. Its keys are fixed:

```
ETF2L - Configs

Last check: 22 min ago
Last update: 30 October 2026

1. Check for updates
2. Show changelog
3. Verify

Current map: cp_process_f12
4. Load: 6v6 - 5cp
5. Load: 9v9 - 5cp
6. Load custom

0. Exit
```

| Item | Does |
|---|---|
| Last check | the last fetch of the repository that worked; "never" before the first one |
| Last update | the day of the newest change of the deployed revision; "unknown" until it is read |
| 1. Check for updates | runs `update` for those who may update; tells the status to everyone else |
| 2. Show changelog | the five newest changes in chat |
| 3. Verify | the status, then the settings check of the last ETF2L config of the map, when one ran |
| 4., 5. Load | loads the config of the map's mode in 6v6 and 9v9 |
| 6. Load custom | lists every loadable config |

- The load section (current map, keys 4 to 6) is shown only to those who may load.
- A load key is left out when its config is not deployed. On a map whose mode the plugin cannot
  tell, keys 4 and 5 are missing.
  Ultiduo, BBall and Passtime maps have their one config on key 4.
- After an action, the panel is shown again; the answers come in chat.
- **0** is Back to the ETF2L menu when the panel was opened from there or with `!etf2l config`,
  otherwise it is Exit.

### Load custom

**Load custom** lists the loadable configs in three groups:

```
ETF2L - Load custom config

1. 6v6
2. 9v9 Highlander
3. Other modes

0. Back
```

and then the configs of a group, sorted by their file names and labelled with the name of their
mode, up to eight per page (**9** Next, **0** Previous from the second page on). The 6v6 configs of
release 1.0.30:

```
ETF2L - Load 6v6 config

1. 5cp
2. 5cp Progressive
3. Capture the flag
4. King of the hill
5. Stopwatch
6. Tug of war

0. Back
```

A group without configs shows "No configs.". Selecting a config loads it and shows the configs
panel again. **0** on these panels goes back one panel.

## Console variables

In `cfg/sourcemod/etf2l-configs.cfg`, written on first start.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_configs_url` | `https://github.com/ETF2L/gameserver-configs` | The repository, `https://` only (the git extension refuses other URLs). **Locked**, see [below](#the-locked-repository-url). |
| `sm_etf2l_configs_release_only` | `1` | `1`: the newest release tag is the target. `0`: the default branch. Applies from the next sync. |
| `sm_etf2l_configs_maps` | `0` | `1`: the map configs are managed too (61 files at release 1.0.30). Turning it off again deletes them from `tf/custom/etf2l/cfg/`. Applies from the next sync. |
| `sm_etf2l_configs_interval` | `3600` | Seconds between two syncs, at least 60. A change restarts the timer immediately: the next sync is one new interval later. |
| `sm_etf2l_configs_autoload` | empty | `6v6` or `9v9`: the format whose mode config is loaded at every map start. Empty: none. Other values are logged as a warning (once per value) and load nothing. |
| `sm_etf2l_configs_version` | the version | The plugin's version, set by the plugin when it loads; not written to the config file. |

### The locked repository URL

`sm_etf2l_configs_url` decides where the configs the server executes come from. It keeps the value
it has at the first config execution after the plugin loaded, normally from
`cfg/sourcemod/etf2l-configs.cfg`. A later change is reverted, logged as an error and told in the
server console:

```
[ETF2L|Configs] sm_etf2l_configs_url is locked to "https://github.com/ETF2L/gameserver-configs" until the plugin is reloaded or the server restarts
```

To change it, edit the config file and reload the plugin or restart the server. Reloading the
plugin locks it anew with the value it holds then.

## Admin overrides

| Override | Default | Controls |
|---|---|---|
| `sm_etf2l_configs_update` | `i` | `sm_etf2l_configs update`, and "Check for updates" running it instead of telling the status. |
| `sm_etf2l_configs_load` | `i` | `sm_etf2l_configs load` and the load section of the panel. |
| `etf2l_configs_notice` | `b` | Who gets the update and repair notices. (This override has no `sm_` prefix.) |

`sm_etf2l_configs` and `sm_config` are console commands open to everyone, and SourceMod's command
overrides do not restrict them; the overrides above restrict the actions.

The etf2l plugin adds two overrides, which apply only to what that plugin adds: `sm_etf2l_config`
decides who may run the subcommand `sm_etf2l config` and whether the help of `sm_etf2l` lists
`config`, and `sm_etf2l_menu_config` decides who sees the entry "Configs" of the ETF2L menu. Both
are open to everyone by default. To hide the menu entry from players without the `i` flag, in
`addons/sourcemod/configs/admin_overrides.cfg`:

```
"Overrides"
{
	"sm_etf2l_menu_config"	"i"
}
```

See [Access control with admin overrides](../etf2l/README.md#access-control-with-admin-overrides).

## For other plugins

`etf2l-configs.inc` declares one forward, called when a sync ends, whatever started it:

```sourcepawn
#include <etf2l-configs>

public void ETF2LConfigs_OnSyncDone(ETF2LConfigsSync result, const char[] revision) {
	// result: ETF2LConfigsSync_Synced, _Waiting (a match runs) or _Failed
	// revision: the commit it deployed or was to deploy; empty when it failed before picking one
}
```

With `ETF2LConfigsSync_Synced`, the state file already names the revision as deployed.

Two natives answer later what a plugin did not hear then (the library is `etf2l-configs`):

```sourcepawn
ETF2LConfigsSync result;
char revision[48];
if (ETF2LConfigs_GetLastSync(result, revision, sizeof(revision))) {
	// how the last sync ended, as the forward told it; false when none ended since the plugin loaded
}

char config[64];
int differences;
if (ETF2LConfigs_CompareLastConfig(config, sizeof(config), differences)) {
	// config: the ETF2L config executed last on the map, such as "etf2l_6v6_5cp.cfg"
	// differences: the values it sets that differ on the server, as sm_etf2l_configs check counts them
}
```

`ETF2LConfigs_CompareLastConfig` returns false when no ETF2L config ran on the map (`config` is
empty then) or the game no longer finds its file. [etf2l-preflight](../etf2l-preflight/) uses
both for its configs check.

## Files

| File | Holds |
|---|---|
| `tf/custom/etf2l/cfg/` | the deployed ETF2L configs and whitelists |
| `addons/sourcemod/data/etf2l-configs.cfg` | what was deployed, and what each admin was told |
| `addons/sourcemod/data/git/` | the git extension's clone of the repository, unless its `configs/git.cfg` sets another root |
| `cfg/sourcemod/etf2l-configs.cfg` | the console variables |

Deleting `data/etf2l-configs.cfg` makes the next sync a first run: every file is compared, the ones
that differ are written, and nobody is told. Files an older revision had and the repository has
dropped since are not deleted then. A file that exists but cannot be read stops the plugin with
"Cannot read ...; fix or delete it".

## More documentation

- [How syncing works](docs/syncing.md): deployments, matches, repairs, notices, logging and limits.
- [The settings check](docs/settings-check.md): how configs are read and compared.
- [Seeding](docs/seeding.md): `seed-configs.sh`, the configs written before the server starts.
