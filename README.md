# ETF2L SourceMod plugins

**PRE-RELEASE**: The plugins are in beta and not yet ready for official match use.

They are only publically available for testing and feedback.
Expect errors, broken features and missing or outdated documentation.

Please report any bugs you find, and suggest improvements.

SourceMod plugins for Team Fortress 2 servers that play in [ETF2L](https://etf2l.org), the European
TF2 league. They record and upload match demos, keep the league's configs current, make pauses fair,
show players' divisions, give a team's members admin rights by their ETF2L role, and more.

Every plugin works on its own. Install only the ones you need.

## Contents

- [The plugins](#the-plugins)
- [How they fit together](#how-they-fit-together)
- [The etf2l plugin is optional](#the-etf2l-plugin-is-optional)
- [Quick start](#quick-start)
- [Common behaviour](#common-behaviour)
- [Documentation](#documentation)
- [Platform](#platform)
- [Reporting a bug](#reporting-a-bug)
- [Contributing](#contributing)

## The plugins

| Plugin | What it does | For |
|---|---|---|
| [etf2l](etf2l/) | One command, `!etf2l`, and one menu for all ETF2L plugins; the shared prefix, colors and log; names, prefix and commands for another league | every server with more than one of these plugins |
| [etf2l-api](etf2l-api/) | Asks the ETF2L API for other plugins, with stored answers and the rate limit handled | plugins that need ETF2L data |
| [etf2l-team](etf2l-team/) | Admin rights by ETF2L team role, and the team's members, results and fixtures in game | a team's own server |
| [etf2l-division](etf2l-division/) | Each player's ETF2L team and division, at connect and with `!div` | mix, pug and public servers |
| [etf2l-maps](etf2l-maps/) | A menu of the maps ETF2L plays now; changes and downloads maps | any league server |
| [etf2l-configs](etf2l-configs/) | Keeps ETF2L's config files current from ETF2L's repository; compares settings | match servers |
| [etf2l-sourcetv](etf2l-sourcetv/) | Records every match and uploads it to demos.tf; holds map changes for SourceTV | match servers |
| [etf2l-pause](etf2l-pause/) | Freezes players during a pause, keeps chat working, adds league pause rules | match servers |
| [etf2l-connect](etf2l-connect/) | Connect strings for the server and SourceTV, with or without Steam Datagram Relay | any server |
| [etf2l-tournament-state](etf2l-tournament-state/) | Follows tournament matches for other plugins; `!tournament` tells the match's state | match servers, for etf2l-sourcetv and etf2l-configs |
| [etf2l-preflight](etf2l-preflight/) | Checks before a match that players record demos, the configs are current, nobody is AFK, SourceTV records, the required plugins run and the whitelist is loaded; can block the ready-up while a check fails | match servers |
| [etf2l-director](etf2l-director/) | Directs SourceTV's camera instead of the engine's auto director: it uses `tv_delay` to see what happens next, and the tf2director extension decides the shots. With demoadddata the cut also goes into the demo | servers that broadcast or record matches |
| [etf2l-feedback](etf2l-feedback/) | Writes a report about the server for bug reports: versions, plugins, extensions, cvars, the other plugins' state and the last log lines | every server, when you report a bug |
| [etf2l-demo-additions](etf2l-demo-additions/) | Five plugins that write the players' inputs, network values and client cvars, every hitscan shot and hit, and the server's setup into SourceTV demos, with a Perl command that reads them back | servers that record matches |
| [etf2l-branding](etf2l-branding/) | Places tournament medals of ETF2L and every other league anywhere on a map, at any size, through panels or commands; kept per map; seen by SourceTV only, or also by spectators or everyone | servers that broadcast or record matches, or show medals to players |

## How they fit together

Only six dependencies exist between the plugins themselves. Everything else is optional: a plugin
uses another one when it runs, and works without it.

```mermaid
flowchart TB
    api[etf2l-api]
    team[etf2l-team]
    division[etf2l-division]
    maps[etf2l-maps]
    sourcetv[etf2l-sourcetv]
    configs[etf2l-configs]
    pause[etf2l-pause]
    connect[etf2l-connect]
    tstate[etf2l-tournament-state]
    preflight[etf2l-preflight]
    director[etf2l-director]
    feedback[etf2l-feedback]
    branding[etf2l-branding]
    core[etf2l]

    team -- requires --> api
    division -- requires --> api
    maps -- requires --> api
    sourcetv -- requires --> tstate
    configs -- requires --> tstate
    preflight -- requires --> tstate

    division -. "optional: home team's type" .-> team
    maps -. "optional: home team's map group" .-> team
    maps -. "no dependency: its changelevel is held back" .- sourcetv

    feedback -. "optional: their state in the report" .-> api & tstate
    preflight -. "optional: their checks" .-> configs & sourcetv

    team & division & maps & sourcetv & configs & pause & connect & tstate & preflight & director & feedback & branding -. "optional: !etf2l subcommand or menu entry, prefix, log level" .-> core
    api -. "optional: log prefix, log level" .-> core
```

Solid arrows are required: the plugin does not load without the other one. Dotted arrows are
optional. The dotted line without an arrowhead between etf2l-maps and etf2l-sourcetv is no
dependency at all: etf2l-maps changes maps with `changelevel`, which etf2l-sourcetv holds back
for SourceTV like any other, without either plugin knowing the other.

The plugins also need some SourceMod extensions that are not part of this repository. Solid
arrows are required again, dotted arrows optional. Of the extensions that ship with SourceMod the
diagram shows only DHooks; it leaves out SDKTools, SDKHooks (required by etf2l-branding), TF2
Tools, clientprefs (required by etf2l-pause) and RegEx (required by etf2l-division):

```mermaid
flowchart LR
    subgraph This repository
        core[etf2l]
        api[etf2l-api]
        team[etf2l-team]
        division[etf2l-division]
        maps[etf2l-maps]
        sourcetv[etf2l-sourcetv]
        configs[etf2l-configs]
        pause[etf2l-pause]
        connect[etf2l-connect]
        tstate[etf2l-tournament-state]
        preflight[etf2l-preflight]
        director[etf2l-director]
        feedback[etf2l-feedback]
        demoadditions[etf2l-demo-additions]
        branding[etf2l-branding]
    end
    getopt([getopt extension])
    steamworks([SteamWorks extension])
    jansson([SMJansson extension])
    git([git extension])
    smarchive([smarchive extension])
    dhooks([DHooks, ships with SourceMod])
    demoadd([demoadddata extension])
    stvm([SourceTV Manager extension])
    tf2director([tf2director extension])
    stvcameras([stvcameras extension])

    api --> steamworks
    api --> jansson
    core & team & division & maps & sourcetv & configs & connect & tstate & preflight & director & feedback & branding --> getopt
    maps --> steamworks
    sourcetv --> steamworks
    connect --> steamworks
    configs --> git
    connect & pause & preflight & director --> dhooks
    maps -.-> smarchive
    sourcetv -.-> smarchive
    sourcetv -.-> demoadd
    sourcetv -.-> stvm
    director --> stvm
    director --> tf2director
    director -.-> demoadd
    director -.-> stvcameras
    demoadditions --> demoadd
```

The full table, with download links and what each optional dependency adds, is in
[dependencies.md](dependencies.md).

## The etf2l plugin is optional

The [etf2l](etf2l/) plugin is the shared front end: with it, players type `!etf2l` and get one
menu with the entries of the installed plugins, and every message starts with `[ETF2L|...]`.

**No plugin requires it.** Without it, each plugin behaves like an ordinary, unbranded SourceMod
plugin:

| | With the etf2l plugin | Without it |
|---|---|---|
| Commands | `!etf2l team`, `!etf2l maps`, ... and each plugin's own | each plugin's own: `!team`, `!etf2l_maps`, `!record`, ... |
| Menu | one ETF2L menu with every plugin's entry | each plugin's own menu |
| Message prefix | `[ETF2L\|Pause]`, configurable | `[Pause]` |
| Colors | configurable in `configs/etf2l/colors.cfg` | built in |
| Log level | `sm_etf2l_log_level` | `info` |

So a server owner who only wants pause handling installs etf2l-pause and nothing else. Its players
read `[Pause] kaiser paused the game.` and never see the word ETF2L.

## Quick start

For any server with all the plugins (install fewer if you need fewer):

1. Download `etf2l-plugins-<version>.tar.gz` and `sha256sums.txt` of the latest
   [release](https://github.com/ETF2L/plugins/releases). Every plugin of a release has the same
   version. `sha256sums.txt` holds the SHA-256 of every `.smx` in the archive.
2. Install SourceMod 1.12 and the extensions: [getopt](https://github.com/ETF2L/sm-getopt),
   [SteamWorks](https://github.com/alliedmodders/SM-SteamWorks) 1.2.167 or later,
   [SMJansson](https://github.com/davenonymous/SMJansson) (for etf2l-api),
   [git](https://github.com/ETF2L/sm-git) (for etf2l-configs), and optionally
   [smarchive](https://github.com/ETF2L/sm-archive) with its companion plugin `smarchive.smx`.
   DHooks ships with SourceMod. etf2l-director
   also needs [tf2director](https://github.com/etf2l/sm-tf2-director) and
   [SourceTV Manager](https://github.com/peace-maker/sourcetvmanager); see
   [dependencies.md](dependencies.md) for every dependency.
3. Unpack the archive into the server's `tf/` directory: it is laid out like it, with every
   plugin in `addons/sourcemod/plugins/` and their translations, gamedata, configs and sources
   next to them. For fewer plugins, copy only their files. For example, for etf2l-pause:

   ```
   addons/sourcemod/plugins/etf2l-pause.smx
   addons/sourcemod/gamedata/etf2l-pause.games.txt
   addons/sourcemod/translations/etf2l-pause.phrases.txt
   ```

   Several plugins also share `translations/etf2l-common.phrases.txt` and
   `gamedata/etf2l-common.games.txt`; each plugin's README says which it needs.

4. Create the directory `tf/custom/etf2l/` (for etf2l-configs) and start the server once. Each
   plugin except etf2l writes its config file to `cfg/sourcemod/`.
5. Set what you need, such as the demos.tf API key (`sm_etf2l_sourcetv_demostf_apikey`) or the
   team id (`sm_etf2l_team_id`), and restart.

## Common behaviour

These hold for every plugin of this repository:

- **One look.** Every chat message has the plugin's tag (`[ETF2L|Maps]`, or `[Maps]` without the
  etf2l plugin) and uses the same color roles. Every menu uses the same keys: items on 1 to 8,
  **9** Next while another page follows, **0** Back or Exit on the first page and Previous from
  the second (the pause panel keeps 1 to 5 free for weapon switching).
- **Logs** go to SourceMod's logs and to the shared `addons/sourcemod/logs/etf2l_<date>.log`.
- **Translations:** every message to players is in English, German, Polish, Spanish, French,
  Portuguese (European), Swedish, Italian, Russian and Finnish; a player reads their TF2 client's
  language, English for any other. etf2l-api has no messages and no translations.
- **Config files:** each plugin except etf2l and etf2l-feedback writes
  `cfg/sourcemod/<plugin>.cfg` on its first start. Every plugin but etf2l-pause has a version cvar, such as `sm_etf2l_maps_version`; the
  plugin sets it when it loads, and it is not written to that file. The etf2l plugin's cvar `sm_etf2l_log_level`
  goes into `server.cfg`; its names, prefix and extra commands for another league are in
  `configs/etf2l/branding.cfg` (see [Branding](etf2l/README.md#branding-for-another-league)).
- **Admin overrides:** each plugin's admin checks can be changed with SourceMod's overrides. Each
  plugin's README lists its overrides, where it has any. With the etf2l plugin, the overrides
  `sm_etf2l_<subcommand>` and `sm_etf2l_menu_<entry>` also decide who may run a plugin's
  `!etf2l` subcommand and who sees its menu entry; see
  [Access control](etf2l/README.md#access-control-with-admin-overrides).
- **Locked cvars:** some cvars keep the value they have after the first config execution:
  `sm_etf2l_api_url`; every `sm_etf2l_team_*` cvar except `sm_etf2l_team_version`;
  `sm_etf2l_maps_download_url` and `sm_etf2l_maps_fastdl_path`; and `sm_etf2l_configs_url`. A
  later change is reverted and logged. Edit the plugin's config file and restart the server to
  change them.
- **No match disruption:** etf2l-configs writes and loads no config while a match runs.
  etf2l-sourcetv starts no automatic upload while a match runs; an upload an admin starts runs at
  any time. etf2l-maps does not wait: its downloads can run during a match.

## Documentation

| | |
|---|---|
| [dependencies.md](dependencies.md) | Every dependency, where to get it, and which plugin needs it |
| each plugin's `README.md` | What it does, commands, menus, cvars, overrides |
| each plugin's `docs/` | Details, and APIs for other plugins |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Building, testing, code rules and the documentation style |

Plugins with an API for other plugins:

| Plugin | API |
|---|---|
| etf2l | [subcommands and menu entries](etf2l/docs/api.md), [messages and logs](etf2l/docs/messages.md), [panels](etf2l/docs/panels.md) |
| etf2l-api | [getting started](etf2l-api/docs/getting-started.md), [reference](etf2l-api/docs/reference.md), [caching and the rate limit](etf2l-api/docs/caching.md) |
| etf2l-team | [the home team](etf2l-team/docs/api.md) |
| etf2l-sourcetv | [recording and demos](etf2l-sourcetv/docs/api.md) |
| etf2l-tournament-state | [the tournament match](etf2l-tournament-state/docs/api.md) |
| etf2l-configs | [the last sync and the settings comparison](etf2l-configs/README.md#for-other-plugins) |
| etf2l-connect | [addresses and SDR clients](etf2l-connect/docs/api.md) |

## Platform

The plugins run on Linux and Windows servers, 32-bit and 64-bit, except etf2l-director. The gamedata of etf2l-pause,
etf2l-preflight, etf2l-connect and etf2l-director finds the game's and the engine's functions by
symbol on Linux and by byte signature on Windows; mm-gamedata-recipes computes its Windows values
and offsets from the recipes next to each file. **etf2l-director** needs a Linux server: its
tf2director extension is built for Linux only.

etf2l-feedback and etf2l-demo-additions-server-info share the gamedata file
`etf2l-common.games.txt`, which only tells 32-bit from 64-bit and works on every platform. The
other plugins have no gamedata.

## Reporting a bug

Install [etf2l-feedback](etf2l-feedback/), run `sm_etf2l_feedback` in the server console and
paste the report into the [bug report form](https://github.com/ETF2L/plugins/issues/new/choose).

## AI disclosure

AI helped build this project. If that bothers you, no hard feelings - this project is just not for you.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).
