/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Connect: tells players how to connect to the server and its
 * SourceTV. !connect (also !sdr) gives the direct connect command and, on a
 * server started with -enablefakeip, the one through Steam Datagram Relay,
 * with steam links and whether the server is VAC secured; !stv the SourceTV
 * connect commands. On an SDR server it reads the fake address Steam
 * allocated from the engine itself, offers players the reconnect through SDR
 * with !sdr_me, refuses SDR clients on request, adds the SDR clients after the
 * status command's output and marks them in the join line in chat and in the
 * game log. sm_etf2l_connect_direct_show keeps the direct address out of
 * !connect, !stv, the status summary and the refusal message for players
 * who are not admins. Steam's public IP, logon and VAC state come from the
 * SteamWorks extension. Other plugins get natives and forwards through
 * include/etf2l-connect.inc. sm_etf2l_connect is read with the getopt
 * extension; when the etf2l plugin of etf2l runs, which this plugin does
 * not need, the same is its subcommand "connect" and its menu has an entry
 * for the Connect menu.
 */

#include <sourcemod>
#include <dhooks>
#include <getopt>
#include <SteamWorks>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

public Plugin myinfo = {
	name = "ETF2L Connect",
	author = "ETF2L Contributors, davenonymous",
	description =
		"Tells players how to connect, directly and through Steam Datagram Relay, and reports SDR connections",
	version = PLUGIN_VERSION,
	url = ""
};

#define ADDRESS_LENGTH 128
#define STEAMID_LENGTH 32
#define PASSWORD_LENGTH 256
#define ETF2L_LIBRARY "etf2l"
#define MENU_ENTRY_ID "connect"
#define MENU_ENTRY_ORDER 60

ConVar g_CvarAddress;
ConVar g_CvarDirectAddress;
ConVar g_CvarPassword;
ConVar g_CvarDirectShow;
ConVar g_CvarBlock;
ConVar g_CvarBlockImmunity;
ConVar g_CvarBlockMessage;
ConVar g_CvarStatus;
ConVar g_CvarAnnounce;
ConVar g_CvarLog;
ConVar g_CvarOffer;
ConVar g_CvarOfferTime;
ConVar g_CvarStv;

#include <etf2l-connect/api>
#include <etf2l-connect/clients>
#include <etf2l-connect/address>
#include <etf2l-connect/block>
#include <etf2l-connect/output>
#include <etf2l-connect/status>
#include <etf2l-connect/announce>
#include <etf2l-connect/actions>
#include <etf2l-connect/visibility>
#include <etf2l-connect/tell>
#include <etf2l-connect/offer>
#include <etf2l-connect/commands>
#include <etf2l-connect/menu>

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int err_max) {
	Api_Init();
	return APLRes_Success;
}

