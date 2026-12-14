# etf2l-maps

The `etf2l-maps` plugin shows the maps of ETF2L's competitions in a menu. Admins change to a map
with a few key presses, and download maps the server does not have yet from a fast download server.

## Contents

- [Why it exists](#why-it-exists)
- [Examples](#examples)
- [Requirements](#requirements)
- [Installation](#installation)
- [The map menu](#the-map-menu)
  - [Groups](#groups)
  - [A group's maps](#a-groups-maps)
  - [A map's panel](#a-maps-panel)
  - [From the ETF2L menu and in the server console](#from-the-etf2l-menu-and-in-the-server-console)
- [Which maps are listed](#which-maps-are-listed)
  - [When a map counts as on the server](#when-a-map-counts-as-on-the-server)
- [How the map pools are loaded](#how-the-map-pools-are-loaded)
- [Changing the map](#changing-the-map)
- [Downloading maps](#downloading-maps)
  - [Starting a download](#starting-a-download)
  - [The progress panel](#the-progress-panel)
  - [Where maps are saved](#where-maps-are-saved)
- [Commands](#commands)
- [Console variables](#console-variables)
- [Admin overrides](#admin-overrides)
- [More documentation](#more-documentation)

## Why it exists

ETF2L's map pools change every season, and map versions change between them (`cp_process_f12`,
`koth_bagel_rc12`, ...). Typing the exact name into `sm_map` is error-prone, and a server that
lacks the new version cannot change to it at all.

This plugin reads the current map pools from the ETF2L API, so the menu always shows the maps
ETF2L plays right now. A missing map is one key press away from being downloaded.

## Examples

**Scrim night.** The other team asks for koth_product_final. An admin opens `!etf2l_maps`, picks
**6v6**, presses the map's key, then **Change to this map**. The players read (following
`sm_show_activity`):

```
[ETF2L|Maps] ADMIN: Changing the map to koth_product_final.
```

Three seconds later the map changes.

**A new season starts.** ETF2L adds cp_granary_pro_rc17a3 to the pool, and the server does not
have it. The menu marks it `(start download...)` for admins. One key press downloads it from
serveme.tf's fast download server and shows the progress. When the download is done, the map can
be chosen like any other.

**`sm_map` to a missing map.** An admin types `sm_map pl_upward_f12` on a server without that map.
The plugin holds the command, downloads the map, and runs the command again once the map is
there:

```
[ETF2L|Maps] pl_upward_f12 is not on the server; it is downloaded first.
[ETF2L|Maps] pl_upward_f12 is queued for download.
[ETF2L|Maps] pl_upward_f12 has been downloaded.
[SM] Changing map to pl_upward_f12...
```

The last line is SourceMod's own `sm_map`, run again. An admin in game reads the lines in chat and
watches the download in the progress panel meanwhile.

**A team's own server.** With [etf2l-team](../etf2l-team/) and a 6v6 home team, the menu skips the
group level and opens directly with the 6v6 maps.

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| [etf2l-api](../etf2l-api/) plugin | yes | Asks the ETF2L API and stores the answers. Needs SteamWorks 1.2.167 or later and SMJansson. |
| [SteamWorks](https://github.com/alliedmodders/SM-SteamWorks) 1.2.167 or later | yes | Downloads the maps. |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command line of `sm_etf2l_maps`. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l maps`, the menu entry "Maps", and the shared prefix, colors and log level. Without it, messages start with `[Maps]` instead of `[ETF2L\|Maps]`. |
| [etf2l-team](../etf2l-team/) plugin | no | Shows only the home team's map group. |
| [smarchive extension](https://github.com/ETF2L/sm-archive) with its companion plugin | no | Downloads `.bsp.bz2` files (much smaller) and puts `.bz2` maps on a local fast download. |
| [etf2l-sourcetv](../etf2l-sourcetv/) plugin | no | Holds back this plugin's map changes until SourceTV viewers have seen the end of a match. No setting needed. |

## Installation

1. Install etf2l-api with its extensions, and the getopt extension.
2. Copy `addons/sourcemod/plugins/etf2l-maps.smx` of the [release archive](../README.md#quick-start) to
   `addons/sourcemod/plugins/`.
3. Copy `translations/etf2l-maps.phrases.txt` and `translations/etf2l-common.phrases.txt`, shared
   with other ETF2L plugins, to `addons/sourcemod/translations/`. Both have
   every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour)).
4. Load the plugin or change the map. It writes `cfg/sourcemod/etf2l-maps.cfg` on first start.

## The map menu

### Groups

`!etf2l_maps` opens the menu. Its first level is the group of competitions:

```
ETF2L maps
1. 6v6 (9 maps)
2. 9v9 (11 maps)
3. Other modes (3 maps)

0. Exit
```

### A group's maps

The second level lists the maps of a group. What an admin with the change map flag sees:

```
ETF2L maps: 6v6
from the archived 6v6 Season 52 (Summer 2026)
1. Download all missing maps (6)
2. cp_granary_pro_rc17a3 (start download...)
3. cp_gullywash_f9 (start download...)
4. cp_metalworks_f7 (start download...)
5. cp_process_f12
6. cp_subbase_b3a (start download...)
7. cp_sunshine (current map)                  (greyed out)
8. koth_bagel_rc12 (start download...)

9. Next
0. Back
```

**Download all missing maps** is there for admins who may download, when more than one map of the
group is missing and not downloading or queued yet. The number counts all such maps of the group,
also those on later pages. Selecting it answers `6 maps are queued for download.` in chat. Another
admin may queue some of them while the menu is open: when only one is left to queue, the answer
names it (`koth_govan_rc2 is queued for download.`), and when none is left, it is
`The missing maps are being downloaded already.`

What a player without admin rights sees: the same maps, all greyed out, with the missing ones
marked:

```
ETF2L maps: 6v6
from the archived 6v6 Season 52 (Summer 2026)
1. cp_granary_pro_rc17a3 (not on the server)  (greyed out)
2. cp_gullywash_f9 (not on the server)  (greyed out)
3. cp_metalworks_f7 (not on the server)  (greyed out)
4. cp_process_f12  (greyed out)
5. cp_subbase_b3a (not on the server)  (greyed out)
6. cp_sunshine (current map)  (greyed out)
7. koth_bagel_rc12 (not on the server)  (greyed out)
8. koth_govan_rc2 (not on the server)  (greyed out)

9. Next
0. Back
```

The marks after a map name:

| Mark | Meaning |
|---|---|
| (none) | The server has the map. Admins can change to it. |
| `(current map)` | The map the server runs. Greyed out. |
| `(start download...)` | Missing; selecting it starts the download. Only for admins who may download. |
| `(downloading 40%)` | Being downloaded; for admins who may download, selecting it opens the progress panel. Greyed out for everyone else. |
| `(queued for download)` | Waiting for its download; as above. |
| `(not on the server)` | Missing, for players who may not download. Greyed out. |

### A map's panel

For admins who may download, selecting a map the server has opens its panel:

```
cp_process_f12
On the server: maps/cp_process_f12.bsp

1. Change to this map
2. Download again

0. Back
```

The second line names the file: `maps/<map>.bsp` for the server owner's own file,
`download/maps/<map>.bsp` for a downloaded one. **Download again** replaces that file with a fresh
download. For a map in a workshop, VPK or `custom/` file, which is never replaced, the panel says so
and **Download again** is greyed out:

```
koth_product_final
On the server in a workshop, VPK or custom/ file; it cannot be downloaded again.

1. Change to this map
2. Download again                             (greyed out)

0. Back
```

**Change to this map** is greyed out for admins who may download but not change the map (see
[Admin overrides](#admin-overrides)).

Admins who may change the map but not download (for example while the cvar
`sm_etf2l_maps_download` is 0, or with a stricter override) skip this panel: selecting a map changes
to it directly.

### From the ETF2L menu and in the server console

Opened from the ETF2L menu (`!etf2l`, entry "Maps"), the group level has **0. Back** to that
menu. Every **0. Back** redraws the previous level with current data.

In the server console, `sm_etf2l_maps` prints the groups with their competitions and maps instead
(only the home team's group with a 6v6 or Highlander home team):

```
[ETF2L|Maps] 9v9, 11 maps:
  from Highlander Season 36 (Autumn 2026): Premiership
  from Highlander Season 36 (Autumn 2026): High
  ...
  cp_steel_f12 (not on the server)
  koth_ashville_final2 (not on the server)
  koth_product_final
  ...
```

## Which maps are listed

- **6v6** collects the competitions whose team type starts with "6v6", such as "6v6" and "6v6 Fun
  Team". **9v9** those whose team type starts with "Highlander". **Other modes** every other team
  type. A group without maps is not shown.
- A group's maps are the merged map pools of all its **running** competitions, each map once,
  sorted by name.
- When no competition of the 6v6 group runs, it shows the maps of its newest **archived season**
  instead, and so does 9v9; the menu says so ("from the archived 6v6 Season 52 (Summer 2026)").
  Between two seasons, 6v6 keeps showing the last season's maps. Other modes have no such
  fallback.
  - The fallback takes only season competitions (a category with "Season" in it, such as "6v6
    Season"), not archived cups. A running competition of any kind, a cup too, ends the fallback.
  - The season's maps are the merged pools of all its archived competitions: divisions, playoffs,
    3rd place matches and qualifiers, because a playoff may play fewer maps than the top division.
  - A competition's season is the part of its name before the first `:`; "6v6 Season 52 (Summer
    2026)" for "6v6 Season 52 (Summer 2026): Fresh 3rd Place". Two seasons are the same when
    their names match up to the first ` (`.
- With [etf2l-team](../etf2l-team/) and a 6v6 or Highlander home team, only that group is shown:
  the menu opens with its maps, and its **0** is Exit (or Back to the ETF2L menu). When that group
  has no maps, the menu says "ETF2L lists no maps right now." For any other type, or before the
  team's type is known, every group is shown.
- A name from the API that is not a valid map name is logged and left out, so every map is safe in
  paths and URLs. A valid name has only letters, digits, `_`, `-` and `.`, does not start with `.`,
  does not contain `..`, and has at most 63 characters.

### When a map counts as on the server

A map the server has under another name, such as a workshop map, counts as there. A map whose name
only starts with the pool's name (`cp_sunshine_event` for `cp_sunshine`) does not, and neither does
a workshop map not fetched yet. Such a map is shown as missing and is downloaded.

## How the map pools are loaded

At every map start (after the configs ran), and when the plugin is loaded late, the map pools are
loaded anew. One load runs at a time:

1. the running competitions (`/competition/list?archived=0`, 100 per page, every page);
2. only when 6v6 or 9v9 has no running competition: the archived competitions, newest first, until
   a season competition of an older season than the newest of each comes (at most 5 pages);
3. every competition found (`/competition/<id>`), for its map pool.

That is one request per competition plus one per page of the lists, about 30 in November 2026.
etf2l-api keeps every answer and uses it again while it is younger than `sm_etf2l_maps_maxage`
hours, so most map starts ask the API nothing. When the API fails, an older stored answer stands
in. A load that still misses an answer, even a single competition's, is logged and dropped as a
whole: the menu keeps the map pools it had.

Until a load has succeeded, opening the menu or the console listing starts one. A player who opens
the menu then reads "The maps are being loaded from ETF2L; the menu opens when they are there." and
gets the menu when the load finishes, or "The maps could not be loaded from ETF2L. Try again
later." when it fails. When no group has any map, the menu and the console listing say "ETF2L
lists no maps right now."

## Changing the map

Changing needs access to the admin override `sm_etf2l_maps_change`: the change map flag `g` by
default; a configured override replaces that flag.

- The change is announced as an admin action (following `sm_show_activity`), logged, and done
  three seconds later, as `sm_map` does it.
- Another selection within those three seconds replaces the first. A map change from elsewhere
  within them drops it.
- Access and the map are checked again on selection, as the menu may have been open for a while:
  "You may not change the map.", "cp_process_f12 is not on the server." or "cp_process_f12 is the
  current map." answer instead.
- Players who may neither change the map nor download see every map greyed out.
- For a workshop map, `changelevel` gets the name the server finds the map under; the
  announcement shows the pool's name.

The map changes through the `changelevel` server command, the same command that `sm_map` and
SourceMod's `ForceChangeLevel` run in the end. [etf2l-sourcetv](../etf2l-sourcetv/) holds back
`changelevel` during and right after a match, until SourceTV's viewers have seen the end, so it
holds back this plugin's changes as well, without either plugin knowing the other.

## Downloading maps

Admins with access to the admin override `sm_etf2l_maps_download` (the change map flag `g` by
default) download missing maps, while the cvar of the same name, `sm_etf2l_maps_download`, is 1
(the default). The override decides who may download, the cvar whether anybody may. Downloads come
from `sm_etf2l_maps_download_url`, by default serveme.tf's fast download server.

### Starting a download

There are four ways to start one:

| From | How |
|---|---|
| The menu | Select a map marked `(start download...)`, or **Download all missing maps** at the top of a group with more than one missing map not downloading or queued yet. |
| The map's panel | **Download again** replaces a map the server has (a forced download). |
| `sm_map` and `changelevel` | A change to a map the server cannot find, not even by a fuzzy match, is held, the map downloaded and the command run again. `changelevel` only from the server console or RCON; see [docs/downloads.md](docs/downloads.md#sm_map-and-changelevel-to-a-missing-map). |
| The command line | `sm_etf2l_maps download <map>... [--force]` |

### The progress panel

The downloads run one after the other. While one runs, the progress panel shows it every second:

```
Map download 1 of 3
cp_granary_pro_rc17a3.bsp.bz2
12.0 of 31.4 MB at 4.0 MB/s
[|||||||.............] 38%

1. Cancel all 3 downloads

0. Back
```

The third line shows the stage of the running download; the stages and their lines are listed in
[The steps of a download](docs/downloads.md#the-steps-of-a-download).

- **1** cancels the running download and every queued one at once; with a single download it
  reads **Cancel the download**. Everyone reads the cancel, following `sm_show_activity`: "Map
  downloads cancelled: 3."
- A copy onto the [local fast download](docs/downloads.md#local-fast-download) is never cancelled:
  once a map is installed, its copy finishes, whatever cancels the downloads.
- **0** goes back to the menu it came from while the downloads go on; it is Exit when the panel was
  opened by a command.
- When the queue is empty, the panel opens the menu it came from again.
- The admin who started a download is told its result in chat (an admin at the server console reads
  it there), and so is an admin whose held `sm_map` waits for it. The results are listed in
  [The steps of a download](docs/downloads.md#the-steps-of-a-download).
- SourceMod's logs get every queued download, every installed map and copy onto the local fast
  download, every cancel and every error. A map the download server does not have, one over the
  size limit or not a map file, and a download with nothing to do are only told to the admin.

### Where maps are saved

Maps are saved to `tf/download/maps/`, where a TF2 client also saves the maps it downloads. The
server searches that directory last, so a server owner's own files in `maps/` and `custom/` always
win. Players get the new map from the server's `sv_downloadurl` like any other map.

## Commands

| Command | Who | Does |
|---|---|---|
| `sm_etf2l_maps` (`!etf2l_maps`) | everyone | In game: opens the map menu. In the server console: lists the groups and maps. |
| `sm_etf2l_maps download <map>... [--force]` | override `sm_etf2l_maps_download` (`g`) | Queues downloads and, in game, opens the progress panel. `--force` (`-f`) downloads maps the server has again. |
| `sm_etf2l_maps cancel` | override `sm_etf2l_maps_download` (`g`) | Cancels the running and all queued downloads. |
| `sm_etf2l maps ...` | as above | The same, while the etf2l plugin runs. |

`download` and `cancel` work only while `sm_etf2l_maps_download` is 1 ("Map downloads are turned
off." otherwise). Then the server console may always use them, and a player without access to the
override reads "You may not download maps." Examples:

```
sm_etf2l_maps download cp_granary_pro_rc17a3 koth_bagel_rc12
sm_etf2l_maps download cp_process_f12 --force
sm_etf2l_maps cancel
```

`sm_etf2l_maps --help` prints the help, also in the server console; `sm_etf2l_maps download
--help` prints the help of `download`. A wrong command line is answered with an error and the
help. Typed in chat, the help goes to the console and `See console for output.` to chat; a wrong
command line prints the error and `See console for output.` to chat, and the error and the help to
the console.

What `download` answers for each map:

| Answer | When |
|---|---|
| `cp_granary_pro_rc17a3 is queued for download.` | Queued. |
| `cp_process_f12 is on the server already; download it again with --force.` | Without `--force`, for a map the server has. |
| `cp_granary_pro_rc17a3 is being downloaded already.` | The map is downloading or queued; it is not queued twice. |
| `maps/cp_process_f12 is no map name that can be downloaded.` | The name is not [valid](#which-maps-are-listed). |

`cancel` answers "No map download is running." when there is nothing to cancel, and
"cp_granary_pro_rc17a3 is installed already; its copy onto the local fast download finishes." when
only that copy is left (see [The progress panel](#the-progress-panel)).

## Console variables

In `cfg/sourcemod/etf2l-maps.cfg`, written on first start, except `sm_etf2l_maps_version`.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_maps_maxage` | `6` | Hours etf2l-api's stored answers are used before the API is asked again (1 to 168). Applies from the next load of the map pools. |
| `sm_etf2l_maps_download` | `1` | Download missing maps. `0` turns every download off and cancels the running and queued ones, except a [copy onto the local fast download](#the-progress-panel). |
| `sm_etf2l_maps_download_url` | `https://fastdl.serveme.tf/maps` | The fast download directory maps come from, as `<url>/<map>.bsp(.bz2)`, at most 439 characters without a trailing `/`. Empty or longer, every download fails. **Locked**, see below. |
| `sm_etf2l_maps_download_maxsize` | `512` | The largest map in megabytes, compressed and uncompressed (1 to 2047). Applies from the next download. |
| `sm_etf2l_maps_fastdl_path` | empty | The absolute path of a [local fast download](docs/downloads.md#local-fast-download)'s maps directory, at most 144 characters without a trailing `/`. Empty for none. **Locked**, see below. |
| `sm_etf2l_maps_version` | the version | The plugin's version, set by the plugin when it loads; not written to the config file. |

The two locked cvars decide where files come from and where they are written. They keep the value
they have after the first config execution; a later change is reverted, logged and told on the
server console. Reloading the plugin locks them anew with the values they hold then.

The API's URL and timeout are etf2l-api's `sm_etf2l_api_url` and `sm_etf2l_api_timeout`.

## Admin overrides

The cvar `sm_etf2l_maps_download` and the override `sm_etf2l_maps_download` share a name; the
cvar turns downloads on or off for the server, the override decides who may start them.

| Override | Default | Controls |
|---|---|---|
| `sm_etf2l_maps_change` | `g` | Changing the map from the menu. |
| `sm_etf2l_maps_download` | `g` | Downloading maps from the menu and with `sm_etf2l_maps download`, cancelling them with `sm_etf2l_maps cancel` and in the progress panel, and holding an admin's `sm_map` to a missing map for its download. |

Example: only root admins may download, every admin with the change map flag may change maps.
In `addons/sourcemod/configs/admin_overrides.cfg`:

```
"Overrides"
{
	"sm_etf2l_maps_download"	"z"
}
```

A host that does not allow downloads at all sets the cvar instead, in
`cfg/sourcemod/etf2l-maps.cfg`: `sm_etf2l_maps_download 0`.

The etf2l plugin adds two overrides, which apply only to what that plugin adds: `sm_etf2l_maps`
decides who may run the subcommand `sm_etf2l maps` and whether the help of `sm_etf2l` lists
`maps`, and `sm_etf2l_menu_maps` decides who sees the entry "Maps" of the ETF2L menu. Both are open
to everyone by default; the commands still check the two overrides above. `sm_etf2l_maps` has the
name of this plugin's command `sm_etf2l_maps` but does not restrict it. See
[Access control with admin overrides](../etf2l/README.md#access-control-with-admin-overrides).

## More documentation

- [Map downloads in detail](docs/downloads.md): how a download works step by step with its messages,
  forced downloads, the held `sm_map` and `changelevel`, the local fast download with its file
  permissions, and how the downloads work together with etf2l-sourcetv.
