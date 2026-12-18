# etf2l

The `etf2l` plugin gives all ETF2L plugins one shared command, `sm_etf2l`, and one shared menu. It is
**optional**: every other plugin in this repository works without it.

## Contents

- [Why it exists](#why-it-exists)
- [What players see](#what-players-see)
- [Requirements](#requirements)
- [Installation](#installation)
- [Branding for another league](#branding-for-another-league)
- [Customizing messages: prefix and colors](#customizing-messages-prefix-and-colors)
- [Logging](#logging)
- [Running without this plugin](#running-without-this-plugin)
- [The sm_etf2l command](#the-sm_etf2l-command)
- [The ETF2L menu](#the-etf2l-menu)
- [Console variables](#console-variables)
- [Access control with admin overrides](#access-control-with-admin-overrides)
- [More documentation](#more-documentation)

## Why it exists

A server with several ETF2L plugins would otherwise have a command and a menu per plugin. Players
would have to remember `!team`, `!record`, `!connect` and the rest. With this plugin installed,
`!etf2l` is the one entry point: it opens a menu that lists what each installed plugin offers, and
`!etf2l <subcommand>` runs any plugin's command.

It also makes all ETF2L plugins look the same. Their chat messages share one prefix, one set of
colors and one log file, and a server owner changes all of them in one place.

The plugin does nothing visible on its own. Its menu and its subcommands come from the other
plugins. Each plugin registers its own menu entry and subcommand while the etf2l plugin runs; the etf2l
plugin only routes the player to them.

## What players see

A player types `!etf2l` in chat and gets the ETF2L menu. Each line is an entry added by another
plugin. This server runs etf2l-team, etf2l-pause, etf2l-configs, etf2l-maps, etf2l-sourcetv and
etf2l-connect:

```
ETF2L
1. Team
2. Pause
3. Configs
4. Maps
5. SourceTV
6. Connect

0. Exit
```

The same player can skip the menu and run a subcommand directly:

```
!etf2l team             opens the Team panel of etf2l-team
!etf2l div              shows everyone's ETF2L division (etf2l-division)
!etf2l maps download cp_process_f12
```

Every message of an ETF2L plugin starts with the same prefix, followed by the plugin's tag:

```
[ETF2L|Team] You have admin rights as Leader of Eight Bit Heroes.
[ETF2L|Pause] kaiser paused the game.
```

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| [getopt extension](https://github.com/ETF2L/sm-getopt) (`getopt.ext.so`) | yes | Reads the command line of `sm_etf2l` (`--help`, `--version`, errors). The plugin does not load without it. |
| `adminmenu` (ships with SourceMod) | no | Adds the ETF2L menu to SourceMod's admin menu. |

No other ETF2L plugin is needed. This plugin does not talk to the ETF2L API; that is the job of
[etf2l-api](../etf2l-api/).

## Installation

1. Install the getopt extension.
2. Copy `addons/sourcemod/plugins/etf2l.smx` of the [release archive](../README.md#quick-start) to
   `addons/sourcemod/plugins/`.
3. Copy `translations/etf2l.phrases.txt` to `addons/sourcemod/translations/`. It has
   every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour)).
4. Optional: create `addons/sourcemod/configs/etf2l/branding.cfg` to present the plugins as
   another league, with its names, prefix and commands (see
   [Branding for another league](#branding-for-another-league)).
5. Optional: create `addons/sourcemod/configs/etf2l/colors.cfg` to change the message colors (see
   [Customizing messages](#customizing-messages-prefix-and-colors)).
6. Load the plugin with `sm plugins load etf2l` or change the map.

The other ETF2L plugins find it at once: they register their entries when it loads, even if it is
loaded after them.

## Branding for another league

Other leagues can run the plugins under their own name. Create
`addons/sourcemod/configs/etf2l/branding.cfg`:

```
"Branding"
{
	// The league's short name; the default prefix is built from it.
	"short"		"ozf"
	// The league's long name: the title of the menu and of the admin menu item.
	"long"		"ozfortress"
	// The prefix of every message (see "The prefix" below). Without this key it is
	// {etf2l}[<short>{tag}]{default}, here [ozf|Pause].
	"prefix"	"{etf2l}[ozf{tag}]{default}"
	// More commands that run like sm_etf2l, separated by spaces: each name gets
	// sm_ in front, so these are sm_oz and sm_ozf, or !oz and !ozf in chat.
	"commands"	"oz ozf"
}
```

Every key is optional. Without the file, or without a key, the plugin uses its built-in value:
`ETF2L` for both names, the prefix built from the short name and no more commands. `sm_etf2l`
(`!etf2l`) is always registered.

The plugin reads the file once, when it loads. A change takes effect when the plugin is reloaded
(`sm plugins reload etf2l`) or the server restarts. A command removed from the file keeps working
until then, because SourceMod cannot remove a command.

A mistake is logged as an error and only that part is left out; the rest of the file applies:

| Mistake | What happens |
|---|---|
| A key other than `short`, `long`, `prefix` and `commands` (case does not matter) | Ignored. |
| An empty name, or one longer than 63 bytes | The built-in `ETF2L` (or the other name) stays. |
| A command with anything but `a` to `z`, `0` to `9` and `_`, or longer than 28 characters | Not registered. Upper case letters are lowered first, so `OZ` is `sm_oz`. |
| The command `etf2l`, or a command listed twice | Registered once, as `sm_etf2l` or as the first of the two. |
| A command that exists already, from SourceMod or another plugin | Not registered, so the other command stays as it was. |

Only commands that exist when this plugin starts are found. A plugin loaded later that registers
the same `sm_<name>` shares the command with this one: both run.

The names change only this plugin's texts: the menu title, the admin menu item and the
description in the help of `sm_etf2l`. Other plugins can read them with `ETF2L_GetShortName` and
`ETF2L_GetLongName` (see [docs/api.md](docs/api.md)). Texts of the other plugins that mean
ETF2L itself, such as the ETF2L API, the ETF2L configs or ETF2L divisions, still say ETF2L. The
help and errors of the subcommands always show `sm_etf2l`, whichever command was typed.

## Customizing messages: prefix and colors

### The prefix

The prefix is the text in front of every ETF2L message. It is the `prefix` of
[branding.cfg](#branding-for-another-league), or built from the short name. The default is:

```
{etf2l}[ETF2L{tag}]{default}
```

`{tag}` becomes `|` and the plugin's tag, so etf2l-pause writes `[ETF2L|Pause]`. A plugin without
a tag, such as this plugin itself, writes `[ETF2L]`. The color codes are explained below. Some
examples:

| `prefix` | Result |
|---|---|
| `{etf2l}[ETF2L{tag}]{default}` | `[ETF2L\|Pause] kaiser paused the game.` |
| `{etf2l}[8BH{tag}]{default}` | `[8BH\|Pause] kaiser paused the game.` |
| `{highlight}>>{default}` | `>> kaiser paused the game.` (no tag at all) |

Only the first 127 bytes of the prefix are used.

Consoles and log files get the prefix and the message without colors; emotes such as `:check:`
appear there as their symbols too.

The codes work in the plugins' messages and phrases only. Text from outside, such as player
names, ETF2L team names, map names and values from ETF2L's config repository, is shown as it is: a
player named `{admin}kaiser` reads `{admin}kaiser`, not `kaiser` in the admin color.

### Color roles

Messages do not use fixed colors. They use **roles**, such as `{highlight}` for the subject of a
message. Each role has a built-in color:

| Role | Built-in color | Used for |
|---|---|---|
| `{etf2l}` | `#5B7BB0` | the prefix (a lighter shade of ETF2L's blue) |
| `{value}` | `#DA790B` | values in a message |
| `{highlight}` | `#99CCFF` | what a message is about |
| `{success}` | `#9EC34F` | something that worked |
| `{warning}` | `#FFB000` | something to look at |
| `{error}` | `#FF4040` | something that failed |
| `{muted}` | `#AAAAAA` | details |
| `{admin}` | `#D4A0FF` | notices for admins |
| `{red}` | `#FF3F3F` | the RED team |
| `{blu}` | `#99CCFF` | the BLU team |
| `{spectator}` | `#CCCCCC` | spectators |

Besides the roles, `{default}` is the game's normal chat color, `{team}` the team color of the
player a message is about, and `{#RRGGBB}` any color. All codes and emotes are listed in
[docs/messages.md](docs/messages.md#color-codes).

To change the roles, create `addons/sourcemod/configs/etf2l/colors.cfg`. List only the roles you
want to change, by their name in lower case; the `#` is optional:

```
"Colors"
{
	"highlight"	"#FFD700"
	"etf2l"		"5B7BB0"
	"success"	"#00FF7F"
}
```

The file is read at every map start, and when the plugin is loaded during a map. A role it leaves
out keeps its built-in color. An unknown role, or a value that is not a six-digit hex color, is
logged as an error and ignored. A file that is not a valid KeyValues file is logged as an error, and
all roles keep their built-in colors.

## Logging

Every ETF2L plugin writes its log lines to two places:

- SourceMod's normal log (`addons/sourcemod/logs/L<date>.log`); errors go to its error log
  (`errors_<date>.log`) instead.
- The shared file `addons/sourcemod/logs/etf2l_<date>.log`, with the plugin's file name and the
  level on every line.

A line has the plugin's prefix and no colors. A line of etf2l-sourcetv in the shared log:

```
L 12/04/2026 - 20:41:07: [etf2l-sourcetv.smx] [INFO] [ETF2L|SourceTV] Holding back the map change to cp_process_f12 for 90 seconds, until SourceTV caught up
```

`sm_etf2l_log_level` sets the lowest level that is written: `debug`, `info`, `warning` or `error`,
in any case. A change applies at once. Set it to `debug` while you look into a problem:

```
sm_etf2l_log_level debug
```

Any other value is logged as an error, and `info` holds until the cvar has a valid level again.

## Running without this plugin

Every ETF2L plugin includes this plugin's message, menu and log code at compile time, so it works
the same way without it. What changes:

| With the etf2l plugin | Without it |
|---|---|
| `!etf2l` menu and `sm_etf2l <subcommand>` | Gone. Each plugin keeps its own commands (`!team`, `!record`, ...). |
| Names, prefix `[ETF2L\|Pause]` and commands from `configs/etf2l/branding.cfg` | Only the tag: `[Pause]`, in the built-in `{etf2l}` color. `ETF2L_GetShortName` and `ETF2L_GetLongName` give `ETF2L`. |
| Colors from `configs/etf2l/colors.cfg` | The built-in colors. |
| Log level from `sm_etf2l_log_level` | `info`. |
| Menu keys in the player's language | English. |
| Menus opened from an entry have **0. Back** | Menus have **0. Exit**. |

This makes the ETF2L plugins usable on any server: without this plugin they look and behave like
ordinary, unbranded SourceMod plugins.

The plugin can be loaded and unloaded at any time. When it is reloaded, the other plugins register
their subcommands and entries again on their own.

## The sm_etf2l command

`sm_etf2l` (`!etf2l` or `/etf2l` in chat) is open to everyone. The commands of
[branding.cfg](#branding-for-another-league), such as `sm_oz`, do the same; the help keeps showing
`sm_etf2l`.

| Command line | What happens |
|---|---|
| `sm_etf2l` | In game: opens the ETF2L menu. In the server console: prints the help. A player who sees no menu entry gets the help instead. |
| `sm_etf2l <subcommand> [arguments]` | Runs a subcommand of another plugin with the arguments after it. The subcommand name is case-insensitive. |
| `sm_etf2l <subcommand> --help` | Prints the subcommand's own help, for subcommands that read their arguments with getopt (all of this repository's do). |
| `sm_etf2l --help` | Prints the help with every subcommand the caller may run. |
| `sm_etf2l --version` | Prints the plugin's version, such as `sm_etf2l 3.5.0`. |

The help lists only the subcommands the caller has access to, sorted by name. On a team server
with etf2l-team and etf2l-maps:

```
# sm_etf2l <command>
# The ETF2L menu, or a subcommand of one of its plugins

## Commands
   maps     The maps of ETF2L's competitions; admins change to one
   team     The ETF2L team of this server: members, results, fixtures and player history
```

An unknown subcommand or option is answered with an error and the help. Typed in chat, the error
and `See console for output.` go to chat, and the error and the help go to the console. `--help`
typed in chat works the same way: the help goes to the console, `See console for output.` to chat.
A typo on the same team server:

```
ERROR: unknown command 'mpas', expected one of: maps, team
```

Other answers:

| Situation | Answer |
|---|---|
| The caller may run no subcommand at all and types anything but an option, such as `sm_etf2l mpas` (or `sm_etf2l` alone without a menu entry); the server console gets this while no plugin has registered a subcommand | `[ETF2L] sm_etf2l has no subcommands for you.`, with the command as it was typed, such as `sm_oz` |
| The player has no access to the subcommand | `[ETF2L] You do not have access to this subcommand.` |
| A menu entry's plugin was unloaded, or the player lost access to the entry, while the menu was open | `[ETF2L] This menu entry is no longer available.` |

The subcommand of a paused or failed plugin is neither listed nor run: it is answered as an
unknown subcommand.

### Subcommands of the ETF2L plugins

| Subcommand | Plugin | Same as |
|---|---|---|
| `team` | [etf2l-team](../etf2l-team/) | `sm_etf2l_team`, `sm_team` |
| `div`, `divdetail` | [etf2l-division](../etf2l-division/) | `sm_div`, `sm_divdetail` |
| `maps` | [etf2l-maps](../etf2l-maps/) | `sm_etf2l_maps` |
| `config` (singular) | [etf2l-configs](../etf2l-configs/) | `sm_etf2l_configs` |
| `sourcetv` | [etf2l-sourcetv](../etf2l-sourcetv/) | `sm_etf2l_sourcetv`, `sm_record` |
| `connect` | [etf2l-connect](../etf2l-connect/) | `sm_etf2l_connect` |
| `tournament` | [etf2l-tournament-state](../etf2l-tournament-state/) | `sm_etf2l_tournament_state`, `sm_tournament` |
| `preflight` | [etf2l-preflight](../etf2l-preflight/) | `sm_etf2l_preflight`, `sm_preflight` |
| `director` | [etf2l-director](../etf2l-director/) | `sm_etf2l_director` |
| `feedback` | [etf2l-feedback](../etf2l-feedback/) | `sm_etf2l_feedback` |

etf2l-pause has a menu entry but no subcommand. etf2l-division, etf2l-tournament-state,
etf2l-director and etf2l-feedback have subcommands but no menu entry, and etf2l-api has neither.

## The ETF2L menu

The menu lists the entries a player may see, sorted by the order each plugin gives its entry:

| Order | Entry | Plugin | Opens |
|---:|---|---|---|
| 10 | Team | etf2l-team | the Team panel |
| 20 | Pause | etf2l-pause | the pause panel |
| 30 | Configs | etf2l-configs | the configs panel |
| 35 | Preflight | etf2l-preflight | the checklist panel |
| 40 | Maps | etf2l-maps | the map menu |
| 50 | SourceTV | etf2l-sourcetv | the SourceTV menu |
| 60 | Connect | etf2l-connect | the Connect menu |

The Pause entry shows the pause's state in its label: `Pause (paused 0:35)` while the game is
paused, `Pause (unpausing)` during the unpause countdown, and `Pause (Red asks)` while RED asks
for a pause (`Pause (Blue asks)` for BLU).

Every menu opened from an entry has **0. Back** to return to the ETF2L menu. The same menu opened
with its own command (for example `!team`) has **0. Exit** instead.

All ETF2L menus use the same keys:

| Key | Meaning |
|---|---|
| 1 to 8 | The items of the page. |
| 9 | Next page, while there is one. |
| 0 | Previous page from the second page on. On the first page: Back, or Exit when there is nowhere to go back to. |

The pause panel of etf2l-pause is the exception: its items are on keys 6 to 8, which keeps 1 to 5
free for weapon switching during a match. When the plugin opens it by itself for a pause, it has
no 0 key either.

### In SourceMod's admin menu

When the `adminmenu` plugin runs, admins also find the item **ETF2L** (the long name of
[branding.cfg](#branding-for-another-league)) in the **Server Commands** category of `!admin`. It
is shown to an admin only when the ETF2L menu has at least one entry for them. Opened from there, the ETF2L menu has **0. Back** to the admin menu.

## Console variables

The plugin writes no config file of its own. Set its cvars in `server.cfg`; the log level applies
at once. The names, prefix and commands are in [branding.cfg](#branding-for-another-league).

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_log_level` | `info` | The lowest level that is logged: `debug`, `info`, `warning` or `error`, in any case. Any other value is logged as an error and `info` holds. |
| `sm_etf2l_version` | the version | The plugin's version, set by the plugin when it loads; not written to the config file. |

## Access control with admin overrides

Each plugin decides who may run its subcommands and see its menu entries. Change that with
SourceMod's command overrides in `addons/sourcemod/configs/admin_overrides.cfg`:

| Override | Controls |
|---|---|
| `sm_etf2l_<subcommand>` | Who may run `sm_etf2l <subcommand>`, and whether the help lists it. |
| `sm_etf2l_menu_<id>` | Who sees the menu entry with that id. |

Example: only admins with the `b` flag may run the subcommand `!etf2l connect` (players can still
type `!etf2l_connect`; see below):

```
"Overrides"
{
	"sm_etf2l_connect"	"b"
}
```

Where a plugin has its own command named `sm_etf2l_<subcommand>` (`sm_etf2l_connect`,
`sm_etf2l_team`, `sm_etf2l_maps`, ...), the subcommand override has the same name, but it **only
restricts the subcommand**. The plugins' own commands are console commands open to everyone, and
SourceMod's overrides do not restrict those. To restrict a feature completely, use the admin
overrides each plugin's README lists for its actions.

The menu entry ids are `team`, `pause`, `config`, `preflight`, `maps`, `sourcetv`, `connect` and
`branding`. To hide the Configs entry from everyone without the `i` flag:

```
"Overrides"
{
	"sm_etf2l_menu_config"	"i"
}
```

The override of a subcommand does not change the menu, and the override of a menu entry does not
change the subcommand. The server console may always run every subcommand.

## More documentation

The include `scripting/include/etf2l.inc` (library `etf2l`) lets your plugin add subcommands and
menu entries, and gives it the shared messages, panels and logs:

- [Subcommands and menu entries](docs/api.md): how a plugin adds a subcommand to `sm_etf2l` and an
  entry to the ETF2L menu, and how it depends on the plugin optionally.
- [Messages, colors, emotes and logs](docs/messages.md): the stocks that print chat and console
  messages and write logs, with the shared prefix, color roles, emotes and translations.
- [Panels](docs/panels.md): `ETF2LPanel`, the menu every ETF2L plugin shows, with its keys and its
  way back.
- [Symbols the TF2 chat font can draw](docs/chat-glyphs.md): which Unicode symbols a TF2 client
  shows in chat, and why the emotes are the ones they are.
