# etf2l-configs: how syncing works

## Contents

- [Words used on this page](#words-used-on-this-page)
- [The sync](#the-sync)
- [Opening the repository](#opening-the-repository)
- [The deployment](#the-deployment)
- [Matches](#matches)
- [Files that cannot be written](#files-that-cannot-be-written)
- [Applying the new configs](#applying-the-new-configs)
- [Notices to admins](#notices-to-admins)
- [Logging](#logging)
- [Limits](#limits)

## Words used on this page

| Word | Meaning |
|---|---|
| **sync** | one fetch of the repository, followed by a deployment when it is allowed |
| **target revision** | the revision the server should have: the newest release tag, or the tip of the default branch |
| **deployment** | writing the target revision's managed files to `tf/custom/etf2l/cfg/` |
| **first deployment** | a deployment while the state file records none, at the first start or after `data/etf2l-configs.cfg` was deleted |
| **update** | a deployment to a new revision |
| **repair** | a deployment of the same revision that only replaced files that were missing or changed on the server |
| **map configs switch** | a deployment of the same revision after `sm_etf2l_configs_maps` was changed, which writes or deletes the map configs |
| **managed file** | a file the plugin keeps: `etf2l.cfg`, everything named `etf2l_*`, and with `sm_etf2l_configs_maps 1` the map configs, `<map>.cfg` with a `_` in the map's name (never the game's own configs, such as `server.cfg` or `config_default.cfg`); only files directly in `configs/`, not in its directories |
| **last ETF2L config** | the ETF2L config executed last on the current map: the one that was executed, not the base configs it executes in turn |

## The sync

A sync happens when the repository is open after the plugin's start, then every
`sm_etf2l_configs_interval` seconds (3600), and on `sm_etf2l_configs update`. A sync that waits for
a match runs again as described in [Matches](#matches).

1. Fetch the repository.
2. Find the target revision. With `sm_etf2l_configs_release_only 1` that is the release tag with
   the highest dotted number, such as `1.0.30`, of up to 8 numbers with up to 9 digits each; a tag
   like `v1.0.30` or `1.0.30-rc1` does not count. Without such a tag the sync fails and logs an
   error. With `0` it is the tip of the default branch.
3. Unless a match runs, deploy it.

Only one sync runs at a time. A failing fetch is logged once, until a fetch works again. Nothing is
deployed or repaired without a fetch.

## Opening the repository

At the plugin's first config execution, the git extension opens its clone of the repository, and
clones it first when there is none. When it cannot be opened, the plugin tries again after a
minute, then after twice as long each time, at most every `sm_etf2l_configs_interval` seconds, and
at every map change. The failure is logged once until it opens.

Every attempt opens the repository of `sm_etf2l_configs_url` as it was at the first config
execution: the cvar is locked then. Fix a wrong URL in `cfg/sourcemod/etf2l-configs.cfg` and reload
the plugin.

## The deployment

- Every managed file of the repository's `configs/` directory is written to
  `tf/custom/etf2l/cfg/`, unless the file there already has that content. Missing directories are
  created.
- Files that are no longer managed are deleted: files the repository dropped since the deployed
  revision, and the map configs after `sm_etf2l_configs_maps` was turned off.
- `etf2l_custom.cfg` is never written, replaced, deleted or checked.
- A file with a backslash in its name (the git extension cannot write such a path) or with a name
  of 96 characters or more is never written; the others are. A warning in the log names it once
  per target revision.
- A target revision without any managed file is not deployed: the sync fails and logs an error.
- A file changed or deleted on the server is written again with ETF2L's version at the next sync.
  That is a repair, and admins are told which files were replaced:

```
[ETF2L|Configs] ETF2L configs had been changed on the server and were replaced with ETF2L's: etf2l_6v6.cfg, etf2l_whitelist_6v6.txt
```

Put your own settings into `etf2l_custom.cfg`, which the plugin never touches.

## Matches

During a match, as etf2l-tournament-state tells it (from the start of the ready-up countdown, or a
round restart in tournament mode, until the match ends or is stopped), nothing is written.

- A sync during a match is **waiting**. It runs again at the first of these, and deploys when no
  match runs then:
  - the next map start;
  - the next regular sync, every `sm_etf2l_configs_interval` seconds;
  - a player leaves, when no human player is left and no match runs;
  - a second after the match ends or is reset, when no human player is on the server.
- The match is checked again before files are deleted, before each file is written (they are
  written one after the other) and before the deployment is finished. A match that starts during a
  deployment stops it before the next file. Nothing is executed again, and the deployment is
  finished after the match.
- The finished deployment then counts and logs every file it wrote and deleted, also those before
  the match, and a repair's notice names them.
- `sm_etf2l_configs update` and `sm_etf2l_configs load` are refused during a match: "A match is
  running: the ETF2L configs are not updated now." and "A match is running: no ETF2L config is
  loaded now."

## Files that cannot be written

A file that cannot be written does not stop the others, but the deployment is not recorded:

- The server keeps the files that were written, so it has files of two revisions.
- Nothing is executed again and nobody is told, except the admin who ran `update`: "The ETF2L
  configs could not be updated: " and the first file that failed, with the git extension's error.
- The next sync tries again.
- The files that failed are written to the error log once per target revision. When they can be
  written, the log says "Writing the ETF2L configs works again" and the deployment is finished,
  with every file it wrote.

## Applying the new configs

After a deployment that changed a file, by a sync of the plugin's own:

| Server | Then |
|---|---|
| no ETF2L config ran on this map | nothing |
| the game does not find the configs (`tf/custom/etf2l/` did not exist at its start) | nothing until the server is restarted |
| human players connected (bots do not count) | the last ETF2L config is executed again |
| no human players | the current map is reloaded, which runs the map's configs again |

The first row that holds decides. ETF2L's base config ends with `mp_tournament_restart`, so
executing it again resets the ready-up.

After `sm_etf2l_configs update` that changed a file, the last ETF2L config is executed again
whoever is on the server, and the map is never reloaded. Without a config that ran on the map, or
while the game does not find the configs, nothing happens.

## Notices to admins

Admins with the generic flag (`b`, override `etf2l_configs_notice`) get a notice in chat:
immediately when they are on the server, otherwise the next time they join. Each admin, by SteamID,
is told once.

- For an update that changed a file: the commits since the one they were last told about. They are
  read from the repository, so an admin who joins while it is not open yet (right after a restart)
  is told once it opens.
- For a repair: the files the last repair replaced, at most five, then `, ...`.
- The first deployment and a map configs switch are told to nobody.
- Only commits that changed `configs/` are listed, so merge commits never are.
- Chat shows at most five commits; with more, all of them are in the console.
- An admin the plugin sees for the first time is told nothing; from then on they are told what
  follows.

The day in the first line is the day this server deployed the update, the days of the commits are
their commit days. An admin last told about release 1.0.27, after the update to 1.0.30, reads in
chat:

```
[ETF2L|Configs] The ETF2L configs were updated on 30 Oct. Changes:
[ETF2L|Configs] 30 Oct: fixed issue with bumper cart spells
[ETF2L|Configs] 11 Oct: whitelists
[ETF2L|Configs] 11 Oct: added sm_class_ordered_spawnpoints 1 for 6s only & sv_wallbug 1 for everyone pending community vote on it
[ETF2L|Configs] 30 Sep: version update
[ETF2L|Configs] 27 Sep: Added halloween cup configs
[ETF2L|Configs] ... and 1 more, see your console.
```

and in the console the same heading with all six, the last one
`16 Sep: update 5cp configs, removed leftover configs, updated map configs`.

When the history cannot be read, the notice is only "The ETF2L configs were updated on 30 Oct.".

## Logging

Every deployment is logged with the revisions, the files written and deleted, and for an update
that changed a file its commits, newest first; only a sync that kept the deployed revision and
changed no file logs nothing. Revisions are logged as their full SHAs. The update from release
1.0.29 to 1.0.30, in the shared `addons/sourcemod/logs/etf2l_<date>.log`:

```
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs] ETF2L configs updated from 8e03ff12f140c4634df8c4687af65365ffd828fe to 4ee83a45c70e7b5b89b229a5eb37248450acf459: 8 files written, 0 deleted
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   written: etf2l.cfg
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   written: etf2l_9v9_koth_spooky.cfg
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   written: etf2l_9v9_koth_spooky_slasher.cfg
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   written: etf2l_9v9_stopwatch_spooky.cfg
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   written: etf2l_whitelist_6v6.txt
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   written: etf2l_whitelist_9v9.txt
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   written: etf2l_whitelist_bball.txt
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   written: etf2l_whitelist_ultiduo.txt
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs] Executing etf2l_6v6_5cp again
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   change of 2026-10-30: fixed issue with bumper cart spells
L 10/30/2026 - 19:41:07: [etf2l-configs.smx] [INFO] [ETF2L|Configs]   change of 2026-10-11: whitelists
```

The first line of the other outcomes:

```
[ETF2L|Configs] First deployment of the ETF2L configs at 4ee83a45c70e7b5b89b229a5eb37248450acf459 to custom/etf2l/cfg: 31 of 31 files written
[ETF2L|Configs] ETF2L configs repaired: 2 files differed from 4ee83a45c70e7b5b89b229a5eb37248450acf459 and were replaced
[ETF2L|Configs] ETF2L map configs turned on: 61 files written, 0 deleted
```

Other lines:

| Level | Line |
|---|---|
| info | `No players on the server, reloading cp_process_f12`, instead of executing a config again |
| info | `Loading etf2l_6v6_5cp (sm_etf2l_configs_autoload 6v6)` |
| info | `The repository of the ETF2L configs is open now`, `Fetching the ETF2L configs works again`, `Writing the ETF2L configs works again`, after a failure |
| warning | files whose names cannot be written, once per target revision |
| warning | an `sm_etf2l_configs_autoload` value other than `6v6` or `9v9`, and an autoload skipped while the game does not find the configs |
| error | the repository cannot be opened or fetched (once until it works again), has no release tag, or has no managed file at the target revision |
| error | files that cannot be written (once per target revision) or deleted |
| error | the game does not find the configs: `tf/custom/etf2l/` did not exist when the server started |
| error | the history or the files cannot be read for a notice, the changelog or the status |
| error | the state file cannot be written; admins will be told about updates again |
| error | a refused change of the locked `sm_etf2l_configs_url` |

Loading a config with `sm_etf2l_configs load` or the panel goes into SourceMod's log through
`LogAction`, not into the ETF2L log.

## Limits

- An update that changes no managed file on the server, such as a release that only changed map
  configs while they are off, or one that changed nothing in `configs/`, is logged and not told to
  anyone, and nothing is executed again. Its commits that changed `configs/` are told with the
  next update that changes a file.
- An update and a repair in the same deployment are told as the update.
- A deployment cut short by a match or a failed write is remembered only while the plugin runs.
  When the plugin is reloaded in between, the next deployment's log line, and a repair's notice,
  count only the files that deployment writes; if it writes none, nobody is told about the update
  and no config is executed again.
- An update's commits are found among the 200 newest commits of `configs/` in each revision.
- On `sv_lan 1` servers every player has the same SteamID, so all admins share one record of what
  they were told.
