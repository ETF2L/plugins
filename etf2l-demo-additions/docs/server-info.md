# ETF2L Demo Additions: Server Info

A SourceMod plugin that writes what the server is and runs into the SourceTV demo being recorded: the map, tick rate
and versions, a list of cvars with their changes, the loaded plugins and the running extensions, each with the
SHA-256 of its file. A demo then tells an admin on what kind of server it was recorded. With a command line tool that
reads the info back from a demo.

The hashes need the optional extension [smcrypto](https://github.com/ETF2L/sm-crypto); without it they are empty.

It writes through the `demoadddata` extension (see [Requirements](../README.md#requirements)).
Players and SourceTV spectators are sent nothing; only the demo file grows, by a few kilobytes.

Status: new. Tested end to end (`t/server-info.t`), with smcrypto and with smcrypto unloaded.
Playback of the demos in a game client has not been tested yet.

## What is in the demo

One table, `server-info/server`, a stateful table of the extension: the plugin writes every key when it changes, also
while nothing is recorded, and the extension starts every demo with the last record of each key at demo tick 0. An
empty record removes its key. Every record is a text record
(version 1 under the key `.version`): fields separated by tabs, each escaped.

| Key | Fields |
|---|---|
| `map`, `tickrate`, `hostname` | the map's name, the ticks per second, the server's name |
| `sourcemod`, `metamod` | their versions |
| `recorded` | the Unix time the recording started, written when it starts |
| `cvar:<name>` | the value of a listed cvar |
| `plugin:<file>` | a loaded plugin's file, name, version, author, status (`running`, `paused`, `error` ...) and SHA-256 |
| `extension:<name>` | a running extension, such as `sdktools.ext`: the path of its file and its SHA-256 |

Paths are relative to the game directory (`tf/`), such as `addons/sourcemod/extensions/sdktools.ext.2.tf2.so`. The
SHA-256 is empty without smcrypto, and for a file that could not be read. Such a file is logged as an error.

- Keys are folded to lower case by the extension, so the plugin's file and the file's path are fields too, in their
  own case. A key longer than a demo holds (255 bytes) is cut and ended with `#` and a hash of the whole key.
- A listed cvar is written when its value changes, at the tick it changed, and when the list is read again.
- The loaded plugins and the running extensions are looked at every 5 seconds. A plugin that was loaded, changed or
  unloaded, or an extension that started or stopped, is written again. A plugin that failed
  while it loaded is not there: SourceMod gives plugins no handle of it.
- A plugin or extension is hashed when its record is written: when it first appears and whenever its other fields
  change. The hash is
  computed on smcrypto's worker thread, so the record goes into the table a frame or more later, with its hash. A file
  replaced on disk without a change of its other fields keeps its old hash in the table.

No password and no address is written: the cvars come from a list, and the list's default has none.

### The list

`configs/etf2l-demo-additions-server-info.txt` (for `addons/sourcemod/configs/`): one cvar per line, with the rules of
tf2-demo-add-data's `demo-add-stocks.inc` (`//` starts a comment, each name once), read when the plugin starts and
after every map's configs ran. A cvar the server does not have is left out, and one that is no longer listed is
removed. Demos get published, so list no cvar that holds a password or an address.

### Extensions

SourceMod gives plugins no list of its extensions, and nothing about one but whether it runs. The plugin asks
SourceMod about every extension file in the server's extension directory.
That is `extensions/` on a 32-bit server and `extensions/x64/` on a 64-bit one; the gamedata file
`etf2l-common.games.txt`, shared by the ETF2L plugins, tells which one is running. For every running extension it
writes the file SourceMod loads for its name, by SourceMod's lookup order:
1. `<name>.2.tf2.so`
2. `<name>.2.ep2v.so`
3. `auto.<name>/<name>.so`
4. `<name>.so`

Their versions and other details are not in the demo.

SourceMod binds the natives of smcrypto into the plugin only when the plugin loads. If smcrypto is loaded after the
plugin, the plugin works as without it until it is loaded again itself.

## Reading a demo

The command `tf2-demo-additions` of [`tools/`](../tools/), the Perl distribution Games::TF2::DemoAdditions, prints
what the plugin wrote into a demo as JSON, with the keys sorted. Install it with `cpanm ./tools` from
`etf2l-demo-additions/`, or from the distribution's tarball of a release:

```
tf2-demo-additions server-info match.dem
```

```json
{
  "changes": [
    { "kind": "cvar", "name": "sv_cheats", "tick": 4711, "time": 70.665, "value": "1" },
    { "kind": "plugin", "name": "etf2l-demo-additions-networking.smx", "plugin": { "author": "ETF2L Contributors, davenonymous",
      "name": "ETF2L Demo Additions Networking", "sha256": "a92c...", "status": "running", "version": "1.0.0" },
      "tick": 5000, "time": 75.0 },
    { "kind": "extension", "name": "smcrypto.ext", "removed": true, "tick": 5100, "time": 76.5 }
  ],
  "cvars": {
    "mp_tournament": "1",
    "sv_cheats": "0"
  },
  "demo": { "map": "cp_badlands", "seconds": 1800.0, "server": "My server", "tick_interval": 0.015, "ticks": 120000 },
  "extensions": {
    "sdktools.ext": { "file": "addons/sourcemod/extensions/sdktools.ext.2.tf2.so", "sha256": "5b1e..." }
  },
  "info": {
    "hostname": "My server",
    "map": "cp_badlands",
    "metamod": "1.12.0-dev+1224V",
    "recorded": "1794531356",
    "sourcemod": "1.12.0.7236",
    "tickrate": "67"
  },
  "plugins": {
    "etf2l-demo-additions-server-info.smx": {
      "author": "ETF2L Contributors, davenonymous", "name": "ETF2L Demo Additions Server Info", "sha256": "a92c...",
      "status": "running", "version": "1.0.0"
    }
  },
  "unknown_records": { "server-info/server": 0 }
}
```

`demo` is the demo's map, server name, length and tick interval. `info`, `cvars`, `plugins` and `extensions` are the
server as it was when the recording started: every record at demo tick 0. An empty `sha256`, of a server without
smcrypto, is left out. `changes` is every record after that, in the demo's order: its `tick` (the demo tick, as
tf-demo-parser gives it for everything else in the demo), its `time` in seconds from the demo's start, the `kind`
(`cvar`, `plugin`, `extension` or `info`) and `name` of its key as in the table above, and its `value`, `plugin` or
`extension`, or `removed: true` for a removed key. A plugin's name is its file name, a removed plugin's that of the
table's key, in lower case. The tick rate is the rounded number of ticks per second, 67 for TF2's 66.67. `server-info`
takes no `--player`, `--from` or `--to`; `--compact` prints one line. `unknown_records` counts the records the tool
cannot read, such as those of a newer format version. `perldoc Games::TF2::DemoAdditions` describes the reading code
for other Perl programs.
