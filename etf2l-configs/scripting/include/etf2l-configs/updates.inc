/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What an update changed: the commits since the revision the admins were
 * last told of, telling them, and the time of the newest change of the
 * deployed configs.
 *
 * Part of etf2l-configs.sp, included at its end: it uses the plugin's
 * defines and globals.
 */

#if defined _etf2l_configs_updates_included
#endinput
#endif
#define _etf2l_configs_updates_included

// ---------------------------------------------------------------- commits

/**
 * Gets the commits asked for with Updates_RequestCommits, as their times and
 * summaries, newest first; both are null when the history could not be
 * read. They are deleted after it returns.
 */
typedef CommitsCallback = function void (ArrayList times, ArrayList summaries, any data);

/**
 * Asks for the commits that changed configs/ and are in newRevision but not
 * in oldRevision, newest first. Merge commits are not among them: the log of
 * a path leaves out a commit whose path is the same as in one of its
 * parents, which a merge's is.
 */
void Updates_RequestCommits(const char[] oldRevision, const char[] newRevision, CommitsCallback callback, any data) {
	DataPack pack = new DataPack();
	pack.WriteFunction(callback);
	pack.WriteCell(data);
	pack.WriteString(oldRevision);
	g_Repo.Log(newRevision, OnNewLog, pack, REPO_DIR, MAX_LOG_COMMITS);
}

static void OnNewLog(GitStatus status, GitCommitList commits, const char[] error, DataPack pack) {
	pack.Reset();
	pack.ReadFunction();
	pack.ReadCell();
	char oldRevision[SHA_LENGTH];
	pack.ReadString(oldRevision, sizeof(oldRevision));
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot read the history of the ETF2L configs: %s", escapedError);
		DeliverCommits(pack, null, null);
		return;
	}
	pack.WriteCell(commits);
	g_Repo.Log(oldRevision, OnOldLog, pack, REPO_DIR, MAX_LOG_COMMITS);
}

static void OnOldLog(GitStatus status, GitCommitList oldCommits, const char[] error, DataPack pack) {
	pack.Reset();
	pack.ReadFunction();
	pack.ReadCell();
	char oldRevision[SHA_LENGTH];
	pack.ReadString(oldRevision, sizeof(oldRevision));
	GitCommitList commits = pack.ReadCell();
	if (status != Git_OK) {
		delete commits;
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot read the history of the ETF2L configs before %s: %s", oldRevision, escapedError);
		DeliverCommits(pack, null, null);
		return;
	}

	StringMap known = new StringMap();
	char sha[SHA_LENGTH];
	for (int i = 0; i < oldCommits.Length; i++) {
		oldCommits.GetSha(i, sha, sizeof(sha));
		known.SetValue(sha, true);
	}
	delete oldCommits;

	ArrayList times = new ArrayList();
	ArrayList summaries = new ArrayList(ByteCountToCells(SUMMARY_LENGTH));
	for (int i = 0; i < commits.Length; i++) {
		commits.GetSha(i, sha, sizeof(sha));
		if (known.ContainsKey(sha)) {
			continue;
		}
		char summary[SUMMARY_LENGTH];
		commits.GetSummary(i, summary, sizeof(summary));
		times.Push(commits.GetTime(i));
		summaries.PushString(summary);
	}
	delete known;
	delete commits;
	DeliverCommits(pack, times, summaries);
	delete times;
	delete summaries;
}

/** Calls the callback of a request with its commits, and deletes the request's pack. */
static void DeliverCommits(DataPack pack, ArrayList times, ArrayList summaries) {
	pack.Reset();
	Function callback = pack.ReadFunction();
	any data = pack.ReadCell();
	delete pack;
	Call_StartFunction(null, callback);
	Call_PushCell(times);
	Call_PushCell(summaries);
	Call_PushCell(data);
	Call_Finish();
}

/** Logs the commits of an update just deployed, then tells the admins online. */
void Updates_LogCommits(ArrayList times, ArrayList summaries, any data) {
	for (int i = 0; times != null && i < times.Length; i++) {
		char summary[SUMMARY_LENGTH + ETF2L_ESCAPE_BYTES];
		summaries.GetString(i, summary, sizeof(summary));
		ETF2L_Escape(summary, summary, sizeof(summary));
		char day[32];
		FormatTime(day, sizeof(day), "%Y-%m-%d", times.Get(i));
		ETF2L_LogInfo("  change of %s: %s", day, summary);
	}
	Updates_NotifyAdmins();
}

