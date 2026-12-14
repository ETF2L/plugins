# etf2l-connect: SDR internals

Read this when a TF2 update breaks etf2l-connect's gamedata: it lists what the plugin relies on in TF2's engine
(`bin/engine_srv.so`) and what was found out while building it. The gamedata
(`gamedata/etf2l-connect.games.txt`) looks the symbols up by name in the 32-bit and the 64-bit Linux build and finds
them through byte signatures on Windows (see [The fake address](#the-fake-address)); the observations below were made on the 32-bit build 11191711.

The TF2 engine sources of 2020 predate fake IP; the hl2sdk `tf2` branch has only its interface
(`IServer::IsUsingFakeIP()`, Steam's networking headers), not the engine code. Statements marked **(observed)** were
found on build 11191711 and cannot be checked against these sources; the others name the source that confirms them.

## Contents

- [The fake address](#the-fake-address)
- [The status command](#the-status-command)
- [Connect messages](#connect-messages)
- [Crash when sv_lan changes](#crash-when-sv_lan-changes)

## The fake address

**(observed)** With `-enablefakeip` the engine asks Steam for a fake IP after it logged on and prints
`FakeIP allocation succeeded: 169.254.236.50:41888, 41889`. It keeps the result in two globals, both exported as
symbols:

- `g_nFakeIP`: 4 bytes, the IP as a host-order integer, 0 until allocated.
- `g_arFakePorts`: 4 bytes, two 16-bit ports: the game port first, then SourceTV's.

The plugin reads both globals at every map start and, while the IP is 0, once a second.

Windows has no symbols for them. `CSteam3Server::OnFakeIPResult`, the Steam callback that prints the line above,
stores both, and the gamedata reads their addresses out of its stores (recipes in
`gamedata/etf2l-connect.games.recipes.toml`). On 32-bit Windows a store holds the global's address, which the
gamedata's `"read"` follows. On 64-bit Windows it holds a displacement from the end of the instruction, which
SourceMod cannot follow: the gamedata names the displacement under `<name>::displacement`, and the plugin follows it
with `Addresses_Get` of `etf2l-common/addresses.inc`.

**(observed)** `g_bUseFakeIP` (1 byte) says whether fake IP is on; the plugin does not read it, and decides by
`-enablefakeip` on the command line instead.

`IServer::GetPublicAddress()` returns the fake address when fake IP is on (the comment of `IsUsingFakeIP()` in the
hl2sdk's `public/iserver.h`). **(observed)** That is why status shows it as `udp/ip`.
**(observed)** A server with `sv_lan 1` given on its command line also gets a fake IP.

**(observed)** The status output of a server with a fake IP:

```
udp/ip  : 169.254.236.50:41888  (local: 0.0.0.0:27015)  (public IP from Steam: 203.0.113.7)
sourcetv:  169.254.236.50:41888, delay 10.0s  (local: 0.0.0.0:27020)
```

**(observed)** The `sourcetv` line shows the game port, not SourceTV's second fake port. `hostip` is empty and there is no
`net_public_adr` cvar, so among the engine's own outputs the public IP Steam sees appears only in this header. The
plugin asks the SteamWorks extension for it instead (`SteamWorks_GetPublicIP`).

## The status command

`status` is `static void status(const CCommand &)`, as the `CON_COMMAND` macro declares it (`public/tier1/convar.h`
of the hl2sdk), a local symbol `_ZL6statusRK8CCommand` that SourceMod's symbol lookup finds, with the standard cdecl
convention because its address is passed to the `ConCommand`. It prints through a function pointer: `ConMsg` for the
server and RCON, the client's console for a client, and for a client it prints no `adr` column
(`engine/host_cmd.cpp` of the 2020 sources). **(observed)** A post-detour runs while the RCON redirect and the client
printing are still in place.

In the 2020 sources, `status` from a client returns early when the same client ran it less than five seconds before.
The post-detour runs then too, so the SDR lines can come without the rest of the output; whether the current build
still has this limit was not checked.

**(observed)** SourceMod's command listener on `status` fires for clients too, with the client index, before the
callback.
## Connect messages

When a player connects, the engine fires `player_connect` (with `address`) and then `player_connect_client` (without
it), in `CGameClient::Connect`, before it asks the server plugins in `CGameClient::CheckConnect`, which is where
SourceMod's `OnClientConnect` runs (`engine/sv_client.cpp` of the 2020 sources). So `GetClientOfUserId` is still 0
for their `userid`. `index` is the player's slot, the client index minus one. The client shows
`player_connect_client` as `#game_player_joined_game`, "%s1 has joined the game", in chat
(`game/client/clientmode_shared.cpp` of the hl2sdk). Both come for a client that SourceMod then refuses in
`OnClientConnect` as well; `OnClientConnected` follows only for an accepted one.

When the player is put in the server, the game sends the TextMsg `#Game_connected` with destination 1
(`HUD_PRINTNOTIFY`, the console) and the name as first parameter: "%s1 connected". The game replaces every `%` of
the name with a space first (`game/server/tf/tf_client.cpp` of the hl2sdk). **(observed)** The engine already drops
every `%` from a name, at the connect and at every change, also through SourceMod's `SetClientName` (`"a%b"` becomes
`"ab"`), so in this build the parameter is the name `GetClientName` gives; the plugin applies the game's replacement
anyway. A TextMsg is the destination byte and five strings, the text and four parameters, all of which the client
reads (`UTIL_ClientPrintFilter` in `game/server/util.cpp` of the hl2sdk).

The game log line `"Name<userid><steamid><>" connected, address "ip:port"` comes with the connect,
`"Name<userid><steamid><>" entered the game` when the player is put in the server (`UTIL_LogPrintf` in
`game/server/EventLog.cpp` of the hl2sdk). Both pass through
`IVEngineServer::LogPrint`, which SourceMod's game log hooks see without the timestamp and with the trailing newline.
`LogToGame` from inside such a hook calls the original function (`Engine_LogPrintWrapper` in SourceMod's
`core/Logger.cpp`) and reaches no hook again. The game log hooks are one forward of type `ET_Hook`
(`core/logic/smn_filesystem.cpp`): `Plugin_Handled` blocks the line but does not stop the other hooks, so they still
see the original line; only `Plugin_Stop` does.

## Crash when sv_lan changes

**(observed)** A server started with `-enablefakeip` crashes (segmentation fault) on the next map change after `sv_lan` was switched
at run time, with or without SourceMod plugins: the engine requests a new fake IP while the Steam API is shut down
(`[S_API FAIL] Tried to access Steam interface SteamNetworkingUtils004 before SteamAPI_Init succeeded`). Give
`sv_lan` on the command line instead.
