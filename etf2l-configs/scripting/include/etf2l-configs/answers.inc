/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The answers of sm_etf2l_configs: the status (whether the files match),
 * the changelog of the newest changes, and the check of an ETF2L config's
 * settings against the server's cvars.
 *
 * Part of etf2l-configs.sp, included at its end: it uses the plugin's
 * defines and globals.
 */

#if defined _etf2l_configs_answers_included
#endinput
#endif
#define _etf2l_configs_answers_included

// A list of names in an answer, and room for its escape.
#define ANSWERS_NAMES_LENGTH 256

/**
 * Who waits for the status check: an ETF2LAsker's fields (an enum struct
 * cannot hold another) and whether the settings check of the last ETF2L
 * config follows the status (verify).
 */
enum struct StatusWaiter {
	int userid;
	ReplySource source;
	bool thenCheck;

	void GetAsker(ETF2LAsker asker) {
		asker.userid = this.userid;
		asker.source = this.source;
	}
}

/** The running status check. */
enum struct StatusCheck {
	bool isRunning;
	ArrayList waiters;   /**< StatusWaiter: who waits for it */
	ArrayList differing; /**< the files that differ from the repository */
	int files;
	int left;                  /**< files still being compared */
	int time;                  /**< the newest change of configs/ in the revision */
	char revision[SHA_LENGTH]; /**< the deployed revision when the check started */
	bool withMaps;
}

static StatusCheck s_Status;

// ----------------------------------------------------------------- status

/**
 * Creates the lists of the status check.
 */
void Answers_Init() {
	s_Status.waiters = new ArrayList(sizeof(StatusWaiter));
	s_Status.differing = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
}

/**
 * Compares the managed files on disk with the deployed revision and tells
 * every asker. Nothing is fetched and nothing is replaced. The deployed
 * revision is read once, when the check starts, so that a deployment that
 * finishes meanwhile does not mix two revisions into one answer.
 */
void Answers_AskStatus(ETF2LAsker asker, bool thenCheck = false) {
	if (g_Repo == null) {
		ETF2L_Answer(asker, "{error}%t", "Repository unavailable");
		FinishStatus(asker, thenCheck);
		return;
	}
	if (g_Deployed[0] == '\0') {
		ETF2L_Answer(asker, "{warning}%t", "Status not deployed");
		FinishStatus(asker, thenCheck);
		return;
	}
	StatusWaiter waiter;
	waiter.userid = asker.userid;
	waiter.source = asker.source;
	waiter.thenCheck = thenCheck;
	s_Status.waiters.PushArray(waiter);
	if (s_Status.isRunning) {
		return;
	}
	s_Status.isRunning = true;
	strcopy(s_Status.revision, sizeof(s_Status.revision), g_Deployed);
	s_Status.withMaps = g_MapsDeployed;
	g_Repo.Log(s_Status.revision, OnStatusLog, _, REPO_DIR, 1);
}

static void OnStatusLog(GitStatus status, GitCommitList commits, const char[] error, any data) {
	if (status != Git_OK) {
		FailStatus(error);
		return;
	}
	s_Status.time = commits.Length > 0 ? commits.GetTime(0) : 0;
	// A deployment that finished meanwhile asked for its own time.
	if (StrEqual(s_Status.revision, g_Deployed)) {
		g_DeployedTime = s_Status.time;
	}
	delete commits;
	g_Repo.ListTree(s_Status.revision, OnStatusTree, _, REPO_DIR, false);
}

static void OnStatusTree(GitStatus status, GitTree tree, const char[] error, any data) {
	if (status != Git_OK) {
		FailStatus(error);
		return;
	}
	ArrayList names = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	Files_Collect(tree, s_Status.withMaps, names);
	delete tree;

	s_Status.differing.Clear();
	s_Status.files = names.Length;
	s_Status.left = names.Length;
	if (s_Status.left == 0) {
		delete names;
		FailStatus("no files");
		return;
	}
	for (int i = 0; i < names.Length; i++) {
		char name[CONFIG_NAME_LENGTH];
		names.GetString(i, name, sizeof(name));
		char source[PLATFORM_MAX_PATH];
		Files_RepoPath(name, source, sizeof(source));
		char dest[PLATFORM_MAX_PATH];
		Files_ServerPath(name, dest, sizeof(dest));
		DataPack pack = new DataPack();
		pack.WriteString(name);
		g_Repo.CompareFile(s_Status.revision, source, dest, OnStatusCompared, pack);
	}
	delete names;
}

static void OnStatusCompared(GitStatus status, GitFileState state, const char[] error, DataPack pack) {
	pack.Reset();
	char name[CONFIG_NAME_LENGTH];
	pack.ReadString(name, sizeof(name));
	delete pack;
	if (status != Git_OK || state != GitFile_Same) {
		s_Status.differing.PushString(name);
	}

	if (--s_Status.left == 0) {
		TellStatus();
	}
}

