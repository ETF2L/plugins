/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The report: what the server runs is read when it is asked for, and the
 * report is written on a later frame: once the files are hashed with
 * SHA-256, else on the next frame. Inside a command ServerCommandEx captures
 * nothing, as the engine runs the commands it queues only after the running
 * one. The report goes to logs/etf2l_feedback_<date>-<time>.txt and, for
 * the server console, to the server console as well; the command answers
 * at once with the file's path. One report is written at a time.
 */

#if defined _etf2l_feedback_report_included
#endinput
#endif
#define _etf2l_feedback_report_included

#define REPORT_STAMP_LENGTH 32

// Whether a report is being written.
static bool s_IsWaiting;
// Who asked, as a user id, 0 for the server console, and the report's file.
static int s_RequesterUserId;
static char s_Path[PLATFORM_MAX_PATH];
// What the server ran when the report was asked for.
static ArrayList s_Plugins;
static StringMap s_Extensions;
static char s_DirectoryError[PLATFORM_MAX_PATH];

/**
 * Writes a report for the client, 0 for the server console.
 */
void Report_Start(int client, bool withHashes) {
	if (s_IsWaiting) {
		ETF2L_Reply(client, "%t", "Report busy");
		return;
	}
	s_RequesterUserId = client == 0 ? 0 : GetClientUserId(client);
	char stamp[REPORT_STAMP_LENGTH];
	FormatTime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S");
	BuildPath(Path_SM, s_Path, sizeof(s_Path), "logs/etf2l_feedback_%s.txt", stamp);
	Tell(client, "Report coming", true);
	s_IsWaiting = true;
	ReadWhatRuns();
	ArrayList paths = CollectPaths();
	if (withHashes && ServerInfo_CanHash() && paths.Length > 0) {
		Hashes_Start(paths);
	} else {
		RequestFrame(Frame_WriteWithoutHashes);
	}
	delete paths;
}

/**
 * The digests of the files arrived; the report is written.
 */
void Report_OnHashesDone(StringMap digests) {
	Finish(digests);
}

static void Frame_WriteWithoutHashes() {
	Finish(new StringMap());
}

static void ReadWhatRuns() {
	delete s_Plugins;
	delete s_Extensions;
	s_Plugins = ServerInfo_ListPlugins();
	s_DirectoryError[0] = '\0';
	char directory[PLATFORM_MAX_PATH];
	if (ServerInfo_ReadExtensionDirectory(directory, sizeof(directory), s_DirectoryError,
	                                      sizeof(s_DirectoryError))) {
		s_Extensions = ServerInfo_FindRunningExtensions(directory);
	} else {
		s_Extensions = new StringMap();
	}
}

// The paths of the plugins' and extensions' files, below the game directory.
static ArrayList CollectPaths() {
	ArrayList paths = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	for (int i = 0; i < s_Plugins.Length; i++) {
		ServerInfoPlugin plugin;
		s_Plugins.GetArray(i, plugin, sizeof(plugin));
		char path[PLATFORM_MAX_PATH];
		BuildPath(Path_SM, path, sizeof(path), "plugins/%s", plugin.file);
		paths.PushString(path);
	}
	StringMapSnapshot names = s_Extensions.Snapshot();
	for (int i = 0; i < names.Length; i++) {
		char name[PLATFORM_MAX_PATH];
		names.GetKey(i, name, sizeof(name));
		char file[PLATFORM_MAX_PATH];
		s_Extensions.GetString(name, file, sizeof(file));
		paths.PushString(file);
	}
	delete names;
	return paths;
}

// Writes the report and tells the one who asked, if still there.
static void Finish(StringMap digests) {
	s_IsWaiting = false;
	ArrayList report = Render(digests);
	delete digests;
	bool isWritten = WriteLines(s_Path, report);
	if (s_RequesterUserId == 0) {
		PrintLines(report);
	}
	delete report;
	if (isWritten) {
		ETF2L_LogInfo("Wrote the report %s", s_Path);
	}
	int client = s_RequesterUserId == 0 ? 0 : GetClientOfUserId(s_RequesterUserId);
	if (s_RequesterUserId != 0 && client == 0) {
		return;
	}
	Tell(client, isWritten ? "Report written" : "Report not written", false);
}

static ArrayList Render(StringMap digests) {
	ArrayList report = Text_NewLines();
	char time[REPORT_STAMP_LENGTH];
	FormatTime(time, sizeof(time), "%Y-%m-%d %H:%M:%S");
	Text_Add(report, "# etf2l-feedback report");
	report.PushString("");
	Text_Add(report, "Written %s by etf2l-feedback %s. Check it for anything private before you post it.", time,
	         PLUGIN_VERSION);
	report.PushString("");
	Text_AddSection(report, "Versions and platform", Sections_Versions());
	Text_AddSection(report, "Game version", Text_CommandOutput("version"));
	Text_AddSection(report, "Plugins", Sections_Plugins(s_Plugins, digests));
	Text_AddSection(report, "Plugins that failed to load", Sections_LoadErrors());
	Text_AddSection(report, "Extensions", Sections_Extensions(s_Extensions, s_DirectoryError, digests));
	Text_AddSection(report, "sm exts list", Text_CommandOutput("sm exts list"));
	Text_AddSection(report, "ETF2L cvars", Sections_Cvars());
	Text_AddSection(report, "ETF2L state", Sections_State());

	char date[REPORT_STAMP_LENGTH];
	FormatTime(date, sizeof(date), "%Y%m%d");
	char log[PLATFORM_MAX_PATH];
	ETF2L_GetSharedLogPath(log, sizeof(log));
	char heading[PLATFORM_MAX_PATH + 32];
	FormatEx(heading, sizeof(heading), "Last %d lines of %s", SECTIONS_LOG_LINES, log);
	Text_AddSection(report, heading, Sections_LogTail(log));
	BuildPath(Path_SM, log, sizeof(log), "logs/errors_%s.log", date);
	FormatEx(heading, sizeof(heading), "Last %d lines of %s", SECTIONS_LOG_LINES, log);
	Text_AddSection(report, heading, Sections_LogTail(log));
	return report;
}

static bool WriteLines(const char[] path, ArrayList lines) {
	File file = OpenFile(path, "w");
	if (file == null) {
		ETF2L_LogError("Cannot write the report %s", path);
		return false;
	}
	for (int i = 0; i < lines.Length; i++) {
		char line[TEXT_LINE_LENGTH];
		lines.GetString(i, line, sizeof(line));
		file.WriteLine("%s", line);
	}
	delete file;
	return true;
}

// The report as it is, without the prefix and color handling of messages.
static void PrintLines(ArrayList lines) {
	for (int i = 0; i < lines.Length; i++) {
		char line[TEXT_LINE_LENGTH];
		lines.GetString(i, line, sizeof(line));
		PrintToServer("%s", line); // no critic (ProhibitRawOutput) - the report is text to paste, not a message
	}
}

// Tells a phrase with the report's path: inCommand in the reply of the
// running command, later in the server console or the player's chat.
static void Tell(int client, const char[] phrase, bool inCommand) {
	char shown[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(s_Path, shown, sizeof(shown));
	if (inCommand) {
		ETF2L_Reply(client, "%t", phrase, shown);
	} else if (client == 0) {
		ETF2L_PrintToServer("%t", phrase, shown);
	} else {
		ETF2L_PrintToChat(client, "%t", phrase, shown);
	}
}
