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

/** The running status check. */
enum struct StatusCheck {
	bool isRunning;
	ArrayList askers;    /**< Asker: who waits for it */
	ArrayList differing; /**< the files that differ from the repository */
	int files;
	int left;                  /**< files still being compared */
	int time;                  /**< the newest change of configs/ in the revision */
	char revision[SHA_LENGTH]; /**< the deployed revision when the check started */
	bool withMaps;
}

static StatusCheck s_status;

// ----------------------------------------------------------------- status

void Status_Init() {
	s_status.askers = new ArrayList(sizeof(Asker));
	s_status.differing = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
}

/**
 * Compares the managed files on disk with the deployed revision and tells
 * every asker. Nothing is fetched and nothing is replaced. The deployed
 * revision is read once, when the check starts, so that a deployment that
 * finishes meanwhile does not mix two revisions into one answer.
 */
void AskStatus(Asker asker) {
	if (g_repo == null) {
		Answer(asker, "{error}%t", "Repository unavailable");
		FinishStatus(asker);
		return;
	}
	if (g_deployed[0] == '\0') {
		Answer(asker, "{warning}%t", "Status not deployed");
		FinishStatus(asker);
		return;
	}
	s_status.askers.PushArray(asker);
	if (s_status.isRunning) {
		return;
	}
	s_status.isRunning = true;
	strcopy(s_status.revision, sizeof(s_status.revision), g_deployed);
	s_status.withMaps = g_mapsDeployed;
	g_repo.Log(s_status.revision, OnStatusLog, _, REPO_DIR, 1);
}

void OnStatusLog(GitStatus status, GitCommitList commits, const char[] error, any data) {
	if (status != Git_OK) {
		FailStatus(error);
		return;
	}
	s_status.time = commits.Length > 0 ? commits.GetTime(0) : 0;
	// A deployment that finished meanwhile asked for its own time.
	if (StrEqual(s_status.revision, g_deployed)) {
		g_deployedTime = s_status.time;
	}
	delete commits;
	g_repo.ListTree(s_status.revision, OnStatusTree, _, REPO_DIR, false);
}

void OnStatusTree(GitStatus status, GitTree tree, const char[] error, any data) {
	if (status != Git_OK) {
		FailStatus(error);
		return;
	}
	ArrayList names = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	Files_Collect(tree, s_status.withMaps, names);
	delete tree;

	s_status.differing.Clear();
	s_status.files = names.Length;
	s_status.left = names.Length;
	if (s_status.left == 0) {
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
		g_repo.CompareFile(s_status.revision, source, dest, OnStatusCompared, pack);
	}
	delete names;
}

void OnStatusCompared(GitStatus status, GitFileState state, const char[] error, DataPack pack) {
	pack.Reset();
	char name[CONFIG_NAME_LENGTH];
	pack.ReadString(name, sizeof(name));
	delete pack;
	if (status != Git_OK || state != GitFile_Same) {
		s_status.differing.PushString(name);
	}

	if (--s_status.left == 0) {
		TellStatus();
	}
}

void FailStatus(const char[] error) {
	char escapedError[ESCAPED_ERROR_LENGTH];
	ETF2L_Escape(error, escapedError, sizeof(escapedError));
	ETF2L_LogError("Cannot compare the ETF2L configs with the repository: %s", escapedError);
	ArrayList askers = EndCheck();
	Asker asker;
	for (int i = 0; i < askers.Length; i++) {
		askers.GetArray(i, asker);
		Answer(asker, "{error}%t", "Status failed");
		FinishStatus(asker);
	}
	delete askers;
}

/** Ends the running status check before anyone is told; its askers, a list to delete. */
ArrayList EndCheck() {
	ArrayList askers = s_status.askers.Clone();
	s_status.askers.Clear();
	s_status.isRunning = false;
	return askers;
}

void TellStatus() {
	s_status.differing.Sort(Sort_Ascending, Sort_String);
	char names[ANSWERS_NAMES_LENGTH + ETF2L_ESCAPE_BYTES];
	Names_Join(s_status.differing, MAX_LISTED_FILES, names, ANSWERS_NAMES_LENGTH);
	ETF2L_Escape(names, names, sizeof(names));
	bool isUpdateWaiting = g_isWaiting && !StrEqual(g_knownTarget, s_status.revision);
	int differing = s_status.differing.Length;

	ArrayList askers = EndCheck();
	Asker asker;
	for (int i = 0; i < askers.Length; i++) {
		askers.GetArray(i, asker);
		if (IsAskerGone(asker)) {
			continue;
		}
		int target = AskerLanguage(asker);

		if (differing > 0) {
			Answer(asker, "{warning}%t", "Status differs", differing, s_status.files, names);
		} else {
			char day[32];
			Dates_Day(target, s_status.time, day, sizeof(day));
			char fetched[64];
			Dates_Ago(target, g_lastFetch, fetched, sizeof(fetched));
			Answer(asker, "{success}%t", "Status current", day, s_status.files, fetched);
		}
		if (isUpdateWaiting) {
			Answer(asker, "{muted}%t", "Status waiting");
		}
		if (g_isUnmounted) {
			Answer(asker, "{warning}%t", "Restart needed");
		}
		FinishStatus(asker);
	}
	delete askers;
}

/** Verify: the status, then the settings check of the last ETF2L config when one ran. */
void Verify(Asker asker) {
	asker.thenCheck = true;
	AskStatus(asker);
}

/** What follows the status for its asker. */
void FinishStatus(Asker asker) {
	if (asker.thenCheck && g_lastExec[0] != '\0') {
		CheckSettings(asker, "");
	}
}

