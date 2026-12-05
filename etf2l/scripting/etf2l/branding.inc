/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The league the plugins present themselves as, from
 * configs/etf2l/branding.cfg, read once when the plugin loads: its short and
 * long name ("ETF2L" both without the file), the prefix of the messages
 * (built from the short name unless the file gives one) and the commands
 * sm_<name> that run like sm_etf2l, which stays registered always. A key
 * the file does not know, a name that is no usable command and a command
 * that exists already are logged and left out; the rest of the file holds.
 */

#if defined _etf2l_branding_included
#endinput
#endif
#define _etf2l_branding_included

#define BRANDING_PATH "configs/etf2l/branding.cfg"
#define BRANDING_PREFIX_FORMAT "{etf2l}[%s{tag}]{default}"
#define BRANDING_COMMANDS_LENGTH 512
// "sm_" and the name the file gives, which has at most
// BRANDING_NAME_MAX_LENGTH bytes.
#define BRANDING_COMMAND_LENGTH 32
#define BRANDING_COMMAND_PREFIX "sm_"
#define BRANDING_NAME_MAX_LENGTH 28
// The name of the command every server has, which the file cannot add.
#define BRANDING_BUILT_IN_NAME "etf2l"

static char s_ShortName[ETF2L_LEAGUE_NAME_LENGTH] = ETF2L_DEFAULT_NAME;
static char s_LongName[ETF2L_LEAGUE_NAME_LENGTH] = ETF2L_DEFAULT_NAME;
static char s_Prefix[ETF2L_PREFIX_LENGTH];
// The usable commands of the file as "sm_<name>", whether they exist
// already or not: Branding_RegisterCommands checks that.
static ArrayList s_Commands;

stock void Branding_CreateNatives() {
	CreateNative("ETF2L_GetPrefix", Branding_Native_GetPrefix);
	CreateNative("ETF2L_ReadShortName", Branding_Native_ReadShortName);
	CreateNative("ETF2L_ReadLongName", Branding_Native_ReadLongName);
}

// Reads branding.cfg: the built-in names and prefix, replaced by those the
// file gives, and its usable commands.
stock void Branding_Load() {
	s_Commands = new ArrayList(ByteCountToCells(BRANDING_COMMAND_LENGTH));
	bool hasPrefix = Branding_ReadFile();
	// The short name is the operator's text like the prefix: its codes count.
	if (!hasPrefix) {
		FormatEx(s_Prefix, sizeof(s_Prefix), BRANDING_PREFIX_FORMAT, s_ShortName);
	}
}

// Registers sm_etf2l and every command of the file with the callback; a
// command that exists already is logged and left out.
stock void Branding_RegisterCommands(ConCmd callback) {
	Branding_RegisterCommand(BRANDING_COMMAND_PREFIX ... BRANDING_BUILT_IN_NAME, callback);
	for (int i = 0; i < s_Commands.Length; i++) {
		char command[BRANDING_COMMAND_LENGTH];
		s_Commands.GetString(i, command, sizeof(command));
		if (CommandExists(command)) {
			ETF2L_LogError("%s: %s exists already, it is not registered", BRANDING_PATH, command);
			continue;
		}
		Branding_RegisterCommand(command, callback);
	}
}

stock void Branding_GetLongName(char[] name, int maxlength) {
	strcopy(name, maxlength, s_LongName);
}

static void Branding_RegisterCommand(const char[] command, ConCmd callback) {
	char description[256];
	FormatEx(description, sizeof(description),
	         "%s [subcommand] [arguments]: the %s menu, or a subcommand of one of its plugins", command, s_LongName);
	RegConsoleCmd(command, callback, description);
}

// Reads the file's keys; true when it gave a prefix.
static bool Branding_ReadFile() {
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), BRANDING_PATH);
	if (!FileExists(path)) {
		return false;
	}
	KeyValues file = new KeyValues("Branding");
	if (!file.ImportFromFile(path)) {
		ETF2L_LogError("%s is no KeyValues file; the built-in branding holds", BRANDING_PATH);
		delete file;
		return false;
	}
	bool hasPrefix = false;
	if (file.GotoFirstSubKey(false)) {
		do {
			hasPrefix = Branding_ReadKey(file) || hasPrefix;
		} while (file.GotoNextKey(false));
	}
	delete file;
	return hasPrefix;
}

