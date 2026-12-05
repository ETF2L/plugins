# Games::TF2::DemoAdditions

Reads what the five etf2l-demo-additions plugins wrote into a SourceTV demo, and prints it as JSON with the command
`tf2-demo-additions`. It reads demos with [Games::TF2::Demo](https://metacpan.org/pod/Games::TF2::Demo).

## Installation

Perl 5.36 or newer. From this directory, or from the tarball of an etf2l-demo-additions release:

```
cpanm .
```

`cpanm` installs the dependencies from CPAN: Games::TF2::Demo 0.02 or newer, Object::Pad, Getopt::Pad,
JSON::MaybeXS, Readonly and Feature::Compat::Try.

## Usage

```
tf2-demo-additions inputs match.dem
tf2-demo-additions inputs --include-angles --compact match.dem
tf2-demo-additions networking --player 12 match.dem
tf2-demo-additions client-cvars --player STEAM_0:0:21 match.dem
tf2-demo-additions hitscan --player '[U:1:42]' --from 1:30 --to 2:00 match.dem
tf2-demo-additions server-info match.dem
```

One command per plugin: `inputs`, `networking`, `client-cvars`, `hitscan` and `server-info`. Each prints one JSON
document, pretty-printed with the keys sorted (`--compact` for one line):

- `demo`: the map, the server's name, the length in `ticks` and `seconds`, and the `tick_interval`.
- The plugin's records, each with its `tick` (the demo tick), its `time` in seconds from the demo's start and its
  `player` (`user`, `name`, `steamid`, `bot`), as the demo's `userinfo` table had them when the record was written.
  `name`, `steamid` and `bot` are null for a user id without an entry; a bot's `steamid` is `BOT`.
- `unknown_records`: by table, the records that could not be read, such as those of a newer format version.

The filters:

- `--player`: only the records of this player, repeatable. A user id, or a SteamID as `[U:1:42]`, `STEAM_0:0:21` or
  `76561197960265770`. A hit is kept for its shooter or its victim.
- `--from`, `--to`: only the records from or up to this point, inclusive. A demo tick (`4711`) or a time from the
  demo's start (`90s`, `90.5s`, `1m30s`, `1h2m`, `1:30`, `1:02:30`).
- `inputs --include-angles`: a demo recorded with `sm_etf2l_demoadd_inputs_angles 1` has a record of every user command
  with its angles. With the option all of them are printed; without it only those that changed something, without
  the angles.

`server-info` takes no filter. Each plugin's document in `../docs/` shows its output; `tf2-demo-additions --help` and
`perldoc tf2-demo-additions` describe the command.

## Library

```perl
use Games::TF2::DemoAdditions;

my $reader = Games::TF2::DemoAdditions->new(file => 'match.dem', players => ['[U:1:42]'], from => '1:30');
foreach my $hit ($reader->hitscan->hits->@*) {
	say $hit->tick, ' ', $hit->victim->name // '?', ' ', $hit->hitgroupName;
}
```

The reader reads the demo once; `inputs`, `networking`, `client_cvars`, `hitscan` and `server_info` decode the
records of one plugin each. See `perldoc Games::TF2::DemoAdditions`.

## Tests

```
perl Makefile.PL && make test
```

The unit tests decode records built in the tests. The end-to-end tests in `../t/` read real demos through this
distribution.
