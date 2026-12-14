# etf2l-sourcetv

The `etf2l-sourcetv` plugin records a SourceTV demo of every tournament match and uploads it to
[demos.tf](https://demos.tf) when the match ends. Admins can also record by hand and upload any
demo on the server. It also keeps map changes from cutting off the end of a match for SourceTV
viewers.

It replaces F2's `recordstv`, `waitforstv` and `fixstvslot` plugins and the demos.tf uploader by
Icewind and sappho.io.

## Contents

- [Why it exists](#why-it-exists)
- [Examples](#examples)
- [Requirements](#requirements)
- [Installation](#installation)
- [Quick start](#quick-start)
- [What gets recorded](#what-gets-recorded)
- [Commands](#commands)
- [Menus](#menus)
  - [The SourceTV menu](#the-sourcetv-menu)
  - [Demo list and upload menu](#demo-list-and-upload-menu)
  - [A demo's menu](#a-demos-menu)
- [Console variables](#console-variables)
- [Admin overrides](#admin-overrides)
- [More documentation](#more-documentation)

## Why it exists

Every official match needs a demo, and the demo should be on demos.tf before the players have left
the server. Doing this by hand means remembering `tv_record` before the first round, `tv_stoprecord`
after the last, and an upload afterwards. People forget, and the demo is lost.

This plugin does all of it on its own: it starts recording when the first round starts, stops when
the match ends, uploads to demos.tf and announces the link in chat. Admins only step in when they
want to.

## Examples

**An official match.** Both teams ready up. When the countdown ends and the first round starts,
everyone reads:

```
[ETF2L|SourceTV] Recording started at 20:15:12
```

The match ends at the time limit. Five seconds later the recording stops; a few seconds after that
it is uploaded:

```
[ETF2L|SourceTV] Recording stopped: demos/match-20261127-201512-cp_process_f12.dem (5 rounds, 64.1 MB)
[ETF2L|SourceTV] Uploading demo match-20261127-201512-cp_process_f12.dem
[ETF2L|SourceTV] Demo uploaded: https://demos.tf/1234567
```

With smarchive installed and `sm_etf2l_sourcetv_compress 1`, admins also read
`[ETF2L|SourceTV] Compressed the demo to demos/match-20261127-201512-cp_process_f12.dem.bz2 (7.0 MB)`.

**A false start.** The teams ready up, but someone was on the wrong class, and an admin resets the
match after twenty seconds. The demo has less than a minute of footage, so it is deleted:

```
[ETF2L|SourceTV] The match was reset, discarded demos/match-20261127-201512-cp_process_f12.dem (under 60 seconds)
```

The next ready-up starts a new recording.

**A scrim without tournament mode.** An admin records by hand with `!record start`, and stops with
`!record stop`. The plugin does not upload manual recordings on its own; it reminds the admin:

```
[ETF2L|SourceTV] Upload demos/manual-20261127-190210-cp_sunshine.dem with !record upload
```

**A caster's SourceTV with a 90 second delay.** The match ends, and an admin types
`sm_map koth_product_final` right away. SourceTV viewers would miss the last 90 seconds. The plugin
holds the change back:

```
[ETF2L|SourceTV] Changing map to koth_product_final in 89 seconds, waiting for SourceTV
```

The last five seconds count down in the hint box. An admin can change immediately or cancel with
`!record mapchange now` or `!record mapchange cancel`. With the SourceTV Manager extension, a map
change goes through immediately when nobody watches SourceTV, and a wait ends when the last viewer
leaves.

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| [etf2l-tournament-state](../etf2l-tournament-state/) plugin | yes | Tells when a tournament match starts, resets and ends. |
| [SteamWorks](https://github.com/alliedmodders/SM-SteamWorks) 1.2.167 or later | yes | Uploads to demos.tf. Older builds lack the `SteamWorksHTTPRequest` methodmap the plugin uses. |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command line of `sm_etf2l_sourcetv` and `sm_record`. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l sourcetv`, the menu entry "SourceTV", and the shared prefix, colors and log level. Without it, messages start with `[SourceTV]` instead of `[ETF2L\|SourceTV]`. |
| [smarchive extension](https://github.com/ETF2L/sm-archive) with its companion plugin | no | Compresses uploaded demos, and decompresses compressed demos for an upload. |
| demoadddata extension (tf2-demo-add-data, not released yet) | no | When another plugin, such as [etf2l-director](../etf2l-director/), writes events into demos through it, uploads wait for the rewritten demo. |
| [SourceTV Manager extension](https://github.com/peace-maker/sourcetvmanager) | no | Counts SourceTV viewers, so map changes are held back only while someone watches. Without it, they are always held back. |
| [etf2l-maps](../etf2l-maps/) plugin | no | Its map changes go through `changelevel`, so they are held back too. No setting needed. |

The plugin records only while SourceTV runs: `tv_enable 1` and the SourceTV bot on the server.
Where to get each dependency is in [dependencies.md](../dependencies.md).

## Installation

1. Install etf2l-tournament-state, SteamWorks and getopt; optionally smarchive, SourceTV Manager
   and demoadddata.
2. Copy `addons/sourcemod/plugins/etf2l-sourcetv.smx` of the [release archive](../README.md#quick-start) to
   `addons/sourcemod/plugins/`.
3. Copy `translations/etf2l-sourcetv.phrases.txt` to `addons/sourcemod/translations/`. It has
   every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour)).
4. Start the server once. The plugin writes `cfg/sourcemod/etf2l-sourcetv.cfg`.
5. Set your demos.tf API key there (see below).

## Quick start

Get the API key of your [demos.tf](https://demos.tf) account. Then set in
`cfg/sourcemod/etf2l-sourcetv.cfg`:

```
sm_etf2l_sourcetv_demostf_apikey "your-demos.tf-key"
```

Make sure SourceTV runs, for example in `server.cfg`:

```
tv_enable 1
tv_delay 90
```

That is all. Matches in tournament mode are now recorded to `tf/demos/` and uploaded.

Useful changes for a league server:

```
// compress uploaded demos (needs smarchive)
sm_etf2l_sourcetv_compress 1
// keep the .dem next to the .dem.bz2
sm_etf2l_sourcetv_compress_keep 1
// smaller files with zstd
sm_etf2l_sourcetv_compress_format "zstd"
sm_etf2l_sourcetv_compress_level 19
// one directory per month
sm_etf2l_sourcetv_path "demos/#Y-#m"
```

## What gets recorded

| Recording | Starts | Ends | Uploaded |
|---|---|---|---|
| **Match recording** | when the first round of a match starts, after the countdown | with the match, which a map change ends too | at game over, and at a midgame end with at least `sm_etf2l_sourcetv_min_rounds` rounds |
| **Manual recording** | `!record start` or the SourceTV menu | `!record stop`, a map change, or the first round of a match | only by hand; the starter is reminded |
| **Foreign recording** | a `tv_record` from outside the plugin | a `tv_stoprecord` from outside, the plugin's own recording, or a map change | never; it is only noted |

A match ends in one of three ways (etf2l-tournament-state decides which, see its
[README](../etf2l-tournament-state/README.md#stop-reset-or-midgame-end)):

- **Game over:** the recording stops `sm_etf2l_sourcetv_stop_delay` seconds later (5) and is
  uploaded.
- **Midgame end:** the match was stopped more than a minute after its start, also by a map change.
  The recording stops immediately and is uploaded when at least `sm_etf2l_sourcetv_min_rounds`
  rounds were played (1).
- **Reset:** the match was stopped within a minute of its start. The recording stops, and the demo
  is deleted when it has less than `sm_etf2l_sourcetv_min_footage` seconds of footage (60). A longer
  one is kept, but not uploaded. See [Match recordings](docs/recording.md#match-recordings) for why
  the default deletes the demo of every reset match.

Automatic uploads never disturb a match: a match demo's upload, and the second attempt of any
upload, wait until no match runs. An upload an admin starts with `!record upload`, the upload
menu or another plugin's `ETF2LSourceTV_Upload` starts immediately, also during a match (see
[docs/uploads.md](docs/uploads.md#uploading-to-demostf)).

Demos record the live game, not SourceTV's delayed broadcast. The stop delay after game over
therefore does not depend on `tv_delay`.

The life of a match recording:

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Recording: first round of a match starts
    Recording --> Stopping: game over
    Stopping --> Upload: after sm_etf2l_sourcetv_stop_delay
    Recording --> Upload: midgame end with enough rounds
    Recording --> Kept: midgame end with too few rounds
    Recording --> Kept: reset with enough footage
    Recording --> Kept: next map without a match end
    Recording --> Deleted: reset with too little footage
    Upload --> Uploaded: demos.tf accepted it
    Upload --> Kept: failed for good
    Uploaded --> Compressed: smarchive loaded and sm_etf2l_sourcetv_compress 1
    Uploaded --> Idle
    Compressed --> Idle
    Kept --> Idle
    Deleted --> Idle
    Kept: Kept, not uploaded
```

Details on file names, foreign recordings and the hint after a manual recording are on
[docs/recording.md](docs/recording.md). How uploads are retried is on
[docs/uploads.md](docs/uploads.md#when-an-upload-fails).

## Commands

`sm_etf2l_sourcetv` (`!etf2l_sourcetv`) and its short form `sm_record` (`!record`) take the same
commands. With the etf2l plugin, `sm_etf2l sourcetv ...` (`!etf2l sourcetv ...`) is the same too.

| Command | Who | Does |
|---|---|---|
| `!record` | everyone | In game: the SourceTV menu. In the server console: the status. |
| `!record status` | everyone | What is being recorded (kind, path, size, start, elapsed time, rounds), or a foreign recording and the last demo with its upload state; and a map change waiting for SourceTV. |
| `!record start` | admins | Starts a manual recording. |
| `!record stop` | admins | Stops the manual recording. Match recordings stop only with the match. |
| `!record list` | admins | In the server console: the newest `sm_etf2l_sourcetv_list_max` demos (20), numbered, uploaded ones with their URL. In game: the demo list menu. |
| `!record upload [number\|name]` | admins | Uploads a demo, by its number in the list or its name. Without an argument: the upload menu in game, the numbered list in the server console. |
| `!record setuploaded <number\|name\|--all>` | admins | Marks a demo as uploaded without uploading it. `--all` (`-a`) marks every demo except those uploaded, being uploaded or being recorded; it does not go with a demo. |
| `!record setnotuploaded <number\|name>` | admins | Forgets a demo's upload, so it can be uploaded again. |
| `!record mapchange <cancel\|now>` | admins | Cancels the map change waiting for SourceTV, or changes the map now. |

Admins are those with access to the override `sm_etf2l_sourcetv_admin`: the change map flag `g`
by default; a configured override replaces that flag (see [Admin overrides](#admin-overrides)).
The server console may run every command. A player without access reads, for example, "You need
to be admin to upload demos".

A demo is found:

- by its number in the full list (1 is the newest), up to `sm_etf2l_sourcetv_list_max`: the
  numbers of `!record list`, not those of the upload menu;
- by its name, with or without its directory and `.dem`, in any case, also beyond the list's
  length. Without its compression suffix the name also finds a compressed demo, unless the `.dem`
  of that name is there too. When demos in several directories have the name, the newest wins.

```
!record upload 2
!record upload match-20261125-203044-koth_product_final
sm_record setuploaded --all
sm_record mapchange now
```

A command that cannot be done says why, for example:

| Situation | Answer |
|---|---|
| `!record start` during a manual recording | `Already recording demos/manual-20261127-190210-cp_sunshine.dem` |
| `!record start` or `!record stop` during a match recording | `A match is being recorded, the recording stops with the match` |
| `!record stop` without a recording | `Nothing is being recorded` |
| `!record start` without the SourceTV bot | `SourceTV is not active, nothing is recorded` (to every admin in game) |
| `!record upload 25` beyond the list | `No demo 25 in the list` |
| `!record upload 1` for an uploaded demo | `demos/match-20261127-201512-cp_process_f12.dem.bz2 is already uploaded: https://demos.tf/1234567` |
| `!record upload` for a demo being uploaded or recorded | `... is being uploaded`, `... is still being recorded` |
| `!record setuploaded` without a demo or `--all` | `Name a demo or use --all` |
| `!record setnotuploaded 2` for a demo without an upload | `demos/match-20261125-203044-koth_product_final.dem is not uploaded` |
| `!record mapchange now` without a waiting map change | `No map change is waiting for SourceTV` |

`!record --help` prints the help, also in the server console. A wrong command line is answered
with an error and the help. Typed in chat, the help goes to the console and
`See console for output.` to chat; a wrong command line prints the error and
`See console for output.` to chat, and the error and the help to the console.

`!record status` while a match is recorded:

```
[ETF2L|SourceTV] Recording match demo demos/match-20261127-201512-cp_process_f12.dem
[ETF2L|SourceTV] 41.2 MB, started 20:15:12 (14:02 ago), 3 rounds
```

During the stop delay after game over, a third line says
`The match is over, the recording stops in a moment`. While nothing is recorded:

```
[ETF2L|SourceTV] Not recording
[ETF2L|SourceTV] Last demo: demos/match-20261127-201512-cp_process_f12.dem.bz2, uploaded to https://demos.tf/1234567
[ETF2L|SourceTV] Changing map to koth_product_final in 61 seconds, waiting for SourceTV
```

The last demo is that of the plugin's last finished recording since it loaded. A foreign recording
shows as `Not recording (foreign recording: demos/stv-backup.dem)`.

From the server console, `sm_record list` prints a numbered list, with the time of each demo's
last change:

```
[ETF2L|SourceTV]  1. demos/match-20261127-201512-cp_process_f12.dem.bz2 (2026-11-27 20:41, 7.0 MB) [uploaded https://demos.tf/1234567]
[ETF2L|SourceTV]  2. demos/match-20261125-203044-koth_product_final.dem (2026-11-25 21:35, 61.3 MB)
[ETF2L|SourceTV]  3. demos/manual-20261124-190210-cp_sunshine.dem (2026-11-24 19:40, 29.7 MB)
```

The state at the end of a line is `[uploaded <url>]`, `[uploaded]` for a demo marked as uploaded,
`[recording]`, `[uploading]`, `[compressed, smarchive not loaded]` or nothing for a demo that can
be uploaded.

## Menus

### The SourceTV menu

`!record` without a command, `!etf2l sourcetv`, or the entry "SourceTV" of the ETF2L menu opens
it. Below the title is the status; admins get the actions below it:

```
SourceTV
Not recording

1. Start a manual recording
2. Demos
3. Upload a demo to demos.tf
4. Refresh

0. Exit
```

After a match, while a map change waits for SourceTV:

```
SourceTV
Not recording
Last demo: demos/match-20261127-2015..._process_f12.dem.bz2, uploaded to https://demos.tf/1234567
Changing map to koth_product_final in 61 seconds, waiting for SourceTV

1. Start a manual recording
2. Demos
3. Upload a demo to demos.tf
4. Change the map now
5. Cancel the map change
6. Refresh

0. Exit
```

| Item | Shown |
|---|---|
| Start a manual recording | for admins, when the plugin records nothing |
| Stop the manual recording | for admins, during a manual recording |
| Recording the match (stops with it) | for admins during a match recording, greyed out |
| Demos | for admins: the demo list |
| Upload a demo to demos.tf | for admins: the upload menu |
| Change the map now, Cancel the map change | for admins, while a map change waits for SourceTV |
| Refresh | for everyone: shows the menu with the current status |

Everyone else gets only the status and **Refresh**. Opened from the ETF2L menu or with
`!etf2l sourcetv`, **0** is Back to the ETF2L menu, otherwise Exit. In the status, demo paths and
map names longer than 48 bytes are shortened in the middle. Access is checked again on every
selection, as the menu may have been open for a while.

### Demo list and upload menu

**Demos** lists the newest `sm_etf2l_sourcetv_list_max` demos with their state and size:

```
Demos
1. [up] match-20261127-201512-cp_process_f12.dem.bz2 (7.0 MB)
2. match-20261125-203044-koth_product_final.dem (61.3 MB)
3. manual-20261124-190210-cp_sunshine.dem (29.7 MB)
4. [up] match-20261123-210507-cp_gullywash_f9.dem.bz2 (5.6 MB)

0. Back
```

**Upload a demo to demos.tf** lists only the demos that can be uploaded, the newest
`sm_etf2l_sourcetv_list_max` of them:

```
Upload a demo to demos.tf
1. match-20261125-203044-koth_product_final.dem (61.3 MB)
2. manual-20261124-190210-cp_sunshine.dem (29.7 MB)

0. Back
```

| Tag | Meaning |
|---|---|
| (none) | can be uploaded |
| `[up]` | uploaded, or marked as uploaded |
| `[rec]` | being recorded |
| `[busy]` | being uploaded |
| `[bz2]`, `[zst]`, ... | compressed, while smarchive is not loaded to decompress it for the upload (the console list and the demo's own menu say `[compressed, smarchive not loaded]`) |

The menus show file names without their directory; names longer than 48 bytes are shortened in
the middle. A menu page holds up to 8 demos, fewer when their lines would not fit into a TF2
menu's 512 bytes. **0** on the first page is Back to the SourceTV menu. Without a demo to show, the player
reads "No demos found" or "No demos left to upload", and the SourceTV menu opens again.

### A demo's menu

Selecting a demo opens its menu, with its path, size and state:

```
demos/match-20261127-201512-cp_process_f12.dem.bz2
7.0 MB [uploaded https://demos.tf/1234567]

1. Upload                    (greyed out)
2. Set as not uploaded

0. Back
```

```
demos/match-20261125-203044-koth_product_final.dem
61.3 MB

1. Upload
2. Set as uploaded

0. Back
```

An uploaded demo's URL is also said in chat, to be copied:
`demos/match-20261127-201512-cp_process_f12.dem.bz2 is already uploaded: https://demos.tf/1234567`.

**Upload** is greyed out when the demo cannot be uploaded. An uploaded demo has
**Set as not uploaded**, any other **Set as uploaded**, which is greyed out while the demo is being
recorded or uploaded. Each item, and **0**, returns to a fresh version of the list it came from.

## Console variables

In `cfg/sourcemod/etf2l-sourcetv.cfg`, written on first start, except `sm_etf2l_sourcetv_version`.
No cvar is locked. A change counts from the next time the
plugin reads the cvar; a running recording, for example, keeps its path.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_sourcetv_version` | the version | The plugin's version, set by the plugin when it loads; not written to the config file. |
| `sm_etf2l_sourcetv_path` | `demos` | Directory of the demos, relative to the game directory. Takes the placeholders below, but not in its first directory: `demos/#Y-#m` works, `#Y/demos` is refused. |
| `sm_etf2l_sourcetv_filename` | `match-#Y#m#d-#H#M#S-#map` | Name of match demos, without `.dem`. |
| `sm_etf2l_sourcetv_manual_filename` | `manual-#Y#m#d-#H#M#S-#map` | Name of manual demos, without `.dem`. |
| `sm_etf2l_sourcetv_stop_delay` | `5` | Seconds the recording goes on after game over. At least 0. |
| `sm_etf2l_sourcetv_min_rounds` | `1` | Rounds a match ended midgame needs to be uploaded. At least 0. |
| `sm_etf2l_sourcetv_min_footage` | `60` | Seconds of footage a reset match's demo needs to be kept. At least 0. |
| `sm_etf2l_sourcetv_list_max` | `20` | Demos the list and the menus show. At least 1. |
| `sm_etf2l_sourcetv_demostf_apikey` | empty | The demos.tf API key. Protected: `sm_cvar` and `sm_resetcvar` read or change it only for admins with the root flag `z` or the password flag `l`, and do not announce a change to other players (SourceMod's log still records the new value). |
| `sm_etf2l_sourcetv_demostf_url` | `https://demos.tf` | The demos.tf base URL, without a trailing `/`; the upload goes to `<url>/upload`. |
| `sm_etf2l_sourcetv_upload_delay` | `3` | Seconds between the end of a match recording and its upload (which also waits until no match runs). At least 0. |
| `sm_etf2l_sourcetv_upload_timeout` | `300` | Seconds the HTTP request of an upload attempt may take in total. At least 1. |
| `sm_etf2l_sourcetv_rewrite_timeout` | `30` | Seconds an upload or a deletion waits for demoadddata's rewrite of the stopped demo. `0` does not wait. |
| `sm_etf2l_sourcetv_compress` | `0` | Compress a demo after its upload (needs smarchive). `0` or `1`. |
| `sm_etf2l_sourcetv_compress_format` | `bzip2` | `bzip2`, `gzip`, `xz`, `zstd`, `lz4` or `brotli`. |
| `sm_etf2l_sourcetv_compress_level` | `9` | 0 to 22, clamped to the format's range. |
| `sm_etf2l_sourcetv_compress_keep` | `0` | Keep the `.dem` next to its compressed demo. `0` or `1`. |
| `sm_etf2l_sourcetv_wait_mapchange` | `1` | Hold back map changes for SourceTV viewers; keeps `tv_delaymapchange_protect` at 0 while on. `0` or `1`. |
| `sm_etf2l_sourcetv_count_viewers` | `1` | Hold back map changes only while someone watches SourceTV; needs the SourceTV Manager extension. `0` or `1`. |
| `sm_etf2l_sourcetv_fix_slot` | `1` | Reload the map of a server without human players when SourceTV is enabled without its bot. `0` or `1`. |

A path or file name that breaks the rules of
[Where demos go](docs/recording.md#where-demos-go-and-how-they-are-named), and an unknown
compression format, are refused: the old value stays, with a warning in the log.

The placeholders of the path and the file names:

| Placeholder | Becomes |
|---|---|
| `#Y`, `#m`, `#d` | year, month, day |
| `#H`, `#M`, `#S` | hour, minute, second |
| `#map` | the map's name, `cp_foo` for `workshop/cp_foo.ugc123` |
| `#red`, `#blue` (or `#blu`) | the tournament team names, cleaned for file names |

## Admin overrides

| Override | Default | Controls |
|---|---|---|
| `sm_etf2l_sourcetv_admin` | `g` | Every command but the status, the admin items of the menus, and who gets the admin messages (failed recordings, failed uploads, compressions, upload hints). |

To let only admins with the `i` flag record and upload, in
`addons/sourcemod/configs/admin_overrides.cfg`:

```
"Overrides"
{
	"sm_etf2l_sourcetv_admin"	"i"
}
```

The etf2l plugin adds two overrides, which apply only to what that plugin adds:
`sm_etf2l_sourcetv` decides who may run the subcommand `sm_etf2l sourcetv` and whether the help of
`sm_etf2l` lists `sourcetv`, and `sm_etf2l_menu_sourcetv` decides who sees the entry "SourceTV" of
the ETF2L menu. Both are open to everyone by default. `sm_etf2l_sourcetv` has the name of this
plugin's command `sm_etf2l_sourcetv` but does not restrict it. See
[Access control with admin overrides](../etf2l/README.md#access-control-with-admin-overrides).

## More documentation

- [Recordings and demo files](docs/recording.md): match, manual and foreign recordings, file
  names, team name cleaning, which demos are listed.
- [Uploads and compression](docs/uploads.md): the demos.tf request, retries, the upload state
  file, marking demos as uploaded, compression formats, waiting for demoadddata.
- [Map changes and the SourceTV slot](docs/map-changes.md): holding back `changelevel`, ending
  the wait, reloading the map for the SourceTV bot.
- [API for other plugins](docs/api.md): natives to read the recording, the demos and the map
  change wait, and to start, stop, upload and end the wait.
