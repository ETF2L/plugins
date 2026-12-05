/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The settings of a config: the cvar values executing it would set, read
 * from its file and every file it executes, as the game finds them, and
 * compared with the values the server has. Nothing is executed.
 *
 * A config's file is read like the console reads it: "//" outside quotes
 * ends a line, ";" outside quotes ends a command, and a command is its name
 * followed by its arguments, quoted or not. "exec <config>" reads that
 * config in its place when the reader's filter allows it, and "sm_cvar
 * <name> <value>" sets like "<name> <value>". A value set twice counts with
 * the value set last.
 */

#if defined _etf2l_configs_settings_included
#endinput
#endif
#define _etf2l_configs_settings_included

#define SETTING_NAME_LENGTH  64
#define SETTING_VALUE_LENGTH 256
#define SETTINGS_LINE_LENGTH 1024
#define SETTINGS_MAX_DEPTH   8
#define CONFIG_NAME_LENGTH   96

/**
 * Whether the reader may read a config that a config it reads executes.
 *
 * @param file      The config's file name in lower case, such as "etf2l.cfg".
 */
typedef SettingsFilter = function bool (const char[] file);

/** One value a config sets. */
enum struct Setting {
	char name[SETTING_NAME_LENGTH];
	char value[SETTING_VALUE_LENGTH];
}

/** A cvar whose value on the server is not the one its config sets. */
enum struct SettingDifference {
	char name[SETTING_NAME_LENGTH];
	char actual[SETTING_VALUE_LENGTH];
	char expected[SETTING_VALUE_LENGTH];
	bool isProtected; /**< FCVAR_PROTECTED or a secret by its name: its values must not be shown */
}

/** What reading a config found. Make it with Settings_Begin, end it with Settings_End. */
enum struct SettingsReading {
	ArrayList settings; /**< Setting, in the order of their first appearance */
	StringMap indexOf;  /**< lower case name -> index in settings */
	ArrayList missing;  /**< configs executed by the chain that were not found */
	ArrayList skipped;  /**< configs executed by the chain that the filter refused */
	bool isTooDeep;     /**< an exec was not followed: SETTINGS_MAX_DEPTH configs deep */
	StringMap reading;  /**< configs of the chain being read, against exec loops */
	SettingsFilter mayRead;
}

stock void Settings_Begin(SettingsReading reading) {
	reading.settings = new ArrayList(sizeof(Setting));
	reading.indexOf = new StringMap();
	reading.missing = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	reading.skipped = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	reading.isTooDeep = false;
	reading.reading = new StringMap();
}

stock void Settings_End(SettingsReading reading) {
	delete reading.settings;
	delete reading.indexOf;
	delete reading.missing;
	delete reading.skipped;
	delete reading.reading;
}

/**
 * The file name of a config as exec takes it: "etf2l" and "etf2l.cfg" are
 * both "etf2l.cfg".
 */
stock void Settings_ConfigFile(const char[] config, char[] file, int maxlength) {
	int length = strlen(config);
	bool hasExtension = length >= 4 && StrEqual(config[length - 4], ".cfg", false);
	FormatEx(file, maxlength, hasExtension ? "%s" : "%s.cfg", config);
}

/**
 * Reads a config and every config it executes that the filter allows into
 * reading. The filter is not asked about the config itself.
 *
 * @return  False when the game does not find the config itself.
 */
stock bool Settings_Read(const char[] config, SettingsReading reading, SettingsFilter mayRead) {
	reading.mayRead = mayRead;
	return Settings_ReadFile(config, reading, 0);
}

/**
 * Compares the values a reading found with the server's cvars. Names that
 * are commands, such as "say", are no settings and are left out.
 *
 * @param differences  Gets a SettingDifference per cvar that differs.
 * @param unknown      Gets the names that are neither a cvar nor a command
 *                     of this server, usually the cvars of a plugin it lacks.
 * @return             The number of cvars the reading sets.
 */
