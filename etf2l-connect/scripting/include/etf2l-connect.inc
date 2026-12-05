/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Natives and forwards of the etf2l-connect plugin for other plugins. The
 * direct address is the server's own; an SDR server is one started with
 * -enablefakeip, whose fake address, which clients connect to through Steam
 * Datagram Relay, is allocated by Steam some time after the start. An SDR
 * client is a player whose address is in Steam's fake range 169.254.0.0/16.
 */

#if defined _etf2l_connect_included
#endinput
#endif
#define _etf2l_connect_included

/**
 * Called when Steam allocated the server's fake address, when the plugin
 * loads late on a server that already has one, and again whenever it changes.
 *
 * @param address           Fake address of the game port, "ip:port".
 * @param sourceTvAddress   Fake address of the SourceTV port, "ip:port", or
 *                          empty when the server got no SourceTV port.
 */
forward void ETF2LConnect_OnFakeAddressAllocated(const char[] address, const char[] sourceTvAddress);

/**
 * Called when an SDR client is about to be refused because sm_etf2l_connect_sdr_block
 * is on, at connect or, with sm_etf2l_connect_sdr_block_immunity set, after the
 * admin check. Not called for a client already on the server that the engine
 * connects again at a map change: blocking never refuses it.
 *
 * @param client     Client index; not in game yet when refused at connect.
 * @param message    The message the client is refused with, may be changed.
 * @param maxlength  Size of message.
 * @return           Plugin_Continue to refuse with the stock message,
 *                   Plugin_Changed to refuse with the changed message,
 *                   Plugin_Handled or Plugin_Stop to let the client in.
 */
forward Action ETF2LConnect_OnBlockSdrConnection(int client, char[] message, int maxlength);

/**
 * Called when an SDR client passed the admin check and was not refused, and
 * again after every map change, as the engine connects every client again
 * and SourceMod runs the admin check again, like OnClientPostAdminCheck. Not
 * called for the SDR clients already on the server when the plugin loads late.
 *
 * @param client     Client index.
 */
forward void ETF2LConnect_OnClientSdr(int client);

/**
 * Whether the server was started with -enablefakeip. Its fake address may
 * still be pending.
 */
native bool ETF2LConnect_IsServerSdr();

/**
 * The server's fake address.
 *
 * @param buffer     Receives "ip:port".
 * @param maxlength  Size of buffer.
 * @param sourceTv   The SourceTV port's address instead of the game port's.
 * @return           False while no fake address is allocated, or for sourceTv
 *                   when the server got no SourceTV port; buffer is empty.
 */
native bool ETF2LConnect_GetFakeAddress(char[] buffer, int maxlength, bool sourceTv = false);

/**
 * The server's direct address: sm_etf2l_connect_direct_address, which may be a
 * host name, else the ip cvar or Steam's public IP (SteamWorks) with hostport. The default
 * port 27015 is left out.
 *
 * @param buffer     Receives "host" or "host:port".
 * @param maxlength  Size of buffer.
 * @return           False when it is unknown; buffer is empty.
 */
native bool ETF2LConnect_GetDirectAddress(char[] buffer, int maxlength);

/**
 * Whether a client came through Steam Datagram Relay.
 *
 * @param client     Client index.
 * @error            Invalid client index or client not connected.
 */
native bool ETF2LConnect_IsClientSdr(int client);

/**
 * Offers a client to reconnect through SDR: shows the game's connect dialog
 * (accepted with F3, needs cl_showpluginmessages 1 on the client) and prints
 * the connect command to their chat and console.
 *
 * @param client     Client index.
 * @param time       Seconds the dialog stays, more than 0.
 * @return           False when no fake address is allocated.
 * @error            Invalid client index, client not in game, or a time
 *                   that is not positive.
 */
native bool ETF2LConnect_OfferSdrConnect(int client, float time = 30.0);

public SharedPlugin __pl_etf2l_connect = {
	name = "etf2l-connect",
	file = "etf2l-connect.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public void __pl_etf2l_connect_SetNTVOptional() {
	MarkNativeAsOptional("ETF2LConnect_IsServerSdr");
	MarkNativeAsOptional("ETF2LConnect_GetFakeAddress");
	MarkNativeAsOptional("ETF2LConnect_GetDirectAddress");
	MarkNativeAsOptional("ETF2LConnect_IsClientSdr");
	MarkNativeAsOptional("ETF2LConnect_OfferSdrConnect");
}
#endif
