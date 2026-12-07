/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The interface of the ETF2L plugin for other plugins (library "etf2l"):
 * subcommands of sm_etf2l and entries of the menu sm_etf2l shows without a
 * subcommand (ETF2L_RegisterCommand, ETF2L_AddMenuEntry).
 *
 * The plugin's registrations are gone when it is reloaded: register in
 * OnAllPluginsLoaded and again in OnLibraryAdded("etf2l").
 *
 * A plugin that should run without the ETF2L plugin includes this file
 * without REQUIRE_PLUGIN and registers only while LibraryExists("etf2l"):
 *
 *     #undef REQUIRE_PLUGIN
 *     #include <etf2l>
 *     #define REQUIRE_PLUGIN
 *
 * A subcommand reads its arguments with a getopt spec of its own when the
 * plugin includes <getopt> before this file: ETF2L_CreateCommandSpec names
 * the spec after the subcommand and ETF2L_ParseCommand parses the arguments
 * after it.
 *
 * The ETF2L API is etf2l-api's etf2l-api plugin; include <etf2l-api> to
 * ask it.
 *
 * The include also brings what every ETF2L plugin shows players, compiled
 * into each plugin, so that it works without the ETF2L plugin, which only
 * configures it while it runs: messages to chat and consoles with the
 * prefix, color roles and emotes (etf2l/chat.inc, etf2l/colors.inc,
 * etf2l/emotes.inc) and outside text escaped from them (etf2l/escape.inc),
 * logs (etf2l/log.inc) and panels whose key 0 is Back or Exit
 * (etf2l/panel.inc).
 *
 * The league the plugins present themselves as is the ETF2L plugin's
 * configs/etf2l/branding.cfg: ETF2L_GetShortName and ETF2L_GetLongName give
 * its names, "ETF2L" without the plugin or the file.
 */

#if defined _etf2l_included
#endinput
#endif
#define _etf2l_included

// ---------------------------------------------------------------- sm_etf2l

/**
 * Called when a client or the server console (client 0) runs a subcommand
 * of sm_etf2l. It runs inside the command, so ReplyToCommand answers where
 * the command was given. Read the arguments after the subcommand with
 * ETF2L_GetCmdArg and ETF2L_GetCmdArgString.
 *
 * @param client    Client index, 0 for the server console.
 * @param args      Number of arguments after the subcommand.
 */
typedef ETF2LCommandCallback = function void (int client, int args);

/**
 * Called when a client selected a menu entry.
 *
 * @param client    Client index.
 * @param id        The entry's id.
 */
typedef ETF2LMenuSelect = function void (int client, const char[] id);

/**
 * Called before a menu entry is shown to a client, to change its label for
 * that client, for example into their language. label holds the label the
 * entry was added with.
 *
 * @param client     Client index.
 * @param id         The entry's id.
 * @param label      The label to show; change it in place.
 * @param maxlength  Size of the label buffer.
 */
typedef ETF2LMenuDisplay = function void (int client, const char[] id, char[] label, int maxlength);

/**
 * Registers "sm_etf2l <name>". The subcommand is gone when the registering
 * plugin is unloaded or the ETF2L plugin is reloaded.
 *
 * Who may run it follows adminFlags and the admin override
 * "sm_etf2l_<name>"; the help of sm_etf2l only lists it to those. The
 * override restricts only the subcommand: a command "sm_etf2l_<name>" the
 * plugin has for the same thing follows it only when it checks it itself
 * with CheckCommandAccess(client, "sm_etf2l_<name>", adminFlags, true).
 * override_only must be true: otherwise SourceMod finds the plugin's own
 * console command of that name first, whose flags are 0, never reads the
 * override and lets everyone through.
 *
 * @param name         A lower case letter, then lower case letters, digits,
 *                     "_" and "-", at most 31 characters, not starting with
 *                     "menu_" (the overrides of menu entries).
 * @param callback     Called when the subcommand is run.
 * @param description  One line for the list of subcommands in the help of
 *                     sm_etf2l.
 * @param adminFlags   Admin flags (ADMFLAG_*) needed to run it, 0 for
 *                     everyone.
 * @error              Invalid name, no callback, or the name is registered
 *                     by another plugin.
 */
native void ETF2L_RegisterCommand(const char[] name, ETF2LCommandCallback callback, const char[] description = "",
                                  int adminFlags = 0);

/**
 * Removes a subcommand the calling plugin registered.
 *
 * @param name      The subcommand's name.
 * @return          True when it was registered by the calling plugin.
 */
native bool ETF2L_UnregisterCommand(const char[] name);

