# ETF2L Demo Additions: Hitscan

A SourceMod plugin that writes what the server knows about every hitscan shot into the SourceTV demo being recorded:
the shot as the server fired it, the user command it came from, and every trace attack on a player, which is every
bullet and melee swing that hit, with its hitbox. With a command line tool that reads the shots and hits back from a
demo.

It writes through the `demoadddata` extension (see [Requirements](../README.md#requirements)).
Players and SourceTV spectators are sent nothing; only the demo file grows.

Status: new. Tested end to end with bots and a headless player. Playback of the demos in a game client has not been
tested yet.

## What is in the demo

Two tables, both keyed by the user id of the player who shot (the id of the demo's own `userinfo` table):

- `hitscan/shots`: one record every time the game fires bullets for a player, from that player's user command, which
  is once per shot whatever the number of pellets. A demo has these shots too, as temp entities, but with the angles
  rounded to 7 bits and the origin to whole units; the record has them as exact as the server had them, plus the
  seed of the spread, the user command the shot came from (its number and the tick count the client sent with it),
  the server's own tick, the shooter's latency (the average and the current one) and their interpolation time.
- `hitscan/hits`: one record for every trace attack on a player: the victim, the hitbox and hit group, the damage
  and the game's damage bits, the shooter's command it came from, and its kind. The game makes trace attacks for
  bullets and melee swings, but also for an explosion whose trace ends on the victim, for flames and for syringes,
  nails and other projectiles that touch a player; the kind tells them apart:
  - `sentry`: the inflictor is a sentry gun the shooter built;
  - `explosion`: the damage bits have a blast (rockets, pipes, stickies, sentry rockets); the damage is after the
    explosion's falloff;
  - `flame`: the damage bits have burning or ignition;
  - `projectile`: the inflictor is a projectile, or the hit came outside the shooter's user command, as a syringe's or
    nail's does when it touches;
  - `melee` and `bullet`: the damage bits of a melee swing or a bullet, from the shooter's own command;
  - `other`: anything else.

A bullet's hit carries the number of the user command it came from, which its shot carries too, so the tool pairs
the two even when a player ran several commands in one tick. A melee hit has no shot.

Bots shoot too, but their user commands are made up by the bot code (the command number is the server's tick, the
tick count 0), so by default their shots and hits are left out.

The shots come from a hook on the game's `Fire Bullets` temp entity, the hits from SDKHooks' trace attack hook on
every player; neither needs gamedata. A `Fire Bullets` temp entity that another plugin sends outside a user command is
no shot and is left out; a plugin that suppresses the game's temp entity (a hook returning `Plugin_Handled` before
this plugin's) hides the shot from this plugin as well.

### Settings

`cfg/sourcemod/etf2l-demo-additions-hitscan.cfg` is created on the first start.

- `sm_etf2l_demoadd_hitscan_bots` (default 0): 1 also writes the shots and hits of bots, with their command fields as
  the bot code makes them. Hits of players on bots are written either way.

### What it does not record

The server rewinds the other players for a shot by the shooter's latency and interpolation, as far as the command's
tick count asks and `sv_maxunlag` allows. The record has the inputs of that calculation (the command's tick count,
the server's tick, the current outgoing latency and the interpolation time `m_fLerpTime`), not its result: where each
player was moved to for the shot is not in the demo. That would need a detour into the game's lag compensation.

### Record layouts

A record of `hitscan/shots`,
little endian, version 1, 57 bytes:

| Offset | Bytes | Content |
|---|---|---|
| 0 | 1 | version, 1 |
| 1 | 1 | flags: bit 0 critical |
| 2 | 2 | the game's weapon id (`TF_WEAPON_...`) |
| 4 | 1 | fire mode, 0 primary or 1 secondary |
| 5 | 4 | the seed of the bullets' spread |
| 9 | 4 | spread, a float |
| 13 | 12 | origin, three floats |
| 25 | 8 | angles: pitch and yaw, two floats, with the weapon's recoil |
| 33 | 4 | the number of the shooter's user command |
| 37 | 4 | the tick count the client sent with that command |
| 41 | 4 | the server's tick |
| 45 | 4 | the shooter's average outgoing latency in seconds, a float; 0 for a bot |
| 49 | 4 | the shooter's current outgoing latency in seconds, the one lag compensation takes, a float; 0 for a bot |
| 53 | 4 | the shooter's interpolation time in seconds (`m_fLerpTime`), a float |

A record of `hitscan/hits`, little endian, version 1, 20 bytes:

| Offset | Bytes | Content |
|---|---|---|
| 0 | 1 | version, 1 |
| 1 | 1 | kind: 0 bullet, 1 melee, 2 sentry, 3 explosion, 4 flame, 5 projectile, 6 other |
| 2 | 4 | the victim's user id |
| 6 | 1 | hitbox |
| 7 | 1 | hit group (1 is the head) |
| 8 | 4 | damage before resistances, an explosion's after its falloff, a float |
| 12 | 4 | the game's damage bits (bit 1 bullet, bit 20 critical) |
| 16 | 4 | the number of the shooter's user command, 0 for a hit outside one |

## Reading a demo

The command `tf2-demo-additions` of [`tools/`](../tools/), the Perl distribution Games::TF2::DemoAdditions, prints
what the plugin wrote into a demo as JSON, with the keys sorted. Install it with `cpanm ./tools` from
`etf2l-demo-additions/`, or from the distribution's tarball of a release:

```
tf2-demo-additions hitscan match.dem
```

```json
{
  "demo": { "map": "cp_badlands", "seconds": 1800.0, "server": "My server", "tick_interval": 0.015, "ticks": 120000 },
  "hits": [
    {
      "command_number": 90214,
      "critical": false,
      "damage": 6,
      "damage_type": 2097154,
      "hitbox": 0,
      "hitgroup": 1,
      "hitgroup_name": "head",
      "kind": "bullet",
      "player": { "bot": false, "name": "dave", "steamid": "[U:1:42]", "user": 12 },
      "shot": 0,
      "tick": 4711,
      "time": 70.665,
      "victim": { "bot": false, "name": "enemy", "steamid": "[U:1:77]", "user": 15 }
    }
  ],
  "shots": [
    {
      "angles": [10, 90],
      "avg_latency": 0.041,
      "command_number": 90214,
      "command_tick": 120347,
      "critical": false,
      "latency": 0.043,
      "lerp": 0.0303,
      "mode": 0,
      "origin": [-1024.5, 310, 68],
      "player": { "bot": false, "name": "dave", "steamid": "[U:1:42]", "user": 12 },
      "seed": 77,
      "server_tick": 120349,
      "spread": 0.0675,
      "tick": 4711,
      "time": 70.665,
      "weapon_id": 13
    }
  ],
  "unknown_records": { "hitscan/hits": 0, "hitscan/shots": 0 }
}
```

`shots` and `hits` are the records in the demo's order; a hit's `victim` is a player like its shooter's `player`. A
bullet's `shot` is the index of its shot in the printed `shots`, null when that shot is not printed. `--player` prints
a hit of its shooter or its victim.

`demo` is the demo's map, server name, length and tick interval. Every record has its `tick`, the demo tick as
tf-demo-parser gives it for everything else in the demo, its `time` in seconds from the demo's start and its `player`
as the demo's `userinfo` table had them when the record was written (`name`, `steamid` and `bot` are null for a user
id without an entry; a bot's `steamid` is `BOT`). `--player` (a user id or a SteamID in any form, repeatable),
`--from` and `--to` (a tick or a time such as `90s`, `1m30s` or `1:30`, inclusive) print only part of the records,
`--compact` prints one line. `unknown_records` counts, by table, the records the tool cannot read, such as those of a
newer format version. `perldoc Games::TF2::DemoAdditions` describes the reading code for other Perl programs.
