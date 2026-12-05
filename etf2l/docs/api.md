# etf2l: subcommands and menu entries

This page shows how a plugin adds a subcommand to `sm_etf2l` and an entry to the ETF2L menu. The
include is `scripting/include/etf2l.inc`, the library name is `etf2l`. Every native and stock has a
doc comment in the include.

The same include also brings [messages and logs](messages.md) and [panels](panels.md). Those work
without the `etf2l` plugin; the natives on this page need it.

## Contents

- [Depend on the plugin optionally](#depend-on-the-plugin-optionally)
- [Register at the right time](#register-at-the-right-time)
- [Subcommands](#subcommands)
- [Subcommands that read their arguments with getopt](#subcommands-that-read-their-arguments-with-getopt)
- [Menu entries](#menu-entries)
- [A complete example](#a-complete-example)
- [Reference](#reference)

## Depend on the plugin optionally

A plugin of this repository must run without the `etf2l` plugin (the pawncritic policy
`ETF2L::RequireOptionalEtf2lPlugin` enforces it). Include the file without `REQUIRE_PLUGIN`:

```sourcepawn
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
```

The natives are then optional. Call them only while the library exists, which the registration
pattern below does. The message, panel and log stocks need no check: they work either way.

## Register at the right time

The `etf2l` plugin forgets every registration when it is reloaded, and drops a plugin's
registrations when that plugin unloads. While a plugin is paused or has failed, its subcommands and
entries keep their names but are neither listed nor run. Register in `OnAllPluginsLoaded`, and
again whenever the library comes back:

```sourcepawn
public void OnAllPluginsLoaded()
{
	if (LibraryExists("etf2l"))
	{
		RegisterWithEtf2l();
	}
}

public void OnLibraryAdded(const char[] name)
{
	if (StrEqual(name, "etf2l"))
	{
		RegisterWithEtf2l();
	}
}
```

Registering the same name again from the same plugin replaces the old registration, so calling
`RegisterWithEtf2l` twice is harmless.

## Subcommands

`ETF2L_RegisterCommand` adds `sm_etf2l <name>`:

```sourcepawn
void RegisterWithEtf2l()
{
	ETF2L_RegisterCommand("hello", Subcommand_Hello, "Says hello to the names given");
	ETF2L_RegisterCommand("secret", Subcommand_Secret, "Only for admins with the config flag", ADMFLAG_CONFIG);
}

void Subcommand_Hello(int client, int args)
{
	char first[64];
	ETF2L_GetCmdArg(1, first, sizeof(first));
	char shown[sizeof(first) + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(first, shown, sizeof(shown)); // a command argument is outside text
	ETF2L_Reply(client, "hello %s", shown);
}
```

`sm_etf2l hello world` answers `[ETF2L] hello world` (the plugin has set no tag). Escaping the
argument keeps codes in it as text: `sm_etf2l hello "{red}x"` answers `[ETF2L] hello {red}x` (see
[outside text](messages.md#outside-text)).

Rules for the name:

- It starts with a lower case letter, then lower case letters, digits, `_` and `-`.
- It has at most 31 characters.
- It must not start with `menu_`, which would clash with the admin overrides of menu entries.
- A name another plugin registered is an error. Your own name replaces your old registration.

`ETF2L_RegisterCommand` throws an error for a name that breaks these rules and for a missing
callback. The description is one line of the help; it is cut at 127 bytes.

Inside the callback:

- The callback runs inside the command. `ETF2L_Reply` and `ReplyToCommand` answer where the
  command was typed: in chat or in the console.
- `client` is 0 for the server console.
- `args` counts the arguments after the subcommand.
- `ETF2L_GetCmdArg(1, ...)` is the first argument after the subcommand.
- `ETF2L_GetCmdArgString(...)` is everything after the subcommand, as it was typed.

Access:

- `adminFlags` (`ADMFLAG_*`, 0 for everyone) decides who may run it. The admin override
  `sm_etf2l_<name>` changes that.
- Players without access are told so and do not see the subcommand in the help. The server console
  may run every subcommand.
- If your plugin has its own command for the same feature, name it `sm_etf2l_<name>`. The
  override restricts only the subcommand; to let it restrict your own command too, check it
  there with `CheckCommandAccess(client, "sm_etf2l_<name>", flags, true)`. The last argument,
  `override_only`, is required: without it SourceMod finds your console command of that name,
  whose flags are 0, and ignores the override. None of the plugins of this repository does this.

`ETF2L_UnregisterCommand(name)` removes one of your subcommands. It returns false when no
subcommand of that name is yours.

One detail of the engine's tokenizer: it also splits the first word of a command line at
`{ } ( ) ' :` and double quotes. So `sm_etf2l hello:x` does not run `hello`; it is reported as an
unknown subcommand.

## Subcommands that read their arguments with getopt

The [getopt extension](https://github.com/ETF2L/sm-getopt) parses command lines with options, help
and error messages. Include `<getopt>` **before** `<etf2l>` to get two more stocks:

- `ETF2L_CreateCommandSpec(name)` creates a spec named `sm_etf2l <name>`, so help and errors show
  the command line exactly as the player types it.
- `ETF2L_ParseCommand(spec, client)` parses the words after the subcommand. It returns `null` when
  the command line was wrong or asked for `--help` or `--version`; the player has already been told
  why.

```sourcepawn
#include <getopt>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

GetoptSpec g_GreetSpec;

public void OnPluginStart()
{
	g_GreetSpec = ETF2L_CreateCommandSpec("greet");
	g_GreetSpec.Description("Greets players by name");
	g_GreetSpec.Option("loud|l").Help("Greet in capitals");
	g_GreetSpec.Arg("names").Required().Multiple().Help("Who to greet");
	g_GreetSpec.Validate();
}

void RegisterWithEtf2l() // called as shown above
{
	ETF2L_RegisterCommand("greet", Subcommand_Greet, "Greets players by name");
}

void Subcommand_Greet(int client, int args)
{
	GetoptResult opt = ETF2L_ParseCommand(g_GreetSpec, client);
	if (opt == null)
	{
		return; // wrong command line, --help or --version: the player was told
	}
	// read the values from opt ...
	delete opt;
}
```

`sm_etf2l greet --help` prints the help of `sm_etf2l greet`, which starts with:

```
# sm_etf2l greet [options] names...
```

A wrong command line, such as `sm_etf2l greet` without a name, is answered with getopt's error
(`ERROR: missing required argument <names>`) and the same help; the callback returns at once.

The spec stays your plugin's own. getopt lets only the plugin that created a spec use it, so the
`etf2l` plugin never parses your arguments. If your plugin also has its own command for the same
feature, build a second spec with the same declarations under that command's name.

## Menu entries

`ETF2L_AddMenuEntry` adds a line to the ETF2L menu:

```sourcepawn
void RegisterWithEtf2l()
{
	ETF2L_AddMenuEntry("hello", "Hello", Menu_OnSelect, 70);
}

void Menu_OnSelect(int client, const char[] id)
{
	ShowHelloPanel(client); // an ETF2LPanel: its 0 becomes Back to the ETF2L menu
}
```

- The id follows the rules of a subcommand name, except that it may start with `menu_`. An id
  another plugin added is an error; your own id replaces your old entry.
- The label is cut at 127 bytes.
- `order` sorts the entries, lowest first; equal orders are sorted by id. The entries of this
  repository use 10 to 60 (see the [table in the README](../README.md#the-etf2l-menu)).
- `adminFlags` decides who sees the entry. The admin override `sm_etf2l_menu_<id>` changes that.
- A select callback is required: `ETF2L_AddMenuEntry` throws an error without one, as for an
  invalid id.
- `ETF2L_RemoveMenuEntry(id)` removes one of your entries. It returns false when no entry of that
  id is yours.

The ETF2L menu is an [ETF2L panel](panels.md) itself: more than 8 entries, or entries too long for
one page, are paged with **9** Next.

### Labels per player

The label is fixed text. To translate it, or to show a state, give a display callback. It runs for
each player before the menu is shown:

```sourcepawn
ETF2L_AddMenuEntry("hello", "Hello", Menu_OnSelect, 70, 0, Menu_OnDisplay);

void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength)
{
	FormatEx(label, maxlength, "%T", "Hello entry", client);
}
```

A plugin cannot translate with another plugin's phrases, so each plugin translates its own label.

### Going back to the menu

The first [panel](panels.md) you show from inside the select callback gets **0. Back** to the ETF2L
menu by itself. `ETF2L_CameFromMenu(client)` is true while that callback runs, and only for the
plugin whose entry was selected. A root panel you show later for the same visit gets Back to the
menu with `panel.BackToMenu()` (see [panels](panels.md#child-panels-and-back)).

To show the menu yourself, call `ETF2L_ShowMenu(client)`. It returns false when the menu has no
entry for that player, or cannot be shown right now (a bot, or while SourceMod is displaying
another menu to them). A player who came through SourceMod's admin menu gets the menu with Back to
the admin menu again. An invalid client index, or a client who is not in game, is an error.

## A complete example

A plugin that works on its own with `!hello`, and also as `!etf2l hello` and a menu entry when the
`etf2l` plugin runs:

```sourcepawn
#include <sourcemod>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

public void OnPluginStart()
{
	LoadTranslations("hello.phrases");
	ETF2L_SetTag("Hello"); // messages read [ETF2L|Hello], or [Hello] without the etf2l plugin
	RegConsoleCmd("sm_hello", Command_Hello, "Says hello");
}

public void OnAllPluginsLoaded()
{
	if (LibraryExists("etf2l"))
	{
		RegisterWithEtf2l();
	}
}

public void OnLibraryAdded(const char[] name)
{
	if (StrEqual(name, "etf2l"))
	{
		RegisterWithEtf2l();
	}
}

void RegisterWithEtf2l()
{
	ETF2L_RegisterCommand("hello", Subcommand_Hello, "Says hello");
	ETF2L_AddMenuEntry("hello", "Hello", Menu_OnSelect, 70);
}

// "Hello" in hello.phrases.txt: "Hello, {highlight}world{default} :smile:"
Action Command_Hello(int client, int args)
{
	ETF2L_Reply(client, "%t", "Hello"); // answers in chat or console, where it was typed
	return Plugin_Handled;
}

void Subcommand_Hello(int client, int args)
{
	ETF2L_Reply(client, "%t", "Hello");
}

void Menu_OnSelect(int client, const char[] id)
{
	ETF2L_PrintToChat(client, "%t", "Hello"); // a menu selection is not a command: print to chat
	ETF2L_ShowMenu(client);
}
```

## Reference

| Native or stock | Needs the plugin running | Does |
|---|:---:|---|
| `ETF2L_RegisterCommand(name, callback, description = "", adminFlags = 0)` | yes | Adds `sm_etf2l <name>`. |
| `ETF2L_UnregisterCommand(name)` | yes | Removes your subcommand; false when no subcommand of that name is yours. |
| `ETF2L_GetCmdArg(index, buffer, maxlength)` | no | Argument `index` after the subcommand, inside its callback. |
| `ETF2L_GetCmdArgString(buffer, maxlength)` | no | Everything after the subcommand, inside its callback. |
| `ETF2L_CreateCommandSpec(name)` | no | A getopt spec named `sm_etf2l <name>` (with `<getopt>` included first). |
| `ETF2L_ParseCommand(spec, client)` | no | Parses the subcommand's arguments; `null` when the player was answered. |
| `ETF2L_AddMenuEntry(id, label, onSelect, order = 0, adminFlags = 0, onDisplay = INVALID_FUNCTION)` | yes | Adds a menu entry. |
| `ETF2L_RemoveMenuEntry(id)` | yes | Removes your entry; false when no entry of that id is yours. |
| `ETF2L_ShowMenu(client)` | yes | Shows the ETF2L menu; false when it cannot. |
| `ETF2L_CameFromMenu(client)` | yes | True inside the select callback of your entry, for that client. |
| `ETF2L_IsPluginNativeAvailable(name)` | no | Whether a native of the plugin can be called now. |
| `ETF2L_GetShortName(name, maxlength)` | no | The league's short name from `configs/etf2l/branding.cfg`; `ETF2L` without the plugin or the key. |
| `ETF2L_GetLongName(name, maxlength)` | no | The league's long name from `configs/etf2l/branding.cfg`; `ETF2L` without the plugin or the key. |

The callback types:

```sourcepawn
typedef ETF2LCommandCallback = function void (int client, int args);
typedef ETF2LMenuSelect = function void (int client, const char[] id);
typedef ETF2LMenuDisplay = function void (int client, const char[] id, char[] label, int maxlength);
```

The include also has natives the message and panel stocks use to read the plugin's settings
(`ETF2L_GetPrefix`, `ETF2L_LookupRoleColor`, `ETF2L_GetLogLevel`, `ETF2L_GetPanelLabel`), and the
natives behind the name stocks (`ETF2L_ReadShortName`, `ETF2L_ReadLongName`). Plugins do not need
to call them.
