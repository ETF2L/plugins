/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The rules of a config's name: which names are ETF2L configs, the custom
 * config, the managed files of the repository, the base configs, the
 * formats, and the parts of a mode config's name (format and mode) that the
 * panel lists and labels by; and joining and pruning lists of names.
 * Nothing here reads the disk.
 */

#if defined _etf2l_configs_names_included
#endinput
#endif
#define _etf2l_configs_names_included

#include <etf2l-configs/settings>

#define ETF2L_PREFIX        "etf2l"
#define CUSTOM_CONFIG       "etf2l_custom.cfg"
#define NAMES_REST_AT       6  // after "etf2l_"
#define NAMES_MODE_REST_AT  10 // after "etf2l_6v6_"
#define NAMES_FORMAT_LENGTH 3  // "6v6", "9v9"

/** The lists of loadable configs in the configs panel. */
enum ConfigGroup {
	ConfigGroup_6v6 = 0, /**< etf2l_6v6_* */
	ConfigGroup_9v9,     /**< etf2l_9v9_* */
	ConfigGroup_Other    /**< every other loadable config: bball, ultiduo, ... */
};

/** Whether a name is ETF2L's own: "etf2l", "etf2l.cfg" in any case, or "etf2l_...". */
stock bool Names_IsEtf2l(const char[] name) {
	int length = sizeof(ETF2L_PREFIX) - 1;
	if (strncmp(name, ETF2L_PREFIX, length) != 0) {
		return false;
	}
	return name[length] == '_' || name[length] == '\0' || StrEqual(name[length], ".cfg", false);
}

/** Whether a file is etf2l_custom.cfg, the server owner's, in any case: never managed, read or loaded. */
stock bool Names_IsCustom(const char[] file) {
	return StrEqual(file, CUSTOM_CONFIG, false);
}

/**
 * Whether an argument of exec names an ETF2L config, and nothing else: no
 * custom config and no path. Also the filter of the settings check.
 */
stock bool Names_IsEtf2lConfig(const char[] config) {
	char file[CONFIG_NAME_LENGTH];
	Settings_ConfigFile(config, file, sizeof(file));
	if (!Names_IsEtf2l(config) || Names_IsCustom(file)) {
		return false;
	}
	for (int i = 0; config[i] != '\0'; i++) {
		bool isPlain = IsCharAlpha(config[i]) || IsCharNumeric(config[i]) || config[i] == '_' || config[i] == '.';
		if (!isPlain) {
			return false;
		}
	}
	return true;
}

/**
 * Whether a file of the repository's configs/ directory is kept current:
 * ETF2L's own files, and with withMaps the map configs.
 */
stock bool Names_IsManaged(const char[] name, bool withMaps) {
	if (Names_IsCustom(name)) {
		return false;
	}
	if (Names_IsEtf2l(name)) {
		return true;
	}
	return withMaps && Names_IsMapConfig(name);
}

/**
 * Whether a file is named like a map's config, "<map>.cfg" with a "_" in
 * the map's name, such as "cp_badlands.cfg". The game's and SourceMod's
 * own configs are none, so that a file of the repository can never stand
 * in for the server's server.cfg or autoexec.cfg: the ones without a "_"
 * by that rule, the others by name.
 */
stock bool Names_IsMapConfig(const char[] file) {
	int length = strlen(file);
	if (length <= 4 || !StrEqual(file[length - 4], ".cfg", false) || FindCharInString(file, '_') == -1) {
		return false;
	}
	static const char engineConfigs[][] = {"config_default.cfg", "banned_user.cfg", "banned_ip.cfg",
	                                       "skill_manifest.cfg"};
	for (int i = 0; i < sizeof(engineConfigs); i++) {
		if (StrEqual(file, engineConfigs[i], false)) {
			return false;
		}
	}
	return true;
}

/** The configs that only other configs execute; they are not offered for loading. */
stock bool Names_IsBase(const char[] name) {
	return StrEqual(name, "etf2l") || StrEqual(name, "etf2l_6v6") || StrEqual(name, "etf2l_9v9")
		|| StrEqual(name, "etf2l_pt_base");
}

/** Whether a format is one of autoload and "load <format>": 6v6 or 9v9. */
stock bool Names_IsFormat(const char[] format) {
	return StrEqual(format, "6v6", false) || StrEqual(format, "9v9", false);
}

/**
 * A config as a player names it, ready to look up: without ".cfg" in any
 * case and in lower case, such as "etf2l_6v6_5cp".
 */
stock void Names_FromRequest(const char[] requested, char[] name, int maxlength) {
	strcopy(name, maxlength, requested);
	int length = strlen(name);
	if (length > 4 && StrEqual(name[length - 4], ".cfg", false)) {
		name[length - 4] = '\0';
	}
	Names_LowerCase(name);
}

/** The list of the configs panel a loadable config, named without ".cfg", is in. */
stock ConfigGroup Names_Group(const char[] name) {
	if (strncmp(name, "etf2l_6v6_", NAMES_MODE_REST_AT) == 0) {
		return ConfigGroup_6v6;
	}
	if (strncmp(name, "etf2l_9v9_", NAMES_MODE_REST_AT) == 0) {
		return ConfigGroup_9v9;
	}
	return ConfigGroup_Other;
}

/**
 * The rest of an ETF2L config's name after its format, or after "etf2l_"
 * when it has none: "5cp" of "etf2l_6v6_5cp", "ultiduo" of "etf2l_ultiduo".
 */
stock void Names_Rest(const char[] name, char[] rest, int maxlength) {
	int restAt = Names_Group(name) == ConfigGroup_Other ? NAMES_REST_AT : NAMES_MODE_REST_AT;
	strcopy(rest, maxlength, name[restAt]);
}

/**
 * The format in an ETF2L config's name, such as "6v6" of "etf2l_6v6_5cp".
 *
 * @return          False when the name has no format (ConfigGroup_Other).
 */
stock bool Names_Format(const char[] name, char[] format, int maxlength) {
	if (Names_Group(name) == ConfigGroup_Other) {
		return false;
	}
	strcopy(format, maxlength, name[NAMES_REST_AT]);
	if (maxlength > NAMES_FORMAT_LENGTH) {
		format[NAMES_FORMAT_LENGTH] = '\0';
	}
	return true;
}

/** Joins the first names of a list with ", ", with "..." when there are more. */
stock void Names_Join(ArrayList names, int most, char[] buffer, int maxlength) {
	buffer[0] = '\0';
	int count = names.Length < most ? names.Length : most;
	for (int i = 0; i < count; i++) {
		char name[CONFIG_NAME_LENGTH];
		names.GetString(i, name, sizeof(name));
		if (i > 0) {
			StrCat(buffer, maxlength, ", ");
		}
		StrCat(buffer, maxlength, name);
	}
	if (names.Length > count) {
		StrCat(buffer, maxlength, ", ...");
	}
}

/** Removes a name from a list of names, when it is there. */
stock void Names_Remove(ArrayList names, const char[] name) {
	int index = names.FindString(name);
	if (index != -1) {
		names.Erase(index);
	}
}

stock void Names_LowerCase(char[] text) {
	for (int i = 0; text[i] != '\0'; i++) {
		text[i] = CharToLower(text[i]);
	}
}
