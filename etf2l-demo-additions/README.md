# etf2l-demo-additions

Five SourceMod plugins that write what a regular SourceTV demo does not have into the demo being recorded: the
players' inputs, their network values, their client cvars, every hitscan shot and hit, and what the server is and
runs. The command `tf2-demo-additions` of `tools/` reads their data back from a demo.

They write through the `demoadddata` extension. Players and SourceTV spectators are sent nothing (only
etf2l-demo-additions-client-cvars sends its cvar queries); only the demo file grows. Every plugin works on its own:
install only the ones you need.

## Contents

- [The plugins](#the-plugins)
- [Requirements](#requirements)
- [Installation](#installation)
- [Console variables](#console-variables)
- [Reading a demo](#reading-a-demo)

## The plugins

| Plugin | What it writes into the demo | Tables | Details |
|---|---|---|---|
| etf2l-demo-additions-inputs | The players' user commands (buttons, weapon switches, movement, on request the exact view angles), chosen console commands, and ticks with too many or too few commands | `inputs/inputs`, `inputs/commands`, `inputs/timing` | [docs/inputs.md](docs/inputs.md) |
| etf2l-demo-additions-networking | Latency, loss, choke, data and packet rates and the client's rate settings of every player, once a second | `networking/samples` | [docs/networking.md](docs/networking.md) |
| etf2l-demo-additions-client-cvars | The answers of every player's client to a list of cvar queries | `client-cvars/answers` | [docs/client-cvars.md](docs/client-cvars.md) |
| etf2l-demo-additions-hitscan | Every hitscan shot as the server fired it, and every trace attack on a player with its hitbox | `hitscan/shots`, `hitscan/hits` | [docs/hitscan.md](docs/hitscan.md) |
| etf2l-demo-additions-server-info | The map, tick rate and versions, a list of cvars, the loaded plugins and running extensions with the SHA-256 of their files | `server-info/server` | [docs/server-info.md](docs/server-info.md) |

## Requirements

- SourceMod 1.12.
- The `demoadddata` extension with its gamedata, for every plugin: a
  [release of tf2-demo-add-data](https://github.com/ETF2L/sm-tf2-demo-add-data/releases); tested with 1.1.0.
- SDKTools and SDKHooks, which ship with SourceMod: etf2l-demo-additions-inputs needs SDKTools,
  etf2l-demo-additions-hitscan both.
- Optional, for etf2l-demo-additions-server-info: the [smcrypto](https://github.com/ETF2L/sm-crypto) extension, for
  the SHA-256 of every plugin's and extension's file.

To build: tf2-demo-add-data's `demo-add-data.inc` and `demo-add-stocks.inc`, from its release, this
project's `scripting/include/` with each plugin's module, and the stocks of this repository's
`common/scripting/include/`. For etf2l-demo-additions-server-info also `smcrypto.inc` from
smcrypto's release, and `etf2l.inc` from this repository's `etf2l/scripting/include/`.

## Installation

Copy each plugin you want and, where there is one, its list from the
[release archive](../README.md#quick-start) into the server's `addons/sourcemod/`; the archive has the same layout.
For example, for etf2l-demo-additions-inputs:

```
addons/sourcemod/plugins/etf2l-demo-additions-inputs.smx
addons/sourcemod/configs/etf2l-demo-additions-inputs.txt
```

etf2l-demo-additions-server-info also needs the shared gamedata file of the ETF2L plugins, which tells it whether the
server runs 32-bit or 64-bit:

```
addons/sourcemod/gamedata/etf2l-common.games.txt
```

The lists say what is written: the console commands of etf2l-demo-additions-inputs, the client cvars of
etf2l-demo-additions-client-cvars and the server cvars of etf2l-demo-additions-server-info. Demos get published, so
list nothing that can carry a password or an address.

## Console variables

Each plugin with settings writes `cfg/sourcemod/<plugin>.cfg` on its first start.

| Cvar | Default | Plugin | Meaning |
|---|---|---|---|
| `sm_etf2l_demoadd_inputs_angles` | 0 | inputs | 1 writes every user command with its exact view angles |
| `sm_etf2l_demoadd_networking_include_sdr` | 1 | networking | 1 also samples players on Steam Datagram Relay |
| `sm_etf2l_demoadd_networking_interval` | 1.0 | networking | seconds between two samples, 0.1 to 60 |
| `sm_etf2l_demoadd_client_cvars_interval` | 2.0 | client-cvars | seconds between two queries of a player, 0.5 to 600 |
| `sm_etf2l_demoadd_client_cvars_timeout` | 10.0 | client-cvars | seconds until a query is unanswered, 1 to 120 |
| `sm_etf2l_demoadd_hitscan_bots` | 0 | hitscan | 1 also writes the shots and hits of bots |

etf2l-demo-additions-server-info has no settings.

## Reading a demo

[`tools/`](tools/) is the Perl distribution Games::TF2::DemoAdditions with the command `tf2-demo-additions`, which
prints what a plugin wrote into a demo as JSON. It reads demos with
[Games::TF2::Demo](https://metacpan.org/pod/Games::TF2::Demo) and needs Perl 5.36. Install it from this directory, or
from the tarball `Games-TF2-DemoAdditions-<version>.tar.gz` of a release:

```
cpanm ./tools
tf2-demo-additions inputs match.dem
```

| Command | Plugin |
|---|---|
| `tf2-demo-additions inputs` | etf2l-demo-additions-inputs |
| `tf2-demo-additions networking` | etf2l-demo-additions-networking |
| `tf2-demo-additions client-cvars` | etf2l-demo-additions-client-cvars |
| `tf2-demo-additions hitscan` | etf2l-demo-additions-hitscan |
| `tf2-demo-additions server-info` | etf2l-demo-additions-server-info |

Each plugin's document in `docs/` shows its output. Every document has `demo` (map, server, length, tick interval) and
`unknown_records`, by table the records the command cannot read, such as those of a newer format version. Every record
has its `tick`, the demo tick as tf-demo-parser gives it for everything else in the demo, its `time` in seconds from
the demo's start and its `player` as the demo had them at that moment. `--player`, `--from` and `--to` print only part
of the records, `--compact` one line; [tools/README.md](tools/README.md) and `tf2-demo-additions --help` describe the
options, `perldoc Games::TF2::DemoAdditions` the reading code for other Perl programs.