static void FailStatus(const char[] error) {
	char escapedError[ESCAPED_ERROR_LENGTH];
	ETF2L_Escape(error, escapedError, sizeof(escapedError));
	ETF2L_LogError("Cannot compare the ETF2L configs with the repository: %s", escapedError);
	ArrayList waiters = EndCheck();
	for (int i = 0; i < waiters.Length; i++) {
		StatusWaiter waiter;
		waiters.GetArray(i, waiter);
		ETF2LAsker asker;
		waiter.GetAsker(asker);
		ETF2L_Answer(asker, "{error}%t", "Status failed");
		FinishStatus(asker, waiter.thenCheck);
	}
	delete waiters;
}

/** Ends the running status check before anyone is told; its waiters, a list to delete. */
static ArrayList EndCheck() {
	ArrayList waiters = s_Status.waiters.Clone();
	s_Status.waiters.Clear();
	s_Status.isRunning = false;
	return waiters;
}

static void TellStatus() {
	s_Status.differing.Sort(Sort_Ascending, Sort_String);
	char names[ANSWERS_NAMES_LENGTH + ETF2L_ESCAPE_BYTES];
	Names_Join(s_Status.differing, MAX_LISTED_FILES, names, ANSWERS_NAMES_LENGTH);
	ETF2L_Escape(names, names, sizeof(names));
	bool isUpdateWaiting = g_IsWaiting && !StrEqual(g_KnownTarget, s_Status.revision);
	int differing = s_Status.differing.Length;

	ArrayList waiters = EndCheck();
	for (int i = 0; i < waiters.Length; i++) {
		StatusWaiter waiter;
		waiters.GetArray(i, waiter);
		ETF2LAsker asker;
		waiter.GetAsker(asker);
		if (ETF2L_IsAskerGone(asker)) {
			continue;
		}
		int target = ETF2L_GetAskerLanguage(asker);

		if (differing > 0) {
			ETF2L_Answer(asker, "{warning}%t", "Status differs", differing, s_Status.files, names);
		} else {
			char day[32];
			Dates_Day(target, s_Status.time, day, sizeof(day));
			char fetched[64];
			Dates_Ago(target, g_LastFetch, fetched, sizeof(fetched));
			ETF2L_Answer(asker, "{success}%t", "Status current", day, s_Status.files, fetched);
		}
		if (isUpdateWaiting) {
			ETF2L_Answer(asker, "{muted}%t", "Status waiting");
		}
		if (g_IsUnmounted) {
			ETF2L_Answer(asker, "{warning}%t", "Restart needed");
		}
		FinishStatus(asker, waiter.thenCheck);
	}
	delete waiters;
}

/** Verify: the status, then the settings check of the last ETF2L config when one ran. */
void Verify(ETF2LAsker asker) {
	Answers_AskStatus(asker, true);
}

/** What follows the status for its asker: with thenCheck the settings check. */
static void FinishStatus(ETF2LAsker asker, bool thenCheck) {
	if (thenCheck && g_LastExec[0] != '\0') {
		Answers_CheckSettings(asker, "");
	}
}

// -------------------------------------------------------------- changelog

/** Lists the newest changes of configs/ in the deployed revision, newest first. */
void Answers_AskChangelog(ETF2LAsker asker, int count) {
	if (g_Repo == null) {
		ETF2L_Answer(asker, "{error}%t", "Repository unavailable");
		return;
	}
	if (g_Deployed[0] == '\0') {
		ETF2L_Answer(asker, "{warning}%t", "Status not deployed");
		return;
	}
	DataPack pack = new DataPack();
	ETF2L_WriteAsker(asker, pack);
	pack.WriteString(g_Deployed);
	g_Repo.Log(g_Deployed, OnChangelog, pack, REPO_DIR, count);
}

static void OnChangelog(GitStatus status, GitCommitList commits, const char[] error, DataPack pack) {
	pack.Reset();
	ETF2LAsker asker;
	ETF2L_ReadAsker(pack, asker);
	char revision[SHA_LENGTH];
	pack.ReadString(revision, sizeof(revision));
	delete pack;
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot read the history of the ETF2L configs: %s", escapedError);
		ETF2L_Answer(asker, "{error}%t", "Changelog failed");
		return;
	}
	if (commits.Length == 0) {
		delete commits;
		ETF2L_Answer(asker, "{muted}%t", "Changelog empty");
		return;
	}

	int language = ETF2L_GetAskerLanguage(asker);
	ArrayList lines = new ArrayList(ByteCountToCells(ETF2L_ASKER_LINE_LENGTH));
	for (int i = 0; i < commits.Length; i++) {
		char summary[SUMMARY_LENGTH + ETF2L_ESCAPE_BYTES];
		commits.GetSummary(i, summary, sizeof(summary) - ETF2L_ESCAPE_BYTES);
		ETF2L_Escape(summary, summary, sizeof(summary));
		char date[32];
		Dates_Date(language, commits.GetTime(i), date, sizeof(date));
		char line[ETF2L_ASKER_LINE_LENGTH];
		FormatEx(line, sizeof(line), "%s: %s", date, summary);
		lines.PushString(line);
	}
	delete commits;

	char heading[ETF2L_ASKER_LINE_LENGTH];
	FormatEx(heading, sizeof(heading), "%T", "Changelog header", language);
	ETF2L_AnswerLines(asker, heading, lines);
	delete lines;
	if (g_IsWaiting && !StrEqual(g_KnownTarget, revision)) {
		ETF2L_Answer(asker, "{muted}%t", "Status waiting");
	}
}