/**
 * Adds an entry to the menu "sm_etf2l" shows a client when it is run
 * without a subcommand. The entry is gone when the adding plugin is
 * unloaded or the ETF2L plugin is reloaded.
 *
 * Who sees it follows adminFlags and the admin override
 * "sm_etf2l_menu_<id>". Entries are sorted by order, then by id.
 *
 * @param id          A lower case letter, then lower case letters, digits,
 *                    "_" and "-", at most 31 characters.
 * @param label       The entry's text.
 * @param onSelect    Called when a client selected the entry. Show your own
 *                    menu from it; ETF2L_ShowMenu brings the client back.
 * @param order       Entries with a lower order come first.
 * @param adminFlags  Admin flags (ADMFLAG_*) needed to see it, 0 for
 *                    everyone.
 * @param onDisplay   Called per client before the entry is shown, to
 *                    change its label; INVALID_FUNCTION for none.
 * @error             Invalid id, no select callback, or the id was added by
 *                    another plugin.
 */
native void ETF2L_AddMenuEntry(const char[] id, const char[] label, ETF2LMenuSelect onSelect, int order = 0,
                               int adminFlags = 0, ETF2LMenuDisplay onDisplay = INVALID_FUNCTION);

/**
 * Removes a menu entry the calling plugin added.
 *
 * @param id        The entry's id.
 * @return          True when it was added by the calling plugin.
 */
native bool ETF2L_RemoveMenuEntry(const char[] id);

/**
 * Shows a client the menu of sm_etf2l, for the back button of a menu
 * opened from one of its entries. A client who came to that entry through
 * SourceMod's admin menu gets the menu with a back button to the admin
 * menu.
 *
 * @param client    Client index.
 * @return          False when the menu has no entry for this client or
 *                  cannot be displayed to them (a fake client, or while
 *                  SourceMod is displaying another menu to them, as from a
 *                  menu's cancel callback for an interrupted menu); nothing
 *                  is shown then.
 * @error           Invalid client index or client not in game.
 */
native bool ETF2L_ShowMenu(int client);

/**
 * An argument of the running subcommand: 1 is the first argument after the
 * subcommand. Only valid inside an ETF2LCommandCallback.
 *
 * @param index      Argument number, starting at 1.
 * @param buffer     Buffer for the argument.
 * @param maxlength  Size of the buffer.
 * @return           Length of the argument.
 */
stock int ETF2L_GetCmdArg(int index, char[] buffer, int maxlength) {
	return GetCmdArg(index + 1, buffer, maxlength);
}

/**
 * Everything after the running subcommand as one string, as it was typed:
 * the command line after its first whitespace-separated word. Only valid
 * inside an ETF2LCommandCallback.
 *
 * @param buffer     Buffer for the arguments.
 * @param maxlength  Size of the buffer.
 * @return           Length of the string.
 */
stock int ETF2L_GetCmdArgString(char[] buffer, int maxlength) {
	int size = maxlength + 64;
	char[] all = new char[size];
	GetCmdArgString(all, size);
	char subcommand[64];
	int rest = BreakString(all, subcommand, sizeof(subcommand));
	if (rest == -1) {
		buffer[0] = '\0';
		return 0;
	}
	return strcopy(buffer, maxlength, all[rest]);
}

#if defined _getopt_included

/**
 * Creates the getopt spec of a subcommand, named "sm_etf2l <name>" so that
 * its help and errors show the command line as it is typed. Declare its
 * options, args and commands as for any spec and parse with
 * ETF2L_ParseCommand inside the subcommand's callback.
 *
 * @param name       The subcommand's name.
 * @return           A spec owned by the calling plugin.
 */
stock GetoptSpec ETF2L_CreateCommandSpec(const char[] name) {
	char command[64];
	FormatEx(command, sizeof(command), "sm_etf2l %s", name);
	return new GetoptSpec(command);
}

/**
 * Parses the arguments after the running subcommand with its spec, as
 * Getopt_ParseCommand does for a command of its own. Only valid inside an
 * ETF2LCommandCallback.
 *
 * @param spec       The subcommand's spec.
 * @param client     The client that runs the subcommand, 0 for the server.
 * @return           The values, a handle to delete; or null when the command
 *                   line was wrong or asked for --help or --version, in which
 *                   case the client has been told and the subcommand is done.
 * @error            A mistake in the spec, or a callback that failed.
 */
stock GetoptResult ETF2L_ParseCommand(GetoptSpec spec, int client) {
	char line[GETOPT_LINE_LENGTH];
	ETF2L_GetCmdArgString(line, sizeof(line));

	GetoptResult result = spec.Parse(line, client);
	if (result.Outcome == Getopt_Parsed) {
		return result;
	}

	Getopt_Reply(result, client);
	delete result;
	return null;
}

#endif

// ------------------------------------------------- messages, logs, panels

// The levels of etf2l/log.inc, lowest first.
enum ETF2LLogLevel {
	ETF2LLog_Debug = 0,
	ETF2LLog_Info,
	ETF2LLog_Warning,
	ETF2LLog_Error
};

// The navigation keys of etf2l/panel.inc.
enum ETF2LPanelLabel {
	ETF2LPanelLabel_Back = 0,
	ETF2LPanelLabel_Exit,
	ETF2LPanelLabel_Previous,
	ETF2LPanelLabel_Next
};

