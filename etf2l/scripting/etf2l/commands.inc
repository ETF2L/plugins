/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The subcommands of sm_etf2l that other plugins register, kept in a
 * registry (registrations.inc) that ends them with their plugin, and the
 * command line of sm_etf2l that runs them or answers with its help.
 */

#if defined _etf2l_commands_included
#endinput
#endif
#define _etf2l_commands_included

#include <getopt>
#include "registrations.inc"
#include "branding.inc"

#define COMMAND_DESCRIPTION_LENGTH 128
#define COMMAND_OVERRIDE_PREFIX "sm_etf2l_"
// Subcommand names never start with it: "sm_etf2l_menu_<id>" is the
// override of a menu entry (menu.inc).
#define COMMAND_RESERVED_PREFIX "menu_"

// Its registration's callback gets the client and the number of arguments
// after the subcommand; it has no display callback and sorts by name alone.
enum struct Subcommand {
	Registration registration;
	char description[COMMAND_DESCRIPTION_LENGTH];
}

static Registry s_Subcommands;

stock void Commands_Init() {
	s_Subcommands.Init(sizeof(Subcommand), "subcommand", "name", "callback", "is already registered",
	                   COMMAND_OVERRIDE_PREFIX);
}

stock void Commands_CreateNatives() {
	CreateNative("ETF2L_RegisterCommand", Commands_Native_Register);
	CreateNative("ETF2L_UnregisterCommand", Commands_Native_Unregister);
}

// Answers the command line of sm_etf2l, args words long: a first word that
// names a subcommand, whatever its case, runs it with the words after it;
// anything else, and no words at all, is read by the getopt spec of
// sm_etf2l, which answers --help and --version and tells what is wrong.
// A client who may run no subcommand is told so instead of a help.
stock void Commands_Dispatch(int client, int args) {
	// Longer than any registered name, so that one typed too long is none.
	char name[REGISTERED_NAME_LENGTH * 2];
	bool isOption = Commands_GetSubcommandName(name, sizeof(name));
	if (args > 0 && !isOption && Commands_Run(client, name, args - 1)) {
		return;
	}

	GetoptSpec spec = Commands_CreateSpec(client);
	if (spec == null) {
		// Options are still answered, by the spec without commands.
		if (!isOption) {
			char command[64];
			GetCmdArg(0, command, sizeof(command));
			ETF2L_Reply(client, "%t", "No subcommands", command);
			return;
		}
		spec = Commands_NewSpec();
	}
	char line[GETOPT_LINE_LENGTH] = "--help";
	if (args > 0) {
		GetCmdArgString(line, sizeof(line));
	}
	GetoptResult result = spec.Parse(line, client);
	// A parsed line named no command (such as "--" alone): the help says what
	// the command takes.
	if (result.Outcome == Getopt_Parsed) {
		Getopt_PrintHelp(result, client);
	} else {
		Getopt_Reply(result, client);
	}
	delete result;
	delete spec;
}

// The first word of the command line in lower case, as the name of a
// subcommand; true when it is an option. The engine also ends a word at any
// of {}()': and at a double quote, while ETF2L_GetCmdArgString and
// ETF2L_ParseCommand cut the subcommand off at the first whitespace: a first
// word the two split differently (such as "hello:x") names no subcommand, so
// that a subcommand always reads the arguments its args count.
static bool Commands_GetSubcommandName(char[] name, int maxlength) {
	GetCmdArg(1, name, maxlength);
	bool isOption = name[0] == '-';
	Commands_LowerCase(name);

	char line[GETOPT_LINE_LENGTH];
	GetCmdArgString(line, sizeof(line));
	char[] typed = new char[maxlength];
	BreakString(line, typed, maxlength);
	Commands_LowerCase(typed);
	if (!StrEqual(name, typed)) {
		name[0] = '\0';
	}
	return isOption;
}

