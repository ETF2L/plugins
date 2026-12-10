/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The plugins check: the plugins ETF2L requires run, in the versions it
 * asks for. The list is etf2l_plugins.txt, a file of ETF2L's config
 * repository that the etf2l-configs plugin keeps current like the configs;
 * it is read as the game finds cfg/etf2l_plugins.txt, at every run of the
 * check. A line names a plugin's file and up to VERSION_MAX_CONDITIONS
 * conditions its version must meet (version.inc):
 *
 *   // plugin            versions
 *   etf2l-pause.smx      >=0.9.0
 *   tf2-comp-fixes.smx   >=1.16.0 <2.0.0
 *   afk.smx
 *
 * A file name that does not end in ".smx" (in this case, as names are
 * compared case-sensitively) gets it. A line with a condition that is none,
 * more conditions or a longer file name than a requirement holds, or whose
 * text, without its line ending ("\n" or "\r\n"), is longer than
 * PLUGINS_LINE_LENGTH - 1 bytes, cannot be read. A plugin in a directory
 * below plugins/ counts by its file name. Without the file the check
 * fails.
 */

#if defined _etf2l_preflight_plugins_included
#endinput
#endif
#define _etf2l_preflight_plugins_included

#define PLUGINS_LIST           "cfg/etf2l_plugins.txt"
#define PLUGINS_LINE_LENGTH    256
#define PLUGINS_ENDING_LENGTH  2 // "\r\n"
#define PLUGINS_FILE_LENGTH    64
#define PLUGINS_VERSION_LENGTH 32
#define PLUGINS_EXTENSION      ".smx"

// One line of the list.
enum struct Requirement {
	char file[PLUGINS_FILE_LENGTH];
	char conditionText[PLUGINS_LINE_LENGTH]; // the conditions as the line has them, for messages
	VersionConditions conditions;
}

/**
 * Whether every plugin of the list runs in a version the list allows.
 */
void Plugins_Check(Verdict verdict) {
	File list = OpenFile(PLUGINS_LIST, "r", true, "GAME");
	if (list == null) {
		Verdict_Fail(verdict, "Plugins list missing", PLUGINS_LIST);
		return;
	}
	ArrayList requirements = new ArrayList(sizeof(Requirement));
	int badLine = ReadList(list, requirements);
	delete list;
	if (badLine > 0) {
		Verdict_Fail(verdict, "Plugins list error", PLUGINS_LIST, badLine);
	} else {
		Judge(requirements, verdict);
	}
	delete requirements;
}

// The number of the first line that cannot be read, 0 when all can.
static int ReadList(File list, ArrayList requirements) {
	// Room for the longest text and its line ending. ReadLine hands a longer
	// line out in pieces, the first of which fills the buffer without "\n"
	// and so is too long once its ending is removed.
	char line[PLUGINS_LINE_LENGTH + PLUGINS_ENDING_LENGTH];
	int number;
	while (list.ReadLine(line, sizeof(line))) {
		number++;
		if (RemoveLineEnding(line) > PLUGINS_LINE_LENGTH - 1) {
			return number;
		}
		int comment = StrContains(line, "//");
		if (comment != -1) {
			line[comment] = '\0';
		}
		TrimString(line);
		if (line[0] == '\0') {
			continue;
		}
		Requirement requirement;
		if (!ParseLine(line, requirement)) {
			return number;
		}
		requirements.PushArray(requirement);
	}
	return 0;
}

// Removes the "\n" or "\r\n" that ReadLine keeps, and returns the length of
// the text that is left.
static int RemoveLineEnding(char[] line) {
	int length = strlen(line);
	if (length > 0 && line[length - 1] == '\n') {
		line[--length] = '\0';
	}
	if (length > 0 && line[length - 1] == '\r') {
		line[--length] = '\0';
	}
	return length;
}

// Whether the line names a file and conditions that fit the requirement.
static bool ParseLine(const char[] line, Requirement requirement) {
	char word[PLUGINS_LINE_LENGTH];
	int position = BreakString(line, word, sizeof(word));
	if (!Strings_EndsWith(word, PLUGINS_EXTENSION)) {
		StrCat(word, sizeof(word), PLUGINS_EXTENSION);
	}
	if (strlen(word) >= sizeof(requirement.file)) {
		return false;
	}
	strcopy(requirement.file, sizeof(requirement.file), word);
	if (position == -1) {
		return true;
	}
	strcopy(requirement.conditionText, sizeof(requirement.conditionText), line[position]);
	TrimString(requirement.conditionText);
	while (position != -1) {
		int consumed = BreakString(line[position], word, sizeof(word));
		position = consumed == -1 ? -1 : position + consumed;
		if (!Version_AddCondition(requirement.conditions, word)) {
			return false;
		}
	}
	return true;
}

// Sorts the requirements into met, not running and wrong version, and
// fails for the plugins that do not run first.
static void Judge(ArrayList requirements, Verdict verdict) {
	VerdictList missing;
	VerdictList wrong;
	Requirement requirement;
	for (int i = 0; i < requirements.Length; i++) {
		requirements.GetArray(i, requirement);
		Handle plugin = FindRunningPlugin(requirement.file);
		if (plugin == null) {
			Verdict_AddText(missing, requirement.file);
			continue;
		}
		char version[PLUGINS_VERSION_LENGTH];
		GetPluginInfo(plugin, PlInfo_Version, version, sizeof(version));
		if (Version_Meets(version, requirement.conditions)) {
			continue;
		}
		char entry[PLUGINS_FILE_LENGTH + PLUGINS_VERSION_LENGTH + PLUGINS_LINE_LENGTH];
		FormatEx(entry, sizeof(entry), "%s %s (%s)", requirement.file, version, requirement.conditionText);
		Verdict_AddText(wrong, entry);
	}
	if (missing.count > 0) {
		Verdict_FailWithList(verdict, "Plugins not running", missing);
		return;
	}
	if (wrong.count > 0) {
		Verdict_FailWithList(verdict, "Plugins wrong version", wrong);
		return;
	}
	Verdict_Pass(verdict);
}

static Handle FindRunningPlugin(const char[] file) {
	Handle iterator = GetPluginIterator();
	Handle found;
	while (found == null && MorePlugins(iterator)) {
		Handle plugin = ReadPlugin(iterator);
		char name[PLATFORM_MAX_PATH];
		GetPluginFilename(plugin, name, sizeof(name));
		int slash = FindCharInString(name, '/', true);
		if (StrEqual(name[slash + 1], file) && GetPluginStatus(plugin) == Plugin_Running) {
			found = plugin;
		}
	}
	delete iterator;
	return found;
}
