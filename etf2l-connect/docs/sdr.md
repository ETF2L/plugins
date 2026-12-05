# etf2l-connect: SDR features in detail

Everything on this page applies only to a server started with `-enablefakeip`. An **SDR client**
is a player whose address is in Steam's fake range `169.254.x.x`, that is, who came through Steam
Datagram Relay.

## Contents

- [Refusing SDR connections](#refusing-sdr-connections)
  - [Letting admins through](#letting-admins-through)
- [SDR lines after status](#sdr-lines-after-status)
- [Join lines in chat and console](#join-lines-in-chat-and-console)
- [Tags in the game log](#tags-in-the-game-log)

## Refusing SDR connections

Some matches must be played over direct connections, for example so that every player's ping is
the real one. With `sm_etf2l_connect_sdr_block 1`, SDR clients are refused with
`sm_etf2l_connect_sdr_block_message`. `{direct}` in the message becomes the server's direct address:

```
sm_etf2l_connect_sdr_block 1
sm_etf2l_connect_sdr_block_message "No SDR here. Connect directly: connect {direct}"
```

The client reads:

```
No SDR here. Connect directly: connect play.8bh.example.org
```

While `sm_etf2l_connect_direct_show` hides the direct address from the client (see
[Hiding the direct address](../README.md#hiding-the-direct-address)), or the address is unknown,
`{direct}` becomes "the server's address" in the server's language. A client refused at connect
has no admin rights yet, so it always gets that text while the address is hidden.

A client refused at connect reads at most 127 bytes of the message, the engine's limit; a client
kicked after the admin check (see below) reads at most 255. A longer message is cut, and the log
gets a warning. Keep the message short enough that the address survives.

Every refusal is logged with the client's name and address, here in the shared
`addons/sourcemod/logs/etf2l_<date>.log`:

```
L 12/04/2026 - 20:41:07: [etf2l-connect.smx] [INFO] [ETF2L|Connect] Refused SDR client kaiser (169.254.1.2)
```

### Letting admins through

`sm_etf2l_connect_sdr_block_immunity` holds admin flag letters. An admin with any of them may
still come through SDR; root counts as every flag.

| Immunity | When an SDR client is refused |
|---|---|
| empty (the default) | at connect, before the client loads the map |
| set, such as `"b"` | right after the admin check; everyone without one of the flags is kicked with the same message |

With immunity set, the plugin can only refuse a client after SourceMod's admin check, which runs
once the client has connected. So SDR clients load the map and are then kicked, unless they have
one of the flags.

- A value without any flag letter is logged when it is set and counts as empty.
- A client that was not judged at connect, because blocking was off or immunity was set, is
  checked at its admin check, against the blocking and immunity settings of that moment, even if
  they changed while it was loading. A client judged at connect is not checked again.
- Players already on the server stay when blocking is turned on, also through later map changes,
  at which the engine connects every client again.

Other plugins can let a client in or change the message through the forward
`ETF2LConnect_OnBlockSdrConnection` (see [api.md](api.md)).

## SDR lines after status

After the output of `status`, the plugin prints a summary and one line per SDR client, in the
style of status's own client table:

```
# SDR clients: 1 (direct play.8bh.example.org, fake address 169.254.236.50:41888, SourceTV 169.254.236.50:41889)
# userid name                uniqueid            connected  rtt  avg loss choke adr
#     15 "kaiser"            [U:1:12345]             03:12   21   18  4.4   0.0 169.254.1.2:47120
```

| Column | Meaning |
|---|---|
| `uniqueid` | the Steam ID, `STEAM_ID_PENDING` until Steam confirmed it |
| `connected` | time on the server, `mm:ss`, from an hour on `h:mm:ss` |
| `rtt` | the round trip now, in milliseconds |
| `avg` | its average |
| `loss`, `choke` | averages in percent, both directions added |
| `adr` | the client's relay address |

- The summary names the direct address when it is known and the reader may see it (see
  [Hiding the direct address](../README.md#hiding-the-direct-address)), then the fake address with SourceTV's,
  `fake address <address>` alone without a SourceTV fake port, `fake address pending` or
  `fake address unavailable (gamedata)`. In `sm_etf2l_connect info`, on a server started without
  `-enablefakeip`, it reads `server launched without -enablefakeip` there.
- Without SDR clients, only the summary is printed:
  `# SDR clients: none (direct play.8bh.example.org, fake address 169.254.236.50:41888, SourceTV 169.254.236.50:41889)`.
- On a server started without `-enablefakeip`, `status` gets no SDR lines.
- The lines come from inside the `status` command, so they reach RCON tools too.
- Clients see them without the `adr` column, as `status` hides client addresses from them.
- `sm_etf2l_connect_sdr_status` decides who sees them: 0 nobody, 1 the server console and RCON,
  2 clients too (the default).

## Join lines in chat and console

`sm_etf2l_connect_sdr_announce` decides how an SDR client's arrival is shown:

| Value | Chat | Console |
|---|---|---|
| `0` | the stock "kaiser has joined the game" | the stock "kaiser connected" |
| `1` | the stock line, plus for admins (`b`, override `sm_etf2l_connect_notice`): `[ETF2L\|Connect] kaiser is connecting via SDR.` | the stock line |
| `2` (default) | `[ETF2L\|Connect] kaiser has joined the game via SDR` for everyone, instead of the stock line | `kaiser connected via SDR`, instead of the stock line |

The plugin's own lines appear only once the connection is accepted. With `2`, a client refused at
connect gets no join line at all, not even the stock one. With `0` and `1`, the stock chat line of
a client refused at connect is still shown, as the engine sends it before the refusal; the
admins' line of `1` is not. A client kicked after the admin check already got its join lines.

## Tags in the game log

With `sm_etf2l_connect_sdr_log 1` (the default), the game log's lines for an SDR client get the
property `(sdr "1")`. That is the log format's own way to add data; log parsers skip properties
they do not know:

```
"kaiser<15><[U:1:12345]><>" connected, address "169.254.1.2:47120" (sdr "1")
"kaiser<15><[U:1:12345]><>" entered the game (sdr "1")
```

The plugin blocks the original line and logs the tagged one in its place. Other plugins' game log
hooks see the original line, without the tag, and not the tagged one.