static void Commands_LowerCase(char[] text) {
	for (int i = 0; text[i] != '\0'; i++) {
		text[i] = CharToLower(text[i]);
	}
}

// Runs the subcommand of that name for the client, args being the number
// of words after it. False when there is none of that name; nothing was
// said then.
static bool Commands_Run(int client, const char[] name, int args) {
	Subcommand subcommand;
	if (!s_Subcommands.Find(name, subcommand)) {
		return false;
	}
	if (!Commands_HasAccess(client, subcommand)) {
		ETF2L_Reply(client, "%t", "No access");
		return true;
	}
	Call_StartForward(subcommand.registration.callback);
	Call_PushCell(client);
	Call_PushCell(args);
	Call_Finish();
	return true;
}

// The getopt spec of sm_etf2l for a client, with the subcommands they may
// run as its commands, for its help and its errors; null when they may run
// none. A subcommand itself is run by Commands_Run and never parsed with
// this spec: the words after its name are its own.
static GetoptSpec Commands_CreateSpec(int client) {
	ArrayList subcommands = s_Subcommands.Snapshot();
	GetoptSpec spec = Commands_NewSpec();
	int listed = 0;
	for (int i = 0; i < subcommands.Length; i++) {
		Subcommand subcommand;
		subcommands.GetArray(i, subcommand);
		if (!Commands_HasAccess(client, subcommand)) {
			continue;
		}
		spec.Command(subcommand.registration.name).Description(subcommand.description);
		listed++;
	}
	delete subcommands;
	if (listed == 0) {
		delete spec;
		return null;
	}
	spec.CommandRequired(false);
	return spec;
}

// The getopt spec of sm_etf2l without commands, which still answers
// --help, --version and wrong options.
static GetoptSpec Commands_NewSpec() {
	GetoptSpec spec = new GetoptSpec("sm_etf2l");
	char longName[ETF2L_LEAGUE_NAME_LENGTH];
	Branding_GetLongName(longName, sizeof(longName));
	char description[128];
	FormatEx(description, sizeof(description), "The %s menu, or a subcommand of one of its plugins", longName);
	spec.Description(description);
	return spec;
}

static any Commands_Native_Register(Handle plugin, int numParams) {
	char name[REGISTERED_NAME_LENGTH];
	if (!s_Subcommands.ReadName(1, name, sizeof(name))) {
		return 0;
	}
	if (StrContains(name, COMMAND_RESERVED_PREFIX) == 0) {
		return ThrowNativeError(SP_ERROR_PARAM,
		                        "\"%s\" is no subcommand name (names starting with \"%s\" would share the admin overrides of menu entries)",
		                        name, COMMAND_RESERVED_PREFIX);
	}
	Function callback = s_Subcommands.ReadCallback(2, name);
	if (callback == INVALID_FUNCTION || !s_Subcommands.Claim(plugin, name)) {
		return 0;
	}

	Subcommand subcommand;
	strcopy(subcommand.registration.name, sizeof(subcommand.registration.name), name);
	GetNativeString(3, subcommand.description, sizeof(subcommand.description));
	subcommand.registration.adminFlags = GetNativeCell(4);
	subcommand.registration.owner = plugin;
	subcommand.registration.callback = new PrivateForward(ET_Ignore, Param_Cell, Param_Cell);
	subcommand.registration.callback.AddFunction(plugin, callback);
	s_Subcommands.Insert(subcommand);
	return 0;
}

static any Commands_Native_Unregister(Handle plugin, int numParams) {
	char name[REGISTERED_NAME_LENGTH];
	if (!Registry_ReadNameParam(1, name, sizeof(name))) {
		return false;
	}
	return s_Subcommands.RemoveOwned(plugin, name);
}

// The server console may run everything; a client needs the subcommand's
// flags unless the override "sm_etf2l_<name>" says otherwise.
static bool Commands_HasAccess(int client, Subcommand subcommand) {
	return client == 0 || s_Subcommands.HasAccess(client, subcommand.registration);
}
