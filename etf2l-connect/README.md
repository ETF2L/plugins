# etf2l-connect

The `etf2l-connect` plugin tells players how to connect to the server and its SourceTV: directly,
and on a server that uses Steam Datagram Relay (SDR), through the relay. On SDR servers it also
shows who is connected through the relay, and can refuse relay connections.

## Contents

- [Why it exists](#why-it-exists)
- [What SDR is](#what-sdr-is)
- [Examples](#examples)
- [Requirements](#requirements)
- [Installation](#installation)
- [The direct address](#the-direct-address)
- [SDR features](#sdr-features)
- [Commands](#commands)
  - [!connect and !sdr](#connect-and-sdr)
  - [!sdr_me](#sdr_me)
  - [!stv](#stv)
  - [sm_etf2l_connect info](#sm_etf2l_connect-info)
- [Hiding the direct address](#hiding-the-direct-address)
- [The Connect menu](#the-connect-menu)
- [Console variables](#console-variables)
- [Admin overrides](#admin-overrides)
- [More documentation](#more-documentation)

## Why it exists

Before a match, someone always asks for the connect string: for a teammate, for the opponents'
ringer, for the caster's SourceTV. The server owner has to know the address, the port, the
password and, on an SDR server, a fake address that changes at every restart.

With this plugin, any player types `!connect` and gets the ready-made command, with the password,
to paste into Discord. `!stv` does the same for SourceTV.

## What SDR is

Steam Datagram Relay routes game traffic through Valve's relay network. A server started with
`-enablefakeip` gets a **fake address** in the range `169.254.x.x`, allocated by Steam a few
seconds after the start. Players who connect to that address reach the server through the relay,
without learning its real IP address. That protects the server from attacks on its IP, and the
relay sometimes gives players a better route.

The same server also stays reachable on its **direct address**. This plugin calls a player who
came through the relay an **SDR client**.

The plugin looks for `-enablefakeip` on the server's command line. Nothing SDR-specific happens on
a server started without it: the plugin then only gives the direct commands.

## Examples

**A player asks for the connect info.** The server has
`sm_etf2l_connect_direct_address "play.8bh.example.org"` and `sv_password "scrim"`. A player types
`!connect` and reads:

```
[ETF2L|Connect] Direct: connect play.8bh.example.org; password "scrim"
[ETF2L|Connect] Through SDR: connect 169.254.236.50:41888; password "scrim"
[ETF2L|Connect] VAC: secured
[ETF2L|Connect] The commands are in your console to copy.
```

Their console has the commands bare, without prefix or colors, so they can be copied; the VAC
line keeps its prefix. Below them are steam links that open the game and connect in one click:

```
Direct: connect play.8bh.example.org; password "scrim"
Through SDR: connect 169.254.236.50:41888; password "scrim"
[ETF2L|Connect] VAC: secured
steam://connect/play.8bh.example.org/scrim
steam://connect/169.254.236.50:41888/scrim
```

**A caster needs SourceTV.** `!stv` gives:

```
[ETF2L|Connect] SourceTV through SDR: connect 169.254.236.50:41889; password "tvpass"
[ETF2L|Connect] SourceTV direct: connect play.8bh.example.org:27020; password "tvpass"
[ETF2L|Connect] The commands are in your console to copy.
```

**An official match where SDR is not allowed.** Turn on blocking, and let admins through:

```
sm_etf2l_connect_sdr_block 1
sm_etf2l_connect_sdr_block_immunity "b"
```

A player connecting through the relay is refused with:

```
This server does not accept connections through Steam Datagram Relay. Connect directly to play.8bh.example.org
```

**An admin wants to see who uses the relay.** `status` in the server console or through RCON
shows the SDR clients at its end:

```
# SDR clients: 1 (direct play.8bh.example.org, fake address 169.254.236.50:41888, SourceTV 169.254.236.50:41889)
# userid name                uniqueid            connected  rtt  avg loss choke adr
#     15 "kaiser"            [U:1:12345]             03:12   21   18  4.4   0.0 169.254.1.2:47120
```

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| Linux server | for SDR | The gamedata finds the engine's fake address and its `status` command by symbol in the Linux binary; elsewhere only the direct commands work. |
| DHooks (ships with SourceMod) | yes | Adds the SDR lines to `status`. |
| [SteamWorks](https://github.com/alliedmodders/SM-SteamWorks) 1.2.167 or later | yes | Steam's public IP, the logon and the VAC state. |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command line of `sm_etf2l_connect`. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l connect`, the menu entry "Connect", and the shared prefix, colors and log level. Without it, messages start with `[Connect]` instead of `[ETF2L\|Connect]`. |

When a gamedata symbol does not resolve after a game update, the plugin logs an error and goes on
without what needs it: without the fake address, or without the SDR lines in `status`. Without the
fake address, `!connect`, `!stv` and `!sdr_me` on a server started with `-enablefakeip` say "The
server's SDR address cannot be read."; `!connect` and `!stv` still give the direct commands.
`sm_etf2l_connect info` shows which part is missing. A missing gamedata file stops the plugin from
loading.

## Installation

1. Install the SteamWorks and getopt extensions.
2. Copy the plugin's files into `addons/sourcemod/`:
   - `plugins/etf2l-connect.smx` of the [release archive](../README.md#quick-start) to `plugins/`
   - `gamedata/etf2l-connect.games.txt` to `gamedata/`
   - `translations/etf2l-connect.phrases.txt` to `translations/`; it has English
3. For SDR, add `-enablefakeip` to the server's command line.
4. Start the server. The plugin writes `cfg/sourcemod/etf2l-connect.cfg` on first start.

Steam allocates the fake address a moment after the start. Until then `!connect` says "Steam has
not allocated the server's SDR address yet, try again in a moment." The plugin checks once a
second until the address is there, and again at every map start. A new address is logged, kept in
`sm_etf2l_connect_sdr_address` and passed to other plugins (see [docs/api.md](docs/api.md)).

**Do not change `sv_lan` at runtime** on a server started with `-enablefakeip`: the engine crashes
on the next map change. Put `sv_lan` on the command line instead.

## The direct address

The address players connect to directly, in this order:

1. `sm_etf2l_connect_direct_address`, when set. It may be a host name, so players read
   `play.example.org` instead of an IP. A port `:27015` in it is left out.
2. The `ip` cvar, when it is a routable address (not unset, `0.0.0.0`, `localhost`, loopback,
   private, carrier-grade NAT or link-local).
3. The public IP that Steam reports through SteamWorks, while the server is logged on to Steam.

The second and third are combined with `hostport`, and the default port 27015 is left out. When
none of the three gives an address, the direct address is unknown.

SourceTV's direct address is the same host with the port `tv_port` in place of the game port,
always written out, even when it is the default 27020.

The direct address is used by `!connect`, `!stv`, the SDR lines of `status`, the message of
refused SDR clients and the native `ETF2LConnect_GetDirectAddress`. All but the native can keep it
from players, see [Hiding the direct address](#hiding-the-direct-address).

## SDR features

On a server started with `-enablefakeip`, the plugin also handles the players who come through
the relay. Each feature is explained in [docs/sdr.md](docs/sdr.md):

- [Refusing SDR connections](docs/sdr.md#refusing-sdr-connections): `sm_etf2l_connect_sdr_block`
  refuses SDR clients, `sm_etf2l_connect_sdr_block_immunity` lets admins through.
- [SDR lines after status](docs/sdr.md#sdr-lines-after-status): `status` ends with the SDR clients
  and their round trip, loss and choke (`sm_etf2l_connect_sdr_status`).
- [Join lines in chat and console](docs/sdr.md#join-lines-in-chat-and-console): the join lines
  say "via SDR", or admins get a line of their own (`sm_etf2l_connect_sdr_announce`).
- [Tags in the game log](docs/sdr.md#tags-in-the-game-log): the game log marks SDR clients with
  `(sdr "1")` (`sm_etf2l_connect_sdr_log`).
- [!sdr_me](#sdr_me): a player connected directly can ask to reconnect through SDR.

## Commands

| Command | Who | Does |
|---|---|---|
| `sm_connect` (`!connect`) | everyone | The direct connect command and, on an SDR server, the one through SDR; VAC state; steam links in the console. |
| `sm_sdr` (`!sdr`) | everyone | The same as `!connect`. |
| `sm_sdr_me` (`!sdr_me`) | players in game, while `sm_etf2l_connect_sdr_offer` is 1 | Offers to reconnect through SDR. |
| `sm_stv` (`!stv`) | everyone, while `sm_etf2l_connect_stv` is 1 | The SourceTV connect commands, through SDR and direct. |
| `sm_etf2l_connect` (`!etf2l_connect`) | everyone | In game: the Connect menu. From the server console or RCON: the same output as `sm_etf2l_connect info`. |
| `sm_etf2l_connect info` | admins (override `sm_etf2l_connect_admin`, `b`), the server console and RCON | Steam, VAC, addresses, blocking and the SDR clients, in the console. |
| `sm_etf2l_connect address` | everyone | What `!connect` does. |
| `sm_etf2l_connect sdr` | as `!sdr_me` | What `!sdr_me` does. |
| `sm_etf2l_connect stv` | as `!stv` | What `!stv` does. |
| `sm_etf2l connect ...` | as above | The same, while the etf2l plugin runs. |

`sm_etf2l_connect --help` prints the help, also in the server console; it lists `info`,
`address`, `sdr` and `stv` in that order. A wrong command line is answered with an error and the
help. Typed in chat, the help goes to the console and `See console for output.` to chat; a wrong
command line prints the error and `See console for output.` to chat, and the error and the help to
the console.

Where a command cannot run, its caller reads why, in chat when it was typed in chat, else in the
console:

| Situation | Message |
|---|---|
| `!sdr_me` from the server console | This command is for players in game. |
| `!sdr_me` with `sm_etf2l_connect_sdr_offer 0` | Reconnecting through SDR is disabled on this server. |
| `!stv` with `sm_etf2l_connect_stv 0` | The SourceTV connect commands are disabled on this server. |
| `!stv` with `tv_enable 0` | SourceTV is not running on this server. (in chat and console) |
| `sm_etf2l_connect info` without access | You have no access to the connect info. |

### !connect and !sdr

The lines, in this order: the direct command, the command through SDR, the VAC state, then in
chat "The commands are in your console to copy." The console gets the commands bare, followed by
a steam link for each address (see the [examples](#examples)).

- The direct command and its steam link are left out for players while
  `sm_etf2l_connect_direct_show` hides the direct address (see
  [Hiding the direct address](#hiding-the-direct-address)).
- The password is `sv_password`, included unless `sm_etf2l_connect_password` is 0.
- The default port 27015 is never shown. Even if `sm_etf2l_connect_direct_address` is
  `play.example.org:27015`, players read `connect play.example.org`.
- Steam links have the password percent-encoded: `steam://connect/<address>/<password>`.
- The VAC line reads "VAC: secured", "VAC: not secured", or "VAC: unknown, the server is not
  logged on to Steam".
- While Steam has not allocated the fake address yet, the direct command is followed by "Steam
  has not allocated the server's SDR address yet, try again in a moment."
- When neither address is known, the player reads "The server's address is unknown.", or the
  pending line above while the fake address is pending.
- A password with a double quote is never included, because a console command cannot carry it;
  the log gets a warning.
- The plugin never cuts a command. One longer than 157 characters, the most one chat line holds
  (with a fake address, a password of about 116 characters), is replaced by a notice, and the log
  gets a warning:

  ```
  [ETF2L|Connect] Direct: the password is too long for a connect command, ask an admin for it
  ```

  A steam link longer than 510 characters is replaced in the console by "The password is too long
  for a steam link." With a password longer than 254 characters, every command and steam link
  that would carry it is replaced by these notices, and the `!sdr_me` dialog leaves the password
  out. This holds per password cvar: a long `tv_password` affects only `!stv`.

### !sdr_me

A server cannot make a client connect elsewhere. `!sdr_me` shows the game's connect dialog, which
the player accepts with **F3**, and puts the connect command into chat and console:

```
[ETF2L|Connect] Press F3 to reconnect through SDR, or type in your console: connect 169.254.236.50:41888; password "scrim"
```

The console gets the command bare, to copy.

- The dialog stays for `sm_etf2l_connect_sdr_offer_time` seconds (30). It carries `sv_password`
  unless `sm_etf2l_connect_password` is 0, the password holds a double quote, or it is longer than
  254 characters. The 157-character limit of the chat command does not apply to it.
- The client shows it only with `cl_showpluginmessages 1`. A player with 0 reads "Your game hides
  the connect dialog: set cl_showpluginmessages 1 in your console, or use the command there."
- With `sm_etf2l_connect_sdr_offer 0`: "Reconnecting through SDR is disabled on this server."
- A player already on SDR is told "You are already connected through SDR."
- On a server without SDR: "SDR is not enabled on this server."
- While the fake address is pending, or cannot be read, it says so, as `!connect` does.
- From the server console: "This command is for players in game."

### !stv

- `!stv` gives the SDR command on an SDR server, and the direct command whenever the direct
  address is known.
- The direct command is the direct address's host with the port `tv_port`, always written out,
  even when it is the default 27020. It is left out for players while
  `sm_etf2l_connect_direct_show` hides the direct address.
- The password is `tv_password`, under the same rules as `sv_password` for `!connect`.
- There are no steam links for SourceTV.
- While the fake address is pending, or cannot be read, it says so, as `!connect` does, and gives
  the direct command.
- When neither address is known: "The server's SourceTV address is unknown."
- While SourceTV is off (`tv_enable 0`): "SourceTV is not running on this server."
- With `sm_etf2l_connect_stv 0`: "The SourceTV connect commands are disabled on this server."

### sm_etf2l_connect info

For the server console, RCON, and admins with access to the override `sm_etf2l_connect_admin`
(the generic flag `b` by default; a configured override replaces that flag). The output goes to
the console; typed in chat, chat reads "See your console for the output.":

```
[ETF2L|Connect] Steam: logged on
[ETF2L|Connect] VAC: secured
[ETF2L|Connect] Steam's public IP: 203.0.113.7
[ETF2L|Connect] SDR server: yes, launched with -enablefakeip
[ETF2L|Connect] Fake address: 169.254.236.50:41888, SourceTV 169.254.236.50:41889
[ETF2L|Connect] Direct address: play.8bh.example.org
[ETF2L|Connect] Direct address public: yes
[ETF2L|Connect] Blocking SDR connections: no
[ETF2L|Connect] SDR lines: available
# SDR clients: 1 (direct play.8bh.example.org, fake address 169.254.236.50:41888, SourceTV 169.254.236.50:41889)
# userid name                uniqueid            connected  rtt  avg loss choke adr
#     15 "kaiser"            [U:1:12345]             03:12   21   18  4.4   0.0 169.254.1.2:47120
```

The last lines are the [SDR lines of status](docs/sdr.md#sdr-lines-after-status), with the
clients' addresses also for an admin in game. The summary line is always printed, also on a server
started without `-enablefakeip`:

```
# SDR clients: none (direct play.8bh.example.org, server launched without -enablefakeip)
```

Without a SourceTV fake port it reads `fake address 169.254.236.50:41888` alone. Other values of
the lines:

| Line | Other values |
|---|---|
| Steam | `not logged on` |
| VAC | `not secured`, `unknown, the server is not logged on to Steam` |
| Steam's public IP | `unknown` |
| SDR server | `no, launched without -enablefakeip` |
| Fake address | `<address>, SourceTV none`, `pending`, `unavailable (gamedata)`, `none` (no SDR server) |
| Direct address | `unknown` |
| Direct address public | `no`, `only without SDR (now: yes)`, `only without SDR (now: no)` |
| Blocking SDR connections | `yes` |
| SDR lines | `unavailable, the gamedata did not resolve` |

## Hiding the direct address

The direct address is the server's real IP, or a host name that leads to it. An SDR server whose
owner does not want its IP known keeps it from players with `sm_etf2l_connect_direct_show`:

| Value | Players read the direct address |
|---|---|
| `0` | never |
| `1` | always (default) |
| `2` | only on a server launched without `-enablefakeip` |

While it is hidden, players get only the commands through SDR: `!connect` leaves out the direct
command and its steam link, `!stv` the SourceTV direct command. Where no other command is left,
they read "The server's address is unknown." or "The server's SourceTV address is unknown.".
The summary line of the [SDR lines of status](docs/sdr.md#sdr-lines-after-status) leaves out
`direct <address>`, and `{direct}` in `sm_etf2l_connect_sdr_block_message` becomes "the server's
address". The server console, RCON and admins with access to `sm_etf2l_connect_admin` read the
direct address whatever the value; a client refused at connect has no admin rights yet.

On a server launched without `-enablefakeip`, `0` leaves players without any connect command. The
log gets a warning once per plugin load, the first time this holds after the configs ran or when
the cvar changes:

```
sm_etf2l_connect_direct_show is 0 on a server launched without -enablefakeip: players get no connect command from !connect and !stv
```

The native `ETF2LConnect_GetDirectAddress` always gives the direct address to other plugins.

## The Connect menu

`sm_etf2l_connect` without arguments in game, and the entry "Connect" of the ETF2L menu, open the
Connect menu. It lists only the actions the player may use right now; the others are left out,
not greyed out. An admin on an SDR server, connected directly, sees:

```
Connect
1. Connect commands
2. Reconnect through SDR
3. SourceTV connect commands
4. Info (console)

0. Back
```

| Item | Shown when |
|---|---|
| Connect commands | always |
| Reconnect through SDR | on an SDR server, for a player connected directly, while `sm_etf2l_connect_sdr_offer` is 1 |
| SourceTV connect commands | while `sm_etf2l_connect_stv` is 1 and `tv_enable` is 1 |
| Info (console) | for admins with access to `sm_etf2l_connect_admin` |

Each item answers in chat and console as its command typed in chat does. An item whose
conditions changed since the menu was shown says why it cannot run, as its command does. After
each item the menu opens again, except after Reconnect through SDR, where the game's connect
dialog takes over. Opened from the ETF2L menu, **0** is Back to it, otherwise Exit.

## Console variables

In `cfg/sourcemod/etf2l-connect.cfg`, written on first start, except `sm_etf2l_connect_sdr_address`
and `sm_etf2l_connect_version`. No cvar is locked; a change applies from the next time the plugin
uses the cvar, except `sm_etf2l_connect_sdr_address`, which the plugin sets and puts back
immediately.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_connect_sdr_address` | empty | The fake address of the game port, set by the plugin once Steam allocated it; not written to the config file. A value set by hand or by a config is put back. |
| `sm_etf2l_connect_direct_address` | empty | The direct address: an IP or host name, with an optional port. Empty to find it (see [The direct address](#the-direct-address)). |
| `sm_etf2l_connect_direct_show` | `1` | Who reads the direct address in `!connect`, `!stv`, the status summary and the refusal message: 0 only admins and the server console, 1 everyone, 2 everyone on a server launched without `-enablefakeip`, else only admins and the server console (see [Hiding the direct address](#hiding-the-direct-address)). |
| `sm_etf2l_connect_password` | `1` | Include `sv_password` in the commands, links and dialog of `!connect` and `!sdr_me`, and `tv_password` in the commands of `!stv` (0 or 1). |
| `sm_etf2l_connect_sdr_block` | `0` | Refuse connections through SDR (0 or 1). |
| `sm_etf2l_connect_sdr_block_immunity` | empty | Admin flag letters, any of which lets an admin connect through SDR while blocked; root counts as every flag. Empty refuses everyone at connect. A value without any flag letter counts as empty, with a warning in the log. |
| `sm_etf2l_connect_sdr_block_message` | `This server does not accept connections through Steam Datagram Relay. Connect directly to {direct}` | What a refused client reads; `{direct}` becomes the direct address, or "the server's address" (in the server's language) when unknown or hidden by `sm_etf2l_connect_direct_show`. A client refused at connect reads at most 127 bytes, one kicked after the admin check 255: a longer message is cut, with a warning in the log. |
| `sm_etf2l_connect_sdr_status` | `2` | SDR lines after `status`: 0 none, 1 server console and RCON only, 2 also clients (without client addresses). |
| `sm_etf2l_connect_sdr_announce` | `2` | SDR clients on connect: 0 the stock lines only, 1 also a chat line for admins, 2 join lines that say "via SDR" for everyone, in place of the stock ones. |
| `sm_etf2l_connect_sdr_log` | `1` | Tag the game log's `connected` and `entered the game` lines of SDR clients with `(sdr "1")` (0 or 1). |
| `sm_etf2l_connect_sdr_offer` | `1` | Allow `!sdr_me` and the menu's Reconnect through SDR (0 or 1). |
| `sm_etf2l_connect_sdr_offer_time` | `30` | Seconds the connect dialog of `!sdr_me` stays (5 to 300). |
| `sm_etf2l_connect_stv` | `1` | Allow `!stv` and the menu's SourceTV connect commands (0 or 1). |
| `sm_etf2l_connect_version` | the version | The plugin's version, set by the plugin when it loads; not written to the config file. |

## Admin overrides

| Override | Default | Controls |
|---|---|---|
| `sm_etf2l_connect_admin` | `b` | `sm_etf2l_connect info` and the menu's Info item. |
| `sm_etf2l_connect_notice` | `b` | Who gets the "is connecting via SDR" chat line with `sm_etf2l_connect_sdr_announce 1`. |

The commands themselves (`sm_connect`, `sm_stv`, ...) are console commands open to everyone;
SourceMod's command overrides do not restrict them. Turn features off with their cvars
(`sm_etf2l_connect_sdr_offer`, `sm_etf2l_connect_stv`) instead.

The etf2l plugin adds two overrides of its own, open to everyone by default, which restrict only
its own ways in: `sm_etf2l_connect` for the subcommand `sm_etf2l connect` (and whether the help of
`sm_etf2l` lists it), and `sm_etf2l_menu_connect` for the entry "Connect" of the ETF2L menu. The
first has the name of this plugin's command `sm_etf2l_connect` but does not restrict it. See
[Access control with admin overrides](../etf2l/README.md#access-control-with-admin-overrides).

## More documentation

- [SDR features in detail](docs/sdr.md): refusing SDR clients, the `status` lines, the join lines
  and the game log.
- [API for other plugins](docs/api.md): natives and forwards for the addresses and the SDR
  clients.
- [SDR internals](docs/sdr-internals.md): what the plugin relies on in the engine, for when a TF2
  update breaks the gamedata.
