# ETF2L Demo Additions: Networking

A SourceMod plugin that writes the network values of the players into the SourceTV demo being recorded: latency,
loss, choke, data and packet rates and the client's rate settings, once a second, for the players connected directly
and, unless turned off, for those connected through Steam Datagram Relay (SDR). With a command line tool that reads the
samples back from a demo.

It writes through the `demoadddata` extension (see [Requirements](../README.md#requirements)).
Players and SourceTV spectators are sent nothing; only the demo file grows, by about 1.7 MB per half hour for twelve
players at one sample a second (a frame of 93 bytes per second and 73 bytes per player).

Status: new. Tested end to end with a headless player that connects directly, and once by hand with a real client
through the relay. Playback of the demos in a game client has not been tested yet.

## What is in the demo

One table, `networking/samples`, keyed by the player's user id (the id of the demo's own `userinfo` table). A record is
a sample: the values of one player at one tick, as the server's net channel to that player has them.

- An **SDR client** is a player whose address is in Steam's fake range, 169.254.x.x, which servers started with
  `-enablefakeip` give everyone who comes through the relay. The plugin checks the address itself and does not need
  etf2l-connect. Without `-enablefakeip` nobody is an SDR client.
- Every `sm_etf2l_demoadd_networking_interval` seconds all recorded players get a sample in the same tick. When a
  recording starts, one is written at demo tick 0, and the next an interval later. A changed interval counts from the
  change.
- Bots and the SourceTV bot have no connection and are never sampled.
- A player's first second or two of samples after joining are warm-up: the engine's averages start from nothing.
- The values are the engine's, not Steam's: the relay a player uses, the ping to it and Steam's own connection
  quality are not in the demo.

### Settings

`cfg/sourcemod/etf2l-demo-additions-networking.cfg` is created on the first start.

- `sm_etf2l_demoadd_networking_include_sdr` (default 1): 1 also samples SDR clients, 0 only players connected directly.
  Every sample says whether its player is on SDR.
- `sm_etf2l_demoadd_networking_interval` (default 1.0): seconds between two samples, 0.1 to 60.

### Record layout

A sample, little endian, version 1, 70 bytes. Each pair of floats is the value for what the server receives from the
player (incoming) and for what it sends (outgoing).

| Offset | Bytes | Content |
|---|---|---|
| 0 | 1 | version, 1 |
| 1 | 1 | flags: bit 0 on SDR, bit 1 timing out |
| 2 | 8 | latency of the latest packet, seconds |
| 10 | 8 | average latency, seconds |
| 18 | 8 | average loss, 0 to 1 |
| 26 | 8 | average choke, 0 to 1 |
| 34 | 8 | average data, bytes per second |
| 42 | 8 | average packets per second |
| 50 | 4 | data rate, the bytes per second the server may send the player |
| 54 | 4 | the client's `cl_cmdrate` |
| 58 | 4 | the client's `cl_updaterate` |
| 62 | 4 | the client's `cl_interp`, a float |
| 66 | 4 | the client's `rate` |

The values come from SourceMod's `GetClientLatency`, `GetClientAvgLatency`, `GetClientAvgLoss`, `GetClientAvgChoke`,
`GetClientAvgData`, `GetClientAvgPackets`, `GetClientDataRate` and `IsClientTimingOut`; the client's settings are what
it told the server and are 0 when it did not.

## Reading a demo

The command `tf2-demo-additions` of [`tools/`](../tools/), the Perl distribution Games::TF2::DemoAdditions, prints
what the plugin wrote into a demo as JSON, with the keys sorted. Install it with `cpanm ./tools` from
`etf2l-demo-additions/`, or from the distribution's tarball of a release:

```
tf2-demo-additions networking match.dem
```

```json
{
  "demo": { "map": "cp_badlands", "seconds": 1800.0, "server": "My server", "tick_interval": 0.015, "ticks": 120000 },
  "samples": [
    {
      "avg_latency": { "in": 0.02, "out": 0.033 },
      "choke": { "in": 0, "out": 0 },
      "cmdrate": 66,
      "data": { "in": 5120, "out": 20480 },
      "data_rate": 80000,
      "interp": 0.0152,
      "latency": { "in": 0.021, "out": 0.034 },
      "loss": { "in": 0, "out": 0.01 },
      "packets": { "in": 66, "out": 66 },
      "player": { "bot": false, "name": "dave", "steamid": "[U:1:42]", "user": 12 },
      "rate": 80000,
      "sdr": true,
      "tick": 4711,
      "time": 70.665,
      "timing_out": false,
      "updaterate": 66
    }
  ],
  "unknown_records": { "networking/samples": 0 }
}
```

`samples` are every sample in the demo's order.

`demo` is the demo's map, server name, length and tick interval. Every record has its `tick`, the demo tick as
tf-demo-parser gives it for everything else in the demo, its `time` in seconds from the demo's start and its `player`
as the demo's `userinfo` table had them when the record was written (`name`, `steamid` and `bot` are null for a user
id without an entry; a bot's `steamid` is `BOT`). `--player` (a user id or a SteamID in any form, repeatable),
`--from` and `--to` (a tick or a time such as `90s`, `1m30s` or `1:30`, inclusive) print only part of the records,
`--compact` prints one line. `unknown_records` counts, by table, the records the tool cannot read, such as those of a
newer format version. `perldoc Games::TF2::DemoAdditions` describes the reading code for other Perl programs.
