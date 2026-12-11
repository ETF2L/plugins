# etf2l-configs: seeding a server before it starts

`seed-configs.sh` writes what the plugin's first sync would write into a server folder before the
server starts: the ETF2L configs, the plugin's state file and the git extension's clone of the
repository. It needs only bash and git. It is meant for servers that start fresh every time, such as
Docker containers and CI test servers:

- The game finds the configs at once. Without them, `tf/custom/etf2l/` does not exist at the first
  start, and the server must be restarted once before the game finds the configs (see
  [Installation](../README.md#installation)).
- Autoload and `load` work on the first map, not only after the first sync.
- The plugin's first sync finds everything current: it fetches instead of cloning, writes nothing
  and tells nobody.

## Contents

- [Getting it](#getting-it)
- [Usage](#usage)
- [What it writes](#what-it-writes)
- [Settings](#settings)
- [Refusal and failures](#refusal-and-failures)
- [Examples](#examples)

## Getting it

Every [release](https://github.com/ETF2L/plugins/releases) has `seed-configs.sh` next to the plugin
archive. Run it with `bash`; the downloaded file is not executable.

## Usage

```
bash seed-configs.sh [options] TF_DIR
```

`TF_DIR` is the server's game folder, `tf/`, with SourceMod in `addons/sourcemod/`. The plugin does
not need to be installed yet.

| Option | Does |
|---|---|
| `--url URL` | the repository, as `sm_etf2l_configs_url` (`https://` only) |
| `--branch` | the tip of the default branch, as `sm_etf2l_configs_release_only 0` |
| `--release` | the newest release tag, as `sm_etf2l_configs_release_only 1` |
| `--maps`, `--no-maps` | with or without the map configs, as `sm_etf2l_configs_maps` |
| `-h`, `--help` | the help |

A seed of release 1.0.30:

```
$ bash seed-configs.sh /srv/tf2/tf
Cloning https://github.com/ETF2L/gameserver-configs...
Seeded 1.0.30 (4ee83a45c70e7b5b89b229a5eb37248450acf459): 31 files in custom/etf2l/cfg/, addons/sourcemod/data/etf2l-configs.cfg and the clone /srv/tf2/tf/addons/sourcemod/data/git/github.com/ETF2L/gameserver-configs.git
```

## What it writes

| Path below `TF_DIR` | Holds |
|---|---|
| `custom/etf2l/cfg/` | the managed files of the target revision, by the plugin's rules (see [syncing](syncing.md#words-used-on-this-page)) |
| `addons/sourcemod/data/etf2l-configs.cfg` | the state file, naming the target revision as deployed, as after a first deployment |
| `addons/sourcemod/data/git/<host>/<path>.git` | the clone, as the git extension makes it: bare, with every branch and tag and the extension's fetch refspecs |

- The target revision is the plugin's: the newest release tag (dotted numbers, such as `1.0.30`,
  compared number by number), or the tip of the default branch.
- The clone follows the `root` of the git extension's `configs/git.cfg`, relative to `TF_DIR` or
  absolute. Other settings of that file do not apply: git uses the system's certificates.
- A file the plugin never writes (a backslash in its name, or a name of 96 bytes or more) is not
  written either, and named.
- Everything is made in a work folder in `TF_DIR` and moved into place at the end.

## Settings

The settings are read from `TF_DIR`'s `cfg/sourcemod/etf2l-configs.cfg`, the plugin's config, when
it exists: `sm_etf2l_configs_url`, `sm_etf2l_configs_release_only` and `sm_etf2l_configs_maps`. The
options override them. Without either, the plugin's defaults apply: ETF2L's repository, the newest
release, no map configs.

Seed with the settings the server will run with. A server whose settings differ from the seed's
fixes that at its first sync: it deploys its own target, or writes or deletes the map configs.

## Refusal and failures

| Exit code | When | Changes |
|---|---|---|
| 0 | seeded | everything of [What it writes](#what-it-writes) |
| 1 | git failed, the repository has no release tag, or no managed file | nothing |
| 2 | a wrong command line, no game folder, or no git | nothing |
| 3 | refused: `TF_DIR` holds files in `custom/etf2l/cfg/`, the state file or the clone already | nothing |

A server that ran the plugin before has all three; the plugin keeps them current itself. To seed a
folder again, delete all three first.

## Examples

**A Dockerfile** that seeds the image, so that every container starts with the configs:

```dockerfile
ARG ETF2L_VERSION=0.10.0
ADD https://github.com/ETF2L/plugins/releases/download/v${ETF2L_VERSION}/seed-configs.sh /tmp/seed-configs.sh
RUN bash /tmp/seed-configs.sh /home/tf2/server/tf && rm /tmp/seed-configs.sh
```

**A CI step** before the test server starts:

```yaml
- name: Seed the ETF2L configs
  run: bash seed-configs.sh tf
```