stock int Settings_Compare(SettingsReading reading, ArrayList differences, ArrayList unknown) {
	int cvars = 0;
	for (int i = 0; i < reading.settings.Length; i++) {
		Setting setting;
		reading.settings.GetArray(i, setting);
		ConVar cvar = FindConVar(setting.name);
		if (cvar == null) {
			if (!CommandExists(setting.name)) {
				unknown.PushString(setting.name);
			}
			continue;
		}
		cvars++;

		SettingDifference difference;
		cvar.GetString(difference.actual, sizeof(difference.actual));
		if (Settings_IsSameValue(cvar, setting.value, difference.actual)) {
			continue;
		}
		strcopy(difference.name, sizeof(difference.name), setting.name);
		strcopy(difference.expected, sizeof(difference.expected), setting.value);
		difference.isProtected = (cvar.Flags & FCVAR_PROTECTED) != 0 || Settings_IsSecret(setting.name);
		differences.PushArray(difference);
	}
	return cvars;
}

/**
 * Whether a cvar has the value a config sets. Numbers are compared as
 * numbers, "10.0" is 10, after the cvar's bounds clamped the set value as
 * the game does; any other value must be the same text.
 */
stock bool Settings_IsSameValue(ConVar cvar, const char[] expected, const char[] actual) {
	float expectedNumber, actualNumber;
	if (!Settings_ParseNumber(expected, expectedNumber) || !Settings_ParseNumber(actual, actualNumber)) {
		return StrEqual(expected, actual);
	}
	float bound;
	if (cvar.GetBounds(ConVarBound_Lower, bound) && expectedNumber < bound) {
		expectedNumber = bound;
	}
	if (cvar.GetBounds(ConVarBound_Upper, bound) && expectedNumber > bound) {
		expectedNumber = bound;
	}
	float tolerance = 0.0001 * (FloatAbs(expectedNumber) > 1.0 ? FloatAbs(expectedNumber) : 1.0);
	return FloatAbs(expectedNumber - actualNumber) <= tolerance;
}

/**
 * Whether a cvar holds a secret by its name, also when it is not flagged
 * protected: a name that contains "password", "passwd", "key", "token" or
 * "secret" in any case.
 */
stock bool Settings_IsSecret(const char[] name) {
	return StrContains(name, "password", false) != -1 || StrContains(name, "passwd", false) != -1
		|| StrContains(name, "key", false) != -1 || StrContains(name, "token", false) != -1
		|| StrContains(name, "secret", false) != -1;
}

/** Whether all of a text is a number, and which. */
stock bool Settings_ParseNumber(const char[] text, float &number) {
	int length = strlen(text);
	return length > 0 && StringToFloatEx(text, number) == length;
}

// ------------------------------------------------------------- reading

static bool Settings_ReadFile(const char[] config, SettingsReading reading, int depth) {
	char file[CONFIG_NAME_LENGTH];
	Settings_ConfigFile(config, file, sizeof(file));
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "cfg/%s", file);
	File handle = OpenFile(path, "r", true, "GAME");
	if (handle == null) {
		return false;
	}

	char key[CONFIG_NAME_LENGTH];
	strcopy(key, sizeof(key), file);
	Settings_LowerCase(key);
	reading.reading.SetValue(key, true);

	char line[SETTINGS_LINE_LENGTH];
	while (handle.ReadLine(line, sizeof(line))) {
		Settings_ReadLine(line, reading, depth);
	}
	delete handle;
	reading.reading.Remove(key);
	return true;
}

/** Reads the commands of one line: split at ";" outside quotes, up to "//" outside quotes. */
static void Settings_ReadLine(const char[] line, SettingsReading reading, int depth) {
	char command[SETTINGS_LINE_LENGTH];
	int length = 0;
	bool isQuoted = false;
	for (int i = 0; line[i] != '\0'; i++) {
		if (line[i] == '"') {
			isQuoted = !isQuoted;
		}
		bool isComment = !isQuoted && line[i] == '/' && line[i + 1] == '/';
		if (isComment) {
			break;
		}
		bool isSeparator = !isQuoted && (line[i] == ';' || line[i] == '\n' || line[i] == '\r');
		if (isSeparator) {
			command[length] = '\0';
			Settings_ReadCommand(command, reading, depth);
			length = 0;
			continue;
		}
		if (length < sizeof(command) - 1) {
			command[length++] = line[i];
		}
	}
	command[length] = '\0';
	Settings_ReadCommand(command, reading, depth);
}

