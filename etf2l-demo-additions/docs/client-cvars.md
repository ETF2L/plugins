# ETF2L Demo Additions: Client Cvars

A SourceMod plugin that asks every player's client for a list of cvars and writes the answers into the SourceTV demo
being recorded: interpolation and rate settings, field of view, lag and cheat-protected cvars, whatever the list
names. With a command line tool that reads the answers back from a demo.

It writes through the `demoadddata` extension (see [Requirements](../README.md#requirements)).
Players and SourceTV spectators are sent nothing but the queries themselves; only the demo file grows, by a few
kilobytes per player.

Status: new. Tested end to end (`t/client-cvars.t`) with headless players whose answers the test sets, every status
included; the answers of a real client are not tested. Playback of the demos in a game client has not been tested
yet.

## What is in the demo

One table, `client-cvars/answers`, keyed by the player's user id (the id of the demo's own `userinfo` table). A record
is one answer: the cvar's name, a status and the value.

- A client is asked for every listed cvar when it joins, also after a map change, and for one cvar every
  `sm_etf2l_demoadd_client_cvars_interval` seconds after that, going round the list. With the default list of 25 cvars
  and 2 seconds, a change shows within 50 seconds. The players are looked at every half second, so an interval shorter
  than a second is about a second in practice.
- A record is written when an answer differs from the player's last one for that cvar. When a recording starts,
  every answer known so far is written at demo tick 0, so the demo starts with the state the later records change.
  The plugin writes these itself: the table cannot be a stateful one of the extension, which keeps one record per
  key, and a key here is a player with many cvars.
- A query the client does not answer within `sm_etf2l_demoadd_client_cvars_timeout` seconds is written as `unanswered`.
  A game client always answers; one that does not is worth a look.
- Bots have no client and are never asked.

The answers are what the client says about itself. A cheat can lie; an answer that contradicts how the player
behaves is the evidence then.

### The list

`configs/etf2l-demo-additions-client-cvars.txt` (for `addons/sourcemod/configs/`): one cvar per line, at most 64, read
at every map start, with the rules of tf2-demo-add-data's `demo-add-stocks.inc` (`//` starts a comment, each name once).
A cvar the client does not have is written as `notfound`.

### Settings

`cfg/sourcemod/etf2l-demo-additions-client-cvars.cfg` is created on the first start.

- `sm_etf2l_demoadd_client_cvars_interval` (default 2.0): seconds between two queries of one player, 0.5 to 600.
- `sm_etf2l_demoadd_client_cvars_timeout` (default 10.0): seconds after which a query without an answer is written as
  unanswered, 1 to 120.

### Record

A text record, version 1 under the key
`.version`: three fields, the cvar's name, the status and the value, each escaped. The status is one of:

| Status | Meaning |
|---|---|
| `ok` | the client told the value |
| `notfound` | the client has no such cvar |
| `notvalid` | the name is a command of the client, not a cvar |
| `protected` | the client has the cvar but may not tell its value |
| `unanswered` | no answer within the timeout |

The value is empty unless the status is `ok`; it is at most 255 bytes, as the engine answers.

## Reading a demo

The command `tf2-demo-additions` of [`tools/`](../tools/), the Perl distribution Games::TF2::DemoAdditions, prints
what the plugin wrote into a demo as JSON, with the keys sorted. Install it with `cpanm ./tools` from
`etf2l-demo-additions/`, or from the distribution's tarball of a release:

```
tf2-demo-additions client-cvars match.dem
```

```json
{
  "cvars": [
    { "cvar": "cl_interp", "player": { "bot": false, "name": "dave", "steamid": "[U:1:42]", "user": 12 }, "status": "ok", "tick": 0, "time": 0.0,
      "value": "0" },
    { "cvar": "fov_desired", "player": { "bot": false, "name": "dave", "steamid": "[U:1:42]", "user": 12 }, "status": "ok", "tick": 4711, "time": 70.665,
      "value": "90" }
  ],
  "demo": { "map": "cp_badlands", "seconds": 1800.0, "server": "My server", "tick_interval": 0.015, "ticks": 120000 },
  "unknown_records": { "client-cvars/answers": 0 }
}
```

`cvars` are every answer in the demo's order. Its `tick` is when the answer arrived, which is later than the change by
up to one round of the list. A player's value of a cvar at a tick is their last answer for it up to that tick.

`demo` is the demo's map, server name, length and tick interval. Every record has its `tick`, the demo tick as
tf-demo-parser gives it for everything else in the demo, its `time` in seconds from the demo's start and its `player`
as the demo's `userinfo` table had them when the record was written (`name`, `steamid` and `bot` are null for a user
id without an entry; a bot's `steamid` is `BOT`). `--player` (a user id or a SteamID in any form, repeatable),
`--from` and `--to` (a tick or a time such as `90s`, `1m30s` or `1:30`, inclusive) print only part of the records,
`--compact` prints one line. `unknown_records` counts, by table, the records the tool cannot read, such as those of a
newer format version. `perldoc Games::TF2::DemoAdditions` describes the reading code for other Perl programs.
