# etf2l-team

The `etf2l-team` plugin is for a server that belongs to one ETF2L team, its **home team**. It
gives the team's members admin rights by their ETF2L role, shows the team in game, and tells
other plugins which team the server is for.

## Contents

- [Why it exists](#why-it-exists)
- [Example: a team's practice server](#example-a-teams-practice-server)
- [Requirements](#requirements)
- [Installation](#installation)
- [Admin rights by role](#admin-rights-by-role)
- [Groups and immunity](#groups-and-immunity)
- [Explicit SourceMod admins win](#explicit-sourcemod-admins-win)
- [When the plugin asks the API](#when-the-plugin-asks-the-api)
- [Commands](#commands)
- [The Team panel](#the-team-panel)
- [Console variables](#console-variables)
- [The cvar lock](#the-cvar-lock)
- [Admin overrides](#admin-overrides)
- [How other plugins use the home team](#how-other-plugins-use-the-home-team)
- [Limitations](#limitations)
- [More documentation](#more-documentation)

## Why it exists

A team's own server usually has an `admins_simple.ini` with the team's SteamIDs. Somebody has to
edit it whenever a player joins or leaves the team, and in practice nobody does. Former members
keep their rights for months, and new members ask in Discord for someone with RCON.

ETF2L already knows who is in the team and in which role. This plugin reads the roster from the
ETF2L API and hands out admin rights by role: for example, Leaders can get root and Members the
change map flag. When ETF2L's roster changes, the rights follow at the next map change.

## Example: a team's practice server

Team *Eight Bit Heroes* (ETF2L team 8081) rents a server for scrims. Leaders and Deputies should
have full rights, Members should be able to change maps and kick, and the team's coach should be
able to change maps only.

`cfg/sourcemod/etf2l-team.cfg`:

```
sm_etf2l_team_id 8081

sm_etf2l_team_leader_flags "z"
sm_etf2l_team_deputy_flags "z"
sm_etf2l_team_member_flags "cg"
sm_etf2l_team_coach_flags  "g"
sm_etf2l_team_buddy_flags  ""
```

After a restart, the leader *kaiser* joins and reads:

```
[ETF2L|Team] You have admin rights as Leader of Eight Bit Heroes.
```

A week later, *tobi* leaves the team on etf2l.org. At the next map change the plugin reads the new
roster, and *tobi*, who is still on the server, reads:

```
[ETF2L|Team] Your team admin rights were removed.
```

Nobody edited a file.

With [etf2l-maps](../etf2l-maps/) on the same server, the map menu shows only 6v6 maps, because the
team is a 6v6 team.

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| [etf2l-api](../etf2l-api/) plugin | yes | Asks the ETF2L API and stores the answers. Needs SteamWorks 1.2.167 or later and SMJansson. |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command line of `sm_etf2l_team` and `sm_team`. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l team`, the menu entry "Team", and the shared prefix, colors and log level. Without it, messages start with `[Team]` instead of `[ETF2L\|Team]`. |

## Installation

1. Install etf2l-api with its extensions, and the getopt extension.
2. Copy `addons/sourcemod/plugins/etf2l-team.smx` of the [release archive](../README.md#quick-start) to
   `addons/sourcemod/plugins/`.
3. Copy `translations/etf2l-team.phrases.txt` and `translations/etf2l-common.phrases.txt` to
   `addons/sourcemod/translations/`. Both have
   every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour)).
4. Start the server once. It writes `cfg/sourcemod/etf2l-team.cfg`.
5. Set `sm_etf2l_team_id` and the role rights in that file, then **restart the server**. The cvars
   are locked after the first config execution; see [The cvar lock](#the-cvar-lock).

The team id is the number in the team's URL on etf2l.org: `https://etf2l.org/teams/8081/` is team
8081.

## Admin rights by role

ETF2L gives every team member one of six roles. Each role has its own admin flags, admin group and
immunity:

| Role | Default flags | Default immunity | Gets rights |
|---|---|---:|---|
| Leader | `z` (root) | 99 | yes |
| Deputy | `z` (root) | 50 | yes |
| Member | `n` | 10 | yes |
| Coach | `n` | 10 | yes |
| Buddy | `n` | 10 | yes |
| Inactive | | | never |

- **By default every role but Inactive gets rights:** Leaders and Deputies root, Members, Coaches
  and Buddies the flag `n` (cheats: `sv_cheats`-protected commands and cvars), which makes them
  admins in SourceMod's sense. Set a role's flags to `""` to give it none.
- The flags are SourceMod's admin flag letters, such as `b` generic, `c` kick, `g` change map,
  `i` config, `n` cheats and `z` root.
- A role can also inherit an admin group from `addons/sourcemod/configs/admin_groups.cfg`
  (`sm_etf2l_team_<role>_group`). The admin then has the role's flags and the group's flags, and
  the higher of the two immunities.
- A role with neither flags nor a group grants nothing.
- A group that does not exist is logged once per map. The role's flags and immunity still apply.
- `sm_etf2l_team_admins_enable 0` turns all role rights off. The Team panel keeps working.
- A roster entry without a SteamID64, or with a role ETF2L may add in the future, is left out of
  the roster. An unknown role is logged once.

A player who gets rights is told in chat, and told again when a later roster change gives them
another role or takes the rights away. A map change alone does not repeat the message: the player
keeps their rights silently, and only a player who joins anew is told again.

```
[ETF2L|Team] You have admin rights as Deputy of Eight Bit Heroes.
[ETF2L|Team] Your team admin rights were removed.
```

The admins the plugin creates are bound to the player's SteamID, so `FindAdminByIdentity` and
every plugin that looks admins up by SteamID see them while the player is connected.

## Groups and immunity

A role can take its rights from an admin group instead of flags. With this group in
`addons/sourcemod/configs/admin_groups.cfg`:

```
"Groups"
{
	"Team Members"
	{
		"flags"		"cgj"
		"immunity"	"20"
	}
}
```

and in `cfg/sourcemod/etf2l-team.cfg`:

```
sm_etf2l_team_member_flags ""
sm_etf2l_team_member_group "Team Members"
sm_etf2l_team_member_immunity "10"
```

every Member gets the flags `cgj` and immunity 20 (the higher of the group's 20 and the role's 10).
To use the Team panel without handing out any rights, set `sm_etf2l_team_admins_enable 0`.

## Explicit SourceMod admins win

An **explicit admin** is a player SourceMod already knows as an admin, from `admins.cfg`,
`admins_simple.ini` or an SQL database, or who holds an admin another plugin gave them: any admin
this plugin did not create. A team member who is an explicit admin gets **exactly what that entry
says** and no role rights.

- A Member who is root through `admins.cfg` stays root.
- A Leader whom `admins_simple.ini` gives only the kick flag gets only the kick flag.
- An entry bound to the player's SteamID wins even when it has a password the player did not
  give: then the player gets neither the entry's rights nor the role's.
- An entry bound by name or IP wins only when it actually applies: when the player's name or IP
  matches and SourceMod gives them the entry.

This lets the server owner keep full control of individual players.

How a connecting player's rights are decided:

```mermaid
flowchart TD
    A[Player connects] --> B{Explicit admin?<br/>admins.cfg, admins_simple.ini, SQL, another plugin}
    B -- yes --> X[Gets exactly that entry's rights]
    B -- no --> C{On the home team's roster?}
    C -- no --> N[No team rights]
    C -- yes --> D{Role grants rights?<br/>flags or group set, not Inactive}
    D -- no --> N
    D -- yes --> E{sm_etf2l_team_admins_enable 1?}
    E -- no --> N
    E -- yes --> R[Role's flags, group and immunity]
```

## When the plugin asks the API

At start and on every map change, when `sm_etf2l_team_id` holds a valid team id, the plugin asks
for:

- the team (`GET /team/<id>`), always fresh, with the stored answer as a fallback;
- the newest of its competitions (`GET /competition/<id>`), whose team type becomes the team's
  type, once the team has been answered and only when it has played a competition;
- up to 40 of its results (`GET /team/<id>/results`), newest first;
- up to 40 of its matches still to play (`GET /team/<id>/matches`, with `scheduled=1`); played
  matches in the answer are left out;
- up to 40 of its transfers (`GET /team/<id>/transfers`), newest first.

The competition and the three lists use a stored answer while it is younger than etf2l-api's
`sm_etf2l_api_maxage`. Without a valid team id, the plugin asks for nothing.

After each team answer, every player online is checked again:

- New members get their rights.
- Members whose role changed get the new role's rights.
- Players who left the team or became Inactive lose their rights at once.

Players are told about new or removed rights once the team answer has arrived, or after 60
seconds if no answer comes; the plugin then logs a warning that the roster request is unanswered.

During an API outage the stored answer stands in, so team admins and the panels keep working.
Without any answer, nothing changes. A team id that ETF2L does not know (404) is logged as an
error; the server keeps the team id but has no roster, no team admins and empty lists, and the
commands say so. The next map change asks again.

Right after a start or a plugin reload, the roster is empty until the first answer arrives, a
moment later.

## Commands

| Command | Who | Does |
|---|---|---|
| `sm_etf2l_team` (`!etf2l_team`) | everyone | Opens the Team panel for the team's members in any role but Inactive, the Members panel for everyone else. |
| `sm_team` (`!team`) | everyone | The same. |
| `sm_etf2l team` (`!etf2l team`) | everyone, see [Admin overrides](#admin-overrides) | The same, while the etf2l plugin runs. |

The commands take no arguments. All three read their command line with getopt. `sm_team --help`
prints the help, also in the server console; its description is "The ETF2L team of this server:
members, results, fixtures and player history". Any other argument is refused with an error and
the help. Typed in chat, the help goes to the console and `See console for output.` to chat; a
wrong command line prints the error and `See console for output.` to chat, and the error and the
help to the console. In the server console the commands otherwise only answer:

```
[ETF2L|Team] The Team panel opens in game only.
```

When the panel cannot open, the commands answer with one of these:

```
[ETF2L|Team] This server has no ETF2L team.
[ETF2L|Team] ETF2L does not know this server's team.
[ETF2L|Team] The ETF2L team is not loaded yet, try again in a moment.
```

The first comes on a server without a valid `sm_etf2l_team_id`, the second when ETF2L answered
that it knows no team with the id (404), the third before the first answer about the team has
arrived (right after a start). The entry "Team" of the ETF2L menu prints the same lines in chat.

## The Team panel

`!team` opens the Team panel for the home team's Leaders, Deputies, Members, Coaches and Buddies:

```
Eight Bit Heroes [8BH] - 6v6
https://8bh.example.org
play.8bh.example.org - #8bh @ QuakeNet
1. Members
2. Results
3. Upcoming fixtures
4. Player history

0. Exit
```

The header has the team's name, tag and type, its homepage, and its game server and IRC channel.
Anything the team has not set on ETF2L is left out. The type is "6v6", "Highlander", or the type
as ETF2L names it, such as "2v2".

Everyone else, Inactive members included, gets the Members panel directly, with **0. Exit**
instead of **0. Back**.

### Members

```
Members of 8BH (2/5 online)
1. kaiser - Leader - root
2. mirai - Deputy - root
3. tobi - Member - admin        (greyed out)
4. zed - Member - admin         (greyed out)
5. oldgreg - Inactive - none    (greyed out)

0. Back
```

- The title has the team's tag, or its name when it has no tag.
- Members on the server come first, then the others. Each part is sorted by role, highest first,
  then by name.
- Each line is "name - role - rights level". An online member is listed by their in-game name, an
  offline member by their ETF2L name.
- The rights level is what the member's role grants on this server, its group's flags included:
  `root` with the root flag, `admin` with any other flag, and `none` without flags or while
  `sm_etf2l_team_admins_enable` is 0. For an explicit admin, the line shows the level their role
  would grant, not the rights they actually have.
- The panel is a snapshot. Selecting a member who has left the team since redraws it with the
  current roster, without them; selecting one who has left the server since shows their details
  with "Not on the server" instead of their in-game name.
- Only online members can be selected. Selecting one shows their details:

```
mirai
Role: Deputy
Rights: root
In game: mirai
SteamID: 76561197960265730

0. Back
```

The title is the member's ETF2L name, "In game" their name on the server. The rights line follows
the same rules as in the list.

### Results

The newest results first, with the team's score first:

```
Results
1. 24 Nov S53 Div2 vs Pocket Rockets 3:1
2. 23 Nov S53 Prem vs Crit Happens 0:2
3. 22 Nov Cup vs Sentry Busters 1:1
4. 21 Nov Special Season F vs Last Point 2:0
5. 20 Nov S53 Div6B vs Mix Team 1:0
...

9. Next
0. Back
```

The competition is shortened: a season to "S" and its number with the division ("Div2", "Div6B",
"Prem" for the Premiership), a cup to "Cup", and any other competition, or a season without a
number, to the first 16 characters of its name.

### Upcoming fixtures

The next match in detail, with its weekday, time and maps, then every later one:

```
Upcoming fixtures
Next: vs Spawn Campers
Sun 29 Nov 20:00
Maps: cp_process_f12, koth_product_final
1. 5 Dec vs Uber Alles
2. not scheduled vs TBA

0. Back
```

Matches already played are left out. The soonest match comes first, matches without a date last,
with "not scheduled" in place of the date; the next match reads "not scheduled" only when no
fixture has a date. The maps line is left out while the match has no maps. "TBA" stands for an
opponent that is not decided yet.

### Player history

The team's transfers, newest first:

```
Player history
1. 24 Nov zed joined
2. 23 Nov ghost left

0. Back
```

The rows of Results, Upcoming fixtures and Player history are greyed out: they are information,
not choices. An empty list says so: "No results yet", "No upcoming matches", "No transfers yet",
and for the roster "No members known".

All lists show at most eight rows per page, fewer when long rows would not fit into a TF2 menu.
**9. Next** appears while another page follows. On the first page 0 is Back or Exit, from the
second page on it is **0. Previous**. The next-match lines of Upcoming fixtures stay above the rows
on every page. Dates and times are in the server's time zone, written as the player's language
writes them.

When a player opens it from the entry "Team" of the ETF2L menu (`!etf2l`), the root panel (the Team
panel, or the Members panel for a non-member) has **0. Back** to that menu.

## Console variables

In `cfg/sourcemod/etf2l-team.cfg`, written on first start, except `sm_etf2l_team_version`. All
cvars but the version are locked after the first config execution.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_team_id` | empty | The ETF2L team id of the home team: a positive number of at most 9 digits. Empty for none. Any other value is logged as an error, and the server has no home team. |
| `sm_etf2l_team_admins_enable` | `1` | Grant role rights at all (0 or 1). |
| `sm_etf2l_team_leader_flags` | `z` | Admin flags of a Leader. |
| `sm_etf2l_team_leader_group` | empty | Admin group from `admin_groups.cfg` a Leader inherits. |
| `sm_etf2l_team_leader_immunity` | `99` | Immunity level of a Leader (0 to 99). |
| `sm_etf2l_team_deputy_flags` | `z` | Admin flags of a Deputy. |
| `sm_etf2l_team_deputy_group` | empty | Admin group from `admin_groups.cfg` a Deputy inherits. |
| `sm_etf2l_team_deputy_immunity` | `50` | Immunity level of a Deputy (0 to 99). |
| `sm_etf2l_team_member_flags` | `n` | Admin flags of a Member. |
| `sm_etf2l_team_member_group` | empty | Admin group from `admin_groups.cfg` a Member inherits. |
| `sm_etf2l_team_member_immunity` | `10` | Immunity level of a Member (0 to 99). |
| `sm_etf2l_team_coach_flags` | `n` | Admin flags of a Coach. |
| `sm_etf2l_team_coach_group` | empty | Admin group from `admin_groups.cfg` a Coach inherits. |
| `sm_etf2l_team_coach_immunity` | `10` | Immunity level of a Coach (0 to 99). |
| `sm_etf2l_team_buddy_flags` | `n` | Admin flags of a Buddy. |
| `sm_etf2l_team_buddy_group` | empty | Admin group from `admin_groups.cfg` a Buddy inherits. |
| `sm_etf2l_team_buddy_immunity` | `10` | Immunity level of a Buddy (0 to 99). |
| `sm_etf2l_team_version` | the version | The plugin's version, set by the plugin when it loads; not written to the config file. |

Inactive members have no cvars: they never get rights. The flags, group and immunity cvars carry
`FCVAR_PROTECTED`: where the engine reports a cvar's value to others, it reports only whether
they are set.

The API's URL and timeout are etf2l-api's `sm_etf2l_api_url` and `sm_etf2l_api_timeout`.

## The cvar lock

All cvars above except the version keep the values they have at the first config execution after
the plugin loaded. A later change, from the console, RCON or an admin, is reverted, logged and reported on the
server console:

```
[ETF2L|Team] sm_etf2l_team_member_flags is locked to "cg" until the plugin is reloaded or the server restarts
```

It is also logged as an error. The line in the shared `etf2l_<date>.log`, with the etf2l plugin
loaded:

```
L 11/27/2026 - 20:15:03: [etf2l-team.smx] [ERROR] [ETF2L|Team] Refused to change sm_etf2l_team_member_flags to "z": it is locked to "cg" until the plugin is reloaded or the server restarts
```

Without the etf2l plugin the line has `[Team]` instead of `[ETF2L|Team]`. SourceMod's error log
gets the same message.

Without the lock, any admin with access to `sm_cvar` could make every team member root. To change
the settings, edit the config and restart the server. etf2l-api locks `sm_etf2l_api_url`
too (it logs the refusal, without a console notice), so nobody can point the roster at another
server either.

Reloading the plugin (`sm plugins reload etf2l-team`) starts the lock over: the plugin's config is
executed again, and the cvars are locked at the values they then have. A plugin cannot keep a lock
across its own unload. Only admins who may reload plugins can start the lock over this way, and
they can replace plugins anyway.

Unloading the plugin takes back every admin it gave, without a message. A reload gives the
rights again, by the new cvars, once the team is answered.

## Admin overrides

The plugin checks no overrides of its own: `sm_etf2l_team` and `sm_team` are console commands open
to everyone, and SourceMod's command overrides do not restrict them. Who gets admin rights is set
with the role cvars above.

The etf2l plugin adds two overrides, which apply only to what that plugin adds:
`sm_etf2l_team` decides who may run the subcommand `sm_etf2l team` and whether the help of
`sm_etf2l` lists `team`, and `sm_etf2l_menu_team` decides who sees the entry "Team" of the ETF2L
menu. Both are open to everyone by default. `sm_etf2l_team` has the name of this plugin's command
`sm_etf2l_team` but does not restrict it. To hide the menu entry from players without the
`b` flag, in `addons/sourcemod/configs/admin_overrides.cfg`:

```
"Overrides"
{
	"sm_etf2l_menu_team"	"b"
}
```

See [Access control with admin overrides](../etf2l/README.md#access-control-with-admin-overrides).

## How other plugins use the home team

Other plugins read the home team through the `ETF2LHomeTeam` methodmap of
`scripting/include/etf2l-team.inc`. In this repository:

| Plugin | Uses |
|---|---|
| [etf2l-maps](../etf2l-maps/) | the team type: a 6v6 or Highlander team's map menu shows only the 6v6 or the 9v9 maps |
| [etf2l-division](../etf2l-division/) | the team type: a 6v6 or Highlander team's server shows players' teams and divisions of that type, in place of `sm_etf2l_division_teamtype` |

Both use it optionally and work without this plugin. For any other team type, or without a home
team, they behave as without it. See [docs/api.md](docs/api.md) for the API.

## Limitations

- **A refresh happens at map changes only.** A roster change on ETF2L takes effect at the next map
  change, or when the plugin is reloaded.
- **`sm_reloadadmins`**, and the admin cache rebuild SourceMod does at every map change, remove the
  plugin's admins along with all others. The plugin gives them back on the next frame after
  `sm_reloadadmins`, and when the player is back in game after a map change.
- **SQL admins that load late** (admin-sql-threaded): a member who also has an SQL entry holds role
  rights until the SQL answer replaces them. When the database was unreachable at the player's
  connect, they keep role rights until the next rebuild finds the database.
- **Long outages:** etf2l-api deletes stored answers that were not fetched for
  `sm_etf2l_api_cache_days` days (30). After an outage that long and a restart, there are no team
  admins until the API answers.
- **One team per server.** A server cannot have two home teams.

## More documentation

- [API for other plugins](docs/api.md): the home team for other plugins: whether there is one, its id, name,
  tag and type, the members' roles, the team admins, and the forward that tells when it changes.