public void OnPluginStart() {
	CreateConVar("sm_etf2l_connect_version", PLUGIN_VERSION, "ETF2L Connect version",
	             FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	g_CvarAddress = CreateConVar("sm_etf2l_connect_sdr_address", "",
	                             "The server's fake SDR address, set by the plugin once Steam allocated it; read only, a value set by hand is put back",
	                             FCVAR_DONTRECORD);
	g_CvarDirectAddress = CreateConVar("sm_etf2l_connect_direct_address", "",
	                                   "The server's direct address for !connect, !stv, status and the block message, an IP or host name with an optional port; empty to take the ip cvar or Steam's public IP with hostport");
	g_CvarPassword = CreateConVar("sm_etf2l_connect_password", "1",
	                              "Include sv_password in the connect commands and steam links of !connect and !sdr_me, and tv_password in those of !stv",
	                              _, true, 0.0, true, 1.0);
	g_CvarDirectShow = CreateConVar("sm_etf2l_connect_direct_show", "1",
	                                "Show the direct address in !connect, !stv, the status summary and the SDR refusal message to players without access to sm_etf2l_connect_admin: 0 never, 1 always, 2 only on a server launched without -enablefakeip",
	                                _, true, 0.0, true, 2.0);
	g_CvarBlock = CreateConVar("sm_etf2l_connect_sdr_block", "0", "Refuse connections through SDR", _, true, 0.0, true,
	                           1.0);
	g_CvarBlockImmunity = CreateConVar("sm_etf2l_connect_sdr_block_immunity", "",
	                                   "Admin flag letters, any of which lets an admin connect through SDR while blocked; empty refuses everyone at connect");
	g_CvarBlockMessage = CreateConVar("sm_etf2l_connect_sdr_block_message",
	                                  "This server does not accept connections through Steam Datagram Relay. Connect directly to {direct}",
	                                  "Message a refused SDR client sees; {direct} becomes the server's direct address");
	g_CvarStatus = CreateConVar("sm_etf2l_connect_sdr_status", "2",
	                            "SDR lines after the status output: 0 none, 1 server console and RCON only, 2 also clients (without client addresses)",
	                            _, true, 0.0, true, 2.0);
	g_CvarAnnounce = CreateConVar("sm_etf2l_connect_sdr_announce", "2",
	                              "SDR clients in chat on connect: 0 not at all, 1 a line for admins, 2 the join line says via SDR for everyone",
	                              _, true, 0.0, true, 2.0);
	g_CvarLog = CreateConVar("sm_etf2l_connect_sdr_log", "1",
	                         "Append (sdr \"1\") to the game log's connected and entered lines of SDR clients", _, true,
	                         0.0, true, 1.0);
	g_CvarOffer = CreateConVar("sm_etf2l_connect_sdr_offer", "1",
	                           "Allow !sdr_me, which offers a player to reconnect through SDR", _, true, 0.0, true,
	                           1.0);
	g_CvarOfferTime = CreateConVar("sm_etf2l_connect_sdr_offer_time", "30",
	                               "Seconds the connect dialog of !sdr_me stays", _,
	                               true, 5.0, true, 300.0);
	g_CvarStv = CreateConVar("sm_etf2l_connect_stv", "1",
	                         "Allow !stv, which shows the SourceTV connect commands through SDR and direct", _, true,
	                         0.0, true, 1.0);
	AutoExecConfig(true, "etf2l-connect");
	LoadTranslations("etf2l-connect.phrases");
	ETF2L_SetTag("Connect");

	Clients_Init();
	Address_Init();
	Block_Init();
	Visibility_Init();
	Status_Init();
	Announce_Init();
	Commands_Init();
}

// The subcommand "connect" of sm_etf2l and the entry of the ETF2L menu. The
// etf2l plugin forgets its registrations when it is reloaded, and this
// plugin runs without it. SourceMod calls this for every library already
// loaded when this plugin starts as well, so it covers loads in either order.
public void OnLibraryAdded(const char[] name) {
	if (StrEqual(name, ETF2L_LIBRARY)) {
		RegisterWithEtf2l();
	}
}

static void RegisterWithEtf2l() {
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Commands_OnConnectSubcommand, COMMAND_DESCRIPTION);
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "Connect", Menu_OnSelect, MENU_ENTRY_ORDER, 0, Menu_OnDisplay);
}

static void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu Entry", client);
}

static void Menu_OnSelect(int client, const char[] id) {
	Menu_ShowConnect(client);
}

public void OnConfigsExecuted() {
	Address_OnConfigsExecuted();
	Visibility_OnConfigsExecuted();
}

public void OnMapEnd() {
	Address_OnMapEnd();
}

public bool OnClientConnect(int client, char[] rejectmsg, int maxlength) {
	return Block_AllowsConnect(client, rejectmsg, maxlength);
}

// Only for connects every plugin accepted; a refused client never
// disconnects in SourceMod's eyes.
public void OnClientConnected(int client) {
	Clients_OnConnected(client);
	Announce_OnClientConnected(client);
}

public void OnClientPostAdminCheck(int client) {
	if (!Clients_IsSdr(client) || !Block_AllowsAfterAdminCheck(client)) {
		return;
	}
	Api_FireClientSdr(client);
}

public void OnClientDisconnect(int client) {
	Clients_OnDisconnect(client);
}