static void Settings_ReadCommand(const char[] command, SettingsReading reading, int depth) {
	char name[SETTING_NAME_LENGTH];
	int rest = BreakString(command, name, sizeof(name));
	if (rest == -1 || name[0] == '\0') {
		return;
	}
	Settings_LowerCase(name);

	if (StrEqual(name, "exec")) {
		char config[CONFIG_NAME_LENGTH];
		BreakString(command[rest], config, sizeof(config));
		Settings_Exec(config, reading, depth);
		return;
	}
	if (StrEqual(name, "sm_cvar")) {
		Settings_ReadSmCvar(command[rest], reading);
		return;
	}
	Setting setting;
	strcopy(setting.name, sizeof(setting.name), name);
	Settings_ValueOf(command[rest], setting.value, sizeof(setting.value));
	Settings_Set(reading, setting);
}

/**
 * "sm_cvar <name> <value>" after "sm_cvar": the value is the one argument
 * after the name, as SourceMod takes it. "sm_cvar protect <name>" and
 * "sm_cvar <name>" set nothing.
 */
static void Settings_ReadSmCvar(const char[] arguments, SettingsReading reading) {
	Setting setting;
	int value = BreakString(arguments, setting.name, sizeof(setting.name));
	if (value == -1 || StrEqual(setting.name, "protect", false)) {
		return;
	}
	Settings_LowerCase(setting.name);
	BreakString(arguments[value], setting.value, sizeof(setting.value));
	Settings_Set(reading, setting);
}

/**
 * The value of a cvar command after its name: its one argument, or with
 * several all of them as written, as the game takes them.
 */
static void Settings_ValueOf(const char[] arguments, char[] value, int maxlength) {
	int next = BreakString(arguments, value, maxlength);
	if (next == -1) {
		return;
	}
	strcopy(value, maxlength, arguments);
	TrimString(value);
	StripQuotes(value);
}

static void Settings_Exec(const char[] config, SettingsReading reading, int depth) {
	if (config[0] == '\0') {
		return;
	}
	char key[CONFIG_NAME_LENGTH];
	Settings_ConfigFile(config, key, sizeof(key));
	Settings_LowerCase(key);
	if (reading.reading.ContainsKey(key)) {
		return;
	}
	if (!Settings_MayRead(reading, key)) {
		Settings_Note(reading.skipped, key);
		return;
	}
	if (depth >= SETTINGS_MAX_DEPTH) {
		reading.isTooDeep = true;
		return;
	}
	if (!Settings_ReadFile(config, reading, depth + 1)) {
		Settings_Note(reading.missing, key);
	}
}

static bool Settings_MayRead(SettingsReading reading, const char[] file) {
	Call_StartFunction(null, reading.mayRead);
	Call_PushString(file);
	bool mayRead;
	Call_Finish(mayRead);
	return mayRead;
}

/** Adds a config to a list of configs once. */
static void Settings_Note(ArrayList configs, const char[] file) {
	if (configs.FindString(file) == -1) {
		configs.PushString(file);
	}
}

static void Settings_Set(SettingsReading reading, Setting setting) {
	char key[SETTING_NAME_LENGTH];
	strcopy(key, sizeof(key), setting.name);
	int index;
	if (reading.indexOf.GetValue(key, index)) {
		reading.settings.SetArray(index, setting);
		return;
	}
	reading.indexOf.SetValue(key, reading.settings.Length);
	reading.settings.PushArray(setting);
}

static void Settings_LowerCase(char[] text) {
	for (int i = 0; text[i] != '\0'; i++) {
		text[i] = CharToLower(text[i]);
	}
}
