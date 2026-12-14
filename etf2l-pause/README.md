# etf2l-pause

The `etf2l-pause` plugin makes TF2's pause usable in a match. It freezes the players while the
game is paused, keeps chat working, unpauses after a countdown, and lets players join a paused
game. For matches it adds rules, if you want them: an automatic pause when a player drops,
limited pauses per team, pauses the opponents agree to, one extra pause once a match runs long,
and an unpause only when everyone is ready.

## Contents

- [Why it exists](#why-it-exists)
- [Examples](#examples)
- [Requirements](#requirements)
- [Installation](#installation)
- [What changes in every pause](#what-changes-in-every-pause)
  - [Freeze](#freeze)
  - [Chat](#chat)
  - [Countdown](#countdown)
  - [Joining](#joining)
  - [Pauses the plugin did not start](#pauses-the-plugin-did-not-start)
- [The pause commands](#the-pause-commands)
- [Match rules](#match-rules): pause limits, length, the extra pause and votes
- [Commands](#commands)
- [The pause panel](#the-pause-panel)
  - [When it opens](#when-it-opens)
  - [Keys](#keys)
  - [The text above the keys](#the-text-above-the-keys)
  - [The menu entry](#the-menu-entry)
- [Console variables](#console-variables)
- [Admin overrides](#admin-overrides)
- [More documentation](#more-documentation)

## Why it exists

TF2's own pause has several problems in a match:

- **The game keeps simulating players.** A medic who keeps holding the heal button builds
  ubercharge during the pause, and a long enough pause hands out a full charge. Cloak meters run.
- **Chat stops** after one message per player, because the game's chat rate limit does not
  advance while paused.
- **The unpause comes without warning.** Players are tabbed out and die in the first second.
- **Nobody can join** until the unpause, so the replacement for a dropped player waits on the
  loading screen.

This plugin fixes all four, and adds the rules leagues use for pauses.

## Examples

**A player's game crashes during a match.** The server hears nothing more from the player's
client. About four seconds later the plugin pauses the game:

```
[ETF2L|Pause] Game paused automatically: Red is missing a player.
```

Every player of both teams gets the pause panel. The player reconnects and joins the paused game.
A RED player types `unpause` in the console:

```
[ETF2L|Pause] kaiser is unpausing the game.
[ETF2L|Pause] Unpausing in 5...
[ETF2L|Pause] Unpausing in 4...
[ETF2L|Pause] Unpausing in 3...
[ETF2L|Pause] Unpausing in 2...
[ETF2L|Pause] Unpausing in 1...
[ETF2L|Pause] Game unpaused.
```

**An official match with pause rules.** Each team's players may pause twice per map, a team's
pauses together may last five minutes, a single pause two minutes, the team is paused
automatically at most once, and the game only unpauses when everyone is ready:

```
sm_etf2l_pause_manual_limit 2
sm_etf2l_pause_auto_limit 1
sm_etf2l_pause_length 120
sm_etf2l_pause_length_total 300
sm_etf2l_pause_ready 1
```

A RED player pauses. Chat shows:

```
[ETF2L|Pause] kaiser paused the game.
[ETF2L|Pause] Red has 1 more pause(s) on this map.
[ETF2L|Pause] This pause ends after 02:00 at the latest.
```

35 seconds into the pause, RED's players see:

```
Paused for 00:35 - Red, manual

Red: 1 manual, 1 auto, 04:25 left
Blue: 2 manual, 1 auto, 05:00 left

Time left: 01:25
Ready: 4 Red, 3 Blue (7 of 12)

6. [ ] Ready to continue

8. [X] Automatic pause if I disconnect
```

**A team used up its pauses but needs one more.** With `sm_etf2l_pause_agree 1`, a RED player types
`pause`, and instead of a refusal chat asks BLU. Three BLU players say `!agree`, and the game
pauses without costing RED a pause.

**A long match.** With `sm_etf2l_pause_extra 1`, once the match has been played for 45 minutes on
the map, pauses not counted, chat says:

```
[ETF2L|Pause] 45:00 played: one extra 05:00 pause is available to either team.
```

RED has used its own pauses. A RED player pauses, and instead of a refusal the game pauses with the
extra pause, for up to five minutes:

```
[ETF2L|Pause] kaiser paused the game.
[ETF2L|Pause] Red takes the extra pause. It is gone for both teams.
[ETF2L|Pause] This pause ends after 05:00 at the latest.
```

**A referee.** An admin with the generic flag (`b`) who sits in spectator pauses and unpauses at
any time, outside every limit, and can give both teams their pauses back for a replay on the same
map with `sm_etf2l_pause_reset`.

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| DHooks (ships with SourceMod) | yes | Freezes players, keeps chat working and lets players join a paused game. |
| clientprefs (ships with SourceMod) | yes | Remembers each player's choice about the automatic pause. |
| `sv_pausable 1` | yes | As without the plugin: with `sv_pausable 0` nobody pauses, and a player who tries is told so. |
| [etf2l](../etf2l/) plugin | no | Adds the menu entry "Pause", and the shared prefix, colors and log level. Without it, messages start with `[Pause]` instead of `[ETF2L\|Pause]`. |

A function that is missing after a TF2 update fails the plugin's load, with its name in the error
log.

## Installation

1. Copy the plugin's files into `addons/sourcemod/`:
   - `plugins/etf2l-pause.smx` of the [release archive](../README.md#quick-start) to `plugins/`
   - `gamedata/etf2l-pause.games.txt` to `gamedata/`
   - `translations/etf2l-pause.phrases.txt` to `translations/`; it has every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour))
2. Set `sv_pausable 1` in `server.cfg`.
3. Load the plugin or change the map. It writes `cfg/sourcemod/etf2l-pause.cfg` on first start.

An update of the plugin needs all three files again. New cvars of an update are not added to an
existing `cfg/sourcemod/etf2l-pause.cfg`; set them there by hand.

## What changes in every pause

These apply to every pause, in a match or not.

### Freeze

While the game is paused, no player is simulated and no user command runs. Ubercharge, cloak and
every other meter stay where they were, for bots too, and go on at the unpause. What a player
presses during the pause is dropped, not run at the unpause. `sm_etf2l_pause_freeze 0` restores
the game's own behaviour.

### Chat

Players write as often during a pause as in play, at most one message every 0.66 seconds.

SourceMod's antiflood plugin counts in game time, which stands still during a pause, and would soon
block every message. Its `sm_flood_time` is set to 0 for the pause and gets its old value back at
the unpause, unless someone set it to another value during the pause.

### Countdown

An unpause first says who asked for it (`kaiser is unpausing the game.`, or `Everyone is ready.`
with the [ready vote](docs/match-rules.md#the-ready-vote)), then counts down in chat once a second
(`sm_etf2l_pause_countdown`, 5 by default) and then unpauses. `pause` or `setpause` during the
countdown cancels it, and the game stays paused:

```
[ETF2L|Pause] mirai cancelled the unpause. The game stays paused.
```

The countdown at the end of a pause whose time is up cannot be cancelled (see
[length](docs/match-rules.md#length)).

With `sm_etf2l_pause_countdown 0` the game unpauses immediately after the announcement.

### Joining

Players can join a paused game (`sm_etf2l_pause_join`). See [docs/joining.md](docs/joining.md)
for how and what it costs.

### Pauses the plugin did not start

A pause that something else starts or ends, such as the game's pause vote or a map change, is
noticed in the next frame. The freeze, the chat and the pause panel apply to it, but players cannot
join it. A countdown that runs when something else unpauses ends without "Game unpaused.".

## The pause commands

The plugin takes `pause`, `setpause` and `unpause` from the engine and pauses and unpauses itself.
Chat says who did it, instead of the engine's console line:

```
[ETF2L|Pause] kaiser paused the game.
```

The server console and RCON use the commands too, as "Console".

| Command | Game runs | Game paused | Countdown runs |
|---|---|---|---|
| `pause` | pauses | starts the countdown | cancels it |
| `setpause` | pauses | nothing | cancels it |
| `unpause` | nothing | starts the countdown | nothing |

Any player can unpause, whichever team the pause belongs to. In a live match the
[match rules](#match-rules) decide whether `pause` pauses, and with the ready vote, "starts the
countdown" becomes "says this player is ready".

A player who may not use the commands is told why:

- `Pausing is turned off on this server (sv_pausable 0).`
- `Only the players of the two teams and admins pause and unpause this match.`, for a spectator
  who is not a referee in a live match.

```mermaid
stateDiagram-v2
    [*] --> Running
    Running --> Paused: pause or setpause, an automatic pause, an agreed pause
    Paused --> Countdown: unpause or pause (ready vote off), everyone ready (ready vote on), a referee's unpause
    Countdown --> Paused: pause or setpause cancels
    Countdown --> Running: countdown ends
    Paused --> FinalCountdown: the pause's time is up
    FinalCountdown --> Running: countdown ends, cannot be cancelled
```

## Match rules

The rules apply in a **live match** only: in tournament mode (`mp_tournament 1`), from the restart
after both teams' ready-up until the game is over, and not while the game waits for players.

| Rule | Cvars | Default |
|---|---|---|
| [Automatic pause when a player drops](docs/match-rules.md#the-automatic-pause) | `sm_etf2l_pause_auto`, `sm_etf2l_pause_auto_cooldown` | off |
| [Number of pauses per team and map](docs/match-rules.md#limits) | `sm_etf2l_pause_manual_limit`, `sm_etf2l_pause_auto_limit`, `sm_etf2l_pause_limit` | no limit |
| [Length of one pause, and of all pauses together](docs/match-rules.md#length) | `sm_etf2l_pause_length`, `sm_etf2l_pause_length_total` | no limit |
| [Extra pause once a match runs long](docs/match-rules.md#the-extra-pause) | `sm_etf2l_pause_extra`, `sm_etf2l_pause_extra_after`, `sm_etf2l_pause_extra_length` | off |
| [Agreement vote for a team without pauses](docs/match-rules.md#the-agreement-vote) | `sm_etf2l_pause_agree`, `sm_etf2l_pause_agree_min` | off |
| [Ready vote before the unpause](docs/match-rules.md#the-ready-vote) | `sm_etf2l_pause_ready` | off |

Some things always hold in a live match:

- A pause belongs to the team it was started for. The plugin counts each team's pauses and their
  time per map, follows the teams when they switch sides, and starts anew on the next map.
- Spectators who are not referees cannot use any pause command.
- **Referees** are the server console, RCON and admins on neither team with access to the
  override `sm_etf2l_pause_referee` (the generic flag `b` by default). They pause and unpause as outside a match: their pauses
  belong to no team, count for nobody, have no time limit, and their unpause skips the ready vote.
  Admins on a team are players like the others.

Messages and the panel call the teams by the game's names for them, Red and Blue.

Every rule is explained with examples in [docs/match-rules.md](docs/match-rules.md).

## Commands

| Command | Who | Does |
|---|---|---|
| `pause`, `setpause`, `unpause` | players, the console, RCON | Pause and unpause, see [the pause commands](#the-pause-commands). |
| `sm_pause` (`!pause`) | everyone in the game | Shows the [pause panel](#the-pause-panel). |
| `sm_ready` (`!ready`) | players, referees | With the ready vote, says you are ready for the unpause; a referee's starts the countdown, as `unpause` does. |
| `sm_agree` (`!agree`) | players of the asked team | Agrees to the pause the other team asks for. |
| `sm_etf2l_pause_reset` | the console, RCON, referees with access to `sm_etf2l_pause_reset` (generic flag `b` by default) | Gives both teams all their pauses and pause time back, see [the reset](docs/match-rules.md#the-reset). |

When there is nothing to do, the commands answer:

| Command | Answer |
|---|---|
| `sm_pause` from the server console | `The pause panel is shown to players in the game only.` |
| `sm_ready` while the game runs, outside a live match or without the ready vote | `There is nothing to be ready for.` |
| `sm_agree` by anyone but a player of the asked team, or without a request | `There is no pause for you to agree to.` |
| `sm_etf2l_pause_reset` by an admin on a team | `Only the console and admins on neither team give the teams their pauses back.` |

## The pause panel

The pause panel shows the running pause, what each team has left, and what the player can do.

### When it opens

- `!pause` shows the panel, and so does the entry "Pause" of the ETF2L menu. It stays open until
  the player closes it, and is redrawn every second.
- **Once per pause it is forced open** for every player of the two teams who has no other menu
  open, without its 0 key. A player who joins a team during the pause gets it too.
- A forced panel leaves the screen within 2 seconds of the unpause. A panel the player opened
  stays open.
- It is not forced over a SourceMod vote or another plugin's menu, which it would cancel. It waits
  until the vote ended or the menu closed; meanwhile the player can open it with `!pause`.
- It is never forced open while the game runs, because an open menu takes the number keys away
  from weapon switching.

### Keys

Its items are on fixed keys **from 6 on**, so pressing a weapon key (1 to 5) selects nothing:

| Key | Item |
|---|---|
| 6 | What the player can do now (see below). |
| 7 | **Reset budgets**, for referees with access to `sm_etf2l_pause_reset`, in a live match only. Press it twice within 5 seconds: the first press changes it to "Really reset? (7 again)". |
| 8 | **[X] Automatic pause if I disconnect**, a toggle, while `sm_etf2l_pause_auto` is on. `[ ]` when the player opted out. |
| 0 | Back to the ETF2L menu when opened from there, Exit when opened with `!pause`. Not in a forced panel. |

Key 6 is one of:

- **Pause now**;
- **Ask Blue for a pause**, greyed out as "Ask Blue again in 00:40" during the wait between two asks;
- **No pause left**, greyed out;
- **[ ] Accept** an asked pause, greyed out as **[X] Accept** once the player accepted;
- **[ ] Ready to continue**, with the ready vote; **[X] Ready to continue** takes the ready back;
- **Unpause**;
- **Cancel unpause**, greyed out when the pause's time is up.

When a redraw changes what key 6 does, such as "Pause now" turning into "Unpause" because a
teammate paused, a press of 6 within the next second is ignored: it was meant for what the key did
before.

Nobody has key 6 with `sv_pausable 0`. In a live match, spectators who are not referees have none,
and neither have the players of a team while its own request runs.

### The text above the keys

- **The title:** `Pause`, `Pause Request` while a team asks, a `Paused for` line during a pause,
  and `Unpausing in 3...` during the countdown. The `Paused for` line names the team and the kind
  of pause in a live match:

  | Pause | Title |
  |---|---|
  | a player's | `Paused for 00:35 - Red, manual` |
  | automatic | `Paused for 00:35 - Red, automatic` |
  | agreed | `Paused for 00:35 - agreed for Red` |
  | the extra pause | `Paused for 00:35 - Red, extra` |
  | a pause of no team | `Paused for 00:35 - referee` |
  | outside a live match | `Paused for 00:35` |

- **In a live match, a line per team** with what it has left: `Red: 1 manual, 2 auto, 04:10 left`,
  `Red: 2 pause(s) left`, `Red: 04:10 left` (only the total time is limited) or
  `Red: no pause left`. Without a limit on the number or total time of pauses
  (`sm_etf2l_pause_length` alone is none), what it used: `Red: paused once (00:10)`,
  `Red: paused 3 times (05:20)` or `Blue: no pause yet`. With `sm_etf2l_pause_extra 1`, a line
  for the [extra pause](docs/match-rules.md#the-extra-pause) follows: `Extra pause: after 45:00
  (12:30 to go)`, `Extra pause: available` or `Extra pause: used by Red`.
- **During a pause:** `Time left: 00:25` when its length is limited, and with the ready vote
  `Ready: 4 Red, 3 Blue (7 of 12)`, or `Waiting for: kaiser, mirai` when at most three players
  are not ready. The ready line is hidden during the countdown.
- **During an asked pause:** who asks whom (`Red asks for a pause!` for BLU's players,
  `Asked for a pause, waiting for Blue.` for RED's, `Red asks Blue for a pause.` for everyone
  else), and `At least 2 more Blue player(s) need to accept (00:14)`.

A pause outside a match, as a player on a team sees the forced panel:

```
Paused for 00:12

6. Unpause

8. [X] Automatic pause if I disconnect
```

### The menu entry

With the [etf2l](../etf2l/) plugin, the ETF2L menu has the entry "Pause". Its label shows the
state: `Pause`, `Pause (Red asks)` during an agreement vote, `Pause (paused 00:35)` during a pause
and `Pause (unpausing)` during the countdown.

## Console variables

In `cfg/sourcemod/etf2l-pause.cfg`, written on first start.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_pause_freeze` | `1` | Freeze players while the game is paused. `0` is the game's own behaviour. |
| `sm_etf2l_pause_countdown` | `5` | Seconds of the countdown before the unpause. `0` unpauses immediately. |
| `sm_etf2l_pause_join` | `1` | Let players join while the game is paused. |
| `sm_etf2l_pause_manual_limit` | `-1` | Pauses per map the players of a team may start in a match. `-1` no limit, `0` none. |
| `sm_etf2l_pause_auto_limit` | `-1` | Automatic pauses per map for a team in a match. `-1` no limit, `0` none. |
| `sm_etf2l_pause_limit` | `-1` | Pauses per map for a team in a match, manual and automatic together. `-1` no limit, `0` none. |
| `sm_etf2l_pause_length` | `0` | Seconds a single pause of a team may last in a match. `0` no limit. |
| `sm_etf2l_pause_length_total` | `0` | Seconds all pauses of a team may last together per map. `0` no limit. |
| `sm_etf2l_pause_extra` | `0` | One extra pause per map for the first team without a pause left, once the match has been played long enough. |
| `sm_etf2l_pause_extra_after` | `2700` | Seconds a match must have been played on a map, pauses not counted, before the extra pause is available. At least `1`. |
| `sm_etf2l_pause_extra_length` | `300` | Seconds the extra pause may last. At least `1`. |
| `sm_etf2l_pause_agree` | `0` | Let a team without a pause left ask its opponents in a vote. |
| `sm_etf2l_pause_agree_min` | `3` | Players of the other team who must agree (all of them when the team is smaller). At least `1`. |
| `sm_etf2l_pause_auto` | `0` | Pause a match immediately for a team whose player disconnected or is timing out. |
| `sm_etf2l_pause_auto_cooldown` | `60` | Seconds after the unpause of a team's automatic pause, or of the agreed pause asked for instead, in which its missing players pause nothing. `0` none. |
| `sm_etf2l_pause_ready` | `0` | Unpause a match only after every player of both teams is ready. |

A change takes effect immediately, with these exceptions:

- `sm_etf2l_pause_length`, `sm_etf2l_pause_length_total` and `sm_etf2l_pause_extra_length`: a
  running pause keeps the length it started with; the change applies from the next pause or reset.
- `sm_etf2l_pause_countdown`: from the next countdown.
- `sm_etf2l_pause_agree_min`: from the next request.
- `sm_etf2l_pause_auto_cooldown`: from the next cooldown.

## Admin overrides

| Override | Default | Controls |
|---|---|---|
| `sm_etf2l_pause_referee` | `b` | Who counts as a referee, while on neither team. A configured override replaces the default flag. |
| `sm_etf2l_pause_reset` | `b` | The command `sm_etf2l_pause_reset` and the panel's key 7. A referee needs both overrides. |
| `sm_etf2l_menu_pause` | none (everyone) | Who sees the entry "Pause" in the ETF2L menu (see [menu entries](../etf2l/docs/api.md#menu-entries)). It does not restrict `sm_pause`. |

See [Access control with admin overrides](../etf2l/README.md#access-control-with-admin-overrides).

## More documentation

- [Match rules](docs/match-rules.md): limits, length, the extra pause, the agreement vote, the
  automatic pause, the ready vote, referees and the reset.
- [Joining a paused game](docs/joining.md): how it works and its limits.
