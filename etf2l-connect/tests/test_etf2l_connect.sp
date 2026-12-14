/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-connect plugin with the real etf2l plugin;
 * Steam's logon, VAC state and public IP come from smrunner's SteamWorks
 * stand-in, the engine from fake-engine.inc, which reads the engine's state
 * from the test's name ("WithoutSdr", "Pending", "WithoutGamedata", ...).
 *
 * Only what the real engine and game do is not tested: the fake address
 * Steam allocates in the engine's globals, the detour of the engine's status,
 * the order of the connect events, the game's #Game_connected line and its
 * names, the game log's lines and the refusal the client sees.
 */

#include <sourcemod>
#include <SteamWorks>
#include <smrunner>
#include <smrunner-steamworks>
#undef REQUIRE_PLUGIN
#include <etf2l-connect>
#define REQUIRE_PLUGIN

#pragma semicolon 1
#pragma newdecls required

#define PLUGIN_FILE "etf2l-connect"
#define PREFIX "[ETF2L|Connect] "
#define DIRECT "play.8bh.example.org"
// A name with codes and emotes, which every message shows as text.
#define CODES_NAME "{admin}x:smile:"
#define FAKE_ADDRESS "169.254.236.50:41888"
#define SOURCETV_FAKE_ADDRESS "169.254.236.50:41889"
#define FAKE_IP ((169 << 24) | (254 << 16) | (236 << 8) | 50)
#define FAKE_PORT 41888
#define SOURCETV_FAKE_PORT 41889
#define SDR_CLIENT_ADDRESS "169.254.1.2"
#define SDR_IP SDR_CLIENT_ADDRESS ... ":27005"
#define DIRECT_IP "203.0.113.20:27005"
#define FAKE_IP_GLOBAL view_as<Address>(0x1000)
#define FAKE_PORTS_GLOBAL view_as<Address>(0x2000)
// Where 64-bit Windows code holds the globals' displacements.
#define FAKE_IP_DISPLACEMENT view_as<Address>(0x3000)
#define FAKE_PORTS_DISPLACEMENT view_as<Address>(0x4000)
#define FAKE_EVENT 0x7E57
#define TEXT_LENGTH 1024
// Frames enough for a reloaded plugin to execute its config and get
// OnConfigsExecuted.
#define LATE_LOAD_FRAMES 10
#define UNAVAILABLE "The server's SDR address cannot be read."
#define PENDING "Steam has not allocated the server's SDR address yet, try again in a moment."
#define COMMAND_TOO_LONG "the password is too long for a connect command, ask an admin for it"
#define LAUNCH_WITH_FAKE_IP "./srcds_linux -game tf -enablefakeip +map cp_badlands"
#define LAUNCH_WITHOUT_FAKE_IP "./srcds_linux -game tf +map cp_badlands"

#include "test_etf2l_connect/fake-engine.inc"
#include "test_etf2l_connect/forwards.inc"

// --------------------------------------------------------------- setup

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	CreateEngineNatives();
	return APLRes_Success;
}

public void OnPluginStart() {
	CreateEngineCommands();
}

// The engine and the plugin's config with a direct address shown to
// everyone, before the plugin starts.
public void OnTestBoot(const char[] test) {
	BootFakeEngine(test);
	CreateDirectory("cfg/sourcemod", 0o755);
	File file = OpenFile("cfg/sourcemod/etf2l-connect.cfg", "w");
	file.WriteLine("sm_etf2l_connect_direct_address \"" ... DIRECT ... "\"");
	file.WriteLine("sm_etf2l_connect_direct_show 1");
	delete file;
}

#include "test_etf2l_connect/helpers.inc"
#include "test_etf2l_connect/connect.inc"
#include "test_etf2l_connect/fakeaddress.inc"
#include "test_etf2l_connect/stv.inc"
#include "test_etf2l_connect/offer.inc"
#include "test_etf2l_connect/commands.inc"
#include "test_etf2l_connect/menu.inc"
#include "test_etf2l_connect/blocking.inc"
#include "test_etf2l_connect/natives.inc"
#include "test_etf2l_connect/status.inc"
#include "test_etf2l_connect/announce.inc"
#include "test_etf2l_connect/visibility.inc"
