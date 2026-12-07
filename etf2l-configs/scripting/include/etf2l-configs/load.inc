/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Loading an ETF2L config: by name or by format for the map's mode, from
 * the command, the panel and, at every map start, sm_etf2l_configs_autoload;
 * and who may load configs and sync now.
 *
 * Part of etf2l-configs.sp, included at its end: it uses the plugin's
 * defines and globals.
 */

#if defined _etf2l_configs_load_included
#endinput
#endif
#define _etf2l_configs_load_included

// The mode of the current map, found once per map.
static MapMode s_MapMode;
static bool s_IsMapModeKnown;
static char s_BadAutoload[FORMAT_LENGTH * 4]; // the invalid autoload value logged last

// ------------------------------------------------------------------- load

/** Forgets the mode of the map that ends. */
void Load_OnMapEnd() {
	s_IsMapModeKnown = false;
}

/** Whether a client may sync now: the config flag, or the override of UPDATE_OVERRIDE. */
bool Load_MayUpdate(int client) {
	return CheckCommandAccess(client, UPDATE_OVERRIDE, ADMFLAG_CONFIG);
}

/** Whether a client may load configs: the config flag, or the override of LOAD_OVERRIDE. */
bool Load_MayLoad(int client) {
	return CheckCommandAccess(client, LOAD_OVERRIDE, ADMFLAG_CONFIG);
}

/** The mode of the current map, found once per map. */
MapMode Load_CurrentMapMode() {
	if (!s_IsMapModeKnown) {
		s_MapMode = Modes_Detect();
		s_IsMapModeKnown = true;
	}
	return s_MapMode;
}

/**
 * The loadable ETF2L config of the current map's mode in a format, such as
 * "etf2l_6v6_5cp"; a mode without a format has one config for every format.
 *
 * @return          False when the mode is unknown or that config is not deployed.
 */
bool Load_ModeConfig(const char[] format, char[] name, int maxlength) {
	char lower[FORMAT_LENGTH];
	strcopy(lower, sizeof(lower), format);
	Strings_ToLowerAscii(lower);
	return Modes_ConfigName(Load_CurrentMapMode(), lower, name, maxlength) && IsLoadable(name);
}

/** Whether a config, named without ".cfg", is a deployed ETF2L config that can be loaded. */
static bool IsLoadable(const char[] name) {
	if (!Names_IsEtf2lConfig(name) || Names_IsBase(name)) {
		return false;
	}
	char file[CONFIG_NAME_LENGTH];
	Settings_ConfigFile(name, file, sizeof(file));
	char path[PLATFORM_MAX_PATH];
	Files_ServerPath(file, path, sizeof(path));
	return FileExists(path);
}

/** Whether the game finds a deployed config, named without ".cfg", where exec looks. */
static bool IsConfigMounted(const char[] name) {
	char file[CONFIG_NAME_LENGTH];
	Settings_ConfigFile(name, file, sizeof(file));
	return Files_IsMounted(file);
}

/** The loadable configs of a group, without ".cfg", sorted; a list to delete. */
ArrayList Load_CollectLoadable(ConfigGroup group) {
	ArrayList names = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	DirectoryListing directory = OpenDirectory(DEST_DIR);
	if (directory == null) {
		return names;
	}
	char file[CONFIG_NAME_LENGTH];
	FileType type;
	while (directory.GetNext(file, sizeof(file), type)) {
		int length = strlen(file);
		bool isConfig = type == FileType_File && length > 4 && StrEqual(file[length - 4], ".cfg");
		if (!isConfig) {
			continue;
		}
		file[length - 4] = '\0';
		if (IsLoadable(file) && Names_Group(file) == group) {
			names.PushString(file);
		}
	}
	delete directory;
	names.Sort(Sort_Ascending, Sort_String);
	return names;
}

/**
 * The phrase of a loadable config's mode, "Mode <rest of the name>".
 *
 * @return          False when there is no such phrase.
 */
static bool ModePhrase(const char[] name, char[] phrase, int maxlength) {
	char rest[CONFIG_NAME_LENGTH];
	Names_Rest(name, rest, sizeof(rest));
	FormatEx(phrase, maxlength, "Mode %s", rest);
	return TranslationPhraseExists(phrase);
}

/**
 * A loadable config as players read it, such as "6v6 - 5cp" or "Ultiduo";
 * withFormat false leaves the format out ("5cp"). The mode's name comes from
 * the phrase "Mode <rest of the name>", else the rest of the name itself.
 */