// ----------------------------------------------------------------- notice

public void OnClientPostAdminCheck(int client) {
	NotifyAdmin(client);
}

/**
 * Tells every admin in game what was deployed since they were last told.
 */
void Updates_NotifyAdmins() {
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client)) {
			NotifyAdmin(client);
		}
	}
}

/**
 * Tells an admin what was deployed since they were last told, and notes it.
 * An admin without a record is noted as told about everything so far. An
 * update is told with its commits, read from the repository: while it is
 * not open, the admin waits for it (repository.inc tells every admin online once it opens).
 */
static void NotifyAdmin(int client) {
	if (IsFakeClient(client) || g_Announced[0] == '\0') {
		return;
	}
	if (!CheckCommandAccess(client, "etf2l_configs_notice", ADMFLAG_GENERIC)) {
		return;
	}
	char steamId[64];
	if (!GetClientAuthId(client, AuthId_Steam2, steamId, sizeof(steamId))) {
		return;
	}

	AdminNews news;
	if (!State_NewsFor(steamId, news)) {
		return;
	}
	bool isWaitingForCommits = !news.isFirstSeen && news.isUpdate && g_Repo == null;
	if (isWaitingForCommits) {
		return;
	}
	State_MarkTold(steamId);
	if (news.isFirstSeen) {
		return;
	}

	if (news.isUpdate) {
		Updates_RequestCommits(news.toldRevision, g_Announced, TellUpdate, GetClientUserId(client));
	}
	if (news.isRepair) {
		char repairedFiles[sizeof(g_RepairedFiles) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(g_RepairedFiles, repairedFiles, sizeof(repairedFiles));
		ETF2L_PrintToChat(client, "{admin}%t", "Repaired", repairedFiles);
	}
}

/**
 * The update notice to an admin, by their userid: the commits in chat, all
 * of them in the console when chat cannot hold them.
 */
static void TellUpdate(ArrayList times, ArrayList summaries, int userid) {
	ETF2LAsker admin;
	ETF2L_AskerInChat(userid, admin);
	if (ETF2L_IsAskerGone(admin)) {
		return;
	}
	int language = ETF2L_GetAskerLanguage(admin);
	char day[32];
	Dates_Day(language, g_DeployedAt, day, sizeof(day));
	if (times == null || times.Length == 0) {
		ETF2L_Answer(admin, "{admin}%t", "Updated without list", day);
		return;
	}
	char heading[ETF2L_ASKER_LINE_LENGTH];
	FormatEx(heading, sizeof(heading), "{admin}%T", "Updated", language, day);
	ArrayList lines = new ArrayList(ByteCountToCells(ETF2L_ASKER_LINE_LENGTH));
	for (int i = 0; i < times.Length; i++) {
		char summary[SUMMARY_LENGTH + ETF2L_ESCAPE_BYTES];
		summaries.GetString(i, summary, sizeof(summary));
		ETF2L_Escape(summary, summary, sizeof(summary));
		Dates_Day(language, times.Get(i), day, sizeof(day));
		char line[ETF2L_ASKER_LINE_LENGTH];
		FormatEx(line, sizeof(line), "{value}%s{default}: %s", day, summary);
		lines.PushString(line);
	}
	ETF2L_AnswerLines(admin, heading, lines);
	delete lines;
}

// ------------------------------------------------------------ last update

/** Asks for the time of the newest change of configs/ in the deployed revision. */
void Updates_RequestDeployedTime() {
	if (g_Repo == null || g_Deployed[0] == '\0') {
		return;
	}
	g_Repo.Log(g_Deployed, OnDeployedTime, _, REPO_DIR, 1);
}

static void OnDeployedTime(GitStatus status, GitCommitList commits, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot read the newest change of the ETF2L configs: %s", escapedError);
		return;
	}
	g_DeployedTime = commits.Length > 0 ? commits.GetTime(0) : 0;
	delete commits;
}
