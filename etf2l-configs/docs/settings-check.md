# etf2l-configs: the settings check

`sm_etf2l_configs check [config]` answers one question: does the server run with the values an
ETF2L config sets? It reads the config and every ETF2L config it executes, and compares the cvar
values they set, the **settings**, with the values the server has. Nothing is executed. Everyone
may run it. The panel's **Verify** runs the status and then this check of the last ETF2L config,
when one ran on the map.

## Contents

- [The answers](#the-answers)
- [How the files are read](#how-the-files-are-read)
- [How values are compared](#how-values-are-compared)
- [What is reported besides differences](#what-is-reported-besides-differences)
- [What is never read or shown](#what-is-never-read-or-shown)

## The answers

Release 1.0.30's `etf2l_6v6_5cp.cfg` executes `etf2l_6v6.cfg`, which executes `etf2l.cfg`; together
they set 107 names. On a server with tf2-comp-fixes and the other plugins whose cvars they set,
but without TFTrue, in the console:

```
] sm_etf2l_configs check etf2l_6v6_5cp
[ETF2L|Configs] etf2l_6v6_5cp.cfg: 2 of the 106 values it sets differ on the server:
[ETF2L|Configs]   mp_timelimit is "20", the config sets "30"
[ETF2L|Configs]   sv_alltalk is "1", the config sets "0"
[ETF2L|Configs] Cvars it sets that the server does not have, maybe of a missing plugin (1): tftrue_whitelist_id
```

Differences and unknown names are listed in the order the configs set them.

In chat the differences are not indented; with more than five, chat shows five and "... and 3
more, see your console.", and the console gets all of them.

When everything matches:

```
[ETF2L|Configs] etf2l_6v6_5cp.cfg: all 106 values it sets are those of the server.
```

The count is the number of cvars of this server that the configs set.

Without a config name, the last ETF2L config executed on the map is compared. When none ran:
"No ETF2L config ran on this map yet. Name the config to compare, such as etf2l_6v6_5cp."

Other answers:

| Answer | When |
|---|---|
| `The server has no config etf2l_6v6_bball.cfg.` | the game finds no such file |
| `"server" is no ETF2L config: only etf2l.cfg and the etf2l_* configs can be compared.` | the name is not an ETF2L config (see [below](#what-is-never-read-or-shown)) |

## How the files are read

The config is named with or without `.cfg`, in any case, as `load` takes it: `ETF2L_6v6_5cp` is
`etf2l_6v6_5cp.cfg`. It is read as the game finds it:
`tf/custom/` before `tf/cfg/`. The files are read as the console reads them:

- `//` comments, quotes, several commands on a line with `;`;
- `exec` of other configs, followed;
- `sm_cvar <name> <value>`, counted as a setting (`sm_cvar protect` is not).

A value set twice counts as set last. An `exec` of a config that is already being read further up
the chain (a loop) is not followed again. Configs executed more than 8 deep are not read, and the
answer says so. Commands such as `say` or `log` are not settings and are ignored.

## How values are compared

- Numbers are compared as numbers: `10.0` equals `10`.
- The number the config sets is first clamped to the cvar's bounds, as the game does.
- Other values must be the same text, in the same case.
- A cheat cvar the game refuses to set without `sv_cheats` (such as `tf_dropped_weapon_lifetime`)
  differs by design.

## What is reported besides differences

Each list names at most five, then `, ...`.

| Line | Meaning |
|---|---|
| `Cvars it sets that the server does not have, maybe of a missing plugin (N): ...` | names that are neither a cvar nor a command of this server, usually cvars of a plugin the server lacks, such as tf2-comp-fixes or TFTrue |
| `Configs it executes that the server does not have: ...` | an `exec` of an ETF2L config the game does not find |
| `Configs it executes that are not ETF2L's and not compared: ...` | an `exec` of a non-ETF2L config |
| `Configs executed more than 8 deep are not compared.` | the chain was cut |

## What is never read or shown

- Only `etf2l.cfg` and the `etf2l_*` configs are read, the one asked for and those it executes,
  so nobody reads the values of the server's other configs. The name must start with `etf2l` and
  hold only letters, digits, `_` and `.`, so no path leads elsewhere.
- `etf2l_custom.cfg`, the owner's, is never read, and not reported as skipped or missing.
- The values of protected cvars, and of every cvar whose name contains `password`, `passwd`,
  `key`, `token` or `secret` in any case, are never shown to anyone. Only the fact that they differ
  is: `sv_password differs (a protected or secret cvar, its values are not shown)`.
