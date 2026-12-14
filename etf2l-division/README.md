# etf2l-division

The `etf2l-division` plugin shows each player's ETF2L team and division. When a player connects,
everyone reads who they are on ETF2L; `!div` lists everyone on the server, and `!divdetail` opens a
player's ETF2L profile. As players join, the chat shows announcements like these:

```
[ETF2L|Division] kaiser (kaiser), Eight Bit Heroes, Season 53 Division 2 [T2]
[ETF2L|Division] newguy (nwg), Some Team, inactive
[ETF2L|Division] random (rnd), no team
[ETF2L|Division] lurker, unregistered
```

## Contents

- [Why it exists](#why-it-exists)
- [Examples](#examples)
- [Requirements](#requirements)
- [Installation](#installation)
- [The division line](#the-division-line)
- [Which team type is shown](#which-team-type-is-shown)
- [Lookups and the rate limit](#lookups-and-the-rate-limit)
- [Commands](#commands)
- [Console variables](#console-variables)
- [Admin overrides](#admin-overrides)

## Why it exists

On a mix, pug or public server, players want to know who they play with and against: whether the
scout who just joined plays in the Premiership or in Open. Without this plugin, someone has to
look up each player on etf2l.org by hand.

## Examples

**A mix server.** Players see at a glance how strong the people joining are, and can balance the
teams before the mix starts. Nothing to configure: install it and it announces every player.

**A public server where only admins see the connect announcement.** Some players do not want
their league history shown to strangers. Show the announcement to admins only:

```
sm_etf2l_division_announce_adminsonly 1
```

Admins still read the announcement in chat; everyone can still run `!div` themselves.

**A Highlander community.** Show players' Highlander teams instead of their 6v6 teams:

```
sm_etf2l_division_teamtype "Highlander"
```

**A team's own server.** With [etf2l-team](../etf2l-team/) on the same server, the home team's
type wins: a Highlander team's server shows Highlander divisions without any setting.

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| [etf2l-api](../etf2l-api/) plugin | yes | Asks the ETF2L API and stores the answers. Needs SteamWorks 1.2.167 or later and SMJansson. |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command lines of `sm_div` and `sm_divdetail`. |
| regex extension (ships with SourceMod) | yes | Reads season numbers from competition names. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l div` and `!etf2l divdetail`, and the shared prefix, colors and log level. Without it, messages start with `[Division]` instead of `[ETF2L\|Division]`. |
| [etf2l-team](../etf2l-team/) plugin | no | Its home team's type (6v6 or Highlander) wins over `sm_etf2l_division_teamtype`. |

## Installation

1. Install etf2l-api with its extensions, and the getopt extension.
2. Copy `addons/sourcemod/plugins/etf2l-division.smx` of the [release archive](../README.md#quick-start) to
   `addons/sourcemod/plugins/`.
3. Copy `translations/etf2l-division.phrases.txt` to `addons/sourcemod/translations/`. It has
   every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour)).
4. Load the plugin or change the map. It writes `cfg/sourcemod/etf2l-division.cfg` on first start.

Loaded onto a running server, it waits for the configs to run, then looks up everyone already
there together in one lookup and announces them as if they had just connected (unless
`sm_etf2l_division_enable` is 0).

## The division line

```
<name in game> (<ETF2L name>), <team>, <season> <division> [T<tier>]
```

| Part | Meaning |
|---|---|
| `kaiser (kaiser)` | the in-game name in the player's team color, and the ETF2L name |
| `Eight Bit Heroes` | the player's team of the [shown team type](#which-team-type-is-shown), highlighted |
| `Season 53` | the team's newest season (see `sm_etf2l_division_seasonsonly`) |
| `Division 2` | the division the team played there, highlighted |
| `[T2]` | the division's tier; 0 is the highest (Premiership) |

A competition is a season when its ETF2L category contains "Season", such as "6v6 Season" or
"Highlander Season"; its name does not matter. A season's name is shortened to "Season N" when it
contains "Season" followed by a number, with that capital S: "Highlander Season 9 powered by
marketplace.tf" becomes "Season 9". A season name without such a number stays as it is. Other
competitions keep their full name, even when it mentions a season, such as "Basketball 2on2 Cup:
Season 25 Warm-up".

With `sm_etf2l_division_seasonsonly 0`, the newest competition may be a cup. One without
divisions has neither division nor tier, so the line ends with its name:

```
[ETF2L|Division] kaiser (kaiser), Lumber Yard, 6v6 Christmas Cup 2026
```

The names and titles from the game and from ETF2L are shown as they are: a `{red}` or `:star:` in
them stays text, without a color or symbol.

A player can end up in one of these states:

| Line ends in | Meaning |
|---|---|
| `..., Season 53 Division 2 [T2]` | registered, with a team that played a season |
| `..., Some Team, inactive` | a team without a season: it never played one (or, with `sm_etf2l_division_seasonsonly 0`, any competition). Not the same as etf2l-team's Inactive role. |
| `..., no team` | registered, without a team of the shown type |
| `lurker, unregistered` | ETF2L does not know the player |
| `..., pending` | the lookup is still running |
| `..., unknown` | no answer: the API failed and nothing is stored for the player, or the player has no SteamID |

`!div` also appends the player's ETF2L title, such as `- Player` or `- League Admin`, when they
have one. The connect announcement does not.

### The connect announcement

- It comes once per connection, as soon as the lookup has finished and the player is in the game,
  in each recipient's language.
- SourceTV and Replay get it too, so it is in their demos, unless only admins see it.
- A player who stays through a map change is not announced again. A player who reconnects is.
- A player whose lookup ends "unknown" is not announced.
- A player whose lookup finishes, or who enters the game, while `sm_etf2l_division_announce` or
  `sm_etf2l_division_enable` is 0 is not announced later, when the cvar is turned on again.

## Which team type is shown

1. When [etf2l-team](../etf2l-team/) runs and its home team is a 6v6 or a Highlander team, that
   type is shown. A fun team counts as its type: a "Highlander Fun Team" home team shows
   Highlander teams.
2. Otherwise `sm_etf2l_division_teamtype`: without etf2l-team, while it does not know its home
   team's type (no home team set, no answer yet, a team ETF2L does not know, or a team without
   competitions), or when the home team is of another type, such as 2v2.

So on a Highlander team's server, players' Highlander teams are shown, whatever the cvar says.

A player's team of exactly the shown type is shown, in any case. A player's fun team counts as its
type too: a player whose only 6v6 team is a "6v6 Fun Team" shows that fun team, while a player
with both shows the 6v6 team. `sm_etf2l_division_teamtype "6v6 Fun Team"` shows players' 6v6 fun
teams only.

## Lookups and the rate limit

The ETF2L API allows 60 requests per minute for everyone behind the same address. etf2l-api
handles the limit for all plugins; this plugin only decides what to ask for and how fresh it must
be:

- A player connecting is one request for `/player/<steamid64>`.
- When the plugin is loaded onto a running server, or `sm_etf2l_division_enable` is turned on,
  the players already there are asked for together: one request per 25 players not stored young
  enough. When one of these requests fails, the stored answers of its players stand in, however
  old. Each player without a stored answer, or with a stored "unregistered" one, is then looked up
  alone, as at a connect.
- A stored answer is used while it is younger than `sm_etf2l_division_maxage` days. An
  "unregistered" answer is stored too, so a stranger does not cost a request at every connect.
- When the API fails, an older stored answer stands in. Without one the player is "unknown" until
  they reconnect, and the log says `No ETF2L data for <name> (<steamid64>)` (info).

To force a fresh lookup of one player, delete their file in `addons/sourcemod/data/etf2l-api/cache/`,
such as `player_76561198014256258.json`.

## Commands

| Command | Who | Does |
|---|---|---|
| `sm_div [target]` (`!div`) | everyone | One line per player on the server, or for the targets. |
| `sm_divdetail <target>` (`!divdetail`) | everyone | Opens the target's ETF2L profile in the MOTD window. |
| `sm_etf2l div [target]` | everyone | The same as `sm_div`, while the etf2l plugin runs. |
| `sm_etf2l divdetail <target>` | everyone | The same as `sm_divdetail`, while the etf2l plugin runs. |

Targets are SourceMod's: a name, `#userid`, `@red`, `@blue` and so on. Put names with spaces in
quotes. Examples:

```
!div                     everyone on the server
!div @red                the RED team
!div "big boss"          one player
!divdetail kaiser        opens https://etf2l.org/forum/user/<id>/ in the MOTD window
```

- `sm_div` lists human players in the game only; bots, SourceTV and players still connecting are
  left out.
- `sm_divdetail` takes exactly one player. A target that matches nobody, several players or a bot
  is answered with SourceMod's usual target error, such as "No matching client".
- Admin immunity does not apply: anyone can read an admin's division and open their profile.
- In the console, `sm_div` prints the lines with the prefix and without colors.
- With `sm_etf2l_division_enable 0` both commands answer "ETF2L division lookups are disabled."
- From the server console, `sm_divdetail` prints the profile URL instead.
- For a target without a profile, `sm_divdetail` says why: "ETF2L knows no account for lurker.",
  "The ETF2L lookup of newguy is still running." or "The ETF2L data of newguy could not be
  fetched."
- `sm_div --help` and `sm_divdetail --help` print the help, also in the server console. A wrong
  command line, such as `sm_divdetail` without a target, is answered with an error and the help.
  Typed in chat, the help goes to the console and `See console for output.` to chat; a wrong
  command line prints the error and `See console for output.` to chat, and the error and the help
  to the console.

## Console variables

In `cfg/sourcemod/etf2l-division.cfg`, written on first start, except
`sm_etf2l_division_version`. No cvar is locked.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_division_enable` | `1` | Look up and show divisions at all. Turned off, it announces nobody, not even a player whose lookup was already on its way. Turned on at runtime, it looks up the players already there, without announcing them. |
| `sm_etf2l_division_announce` | `1` | Announce a player in chat when they connect. |
| `sm_etf2l_division_announce_adminsonly` | `0` | Show the connect announcement to admins only (any admin flag). |
| `sm_etf2l_division_teamtype` | `6v6` | The team type to show, as the API names it: `6v6`, `Highlander`, `2v2`, `1v1` (any case), or a type that starts with one, such as `6v6 Fun Team`. Another value is logged as an error once after the first config execution, and again whenever the cvar is changed to such a value; registered players then show "no team", unless the type of a team of theirs starts with it. The home team's type wins, see [Which team type is shown](#which-team-type-is-shown). |
| `sm_etf2l_division_seasonsonly` | `1` | Show the division of the team's newest season. `0`: of its newest competition, cups included. |
| `sm_etf2l_division_maxage` | `7` | Days a player's stored answer is used before the API is asked again (1 to 31). |
| `sm_etf2l_division_version` | the version | The plugin's version, set by the plugin when it loads; not written to the config file. |

A change of `sm_etf2l_division_teamtype` or
`sm_etf2l_division_seasonsonly` applies at once to every line, also of players already looked up,
without asking the API again. A change of `sm_etf2l_division_maxage` applies to the next lookups.

The API's URL and timeout are etf2l-api's `sm_etf2l_api_url` and `sm_etf2l_api_timeout`.

## Admin overrides

| Override | Default | Controls |
|---|---|---|
| `sm_etf2l_div` | everyone | `sm_etf2l div`. |
| `sm_etf2l_divdetail` | everyone | `sm_etf2l divdetail`. |

The etf2l plugin gives every subcommand of `sm_etf2l` such an override; a player without access
is told so and does not see the subcommand in the help. The overrides restrict only the
subcommands. `sm_div` and `sm_divdetail` are console commands open to everyone; SourceMod's
command overrides do not restrict them. Turn the plugin off with `sm_etf2l_division_enable 0`
instead. See
[Access control with admin overrides](../etf2l/README.md#access-control-with-admin-overrides).
