/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * A plugin for the sm-runner tests of the etf2l plugin that requires it, as
 * a plugin outside ETF2L may: it includes <etf2l> with REQUIRE_PLUGIN, so
 * SourceMod stops it while the etf2l plugin is unloaded and runs it again
 * when that plugin is back. It registers the subcommand "required" whenever
 * the etf2l plugin is there. test.sh copies it to plugins/disabled/, so that
 * only the tests that load it have it.
 */
// no critic (RequireOptionalEtf2lPlugin) - tests the required dependency the include also declares
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - a test plugin that prints what the tests read back

#include <sourcemod>
#include <etf2l>

#pragma semicolon 1
#pragma newdecls required

public Plugin myinfo = {
	name = "ETF2L test, required plugin",
	author = "ETF2L Contributors, davenonymous",
	description = "A plugin requiring the ETF2L plugin in the sm-runner tests",
	version = "1.0.0",
	url = ""
};

public void OnAllPluginsLoaded() {
	if (LibraryExists("etf2l")) {
		RegisterWithEtf2l();
	}
}

public void OnLibraryAdded(const char[] name) {
	if (StrEqual(name, "etf2l")) {
		RegisterWithEtf2l();
	}
}

static void RegisterWithEtf2l() {
	ETF2L_RegisterCommand("required", Subcommand_Required, "From the plugin that requires etf2l");
}

static void Subcommand_Required(int client, int args) {
	ReplyToCommand(client, "etf2l-test-required: required ran");
}
