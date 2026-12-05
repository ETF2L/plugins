# etf2l-connect: API for other plugins

`scripting/include/etf2l-connect.inc` (library `etf2l-connect`) gives other plugins the server's
addresses and its SDR clients. Like most plugin includes, it makes etf2l-connect a required plugin
unless you include it with `REQUIRE_PLUGIN` undefined, as below.

## Contents

- [Depend on the plugin optionally](#depend-on-the-plugin-optionally)
- [Examples](#examples)
  - [Put the connect string into a web page or a bot message](#put-the-connect-string-into-a-web-page-or-a-bot-message)
  - [React when Steam allocated the fake address](#react-when-steam-allocated-the-fake-address)
  - [Let a whitelisted player through SDR blocking](#let-a-whitelisted-player-through-sdr-blocking)
  - [Offer SDR to players with a bad route](#offer-sdr-to-players-with-a-bad-route)
  - [Mark SDR clients in a scoreboard plugin](#mark-sdr-clients-in-a-scoreboard-plugin)
- [Reference](#reference)
  - [Natives](#natives)
  - [Forwards](#forwards)

## Depend on the plugin optionally

```sourcepawn
#undef REQUIRE_PLUGIN
#include <etf2l-connect>
#define REQUIRE_PLUGIN

bool IsConnectRunning()
{
	return LibraryExists("etf2l-connect");
}
```

## Examples

### Put the connect string into a web page or a bot message

```sourcepawn
void BuildConnectString(char[] buffer, int maxlength)
{
	char address[64];
	if (ETF2LConnect_IsServerSdr() && ETF2LConnect_GetFakeAddress(address, sizeof(address)))
	{
		FormatEx(buffer, maxlength, "connect %s", address);
	}
	else if (ETF2LConnect_GetDirectAddress(address, sizeof(address)))
	{
		FormatEx(buffer, maxlength, "connect %s", address);
	}
	else
	{
		strcopy(buffer, maxlength, "address unknown");
	}
}
```

### React when Steam allocated the fake address

```sourcepawn
public void ETF2LConnect_OnFakeAddressAllocated(const char[] address, const char[] sourceTvAddress)
{
	LogMessage("SDR address: %s, SourceTV: %s", address, sourceTvAddress[0] != '\0' ? sourceTvAddress : "none");
}
```

The forward also fires when the plugin loads late on a server that already has a fake address,
and again whenever the address changes. The plugin reads the address from the engine at every map
start and, until Steam allocated one, once a second; a change is therefore seen at the next map
start at the latest.

### Let a whitelisted player through SDR blocking

```sourcepawn
public Action ETF2LConnect_OnBlockSdrConnection(int client, char[] message, int maxlength)
{
	char id[24];
	if (GetClientAuthId(client, AuthId_SteamID64, id, sizeof(id), false) && IsOnMyWhitelist(id))
	{
		return Plugin_Handled; // let them in
	}
	strcopy(message, maxlength, "SDR is blocked for this match. Ask an admin for the direct address.");
	return Plugin_Changed; // refuse with this message
}
```

The forward fires only while `sm_etf2l_connect_sdr_block` is 1, for an SDR client that would be
refused: at connect when `sm_etf2l_connect_sdr_block_immunity` is empty, otherwise after the admin
check, and then not for admins with an immunity flag. At connect the client is not in game yet, so
use only functions that work for a connecting client. It does not fire for players already on the
server, whom the engine connects again at every map change: blocking never refuses them.

`message` holds `sm_etf2l_connect_sdr_block_message` with `{direct}` already replaced; it has room
for 511 bytes. A client refused at connect reads at most 127 bytes of it, one kicked after the
admin check 255; a longer message is cut, with a warning in the log.

### Offer SDR to players with a bad route

```sourcepawn
void OfferSdrIfLossy(int client)
{
	if (!ETF2LConnect_IsClientSdr(client) && GetClientAvgLoss(client, NetFlow_Both) > 0.05)
	{
		ETF2LConnect_OfferSdrConnect(client, 20.0); // dialog for 20 seconds, F3 to accept
	}
}
```

### Mark SDR clients in a scoreboard plugin

```sourcepawn
public void ETF2LConnect_OnClientSdr(int client)
{
	g_IsSdr[client] = true;
}
```

`ETF2LConnect_OnClientSdr` is called when an SDR client passed the admin check and was not
refused, and again after every map change, like `OnClientPostAdminCheck`, since the engine connects
every client again. It is not called for SDR clients already on the server when the plugin loads
late; use `ETF2LConnect_IsClientSdr` for those.

## Reference

### Natives

| Native | Returns |
|---|---|
| `bool ETF2LConnect_IsServerSdr()` | true when the server was started with `-enablefakeip`; the fake address may still be pending |
| `bool ETF2LConnect_GetFakeAddress(char[] buffer, int maxlength, bool sourceTv = false)` | the fake address as `ip:port`, of the game port or of SourceTV; false while none is allocated, or for SourceTV when the server got no SourceTV port |
| `bool ETF2LConnect_GetDirectAddress(char[] buffer, int maxlength)` | the direct address as `host` or `host:port`, without the default port 27015 (see [the direct address](../README.md#the-direct-address)); false when unknown |
| `bool ETF2LConnect_IsClientSdr(int client)` | true when the client came through the relay, false for bots; error for an invalid or unconnected client |
| `bool ETF2LConnect_OfferSdrConnect(int client, float time = 30.0)` | shows the connect dialog for `time` seconds and prints the command, as `!sdr_me` does, including the note to a player with `cl_showpluginmessages 0`, but without its checks (`sm_etf2l_connect_sdr_offer`, already on SDR); false and nothing shown when the server has no fake address (not an SDR server, pending, or unreadable); error for a client not in game or a time that is not positive |

### Forwards

| Forward | Called when |
|---|---|
| `void ETF2LConnect_OnFakeAddressAllocated(const char[] address, const char[] sourceTvAddress)` | Steam allocated the fake address, the plugin loaded late on a server that has one, or the address changed. `sourceTvAddress` is empty without a SourceTV port. |
| `Action ETF2LConnect_OnBlockSdrConnection(int client, char[] message, int maxlength)` | an SDR client that is not on the server yet is about to be refused. `Plugin_Continue` refuses with the stock message, `Plugin_Changed` with the changed message, `Plugin_Handled` or `Plugin_Stop` lets the client in. |
| `void ETF2LConnect_OnClientSdr(int client)` | an SDR client passed the admin check and was not refused, and again after every map change |
