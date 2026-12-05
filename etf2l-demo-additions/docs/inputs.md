# ETF2L Demo Additions: Inputs

A SourceMod plugin that writes what the players send into the SourceTV demo being recorded: their user commands
(buttons, weapon switches, movement, on request the exact view angles) and chosen console commands. A regular SourceTV
demo has none of this, only its visible results. With a command line tool that reads the inputs back from a demo.

It writes through the `demoadddata` extension (see [Requirements](../README.md#requirements)).
Players and SourceTV spectators are sent nothing; only the demo file grows.

Status: new. Tested end to end with a headless player; playback of the demos in a game client has not been tested
yet.

## What is in the demo

Three tables, all keyed by the player's user id (the id of the demo's own `userinfo` table):

- `inputs/inputs`: a player's user command. By default a record is written when its buttons, weapon switch, impulse
  or movement differ from the player's last record, so a held key is one record. The table is stateful: the extension
  starts every demo with each player's last record at demo tick 0, so the demo starts with the state the later
  records change. An empty record is a player who left.
- `inputs/commands`: a console command a client sent, with its arguments, as text. Only the commands listed in
  `configs/etf2l-demo-additions-inputs.txt` are written (one per line, read at every map start); a demo may be
  published, and other commands can carry passwords.
- `inputs/timing`: a tick in which the server ran no user command or more than one for a player, skipped command
  numbers, or ran a command of its own for the player. A client sends about one command per tick, so bursts and
  droughts show fake lag, speed hacks and the like; ordinary network jitter produces such ticks too, so a record is a
  fact about the connection, not a verdict. A player is watched from their first command on. A tick with exactly one
  command of the player's writes nothing.

The server runs commands of its own for a player: a null command (number 0, nothing held) when the client sent none
for `sv_player_usercommand_timeout` seconds, and the client's last command again when it has too few
(`sv_maxusrcmdprocessticks`). Neither is an input of the player's: they are left out of `inputs/inputs` and the
command count and marked by a flag in `inputs/timing`. While the game is paused, no tick passes and nothing is
written.

The buttons are the game's actions (`attack`, `jump`, `forward` ...), not physical keys: binds and scripts are
resolved in the client. The server can run none, one or several commands of a player in one tick; every one that
changed something has its record, in order. Bots are recorded like players, the SourceTV bot is not.

### Settings

`cfg/sourcemod/etf2l-demo-additions-inputs.cfg` is created on the first start.

- `sm_etf2l_demoadd_inputs_angles` (default 0): 1 writes every user command instead of the changed ones, with its exact
  view angles, mouse movement, command number and tick count. A demo has the view angles only per recorded frame and
  rounded; the command numbers show dropped and bundled commands. Roughly 80 MB per half hour for twelve players (45
  bytes per command plus a frame per tick), against a few without.

### Record layout

A record of
`inputs/inputs`, little endian, version 1. Its flags tell the length: without the full flag the first 21 bytes, with
it (`sm_etf2l_demoadd_inputs_angles 1`) all 45.

| Offset | Bytes | Content |
|---|---|---|
| 0 | 1 | version, 1 |
| 1 | 1 | flags: 1 full record |
| 2 | 4 | buttons, the bits of the game's `in_buttons.h` |
| 6 | 1 | impulse |
| 7 | 2 | weapon switch: the entity index of the weapon, 0 for none |
| 9 | 12 | movement: forward, side and up, three floats |
| 21 | 12 | view angles: pitch, yaw and roll, three floats |
| 33 | 4 | mouse movement: x and y, two signed 16-bit integers |
| 37 | 4 | command number |
| 41 | 4 | the client's tick count |

A record of `inputs/commands` is a text record of two fields, the command in lower case and its arguments (at most
511 bytes, the engine's limit of a command line), each escaped; the table's `.version` is 1.

A record of `inputs/timing`, little endian, version 1, 9 bytes. It describes the tick before the one it is written
in, because a tick's commands are only all known once the tick is over; the tool prints the tick it describes.

| Offset | Bytes | Content |
|---|---|---|
| 0 | 1 | version, 1 |
| 1 | 1 | flags: 1 the server ran a null command, 2 it ran the player's last command again |
| 2 | 1 | the player's own user commands the server ran in the tick, at most 255 |
| 3 | 4 | the number of the player's last command so far |
| 7 | 2 | the command numbers skipped in the tick, at most 65535 |

The headless test player had such a tick in 0 to 4 % of its ticks. In the worst case, a record for every player in
every tick, the table adds about 12 bytes per player and tick: about 17 MB per half hour for twelve players, plus
about 11 MB of frame headers in the ticks no other record shares.

## Reading a demo

The command `tf2-demo-additions` of [`tools/`](../tools/), the Perl distribution Games::TF2::DemoAdditions, prints
what the plugin wrote into a demo as JSON, with the keys sorted. Install it with `cpanm ./tools` from
`etf2l-demo-additions/`, or from the distribution's tarball of a release:

```
tf2-demo-additions inputs match.dem
```

```json
{
  "commands": [
    { "arguments": "0 0", "command": "voicemenu", "player": { "bot": false, "name": "dave", "steamid": "[U:1:42]", "user": 12 }, "tick": 4712, "time": 70.68 }
  ],
  "demo": { "map": "cp_badlands", "seconds": 1800.0, "server": "My server", "tick_interval": 0.015, "ticks": 120000 },
  "inputs": [
    {
      "buttons": ["attack", "forward"],
      "impulse": 0,
      "mask": 9,
      "move": [450, 0, 0],
      "player": { "bot": false, "name": "dave", "steamid": "[U:1:42]", "user": 12 },
      "tick": 4711,
      "time": 70.665,
      "weapon": 0
    }
  ],
  "left": [
    { "player": { "bot": false, "name": "dave", "steamid": "[U:1:42]", "user": 12 }, "tick": 9000, "time": 135.0 }
  ],
  "timing": [
    { "commands": 3, "last_command": 90214, "null_command": false, "player": { "bot": false, "name": "dave", "steamid": "[U:1:42]", "user": 12 },
      "replayed_command": false, "skipped": 1, "tick": 4713, "time": 70.695 }
  ],
  "unknown_records": { "inputs/commands": 0, "inputs/inputs": 0, "inputs/timing": 0 }
}
```

`inputs`, `left`, `commands` and `timing` are the records in the demo's order. A player's state at a tick is their
last input record up to it. A button bit without a name is `bit<n>`. A demo recorded with
`sm_etf2l_demoadd_inputs_angles 1` has a record of every user command: `--include-angles` prints them all, each with
`angles`, `mouse`, `command_number` and `tick_count`; without it only those that changed buttons, weapon switch,
impulse or movement are printed, without these four, as from a demo recorded without the angles.

`demo` is the demo's map, server name, length and tick interval. Every record has its `tick`, the demo tick as
tf-demo-parser gives it for everything else in the demo, its `time` in seconds from the demo's start and its `player`
as the demo's `userinfo` table had them when the record was written (`name`, `steamid` and `bot` are null for a user
id without an entry; a bot's `steamid` is `BOT`). `--player` (a user id or a SteamID in any form, repeatable),
`--from` and `--to` (a tick or a time such as `90s`, `1m30s` or `1:30`, inclusive) print only part of the records,
`--compact` prints one line. `unknown_records` counts, by table, the records the tool cannot read, such as those of a
newer format version. `perldoc Games::TF2::DemoAdditions` describes the reading code for other Perl programs.