// ------------------------------------------------------------------ check

/**
 * Compares the values an ETF2L config sets, through every config it
 * executes, with the cvars of the server. Without a config, the last ETF2L
 * config of this map is compared. A named config is taken in any case, as
 * load takes it. Only ETF2L configs can be compared, so that nobody reads
 * the values of the server's other configs.
 */
void Answers_CheckSettings(ETF2LAsker asker, const char[] requested) {
	char config[CONFIG_NAME_LENGTH];
	if (requested[0] != '\0') {
		Names_FromRequest(requested, config, sizeof(config));
	} else {
		strcopy(config, sizeof(config), g_LastExec);
	}
	if (config[0] == '\0') {
		ETF2L_Answer(asker, "{warning}%t", "Check no config");
		return;
	}
	if (!Names_IsEtf2lConfig(config)) {
		char escapedConfig[CONFIG_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(requested, escapedConfig, sizeof(escapedConfig));
		ETF2L_Answer(asker, "{warning}%t", "Check not etf2l", escapedConfig);
		return;
	}
	char file[CONFIG_NAME_LENGTH];
	Settings_ConfigFile(config, file, sizeof(file));

	SettingsReading reading;
	Settings_Begin(reading);
	if (!Settings_Read(config, reading, Names_IsEtf2lConfig)) {
		Settings_End(reading);
		ETF2L_Answer(asker, "{error}%t", "Check not found", file);
		return;
	}
	ArrayList differences = new ArrayList(sizeof(SettingDifference));
	ArrayList unknown = new ArrayList(ByteCountToCells(SETTING_NAME_LENGTH));
	int cvars = Settings_Compare(reading, differences, unknown);
	TellCheck(asker, file, cvars, differences, unknown, reading);
	Settings_End(reading);
	delete differences;
	delete unknown;
}

static void TellCheck(ETF2LAsker asker, const char[] file, int cvars, ArrayList differences, ArrayList unknown,
                      SettingsReading reading) {
	if (differences.Length == 0) {
		ETF2L_Answer(asker, "{success}%t", "Check matches", file, cvars);
	} else {
		char heading[ETF2L_ASKER_LINE_LENGTH];
		FormatEx(heading, sizeof(heading), "%T", "Check differs", ETF2L_GetAskerLanguage(asker), file,
		         differences.Length,
		         cvars);
		ArrayList lines = DescribeDifferences(asker, differences);
		ETF2L_AnswerLines(asker, heading, lines);
		delete lines;
	}

	char names[ANSWERS_NAMES_LENGTH + ETF2L_ESCAPE_BYTES];
	if (unknown.Length > 0) {
		Names_Join(unknown, MAX_LISTED_FILES, names, ANSWERS_NAMES_LENGTH);
		ETF2L_Escape(names, names, sizeof(names));
		ETF2L_Answer(asker, "{warning}%t", "Check unknown", unknown.Length, names);
	}
	// etf2l_custom.cfg is the owner's to have or not, and never compared.
	Names_Remove(reading.missing, CUSTOM_CONFIG);
	Names_Remove(reading.skipped, CUSTOM_CONFIG);
	if (reading.missing.Length > 0) {
		Names_Join(reading.missing, MAX_LISTED_FILES, names, ANSWERS_NAMES_LENGTH);
		ETF2L_Escape(names, names, sizeof(names));
		ETF2L_Answer(asker, "{warning}%t", "Check missing", names);
	}
	if (reading.skipped.Length > 0) {
		Names_Join(reading.skipped, MAX_LISTED_FILES, names, ANSWERS_NAMES_LENGTH);
		ETF2L_Escape(names, names, sizeof(names));
		ETF2L_Answer(asker, "{muted}%t", "Check skipped", names);
	}
	if (reading.isTooDeep) {
		ETF2L_Answer(asker, "{warning}%t", "Check too deep", SETTINGS_MAX_DEPTH);
	}
}

/** One line per difference, in the asker's language; a list to delete. */
static ArrayList DescribeDifferences(ETF2LAsker asker, ArrayList differences) {
	int language = ETF2L_GetAskerLanguage(asker);
	ArrayList lines = new ArrayList(ByteCountToCells(ETF2L_ASKER_LINE_LENGTH));
	char line[ETF2L_ASKER_LINE_LENGTH];
	for (int i = 0; i < differences.Length; i++) {
		SettingDifference difference;
		differences.GetArray(i, difference);
		char name[SETTING_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(difference.name, name, sizeof(name));
		if (difference.isProtected) {
			FormatEx(line, sizeof(line), "%T", "Check value protected", language, name);
			lines.PushString(line);
			continue;
		}
		char actual[SETTING_VALUE_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(difference.actual, actual, sizeof(actual));
		char expected[SETTING_VALUE_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(difference.expected, expected, sizeof(expected));
		FormatEx(line, sizeof(line), "%T", "Check value", language, name, actual, expected);
		lines.PushString(line);
	}
	return lines;
}