// -------------------------------------------------------------- changelog

/** Lists the newest changes of configs/ in the deployed revision, newest first. */
void AskChangelog(Asker asker, int count) {
	if (g_repo == null) {
		Answer(asker, "{error}%t", "Repository unavailable");
		return;
	}
	if (g_deployed[0] == '\0') {
		Answer(asker, "{warning}%t", "Status not deployed");
		return;
	}
	DataPack pack = new DataPack();
	Asker_Write(asker, pack);
	pack.WriteString(g_deployed);
	g_repo.Log(g_deployed, OnChangelog, pack, REPO_DIR, count);
}

void OnChangelog(GitStatus status, GitCommitList commits, const char[] error, DataPack pack) {
	pack.Reset();
	Asker asker;
	Asker_Read(pack, asker);
	char revision[SHA_LENGTH];
	pack.ReadString(revision, sizeof(revision));
	delete pack;
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot read the history of the ETF2L configs: %s", escapedError);
		Answer(asker, "{error}%t", "Changelog failed");
		return;
	}
	if (commits.Length == 0) {
		delete commits;
		Answer(asker, "{muted}%t", "Changelog empty");
		return;
	}

	int language = AskerLanguage(asker);
	ArrayList lines = new ArrayList(ByteCountToCells(ANSWER_LINE_LENGTH));
	for (int i = 0; i < commits.Length; i++) {
		char summary[SUMMARY_LENGTH + ETF2L_ESCAPE_BYTES];
		commits.GetSummary(i, summary, sizeof(summary) - ETF2L_ESCAPE_BYTES);
		ETF2L_Escape(summary, summary, sizeof(summary));
		char date[32];
		Dates_Date(language, commits.GetTime(i), date, sizeof(date));
		char line[ANSWER_LINE_LENGTH];
		FormatEx(line, sizeof(line), "%s: %s", date, summary);
		lines.PushString(line);
	}
	delete commits;

	char heading[ANSWER_LINE_LENGTH];
	FormatEx(heading, sizeof(heading), "%T", "Changelog header", language);
	AnswerLines(asker, heading, lines);
	delete lines;
	if (g_isWaiting && !StrEqual(g_knownTarget, revision)) {
		Answer(asker, "{muted}%t", "Status waiting");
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
void CheckSettings(Asker asker, const char[] requested) {
	char config[CONFIG_NAME_LENGTH];
	if (requested[0] != '\0') {
		Names_FromRequest(requested, config, sizeof(config));
	} else {
		strcopy(config, sizeof(config), g_lastExec);
	}
	if (config[0] == '\0') {
		Answer(asker, "{warning}%t", "Check no config");
		return;
	}
	if (!Names_IsEtf2lConfig(config)) {
		char escapedConfig[CONFIG_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(requested, escapedConfig, sizeof(escapedConfig));
		Answer(asker, "{warning}%t", "Check not etf2l", escapedConfig);
		return;
	}
	char file[CONFIG_NAME_LENGTH];
	Settings_ConfigFile(config, file, sizeof(file));

	SettingsReading reading;
	Settings_Begin(reading);
	if (!Settings_Read(config, reading, Names_IsEtf2lConfig)) {
		Settings_End(reading);
		Answer(asker, "{error}%t", "Check not found", file);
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

void TellCheck(Asker asker, const char[] file, int cvars, ArrayList differences, ArrayList unknown,
               SettingsReading reading) {
	if (differences.Length == 0) {
		Answer(asker, "{success}%t", "Check matches", file, cvars);
	} else {
		char heading[ANSWER_LINE_LENGTH];
		FormatEx(heading, sizeof(heading), "%T", "Check differs", AskerLanguage(asker), file, differences.Length,
		         cvars);
		ArrayList lines = DescribeDifferences(asker, differences);
		AnswerLines(asker, heading, lines);
		delete lines;
	}

	char names[ANSWERS_NAMES_LENGTH + ETF2L_ESCAPE_BYTES];
	if (unknown.Length > 0) {
		Names_Join(unknown, MAX_LISTED_FILES, names, ANSWERS_NAMES_LENGTH);
		ETF2L_Escape(names, names, sizeof(names));
		Answer(asker, "{warning}%t", "Check unknown", unknown.Length, names);
	}
	// etf2l_custom.cfg is the owner's to have or not, and never compared.
	Names_Remove(reading.missing, CUSTOM_CONFIG);
	Names_Remove(reading.skipped, CUSTOM_CONFIG);
	if (reading.missing.Length > 0) {
		Names_Join(reading.missing, MAX_LISTED_FILES, names, ANSWERS_NAMES_LENGTH);
		ETF2L_Escape(names, names, sizeof(names));
		Answer(asker, "{warning}%t", "Check missing", names);
	}
	if (reading.skipped.Length > 0) {
		Names_Join(reading.skipped, MAX_LISTED_FILES, names, ANSWERS_NAMES_LENGTH);
		ETF2L_Escape(names, names, sizeof(names));
		Answer(asker, "{muted}%t", "Check skipped", names);
	}
	if (reading.isTooDeep) {
		Answer(asker, "{warning}%t", "Check too deep", SETTINGS_MAX_DEPTH);
	}
}

/** One line per difference, in the asker's language; a list to delete. */
ArrayList DescribeDifferences(Asker asker, ArrayList differences) {
	int language = AskerLanguage(asker);
	ArrayList lines = new ArrayList(ByteCountToCells(ANSWER_LINE_LENGTH));
	char line[ANSWER_LINE_LENGTH];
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
