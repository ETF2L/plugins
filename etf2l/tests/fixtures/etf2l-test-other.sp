/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * A second plugin for the sm-runner tests of the etf2l plugin, for what
 * takes two plugins: it registers the subcommand "other" and the menu entry
 * "Other" (order 20) the way every ETF2L plugin does, so they end with it
 * and come back when the etf2l plugin is loaded again. Its server commands
 * try what only an owner may do with registrations of the test plugin:
 *
 *   other_take command|menu     registers the test plugin's "hello" or
 *                               "alpha", which must fail with a native error
 *   other_remove command|menu   removes them, which must answer false
 *   other_say                   sends its message to every player
 *
 * It prints one "etf2l-test-other: ..." line per event for the tests.
 */
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - a test plugin that prints what the tests read back

#include <sourcemod>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

#pragma semicolon 1
#pragma newdecls required

public Plugin myinfo = {
	name = "ETF2L test, other plugin",
	author = "ETF2L Contributors, davenonymous",
	description = "A second plugin registering with the ETF2L plugin in the sm-runner tests",
	version = "1.0.0",
	url = ""
};

public void OnPluginStart() {
	ETF2L_SetTag("Other");
	RegServerCmd("other_take", Command_Take, "Tries to register what the test plugin registered");
	RegServerCmd("other_remove", Command_Remove, "Tries to remove what the test plugin registered");
	RegServerCmd("other_say", Command_Say, "Sends every player a message");
	RegServerCmd("other_fail", Command_Fail, "Fails the plugin, which keeps its registrations");
}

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
	ETF2L_RegisterCommand("other", Subcommand_Other, "From the other plugin");
	ETF2L_AddMenuEntry("other", "Other", Menu_OnSelect, 20);
}

static void Subcommand_Other(int client, int args) {
	ReplyToCommand(client, "etf2l-test-other: other ran");
}

static void Menu_OnSelect(int client, const char[] id) {
	PrintToServer("etf2l-test-other: selected %s came-from-menu=%d", id, ETF2L_CameFromMenu(client));
}

static Action Command_Take(int args) {
	char what[16];
	GetCmdArg(1, what, sizeof(what));
	if (StrEqual(what, "menu")) {
		ETF2L_AddMenuEntry("alpha", "Stolen", Menu_OnSelect);
	} else {
		ETF2L_RegisterCommand("hello", Subcommand_Other);
	}
	PrintToServer("etf2l-test-other: took it");
	return Plugin_Handled;
}

static Action Command_Remove(int args) {
	char what[16];
	GetCmdArg(1, what, sizeof(what));
	bool removed = StrEqual(what, "menu") ? ETF2L_RemoveMenuEntry("alpha") : ETF2L_UnregisterCommand("hello");
	PrintToServer("etf2l-test-other: removed=%d", removed);
	return Plugin_Handled;
}

static Action Command_Fail(int args) {
	SetFailState("failed on purpose");
	return Plugin_Handled;
}

static Action Command_Say(int args) {
	ETF2L_PrintToChatAll("other says :star:");
	return Plugin_Handled;
}
