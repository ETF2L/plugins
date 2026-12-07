/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L: the container of our ETF2L plugins. Other plugins register
 * subcommands of sm_etf2l and entries of the menu that sm_etf2l shows without
 * a subcommand; SourceMod's admin menu gets an item that opens that menu. The
 * command line of sm_etf2l is read with the getopt extension; each
 * subcommand reads its own arguments. It also configures the messages, logs
 * and panels the include gives every ETF2L plugin (style.inc), and presents
 * them as the league of configs/etf2l/branding.cfg, with that league's names,
 * prefix and commands next to sm_etf2l (branding.inc).
 */

#include <sourcemod>
#include <getopt>

// Before the plugin's own includes, so that they are held to them too.
#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

#include <etf2l>
#include <etf2l-common/strings>
#include "etf2l/commands.inc"
#include "etf2l/menu.inc"
#include "etf2l/adminmenu.inc"
#include "etf2l/style.inc"
#include "etf2l/branding.inc"

public Plugin myinfo = {
	name = "ETF2L",
	author = "ETF2L Contributors, davenonymous",
	description = "sm_etf2l with the subcommands and menu entries of other plugins",
	version = PLUGIN_VERSION,
	url = ""
};

// SourceMod starts plugins one after another once all of them are loaded,
// and a plugin started before this one may already call its natives: what
// they read is set up here, before they exist.
public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int errorLength) {
	LoadTranslations("etf2l.phrases");
	Branding_Load();
	Style_Init();
	Commands_Init();
	Menu_Init();

	Commands_CreateNatives();
	Menu_CreateNatives();
	Style_CreateNatives();
	Branding_CreateNatives();
	RegPluginLibrary("etf2l");
	return APLRes_Success;
}

public void OnPluginStart() {
	CreateConVar("sm_etf2l_version", PLUGIN_VERSION, "ETF2L version",
	             FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	AdminMenu_Init();

	Branding_RegisterCommands(Command_Etf2l);
}

public void OnMapStart() {
	Style_LoadColors();
}

public void OnClientDisconnect(int client) {
	Menu_ForgetClient(client);
}

public void OnLibraryRemoved(const char[] name) {
	AdminMenu_OnLibraryRemoved(name);
}

public void OnAdminMenuReady(Handle topmenu) {
	AdminMenu_OnReady(TopMenu.FromHandle(topmenu));
}

// Without arguments a client gets the menu; anything else, and the server
// console or a client for whom the menu has no entry, goes to the
// subcommands (Commands_Dispatch).
Action Command_Etf2l(int client, int args) {
	if (args == 0 && client != 0 && Menu_Show(client, false)) {
		return Plugin_Handled;
	}
	Commands_Dispatch(client, args);
	return Plugin_Handled;
}
