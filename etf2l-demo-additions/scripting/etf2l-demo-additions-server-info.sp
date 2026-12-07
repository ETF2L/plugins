/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * etf2l-demo-additions-server-info: writes what the server is and runs into
 * the SourceTV demo being recorded, through the demoadddata extension of
 * tf2-demo-add-data.
 *
 * Table "server-info/server", stateful, every record a text under a key: the
 * map, tick rate and versions, the cvars listed in
 * configs/etf2l-demo-additions-server-info.txt, the loaded plugins and the
 * running extensions. With the smcrypto extension every plugin and
 * extension carries the SHA-256 of its file. Everything
 * is written when it changes, also while nothing is recorded, and the
 * extension starts every demo with the last record of each key; an empty
 * record removes a key. docs/server-info.md documents the keys.
 */

#include <sourcemod>
#include <demo-add-data>
#include <demo-add-stocks>

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

#undef REQUIRE_EXTENSIONS
#include <smcrypto>
#define REQUIRE_EXTENSIONS

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif

public Plugin myinfo = {
	name = "ETF2L Demo Additions Server Info",
	author = "ETF2L Contributors, davenonymous",
	description = "Writes the server's map, cvars, plugins and extensions into SourceTV demos",
	version = ETF2L_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

#define CRYPTO_LIBRARY "smcrypto"

#include <etf2l-demo-additions-server-info/records>

public void OnPluginStart() {
	Records_Init();
}

public void OnAllPluginsLoaded() {
	Records_WriteChanges();
}

// Jobs of an extension that is gone end without callbacks: their records
// are written without a hash.
public void OnLibraryRemoved(const char[] name) {
	if (StrEqual(name, CRYPTO_LIBRARY)) {
		Records_WritePendingWithoutHash();
	}
}

public void OnMapStart() {
	Records_OnMapStart();
}

// The map's configs ran: cvars of plugins loaded since and changed values.
public void OnConfigsExecuted() {
	Records_OnConfigsExecuted();
}

public void OnDemoRecordingStarted() {
	Records_OnRecordingStarted();
}