// The longest short or long name of the league, with the terminator.
#define ETF2L_LEAGUE_NAME_LENGTH 64
// The league's short and long name without the ETF2L plugin or its
// branding.cfg.
#define ETF2L_DEFAULT_NAME "ETF2L"

/**
 * The prefix of the messages, unexpanded: with its color roles and {tag}.
 * It is the prefix of configs/etf2l/branding.cfg, else
 * "{etf2l}[<short name>{tag}]{default}". Messages read it through
 * etf2l/chat.inc.
 *
 * @param prefix     Buffer for the prefix.
 * @param maxlength  Size of the buffer.
 */
native void ETF2L_GetPrefix(char[] prefix, int maxlength);

/**
 * The league's short name, such as "ETF2L", as the ETF2L plugin has it.
 * ETF2L_GetShortName also works without the plugin.
 *
 * @param name       Buffer for the name.
 * @param maxlength  Size of the buffer.
 */
native void ETF2L_ReadShortName(char[] name, int maxlength);

/**
 * The league's long name, such as "ETF2L", as the ETF2L plugin has it.
 * ETF2L_GetLongName also works without the plugin.
 *
 * @param name       Buffer for the name.
 * @param maxlength  Size of the buffer.
 */
native void ETF2L_ReadLongName(char[] name, int maxlength);

/**
 * The color of a role as the ETF2L plugin has it: from
 * configs/etf2l/colors.cfg, else the built-in one. Messages read it through
 * ETF2L_GetRoleColor of etf2l/colors.inc.
 *
 * @param role       The role's name, such as "highlight".
 * @param color      Buffer for the color as "RRGGBB".
 * @param maxlength  Size of the buffer.
 * @return           False when there is no role of that name.
 */
native bool ETF2L_LookupRoleColor(const char[] role, char[] color, int maxlength);

/**
 * The lowest level that is logged, the cvar sm_etf2l_log_level.
 */
native ETF2LLogLevel ETF2L_GetLogLevel();

/**
 * The text of a panel's navigation key in a client's language.
 *
 * @param client     Client index, 0 for the server's language.
 * @param label      Which key.
 * @param text       Buffer for the text.
 * @param maxlength  Size of the buffer.
 * @error            Invalid client index, client not connected, or invalid
 *                   label.
 */
native void ETF2L_GetPanelLabel(int client, ETF2LPanelLabel label, char[] text, int maxlength);

/**
 * Whether the calling plugin is being told right now that the client
 * selected one of its entries of the ETF2L menu: true only inside its
 * ETF2LMenuSelect callback. A first panel shown then gets Back to the menu.
 *
 * @param client     Client index.
 */
native bool ETF2L_CameFromMenu(int client);

/**
 * Whether a native of the ETF2L plugin can be called now: the plugin runs.
 */
stock bool ETF2L_IsPluginNativeAvailable(const char[] name) {
	return GetFeatureStatus(FeatureType_Native, name) == FeatureStatus_Available;
}

/**
 * The league's short name: that of configs/etf2l/branding.cfg while the
 * ETF2L plugin runs, else ETF2L_DEFAULT_NAME.
 */
stock void ETF2L_GetShortName(char[] name, int maxlength) {
	if (!ETF2L_IsPluginNativeAvailable("ETF2L_ReadShortName")) {
		strcopy(name, maxlength, ETF2L_DEFAULT_NAME);
		return;
	}
	ETF2L_ReadShortName(name, maxlength);
}

/**
 * The league's long name: that of configs/etf2l/branding.cfg while the
 * ETF2L plugin runs, else ETF2L_DEFAULT_NAME.
 */
stock void ETF2L_GetLongName(char[] name, int maxlength) {
	if (!ETF2L_IsPluginNativeAvailable("ETF2L_ReadLongName")) {
		strcopy(name, maxlength, ETF2L_DEFAULT_NAME);
		return;
	}
	ETF2L_ReadLongName(name, maxlength);
}

#include <etf2l/colors>
#include <etf2l/emotes>
#include <etf2l/chat>
#include <etf2l/log>
#include <etf2l/panel>
#include <etf2l/asker>

public SharedPlugin __pl_etf2l = {
	name = "etf2l",
	file = "etf2l.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public void __pl_etf2l_SetNTVOptional() {
	MarkNativeAsOptional("ETF2L_RegisterCommand");
	MarkNativeAsOptional("ETF2L_UnregisterCommand");
	MarkNativeAsOptional("ETF2L_AddMenuEntry");
	MarkNativeAsOptional("ETF2L_RemoveMenuEntry");
	MarkNativeAsOptional("ETF2L_ShowMenu");
	MarkNativeAsOptional("ETF2L_GetPrefix");
	MarkNativeAsOptional("ETF2L_ReadShortName");
	MarkNativeAsOptional("ETF2L_ReadLongName");
	MarkNativeAsOptional("ETF2L_LookupRoleColor");
	MarkNativeAsOptional("ETF2L_GetLogLevel");
	MarkNativeAsOptional("ETF2L_GetPanelLabel");
	MarkNativeAsOptional("ETF2L_CameFromMenu");
}
#endif
