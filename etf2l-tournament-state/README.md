# etf2l-tournament-state

The `etf2l-tournament-state` plugin follows the tournament mode (`mp_tournament`) for other
plugins. It tells them when a match starts, is reset, is about to end and ends, and when its
rounds start, are won or end in a stalemate. It lets them block a team or a player from readying
up. They can also ask it what the match looks like right now: countdown, rounds, times, time left,
win conditions, which team plays which color, the score and the stopwatch pair. On its own it does
little: it runs `mp_tournament_restart` when the teams or the server empty out (see
[Empty teams and an empty server](#empty-teams-and-an-empty-server)), and it answers `!tournament`,
which tells anyone the state of the match:

```
[ETF2L|Tournament] Match running for 12:34, 2 rounds played.
[ETF2L|Tournament] 17:26 left on the time limit.
```

## Contents

- [Why it exists](#why-it-exists)
- [Examples](#examples)
- [Requirements](#requirements)
- [Installation](#installation)
- [Matches](#matches)
  - [Start](#start)
  - [Rounds](#rounds)
  - [About to end](#about-to-end)
  - [End at game over](#end-at-game-over)
  - [Stop: reset or midgame end](#stop-reset-or-midgame-end)
  - [Empty teams and an empty server](#empty-teams-and-an-empty-server)
  - [Team A and Team B](#team-a-and-team-b)
- [Score](#score)
  - [Stopwatch](#stopwatch)
- [Late load](#late-load)
- [The log](#the-log)
- [Commands](#commands)
- [Console variables](#console-variables)
- [Admin overrides](#admin-overrides)
- [Credits](#credits)
- [More documentation](#more-documentation)

## Why it exists

Several plugins need to know whether a match runs. [etf2l-sourcetv](../etf2l-sourcetv/) records
from the first round to the end, and [etf2l-configs](../etf2l-configs/) does not write config
files during a match. F2's plugins each compile F2's `match.inc` in, so every plugin keeps its own
view of the match. This plugin is that logic as a library: one view of the match, shared by every
plugin that asks.

## Examples

**A match server with etf2l-sourcetv and etf2l-configs.** Both require this plugin. Install it
and nothing else needs configuring: etf2l-sourcetv starts the demo with the first round, and
etf2l-configs writes no config file while the match runs (see
[its syncing page](../etf2l-configs/docs/syncing.md#matches)).

**Checking what the plugins see.** Before a match, in the ready-up countdown, a player asks in
chat:

```
!tournament
[ETF2L|Tournament] The match is in its ready-up countdown.
```

During the last round of a 5cp match with `mp_winlimit 3`, after the winning capture:

```
[ETF2L|Tournament] Match running for 29:58, round over, 4 rounds played.
[ETF2L|Tournament] A win condition is met: the match ends after this round.
```

Between matches:

```
[ETF2L|Tournament] No match is running.
```

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| SDKTools (ships with SourceMod) | yes | Reads the game rules, the teams' scores and roles and the stopwatch timer. |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command lines of `sm_etf2l_tournament_state`, `sm_tournament` and `sm_etf2l tournament`. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l tournament`, and the shared prefix, colors and log level. Without it, messages start with `[Tournament]` instead of `[ETF2L\|Tournament]`. |

## Installation

1. Install the getopt extension.
2. Copy `addons/sourcemod/plugins/etf2l-tournament-state.smx` of the [release archive](../README.md#quick-start) to
   `addons/sourcemod/plugins/`.
3. Copy `translations/etf2l-tournament-state.phrases.txt` to `addons/sourcemod/translations/`. It
   has every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour)).
4. Load the plugin or change the map. It writes `cfg/sourcemod/etf2l-tournament-state.cfg` on first
   start.

Loaded while a match runs, the plugin takes the match over (see [Late load](#late-load)).

## Matches

A match runs only in tournament mode (`mp_tournament 1`). Its life has these steps; the forwards
that tell other plugins about each are in [docs/api.md](docs/api.md#forwards).

### Start

Before the match, while the game waits for the teams to ready up, other plugins may block a team
(`mp_tournament_readymode 0`) or a player (readymode 1) from readying up; the plugin that blocks
tells the player why.

A match starts:

- when the ready-up countdown starts (the event `teamplay_round_restart_seconds`), or
- when a round restarts in tournament mode while no match runs (`teamplay_restart_round`).

With `mp_tournament_readymode 1` the game starts its countdown without that event. There the
match starts with the restart at the countdown's end, right before its first round, and is never
in its countdown: during the countdown, `!tournament` says `No match is running.`

### Rounds

The first round starts when the countdown is over. Every round start is told to other plugins,
the stages of multi-stage maps included, and so is every end of a round (`teamplay_round_win`),
whether won or a stalemate. The start of sudden death is not a round end.

A full round is a round that ends with a map reset; a stage of a multi-stage map is not. The
rounds played count only full rounds.

### About to end

Once per match, the match is **about to end**:

- when the time limit has 5 seconds or less left (checked every second), or
- when, at the end of a round (a win or a stalemate, a stage too), a win condition is met: the
  time limit ran out, a team reached `mp_winlimit`, the lead reached `mp_windifference` while the
  leader has at least `mp_windifference_min`, or the rounds played reached `mp_maxrounds`.

After such an end of a round, the game is over `mp_bonusroundtime` later.

### End at game over

The match **ends** at game over (`tf_game_over` or `teamplay_game_over`). On ctf maps a game over
counts only when it comes within the bonus time after the end of a round (a win or a stalemate):
`mp_bonusroundtime` (at least 5 seconds) plus 2.5 seconds.

The end waits one frame, so the round win is written to the game's server log first: logs.tf,
which reads that log, refuses a log whose game over comes before its last round.

### Stop: reset or midgame end

The match is **stopped**:

- when a team unreadies,
- on `mp_tournament_restart`,
- when `mp_tournament` goes to 0,
- at map end and map start.

Stopped within a minute of its start, the match is **reset**, as if it never began. Stopped more
than a minute after its start, it **ends midgame**.

After a match ended or was reset, its times, rounds played and first round flag stay readable
until the next match starts or the map changes; its score and stopwatch pair until the next match
starts.

### Empty teams and an empty server

The game's ready state goes wrong when the teams or the server empty out: a player who goes to
spectator in the countdown and joins a team again resumes the countdown, and when one team readied
before everyone left, readying the other team afterwards does nothing. So the plugin runs `mp_tournament_restart` itself:

- when RED and BLU are both empty while a match runs, and
- when the last client leaves the server in tournament mode, match or not. Bots count as clients,
  SourceTV does not.

Both restarts are logged.

### Team A and Team B

The two teams are **Team A**, the team that played RED at the match's start, and **Team B**. They
keep their letters through every swap of the colors (`mp_switchteams`, stopwatch halves), so the
score and the stopwatch captures stay with the right team.

## Score

The score is the match's result per team, A and B. It is kept after the match until the next
match starts, across map changes. What it counts depends on the game mode, fixed at the match's
start together with its cvar:

| Game mode | Cvar | Default | `game` counts | `rounds` counts |
|---|---|---|---|---|
| ctf (the game rules' game type) | `sm_etf2l_tournament_state_score_ctf` | `game` | the flag captures | the won full rounds |
| stopwatch | `sm_etf2l_tournament_state_score_stopwatch` | `rounds` | the captures, added up over all pairs | the pairs won |
| anything else (5cp, koth, ...) | `sm_etf2l_tournament_state_score_other` | `game` | the round wins | the won full rounds |

With `game`, the game's score is read live while the match runs and frozen at its end.

The score is unknown before the first match since the plugin loaded, and for a match taken over
on a late load.

### Stopwatch

A match is stopwatch as TF2 decides it: tournament mode, `mp_tournament_stopwatch` on, and the
map gives one team the attackers' role and the other the defenders'.

A pair is two halves, each a full round with the teams swapped in between; the winner of a pair
is decided in its second half. For the running (or last) pair, other plugins can also ask the
half, and per team the points captured as attackers and the seconds from the end of setup to its
last capture, as TF2's stopwatch counts them.

TF2 does not reset the scores after a pair whose second half ended on the round timer (the
defenders held through overtime), so the plugin counts each pair's captures from the scores at
the pair's start.

## Late load

Loaded while a match runs, the plugin takes the match over from the game rules without calling
any forward:

- **In the countdown**, the match starts now.
- **In a round**, the first round counts as started, and the rounds played are the game's. The
  match's start is taken as its first round's start, so it lies up to one countdown later than
  the real start. The game measures that start in game time, so a server pause before the
  takeover moves it later still. The last round start is unknown until the next round.

Team A is the team playing RED at the takeover. The score is unknown until the next match, and
the stopwatch half and captures until the next pair.

## The log

Every transition goes into the log at level info. In the shared ETF2L log
(`addons/sourcemod/logs/etf2l_<date>.log`) a 5cp match with `mp_timelimit 30` reads:

```
L 12/04/2026 - 20:14:05: [etf2l-tournament-state.smx] [INFO] [ETF2L|Tournament] Match started: the ready-up countdown started
L 12/04/2026 - 20:14:15: [etf2l-tournament-state.smx] [INFO] [ETF2L|Tournament] First round started
L 12/04/2026 - 20:21:07: [etf2l-tournament-state.smx] [INFO] [ETF2L|Tournament] Round 1 won by team A (RED) after 412 seconds
L 12/04/2026 - 20:26:09: [etf2l-tournament-state.smx] [INFO] [ETF2L|Tournament] Round 2 won by team B (BLU) after 292 seconds
L 12/04/2026 - 20:31:50: [etf2l-tournament-state.smx] [INFO] [ETF2L|Tournament] Round 3 won by team A (RED) after 331 seconds
L 12/04/2026 - 20:38:30: [etf2l-tournament-state.smx] [INFO] [ETF2L|Tournament] Round 4 won by team B (BLU) after 390 seconds
L 12/04/2026 - 20:44:10: [etf2l-tournament-state.smx] [INFO] [ETF2L|Tournament] Match about to end after 4 rounds
L 12/04/2026 - 20:44:57: [etf2l-tournament-state.smx] [INFO] [ETF2L|Tournament] Round 5 won by team A (RED) after 377 seconds
L 12/04/2026 - 20:45:07: [etf2l-tournament-state.smx] [INFO] [ETF2L|Tournament] Match ended at game over after 1862 seconds and 5 rounds
```

The round seconds are the round's game time; the match's seconds count from its start, the
countdown included. Only the first round start is logged.

The other lines it writes at level info:

```
Match started: a round restarted
Round 2 ended in a stalemate after 600 seconds
Round 3 won by team B (RED), a stage after 245 seconds
Match reset 18 seconds after its start
Match ended midgame after 1204 seconds and 3 rounds
Ready-up of BLU by kaiser blocked
Player ready-up of kaiser (RED) blocked
Adopted a running match in its ready-up countdown
Adopted a running match: first round 754 seconds ago, 2 rounds played
The teams emptied during the match: restarting the tournament
The last player left the server: restarting the tournament
```

Errors go into SourceMod's error log and, at level error, into the shared log:

```
L 12/04/2026 - 19:02:11: [etf2l-tournament-state.smx] [ERROR] [ETF2L|Tournament] sm_etf2l_tournament_state_score_ctf must be game or rounds, not "flags": using game
L 12/04/2026 - 19:40:36: [etf2l-tournament-state.smx] [ERROR] [ETF2L|Tournament] sm_etf2l_tournament_state_score_ctf must be game or rounds, not "flags": keeping game
L 12/04/2026 - 21:17:48: [etf2l-tournament-state.smx] [ERROR] [ETF2L|Tournament] No stopwatch timer in stopwatch half 1: capture seconds unknown
L 12/04/2026 - 21:31:05: [etf2l-tournament-state.smx] [ERROR] [ETF2L|Tournament] Stopwatch half 2 won without an attacking team: captures unknown
```

The first score line comes when the plugin loads with a wrong value already set (the default is
used), the second when the cvar is changed to one (the old value is kept).

## Commands

| Command | Who | Does |
|---|---|---|
| `sm_etf2l_tournament_state` (`!etf2l_tournament_state`) | everyone | Tells the state of the match: in chat to a player, in the server console when run there. |
| `sm_tournament` (`!tournament`) | everyone | The same. |
| `sm_etf2l tournament` (`!etf2l tournament`) | everyone (override `sm_etf2l_tournament`) | The same, while the etf2l plugin runs. |

The commands take no arguments. `--help` prints the help; any other argument is refused with an
error and the help, such as `ERROR: unexpected extra argument 'now'` for `!tournament now`. Typed
in chat, `--help` prints the help to the console and `See console for output.` to chat; a wrong
argument prints the error and `See console for output.` to chat, and the error and the help to
the console.

The state is one or two lines: what the match does now, then its clock. Durations are `mm:ss`, or
`h:mm:ss` from an hour on.

| First line | When |
|---|---|
| `No match is running.` | no match; with `mp_tournament_readymode 1` also in the countdown |
| `The match is in its ready-up countdown.` | in the countdown; there is no second line |
| `Match running for 12:34, 2 rounds played.` | in a round, or before the first round outside a countdown |
| `Match running for 29:58, round over, 4 rounds played.` | between the end of a round or stage (a win or a stalemate) and the next round start |

The time after "Match running for" counts from the match's start, the countdown included. One
round played reads `1 round played`.

The second line comes only once the first round has started:

| Second line | When |
|---|---|
| `A win condition is met: the match ends after this round.` | the time limit ran out, or the win limit, win difference or max rounds is reached (see [About to end](#about-to-end)) |
| `17:26 left on the time limit.` | with a time limit |
| `No time limit.` | `mp_timelimit 0` |

## Console variables

In `cfg/sourcemod/etf2l-tournament-state.cfg`, written on first start, except
`sm_etf2l_tournament_state_version`.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_tournament_state_score_ctf` | `game` | What the score of a ctf match counts: `game` (the flag captures) or `rounds` (see [Score](#score)). |
| `sm_etf2l_tournament_state_score_stopwatch` | `rounds` | What the score of a stopwatch match counts: `game` (the captures) or `rounds` (the pairs won). |
| `sm_etf2l_tournament_state_score_other` | `game` | What the score of any other match counts: `game` (the round wins) or `rounds`. |
| `sm_etf2l_tournament_state_version` | the version | The plugin's version, set by the plugin when it loads; not written to the config file. |

Any value but `game` or `rounds` is refused: the error goes into the log and the old value
stays (a wrong value set before the plugin loaded is replaced by the default). A change counts
from the next match on.

## Admin overrides

The plugin checks no overrides of its own: `sm_etf2l_tournament_state` and `sm_tournament` are
console commands open to everyone, and SourceMod's command overrides do not restrict them.

The etf2l plugin adds the override `sm_etf2l_tournament`, which applies only to what that plugin
adds: it decides who may run the subcommand `sm_etf2l tournament` and whether the help of
`sm_etf2l` lists `tournament`. It is open to everyone by default. The plugin has no entry in the
ETF2L menu. See
[Access control with admin overrides](../etf2l/README.md#access-control-with-admin-overrides).

## Credits

The match logic is F2's `match.inc` from
[F2s-sourcemod-plugins](https://github.com/F2/F2s-sourcemod-plugins). This plugin adds the
about-to-end forward, the round forwards, the countdown and round start state, the projected end
time, the teams, the score, the stopwatch pair, the ready-up forward and the takeover of a running
match on a late load.

## More documentation

- [API for other plugins](docs/api.md): the forwards and the methods of `ETF2LTournament`, the
  teams, how to require the plugin or depend on it optionally, with examples.