void Load_ConfigLabel(int language, const char[] name, bool withFormat, char[] label, int maxlength) {
	char mode[CONFIG_NAME_LENGTH];
	if (ModePhrase(name, mode, sizeof(mode))) {
		Format(mode, sizeof(mode), "%T", mode, language);
	} else {
		Names_Rest(name, mode, sizeof(mode));
	}
	char format[FORMAT_LENGTH];
	if (!withFormat || !Names_Format(name, format, sizeof(format))) {
		strcopy(label, maxlength, mode);
		return;
	}
	FormatEx(label, maxlength, "%T", "Format and mode", language, format, mode);
}

/**
 * Loads an ETF2L config for a client: a loadable config, with or without
 * ".cfg", or 6v6 or 9v9 for the config of the map's mode in that format.
 * Told to everyone as SourceMod's admin activity and logged.
 *
 * @return          Whether it was loaded.
 */
bool Load_Config(int client, ETF2LAsker asker, const char[] requested) {
	if (!Load_MayLoad(client)) {
		ETF2L_Answer(asker, "{error}%t", "No Access");
		return false;
	}
	if (ETF2LTournament.IsInMatch()) {
		ETF2L_Answer(asker, "{warning}%t", "Load refused");
		return false;
	}
	char name[CONFIG_NAME_LENGTH];
	if (Names_IsFormat(requested)) {
		if (!Load_ModeConfig(requested, name, sizeof(name))) {
			char map[PLATFORM_MAX_PATH];
			GetCurrentMap(map, sizeof(map));
			GetMapDisplayName(map, map, sizeof(map));
			char escapedMap[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
			ETF2L_Escape(map, escapedMap, sizeof(escapedMap));
			ETF2L_Answer(asker, "{warning}%t", "Load no mode config", requested, escapedMap);
			return false;
		}
	} else {
		Names_FromRequest(requested, name, sizeof(name));
		if (!IsLoadable(name)) {
			char escapedRequest[CONFIG_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
			ETF2L_Escape(requested, escapedRequest, sizeof(escapedRequest));
			ETF2L_Answer(asker, "{error}%t", "Load unknown", escapedRequest);
			return false;
		}
	}
	if (!IsConfigMounted(name)) {
		ETF2L_Answer(asker, "{error}%t", "Restart needed");
		return false;
	}

	ShowLoaded(client, name);
	LogAction(client, -1, "\"%L\" loaded the ETF2L config %s", client, name);
	ServerCommand("exec %s", name);
	return true;
}

/**
 * Tells everyone that a client loaded a config, labelled in each reader's
 * language: the mode's phrase goes into the message as a phrase.
 */
static void ShowLoaded(int client, const char[] name) {
	char mode[CONFIG_NAME_LENGTH];
	if (!ModePhrase(name, mode, sizeof(mode))) {
		// Without a phrase, the label is the same text in every language.
		char label[CONFIG_NAME_LENGTH];
		Load_ConfigLabel(LANG_SERVER, name, true, label, sizeof(label));
		ETF2L_ShowActivity(client, "{success}%t", "Loaded", label);
		return;
	}
	char format[FORMAT_LENGTH];
	if (Names_Format(name, format, sizeof(format))) {
		ETF2L_ShowActivity(client, "{success}%t", "Loaded format and mode", format, mode);
		return;
	}
	ETF2L_ShowActivity(client, "{success}%t", "Loaded mode", mode);
}

/** Loads the ETF2L config of the map's mode in the format of sm_etf2l_configs_autoload. */
void Load_Autoload() {
	char format[sizeof(s_BadAutoload)];
	g_CvarAutoload.GetString(format, sizeof(format));
	if (format[0] == '\0') {
		return;
	}
	if (!Names_IsFormat(format)) {
		if (!StrEqual(format, s_BadAutoload)) {
			char escapedFormat[sizeof(format) + ETF2L_ESCAPE_BYTES];
			ETF2L_Escape(format, escapedFormat, sizeof(escapedFormat));
			ETF2L_LogWarning("sm_etf2l_configs_autoload is \"%s\", which is neither 6v6 nor 9v9; nothing is loaded",
			                 escapedFormat);
			strcopy(s_BadAutoload, sizeof(s_BadAutoload), format);
		}
		return;
	}
	s_BadAutoload[0] = '\0';
	char name[CONFIG_NAME_LENGTH];
	if (!Load_ModeConfig(format, name, sizeof(name))) {
		return;
	}
	if (!IsConfigMounted(name)) {
		ETF2L_LogWarning("Not loading %s (sm_etf2l_configs_autoload %s): the game does not find the ETF2L configs "
		                 ... "until the server is restarted once", name, format);
		return;
	}
	ETF2L_LogInfo("Loading %s (sm_etf2l_configs_autoload %s)", name, format);
	ServerCommand("exec %s", name);
}
