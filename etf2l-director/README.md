# etf2l-director

The `etf2l-director` plugin directs SourceTV spectators in Team Fortress 2 instead of the engine's
auto director. With the demoadddata extension the same cut also goes into the SourceTV demo, so
whoever watches the demo later sees what the spectators saw.

The director's decisions are made by the tf2director extension of
[sm-tf2-director](https://github.com/etf2l/sm-tf2-director), a director library in C++. This
plugin is its engine layer: it feeds the extension from the game and carries out its shots. How
shots are chosen and how the camera rigs move is documented there.

## Contents

- [Why it exists](#why-it-exists)
- [Examples](#examples)
- [Requirements](#requirements)
- [Installation](#installation)
- [How it directs](#how-it-directs)
  - [When it directs](#when-it-directs)
  - [Deciding ahead of the broadcast](#deciding-ahead-of-the-broadcast)
  - [Causal and planned camera rigs](#causal-and-planned-camera-rigs)
- [The plugin and the extension](#the-plugin-and-the-extension)
- [The director's cut in the demo](#the-directors-cut-in-the-demo)
- [The timeline log and the replay](#the-timeline-log-and-the-replay)
  - [The timeline log](#the-timeline-log)
  - [Replaying a timeline log](#replaying-a-timeline-log)
- [Logs](#logs)
- [Commands](#commands)
  - [sm_etf2l_director status](#sm_etf2l_director-status)
  - [sm_etf2l_director rigdebug](#sm_etf2l_director-rigdebug)
  - [sm_etf2l_director replay](#sm_etf2l_director-replay)
- [Console variables](#console-variables)
- [Admin overrides](#admin-overrides)
- [More documentation](#more-documentation)

## Why it exists

TF2's own SourceTV director takes random shots. TF2's game events carry no priority, so the
engine's ranking of events never fires, and the TF2 director adds only capture and flag shots. A
spectator sees a random player walking to the next point while a medic dies off screen.

SourceTV broadcasts `tv_delay` seconds behind the server, so everything a spectator will see is
already known on the server. The tf2director extension decides each shot with that recorded future
as lookahead; this plugin sends its shots through SourceTV Manager's forced shots, which also keep
the engine director quiet. While it is enabled, the director always owns the camera; there is no
handback to the engine director when nothing happens.

It is made for competitive 6v6 and Highlander on 5CP and KOTH maps.

## Examples

**An admin checks what the director does.** In the server console:

```
sm_etf2l_director
```

```
[ETF2L|Director] enabled=1 delay=10.0s lead=2.0s shot_length=4.0-10.0s server_tick=7224 broadcast_tick=6557 recording=- timeline_log=0
[ETF2L|Director] demo_events=0 queued_broadcasts=0 tail_until=0
[ETF2L|Director] Camera rigs: planned preroll=0.25s max_flight=4.0s snapshot_rate=66
[ETF2L|Director] Planned rig entities (camera/look per rig and pair): 103.0=550/551 103.1=552/553 104.0=554/555 104.1=556/557 105.0=558/559 105.1=560/561 106.0=562/563 106.1=564/565 107.0=566/567 107.1=568/569 108.0=570/571 108.1=572/573
[ETF2L|Director] Planned shot: rig=105 pair=0 since_tick=6540 poses_written live=51 demo=0
[ETF2L|Director] Director steps this map: 393, median 0.01 ms, p99 4.43 ms, max 8.24 ms
[ETF2L|Director] Current shot: rig target=0 camera=-1 reason=captured score=80 event_tick=6702 broadcast ticks 6540-7046
...
```

The broadcast is 667 ticks (10 seconds) behind the server, nothing is being recorded, the planned
rigs run, and the camera shows the planned point rig on a capture. The lines that follow are the
timeline line, the objective line (if any), then one line per control point and per map camera
(see [sm_etf2l_director status](#sm_etf2l_director-status)).

**Every cut in the log.** With the etf2l plugin and `sm_etf2l_log_level debug`, every cut goes
into `addons/sourcemod/logs/etf2l_<date>.log`:

```
L 11/28/2026 - 03:20:54: [etf2l-director.smx] [DEBUG] [ETF2L|Director] Cut: rig 13 target=13 for 10.0s (idle, score 7)
```

Here the director cut to the follow rig of player 13 for ten seconds, because nothing else was
happening.

**A root admin replays a recorded match.** The director wrote a timeline log next to the demo of a
bot match on cp_badlands. With cp_badlands loaded and SourceTV not recording:

```
sm_etf2l_director replay demos/e2e-director.timeline.jsonl
```

```
[ETF2L|Director] Replayed ticks 1773-5923 (147 facts, 1488 samples, 124 objective samples): 8 cuts written to demos/e2e-director.timeline.jsonl.replay.jsonl
```

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| Linux server | yes | The tf2director extension is built for Linux only. The plugin's gamedata finds two functions in the server binary, on Windows as well: `CBaseEntity::SetAbsOrigin`, without which the causal camera rigs stutter, and `CTFGameRules::RoundCleanupShouldIgnore`, detoured so that a round restart keeps the rigs' entities. |
| tf2director extension ([sm-tf2-director](https://github.com/etf2l/sm-tf2-director)) | yes | Decides the shots and steps the camera rigs. |
| [SourceTV Manager](https://github.com/peace-maker/sourcetvmanager) extension | yes | Sends the forced shots, holds the engine director off and tells the broadcast tick. |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command line of `sm_etf2l_director`. |
| DHooks (ships with SourceMod) | yes | Detours `CTFGameRules::RoundCleanupShouldIgnore`, so that a round restart keeps the camera rigs' entities. |
| demoadddata extension (tf2-demo-add-data, not released yet) | no | Puts the director's cut into the recorded demo. Version 1.2.0 or later also puts the planned rigs' poses in; older versions only the shots. |
| stvcameras extension (sm-stv-cameras, not released yet) | no | Moves the planned rigs' entities in the frames SourceTV still holds, before spectators get them. Without it the director runs the causal rigs. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l director`, the shared prefix, colors and the log level `sm_etf2l_log_level`. Without it, messages start with `[Director]` instead of `[ETF2L\|Director]`, and the log level is `info`, so no debug lines are written. |

SourceTV must run: `tv_enable 1` and the SourceTV bot on the server. The director does not start
recordings; [etf2l-sourcetv](../etf2l-sourcetv/) records matches. Where to get each dependency is
in [dependencies.md](../dependencies.md).

## Installation

1. Install tf2director (its `extensions/` and `scripting/include/` into `addons/sourcemod/`),
   SourceTV Manager and getopt; optionally stvcameras (with its gamedata), demoadddata and the
   etf2l plugin.
2. Copy the plugin's files into `addons/sourcemod/`:
   - `plugins/etf2l-director.smx` of the [release archive](../README.md#quick-start) to `plugins/`
   - `gamedata/etf2l-director.games.txt` to `gamedata/`
   - `translations/etf2l-director.phrases.txt` to `translations/`; it has every language of the ETF2L plugins (see [Common behaviour](../README.md#common-behaviour))
3. Load the plugin or change the map. It writes `cfg/sourcemod/etf2l-director.cfg` on its first
   start.

SourceMod executes that file after `server.cfg`, so set the director's cvars there, not in
`server.cfg`.

## How it directs

The tf2director extension decides the shots and plans the camera rigs' paths; see
[sm-tf2-director](https://github.com/etf2l/sm-tf2-director) for how a shot is chosen and how the
rigs move. This section covers what the plugin does around that.

### When it directs

The director directs while `sm_etf2l_director_enabled` is `1` and SourceTV broadcasts. It runs
four times a second. A new map gets a new director, with that map's observer points and control
points.

The plugin gives the extension what happens in the game all the time, also while the director is
disabled or SourceTV does not broadcast: the game events as facts, and every half second the
players and the control points as samples. So a recording's
[timeline log](#the-timeline-log) has the facts and samples either way; the rigs' poses and the
shots only while the director is enabled.

`sm_etf2l_director_enabled 0` drops the shots still waiting for the broadcast, forgets the shot on
air and gives `tv_snapshotrate` back. The engine director takes over once the hold of the last shot
sent runs out (`sm_etf2l_director_hold_margin` seconds after its end). Back on `1`, the director
starts afresh at its next step.

### Deciding ahead of the broadcast

Each step decides for the tick `sm_etf2l_director_preroll` seconds (0.25 by default) ahead of the
broadcast tick, and sends the shot when the broadcast reaches that tick. A planned rig's entities
are therefore already in place when the cut to them arrives; a client would otherwise glide the
camera there over its interpolation delay. The director sees that much less of the future: its
lookahead is `tv_delay` minus the pre-roll.

### Causal and planned camera rigs

A camera rig is a moving camera built from two invisible entities, which spectators' clients
interpolate smoothly. There are two kinds:

- The **causal rigs** follow the game as it happens: the plugin moves their entities every server
  tick to the poses the extension steps them to.
- The **planned rigs** fly paths the extension plans from the `tv_delay` seconds of known future.
  With the stvcameras extension, the plugin writes their poses into the frames SourceTV still holds
  before spectators get them.

Rig shots go on the planned rigs while `sm_etf2l_director_planned_rigs` is `1` and stvcameras is
loaded. The causal rigs run instead:

- while `sm_etf2l_director_planned_rigs` is `0`,
- without stvcameras,
- for the rest of the map after stvcameras failed to rewrite a frame,
- for `tv_delay` seconds after the planned rigs' entities were spawned: at the start of every map,
  and after they were removed and spawned again.

A round restart, which removes most entities, keeps the rigs' through a detour of the game.

While the planned rigs run, and while they wait for spawned entities to reach the broadcast,
`tv_snapshotrate` is 66: spectators with competitive interpolation settings (`cl_interp 0`,
`cl_interp_ratio 1`) see moved entities step at the default of 16 (see
[docs/measurements.md](docs/measurements.md#in-a-real-client)). The previous value comes back when
the causal rigs take over, when the director is disabled and when the plugin is unloaded.
`sm_etf2l_director status` tells which rigs run and why. How the plugin handles the rigs' entities
is in [docs/camera-rigs.md](docs/camera-rigs.md).

## The plugin and the extension

The director is split in two. The tf2director extension holds the logic: what happened (the facts),
the players' and the control points' samples, the map's cameras and control points, the cut
policy, the camera rigs' programs, the shot on air, the timeline log and the replay. It decides on
the engine's traces. The plugin holds what needs the game and SourceMod:

- it turns the game's events into facts and reads the players and the objective resource into
  samples, and gives both to the extension;
- it gives the extension the map's observer points and control points at map start, and a new
  director for every map;
- it spawns the rigs' entities and moves them every server tick to the poses the extension steps
  the causal rigs to, and writes the planned shot's poses into SourceTV's held frames through
  stvcameras and into the demo through demoadddata;
- it broadcasts the shots the extension decides through SourceTV Manager and puts them into the
  demo through demoadddata;
- it has the command, the cvars (given to the extension on every change), the replies and the
  log lines.

The control points' owners, capping teams and the contested and frontline point come from the
objective samples, taken every half second, live and in a replay alike.

## The director's cut in the demo

SourceTV's demo has no director events: neither the engine's nor the forced shots reach it. With
the demoadddata extension the director puts every shot into the demo as the same `hltv_chase` or
`hltv_fixed` event, at the demo tick it frames. A TF2 client playing the demo with
`spec_autodirector 1` then follows the cut the spectators saw, without any file next to the demo.

The events go in with a rewrite of the demo after the recording stopped. When the recording stops,
the director decides all the shots of the recording's last `tv_delay` seconds in one go, so demo
and spectators get the same cut; this hitches the server once, briefly. etf2l-sourcetv waits for
the rewrite before it uploads the demo. Details in [docs/demo-cut.md](docs/demo-cut.md).

## The timeline log and the replay

### The timeline log

Next to every demo SourceTV records, the director writes a timeline log,
`<demo>.timeline.jsonl`: what happened, the players' and the control points' state, the rigs'
poses and every shot it decided, one JSON object per line. For a demo
`demos/match-20261127-201512-cp_process_f12.dem` it is
`demos/match-20261127-201512-cp_process_f12.timeline.jsonl`.

- It opens when the recording starts, also while the director is disabled. A log that cannot be
  opened is an error in the log.
- It closes when the recording stops; with demo events, after the shots of the recording's last
  seconds are written. A map change closes it too. A log that could not be written whole (a full
  disk) is an error in the log when it closes.
- The extension writes it; its format is documented in
  [sm-tf2-director](https://github.com/etf2l/sm-tf2-director).

### Replaying a timeline log

`sm_etf2l_director replay` runs the director over such a log again, on the loaded map, without
touching SourceTV or the live director. It writes the replay's decisions to `<log>.replay.jsonl`,
in the log's own format. That is how changes to the policy or the settings are compared on
recorded matches.

A replay takes the current values of `sm_etf2l_director_lead_time`, `sm_etf2l_director_min_shot`,
`sm_etf2l_director_max_shot`, `sm_etf2l_director_map_cameras`, `sm_etf2l_director_capture_radius`,
`sm_etf2l_director_capture_push`, `sm_etf2l_director_planned_rigs` and
`sm_etf2l_director_rig_max_flight`. `sm_etf2l_director_enabled`, `sm_etf2l_director_hold_margin`
and `sm_etf2l_director_preroll` do not apply to it. The replay plans its rig shots whenever
`sm_etf2l_director_planned_rigs` is `1`, whether or not the live director runs the planned rigs
at that moment.

```
sm_etf2l_director replay demos/e2e-director.timeline.jsonl
```

- The path is relative to `tf/`.
- The extension runs the whole replay in one go, on the server's main thread, with a director of
  its own: the live director goes on untouched, but the server stands still until the replay is
  done. Replays of eight recorded 6v6 matches took 3 to 6 seconds each (see
  [docs/measurements.md](docs/measurements.md#camera-rigs-on-the-server)). Replay only while
  nobody plays or watches.
- It is refused while SourceTV records, since the server would stand still in the recording:
  `No replay while SourceTV is recording: it holds the server up while it runs.`
- Run it on the map the log was recorded on, since the control points, the map cameras and the
  rigs' traces come from the loaded map. On another map it warns and replays anyway:

  ```
  [ETF2L|Director] The log was recorded on cp_process_f12; map cameras, points and rigs come from cp_badlands.
  ```

- The warning and the result go to the console of whoever started it, also when it was typed in
  chat:

  ```
  [ETF2L|Director] Replayed ticks 1773-5923 (147 facts, 1488 samples, 124 objective samples): 8 cuts written to demos/e2e-director.timeline.jsonl.replay.jsonl
  ```

  Typed in chat, a replay that ran also says so in chat:

  ```
  [ETF2L|Director] The replay's output is in your console.
  ```

A replay that fails is answered where the command was typed:

| Situation | Answer |
|---|---|
| The log cannot be read | `Cannot read demos/e2e-director.timeline.jsonl.` |
| The log's ticks span more than a day: read, but not replayed, and nothing is written | `Not replayed: the ticks of demos/e2e-director.timeline.jsonl span more than a day.` |
| The output cannot be written, or not whole (a full disk) | `Cannot write demos/e2e-director.timeline.jsonl.replay.jsonl.` |

## Logs

The director's lines go into SourceMod's log and into the shared ETF2L log,
`addons/sourcemod/logs/etf2l_<date>.log`, at the levels below (see
[etf2l/docs/messages.md](../etf2l/docs/messages.md#logs)). Which levels are written is set by the
etf2l plugin's `sm_etf2l_log_level`; without the etf2l plugin it is `info`.

| Level | Lines |
|---|---|
| debug | every cut (`Cut: ...`); how many control points and map cameras the map has, at map start, and how many control points the objective resource has, whenever that number changes; every change of the camera rigs' mode at a director step (`Camera rigs: ...`; disabling the director is not logged); at a recording's stop, how many shots were decided for its last seconds (`Decided the recording's last ...`), whose cuts are not logged one by one |
| warning | a shot SourceTV Manager refused; a rig shot whose rig has no entities |
| error | a gamedata function that is missing or cannot be detoured; a rig entity that cannot be created; a timeline log that cannot be opened or was not written whole; `sm_etf2l_director_min_shot` above `sm_etf2l_director_max_shot`; an event demoadddata refused (once per recording); stvcameras failing to rewrite SourceTV's frames (once per map) |

Debug lines are written only while the etf2l plugin runs with `sm_etf2l_log_level debug`. Cuts
from the test server's bot match:

```
L 11/28/2026 - 03:20:48: [etf2l-director.smx] [DEBUG] [ETF2L|Director] Cut: first_person on C++ for 5.2s (kill, score 100)
L 11/28/2026 - 03:20:54: [etf2l-director.smx] [DEBUG] [ETF2L|Director] Cut: rig 13 target=13 for 10.0s (idle, score 7)
L 11/28/2026 - 03:21:10: [etf2l-director.smx] [DEBUG] [ETF2L|Director] Cut: rig 102 target=0 for 7.6s (captured, score 80)
```

The shot kinds are `first_person`, `chase`, `fixed` and `rig`:

- A first person or chase shot names its target player, or `#<client>` when that player has left
  since.
- A rig shot names its rig and target: `Cut: rig <rig> target=<client> for <seconds>s (<reason>,
  score <score>)`.
- A fixed shot names its camera, position and target: `Cut: fixed camera <n> at <x> <y> <z>
  target=<client> for <seconds>s (<reason>, score <score>)`. The camera is the map camera's index,
  or `-2` for a camera the director computed.
- `target` is the client index of the player the shot is about, `0` for none.

## Commands

`sm_etf2l_director` (`!etf2l_director` in chat) takes the commands below. With the etf2l plugin,
`sm_etf2l director ...` (`!etf2l director ...`) is the same.

| Command | Who | Does |
|---|---|---|
| `sm_etf2l_director` | admins | The same as `status`. |
| `sm_etf2l_director status` | admins | The director's view of SourceTV, its camera rigs, the current shot, the control points and the map cameras. |
| `sm_etf2l_director rigdebug <x> <y> <z> <distance>` | root admins | How many wide rig spots around the point see it, at that distance from it. |
| `sm_etf2l_director replay <timeline>` | root admins | Replays a timeline log, a path relative to `tf/`, on the current map. |

Admins are those with access to the override `sm_etf2l_director_admin` (the generic flag `b` by
default), root admins those with access to `sm_etf2l_director_root` (the root flag `z`); see
[Admin overrides](#admin-overrides). The server console may run every command. Without access, a
player reads `You may not see the director's status.` or `Only root admins may do that.`

The answers go where the command was typed, chat or console, except a replay's result (see
[Replaying a timeline log](#replaying-a-timeline-log)). The status has many lines, so run it in the
console. The answers are in the asker's language; the help and command line errors are in English.

`sm_etf2l_director --help` prints the help, also in the server console. A wrong command line is
answered with an error and the help. Typed in chat, the help goes to the console and
`See console for output.` to chat; a wrong command line prints the error and
`See console for output.` to chat, and the error and the help to the console:

```
ERROR: unknown command 'bogus', expected one of: replay, rigdebug, status
```

### sm_etf2l_director status

`SourceTV is not active.` while SourceTV does not run. Otherwise the status has these lines, in this
order; a line marked "if any" is left out when there is nothing to show.

| Line | Tells |
|---|---|
| `enabled=1 delay=10.0s lead=2.0s shot_length=4.0-10.0s server_tick=7224 broadcast_tick=6557 recording=- timeline_log=0` | `sm_etf2l_director_enabled`, `tv_delay`, `sm_etf2l_director_lead_time`, `sm_etf2l_director_min_shot` and `sm_etf2l_director_max_shot`, the server and the broadcast tick, the demo being recorded (`-` for none) and whether a timeline log is open |
| `demo_events=0 queued_broadcasts=0 tail_until=0` | whether the running recording takes demo events, how many decided broadcasts wait for the broadcast to reach their tick, and until which broadcast tick a recording's decided last seconds run (`0` for none) |
| `Camera rigs: planned preroll=0.25s max_flight=4.0s snapshot_rate=66` | which rigs run: `planned`, or the causal rigs with the reason, `causal (cvar off)`, `causal (no stvcameras)`, `causal (stvcameras failed)` or `causal (rigs respawned)`; `off` while the director is disabled or has not run yet. Then `sm_etf2l_director_preroll` (rounded up to whole ticks), `sm_etf2l_director_rig_max_flight` and `tv_snapshotrate` |
| `Planned rig entities (camera/look per rig and pair): 103.0=550/551 ...` | if any: the planned rigs' entities, as `<rig>.<pair>=<camera entity>/<look entity>` |
| `Planned shot: rig=105 pair=0 since_tick=6540 poses_written live=51 demo=0` | if any: the planned shot on air, its entity pair, the broadcast tick its scene began at, and how many ticks of poses the last step wrote into SourceTV's frames and into the demo |
| `Director steps this map: 393, median 0.01 ms, p99 4.43 ms, max 8.24 ms` | how many steps the director took on this map, and what they cost the server's main thread |
| `Current shot: rig target=0 camera=-1 reason=captured score=80 event_tick=6702 broadcast ticks 6540-7046` | the shot on air: kind, target, map camera (`-2` a computed camera, `-1` none), reason, score, the tick of the event it frames (`0` for a filler) and its broadcast ticks; `Current shot: none` without one |
| `Timeline facts=412 first_future_index=380 points=5 contested=2 frontline=2 round_active=1 cameras=6` | the facts kept, the index of the first fact at or after the broadcast tick, and from the server's present: the control points, the contested and the frontline point (`-1` for none) and whether the round runs; then the map cameras |
| `Objective sample of tick 6534: contested=2 frontline=2 round_active=1` | if any: the newest objective sample at or before the broadcast tick, with the server tick it was taken at |
| `Point 2 at -6 2390 -124 owner=0 locked=0 camera_with_sight=3` | one line per control point, from the server's present, with the map camera that sees the players on it (`-1` for none) |
| `Camera 3 at 512 2048 160 angles 20 -90 fov 90 point=2 welcome=0` | one line per map camera (an enabled `info_observer_point`), with its control point (`-1` for none) and whether it is the map's welcome camera |

### sm_etf2l_director rigdebug

Checks where the wide rig could stand to see a point: how many spots around it, at that distance,
have a clear view of it, scored with the players the wide rig framed last. The distance must be 0
or more. A negative coordinate would be read as an option: put `--` before the coordinates.

```
sm_etf2l_director rigdebug -- -1200 -340.5 128 400
```

```
[ETF2L|Director] 41 clear spots, first 16, look outside world 0
```

`first` is the first clear spot (`-1` for none), and `look outside world` is `1` when the point
lies outside the map.

### sm_etf2l_director replay

Described in [Replaying a timeline log](#replaying-a-timeline-log).

## Console variables

In `cfg/sourcemod/etf2l-director.cfg`, written on first start, except `sm_etf2l_director_version`.
No cvar is locked. A change takes effect at the director's next
step at the latest, a quarter of a second later; `sm_etf2l_director_hold_margin` applies to the
shots decided after the change.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_director_enabled` | `1` | Direct SourceTV spectators. `0` hands the camera back to the engine director (see [When it directs](#when-it-directs)). |
| `sm_etf2l_director_lead_time` | `2.0` | Seconds a shot is cut before the event it frames reaches spectators (0 to 10). Kills and medic deaths vary between 0.7 and 1.5 times it. |
| `sm_etf2l_director_min_shot` | `4.0` | Shortest shot in seconds unless an event forces a cut (0.5 to 30). |
| `sm_etf2l_director_max_shot` | `10.0` | Longest shot in seconds before the director reconsiders (1 to 60). Also how far ahead fillers are scored. A `sm_etf2l_director_min_shot` above it is an error in the log, and the director takes `sm_etf2l_director_max_shot` for both. |
| `sm_etf2l_director_hold_margin` | `1.0` | Seconds beyond a shot's end the engine director is held off (0.5 to 5). It must outlast the director's quarter-second step, or the engine cuts in; the lower bound of 0.5 ensures that. |
| `sm_etf2l_director_map_cameras` | `1` | Use the map's observer points for fixed shots. `0` computes every fixed camera. |
| `sm_etf2l_director_capture_radius` | `700` | Units from a control point within which defenders and attackers count for a capture shot (0 to 10000). |
| `sm_etf2l_director_capture_push` | `4` | How many attackers within the capture radius make an uncontested capture a forced shot (at least this many). `0` forces every capture (0 to 12). |
| `sm_etf2l_director_planned_rigs` | `1` | Put rig shots on the planned rigs, which need stvcameras. `0` keeps the causal rigs (see [Causal and planned camera rigs](#causal-and-planned-camera-rigs)). |
| `sm_etf2l_director_rig_max_flight` | `4.0` | Seconds a planned camera may fly within its shot before it jumps instead (0.5 to 30). |
| `sm_etf2l_director_preroll` | `0.25` | Seconds the director decides ahead of the broadcast and holds a shot until spectators reach it (0.1 to 1), rounded up to whole ticks (see [Deciding ahead of the broadcast](#deciding-ahead-of-the-broadcast)). |
| `sm_etf2l_director_version` | the version | The plugin's version, set by the plugin when it loads; not written to the config file. |

## Admin overrides

| Override | Default | Controls |
|---|---|---|
| `sm_etf2l_director_admin` | `b` | `sm_etf2l_director status`, and `sm_etf2l_director` without a command. |
| `sm_etf2l_director_root` | `z` | `sm_etf2l_director rigdebug` and `sm_etf2l_director replay`. |

A configured override replaces the default flag. To let admins with the `i` flag see the status,
in `addons/sourcemod/configs/admin_overrides.cfg`:

```
"Overrides"
{
	"sm_etf2l_director_admin"	"i"
}
```

The etf2l plugin adds the override `sm_etf2l_director`, which applies only to what that plugin
adds: it decides who may run the subcommand `sm_etf2l director` and whether the help of `sm_etf2l`
lists `director`. It needs the generic flag `b` by default, so only admins see `director` in the
help; the commands still check the two overrides above. `sm_etf2l_director` has the name of this plugin's command `sm_etf2l_director` but does not
restrict it. See
[Access control with admin overrides](../etf2l/README.md#access-control-with-admin-overrides).

## More documentation

- [Camera rigs](docs/camera-rigs.md): the rigs' entities, how they move without stutter, how the
  planned rigs' poses reach SourceTV and the demo.
- [The director's cut in the demo](docs/demo-cut.md): how demoadddata puts the shots in, the
  recording's last seconds.
- [What was seen and measured](docs/measurements.md): what SourceTV, SourceTV Manager and the TF2
  client were seen to do, and how the rigs behaved on the server.
- [sm-tf2-director](https://github.com/etf2l/sm-tf2-director): how shots are chosen, the camera
  rigs, the timeline log's format and the replay.