// Reads the key the file is at; true when it is the prefix. KeyValues
// gives a key in the case it was first seen in by any plugin, so its case
// does not count.
static bool Branding_ReadKey(KeyValues file) {
	char key[32];
	file.GetSectionName(key, sizeof(key));
	char value[BRANDING_COMMANDS_LENGTH];
	file.GetString(NULL_STRING, value, sizeof(value));
	if (StrEqual(key, "short", false)) {
		Branding_ReadName(key, value, s_ShortName, sizeof(s_ShortName));
		return false;
	}
	if (StrEqual(key, "long", false)) {
		Branding_ReadName(key, value, s_LongName, sizeof(s_LongName));
		return false;
	}
	if (StrEqual(key, "prefix", false)) {
		strcopy(s_Prefix, sizeof(s_Prefix), value);
		return true;
	}
	if (StrEqual(key, "commands", false)) {
		Branding_ReadCommands(value);
		return false;
	}
	// The file's text is logged as it is, not as codes.
	char shownKey[sizeof(key) + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(key, shownKey, sizeof(shownKey));
	ETF2L_LogError("%s: there is no key \"%s\"", BRANDING_PATH, shownKey);
	return false;
}

// An empty name or one too long for the buffer is logged and leaves the
// name as it is.
static void Branding_ReadName(const char[] key, const char[] value, char[] name, int maxlength) {
	char shownName[ETF2L_LEAGUE_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(name, shownName, sizeof(shownName));
	if (value[0] == '\0') {
		ETF2L_LogError("%s: \"%s\" is empty; %s holds", BRANDING_PATH, key, shownName);
		return;
	}
	if (strlen(value) >= maxlength) {
		ETF2L_LogError("%s: \"%s\" is longer than %d bytes; %s holds", BRANDING_PATH, key, maxlength - 1, shownName);
		return;
	}
	strcopy(name, maxlength, value);
}

// The names of the commands, separated by whitespace, each lowered and
// checked.
static void Branding_ReadCommands(const char[] value) {
	int start = 0;
	while (value[start] != '\0') {
		if (IsCharSpace(value[start])) {
			start++;
			continue;
		}
		int end = start;
		while (value[end] != '\0' && !IsCharSpace(value[end])) {
			end++;
		}
		char name[BRANDING_COMMANDS_LENGTH];
		strcopy(name, end - start + 1, value[start]);
		Branding_AddCommand(name);
		start = end;
	}
}

static void Branding_AddCommand(const char[] typed) {
	char name[BRANDING_COMMANDS_LENGTH];
	strcopy(name, sizeof(name), typed);
	for (int i = 0; name[i] != '\0'; i++) {
		name[i] = CharToLower(name[i]);
	}
	char shownName[sizeof(name) + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(typed, shownName, sizeof(shownName));
	if (!Branding_IsCommandName(name)) {
		ETF2L_LogError("%s: \"%s\" is no command name (a to z, 0 to 9 and _, at most %d of them)", BRANDING_PATH,
		               shownName, BRANDING_NAME_MAX_LENGTH);
		return;
	}
	if (StrEqual(name, BRANDING_BUILT_IN_NAME)) {
		ETF2L_LogError("%s: \"%s\" is the built-in command", BRANDING_PATH, shownName);
		return;
	}
	char command[BRANDING_COMMAND_LENGTH];
	FormatEx(command, sizeof(command), "%s%s", BRANDING_COMMAND_PREFIX, name);
	if (s_Commands.FindString(command) != -1) {
		ETF2L_LogError("%s: \"%s\" is listed twice", BRANDING_PATH, shownName);
		return;
	}
	s_Commands.PushString(command);
}

// Whether the lowered name has 1 to BRANDING_NAME_MAX_LENGTH bytes, each a
// to z, 0 to 9 or _.
static bool Branding_IsCommandName(const char[] name) {
	int length = strlen(name);
	if (length == 0 || length > BRANDING_NAME_MAX_LENGTH) {
		return false;
	}
	for (int i = 0; i < length; i++) {
		bool isLetter = name[i] >= 'a' && name[i] <= 'z';
		bool isDigit = name[i] >= '0' && name[i] <= '9';
		if (!isLetter && !isDigit && name[i] != '_') {
			return false;
		}
	}
	return true;
}

static any Branding_Native_GetPrefix(Handle plugin, int numParams) {
	SetNativeString(1, s_Prefix, GetNativeCell(2));
	return 0;
}

static any Branding_Native_ReadShortName(Handle plugin, int numParams) {
	SetNativeString(1, s_ShortName, GetNativeCell(2));
	return 0;
}

static any Branding_Native_ReadLongName(Handle plugin, int numParams) {
	SetNativeString(1, s_LongName, GetNativeCell(2));
	return 0;
}
