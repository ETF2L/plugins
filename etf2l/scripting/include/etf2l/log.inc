/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The logs of the ETF2L plugins: each line goes into SourceMod's logs (the
 * error log for errors) with the calling plugin's name, and into the shared
 * file logs/etf2l_<date>.log of all ETF2L plugins, with its level. Lines
 * below the level of the ETF2L plugin's cvar sm_etf2l_log_level are
 * dropped; without the plugin the level is info. A line is the message as a
 * console gets it: the prefix and message without colors, the emotes kept.
 */

#if defined _etf2l_log_included
#endinput
#endif
#define _etf2l_log_included

#include <etf2l/chat>

// ETF2LLogLevel is declared in etf2l.inc, for the native that reads it.
static char s_LevelNames[][] = {"DEBUG", "INFO", "WARNING", "ERROR"};

/**
 * The lowest level that is logged: the ETF2L plugin's while it runs, info
 * otherwise.
 */
stock ETF2LLogLevel ETF2L_GetCurrentLogLevel() {
	if (ETF2L_IsPluginNativeAvailable("ETF2L_GetLogLevel")) {
		return ETF2L_GetLogLevel();
	}
	return ETF2LLog_Info;
}

/**
 * A log level by its name (debug, info, warning, error), whatever its case.
 *
 * @return           False when the name is no level.
 */
stock bool ETF2L_ParseLogLevel(const char[] name, ETF2LLogLevel &level) {
	for (int i = 0; i < sizeof(s_LevelNames); i++) {
		if (StrEqual(name, s_LevelNames[i], false)) {
			level = view_as<ETF2LLogLevel>(i);
			return true;
		}
	}
	return false;
}

/**
 * The path of the shared log file of today.
 */
stock void ETF2L_GetSharedLogPath(char[] path, int maxlength) {
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	BuildPath(Path_SM, path, maxlength, "logs/etf2l_%s.log", date);
}

/**
 * Logs a message, already formatted, at a level.
 */
stock void ETF2L_LogText(ETF2LLogLevel level, const char[] text) {
	if (level < ETF2L_GetCurrentLogLevel()) {
		return;
	}
	char line[ETF2L_MESSAGE_LENGTH * 2];
	ETF2L_FormatPlain(text, line, sizeof(line));
	if (level == ETF2LLog_Error) {
		LogError("%s", line); // no critic (ProhibitRawOutput) - the stock
	} else {
		LogMessage("[%s] %s", s_LevelNames[level], line); // no critic (ProhibitRawOutput) - the stock
	}
	ETF2L_WriteSharedLog(s_LevelNames[level], line);
}

// Appends a line to the shared log file in SourceMod's format, without the
// echo to the server console that LogToFile adds.
static void ETF2L_WriteSharedLog(const char[] levelName, const char[] line) {
	char path[PLATFORM_MAX_PATH];
	ETF2L_GetSharedLogPath(path, sizeof(path));
	File file = OpenFile(path, "a");
	if (file == null) {
		LogError("Cannot open the shared log file %s", path); // no critic (ProhibitRawOutput) - the stock
		return;
	}
	char time[32];
	FormatTime(time, sizeof(time), "%m/%d/%Y - %H:%M:%S");
	char plugin[PLATFORM_MAX_PATH];
	GetPluginFilename(null, plugin, sizeof(plugin));
	file.WriteLine("L %s: [%s] [%s] %s", time, plugin, levelName, line);
	delete file;
}

/**
 * Logs a message for debugging, in the server's language.
 */
stock void ETF2L_LogDebug(const char[] format, any ...) {
	SetGlobalTransTarget(LANG_SERVER);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 2);
	ETF2L_LogText(ETF2LLog_Debug, text);
}

/**
 * Logs a message, in the server's language.
 */
stock void ETF2L_LogInfo(const char[] format, any ...) {
	SetGlobalTransTarget(LANG_SERVER);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 2);
	ETF2L_LogText(ETF2LLog_Info, text);
}

/**
 * Logs a warning, in the server's language.
 */
stock void ETF2L_LogWarning(const char[] format, any ...) {
	SetGlobalTransTarget(LANG_SERVER);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 2);
	ETF2L_LogText(ETF2LLog_Warning, text);
}

/**
 * Logs an error, in the server's language; it also goes into SourceMod's
 * error log.
 */
stock void ETF2L_LogError(const char[] format, any ...) {
	SetGlobalTransTarget(LANG_SERVER);
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 2);
	ETF2L_LogText(ETF2LLog_Error, text);
}
