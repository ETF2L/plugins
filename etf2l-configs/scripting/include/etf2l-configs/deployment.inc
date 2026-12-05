/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Deploying the target revision of a sync: writing its managed files that
 * differ, one after the other, deleting the ones no longer managed, and
 * finishing with one outcome (first deployment, update, repair, maps switch
 * or nothing) that is recorded, logged, told and applied. Every check for a
 * match of a deployment is here: before it starts, before files are
 * deleted, before every file is written and before it is finished; a match
 * cuts it short, the sync waits, and it is finished after the match. A
 * deployment whose files could not all be written is not recorded and is
 * tried again at the next sync.
 *
 * Everything git does is answered on a later frame: Deployment_Start ->
 * OnNewTree -> OnDeployedTree -> OnLeftoverTree -> OnFileWritten (once per
 * file) -> FinishDeployment.
 *
 * Part of etf2l-configs.sp, included at its end: it uses the plugin's
 * defines and globals.
 */

#if defined _etf2l_configs_deployment_included
#endinput
#endif
#define _etf2l_configs_deployment_included

/** What a finished deployment was. */
enum DeploymentOutcome {
	DeploymentOutcome_Nothing = 0, /**< the deployed revision stayed and no file changed */
	DeploymentOutcome_First,       /**< nothing was deployed before */
	DeploymentOutcome_Update,      /**< another revision than the deployed one, changed files or not */
	DeploymentOutcome_Repair,      /**< the deployed revision stayed and diverged files were replaced */
	DeploymentOutcome_MapsSwitch   /**< the deployed revision stayed, the map configs were switched, files changed */
};

/** The running deployment. */
enum struct Deployment {
	char target[SHA_LENGTH];
	bool withMaps;      /**< whether the map configs are managed files */
	ArrayList files;    /**< the managed files of the target */
	ArrayList written;  /**< the files written, also by an unfinished deployment it carries over */
	ArrayList deleted;  /**< the files deleted, also by an unfinished deployment it carries over */
	ArrayList failures; /**< "<name>: <error>" of the files this attempt could not write */
}

static Deployment s_running;

// A deployment that touched the disk and did not finish (cut short by a
// match or a failed write): its written and deleted files carry over to the
// next deployment, and when that one has another target the files of the
// unfinished one that it has not are deleted too (the leftover).
static char s_unfinished[SHA_LENGTH];
static bool s_unfinishedMaps;
static char s_leftover[SHA_LENGTH];
static bool s_leftoverMaps;
static char s_failureLogged[SHA_LENGTH];    // the target whose failed writes were logged
static char s_unwritableLogged[SHA_LENGTH]; // the target whose unwritable names were logged

void Deployment_Init() {
	s_running.files = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	s_running.written = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	s_running.deleted = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	s_running.failures = new ArrayList(ByteCountToCells(FAILURE_LENGTH));
}

/**
 * What a finished deployment was, from the revision and map configs on disk
 * before it and the number of files it wrote and deleted.
 */
stock DeploymentOutcome Deployment_Outcome(const char[] deployed, bool mapsDeployed, const char[] target,
                                           bool withMaps, int changes) {
	if (deployed[0] == '\0') {
		return DeploymentOutcome_First;
	}
	if (!StrEqual(deployed, target)) {
		return DeploymentOutcome_Update;
	}
	if (changes == 0) {
		return DeploymentOutcome_Nothing;
	}
	if (mapsDeployed != withMaps) {
		return DeploymentOutcome_MapsSwitch;
	}
	return DeploymentOutcome_Repair;
}

/** Deploys the target of the running sync, unless a match runs: the sync waits then. */
void Deployment_Start(const char[] target) {
	if (WaitIfInMatch()) {
		return;
	}
	g_isWaiting = false;
	strcopy(s_running.target, sizeof(s_running.target), target);
	s_running.withMaps = g_cvMaps.BoolValue;
	g_repo.ListTree(s_running.target, OnNewTree, _, REPO_DIR, false);
}

/**
 * Cuts the running sync short when a match runs: it is waiting then, and
 * what it did not deploy yet is deployed after the match.
 *
 * @return  Whether a match runs and the sync was cut short.
 */
static bool WaitIfInMatch() {
	if (!ETF2LTournament.IsInMatch()) {
		return false;
	}
	g_isWaiting = true;
	g_syncing = false;
	SyncAnswer("%t", "Update interrupted");
	return true;
}

/** Warns once per target about the managed files whose names cannot be written. */
static void LogUnwritable(ArrayList unwritable) {
	if (unwritable.Length == 0 || StrEqual(s_unwritableLogged, s_running.target)) {
		return;
	}
	strcopy(s_unwritableLogged, sizeof(s_unwritableLogged), s_running.target);
	ETF2L_LogWarning("The ETF2L configs at %s have %d files that are not written, as their names have a backslash "
	                 ... "or %d characters or more (logged once for this revision):",
	                 s_running.target, unwritable.Length, CONFIG_NAME_LENGTH);
	for (int i = 0; i < unwritable.Length; i++) {
		char path[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		unwritable.GetString(i, path, sizeof(path));
		ETF2L_Escape(path, path, sizeof(path));
		ETF2L_LogWarning("  not written: %s", path);
	}
}

void OnNewTree(GitStatus status, GitTree tree, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot list the ETF2L configs at %s: %s", s_running.target, escapedError);
		FailSync(error);
		return;
	}
	ArrayList unwritable = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	Files_Collect(tree, s_running.withMaps, s_running.files, unwritable);
	delete tree;
	LogUnwritable(unwritable);
	delete unwritable;
	if (s_running.files.Length == 0) {
		ETF2L_LogError("The ETF2L configs have no managed file at %s", s_running.target);
		FailSyncFor("Update failed no files");
		return;
	}
	if (WaitIfInMatch()) {
		return;
	}
	BeginDeployment();

	bool mayHaveOldFiles = g_deployed[0] != '\0'
		&& (!StrEqual(g_deployed, s_running.target) || g_mapsDeployed != s_running.withMaps);
	if (mayHaveOldFiles) {
		g_repo.ListTree(g_deployed, OnDeployedTree, _, REPO_DIR, false);
		return;
	}
	DeleteLeftoverFiles();
}

/**
 * Makes the target the unfinished deployment until it finishes. The written
 * and deleted files of an unfinished one carry over; when that one had
 * another target, it is the leftover whose files the target has not are
 * deleted.
 */
static void BeginDeployment() {
	bool isResumed = s_unfinished[0] != '\0';
	if (!isResumed) {
		s_running.written.Clear();
		s_running.deleted.Clear();
	}
	// A pending leftover is kept: files are only written once it is deleted,
	// so the unfinished deployment after it wrote nothing.
	bool isOtherTarget = !StrEqual(s_unfinished, s_running.target) || s_unfinishedMaps != s_running.withMaps;
	bool isLeftoverPending = s_leftover[0] != '\0';
	if (isResumed && isOtherTarget && !isLeftoverPending) {
		strcopy(s_leftover, sizeof(s_leftover), s_unfinished);
		s_leftoverMaps = s_unfinishedMaps;
	}
	strcopy(s_unfinished, sizeof(s_unfinished), s_running.target);
	s_unfinishedMaps = s_running.withMaps;
}

/** Deletes what the deployed revision had as managed files and the target has not. */
void OnDeployedTree(GitStatus status, GitTree tree, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot list the ETF2L configs at the deployed revision %s, no old file is deleted: %s",
		               g_deployed, escapedError);
		DeleteLeftoverFiles();
		return;
	}
	if (WaitIfInMatch()) {
		delete tree;
		return;
	}
	DeleteDropped(tree, g_mapsDeployed);
	delete tree;
	DeleteLeftoverFiles();
}

/** Deletes what an unfinished deployment to another target wrote and the target has not. */
static void DeleteLeftoverFiles() {
	if (s_leftover[0] == '\0') {
		WriteNextFile(0);
		return;
	}
	g_repo.ListTree(s_leftover, OnLeftoverTree, _, REPO_DIR, false);
}

void OnLeftoverTree(GitStatus status, GitTree tree, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot list the ETF2L configs at %s, which a deployment did not finish, none of its files is "
		               ... "deleted: %s", s_leftover, escapedError);
		s_leftover[0] = '\0';
		WriteNextFile(0);
		return;
	}
	if (WaitIfInMatch()) {
		delete tree;
		return;
	}
	DeleteDropped(tree, s_leftoverMaps);
	delete tree;
	s_leftover[0] = '\0';
	WriteNextFile(0);
}

/** Deletes the managed files of a listing of configs/ that the target has not. */
static void DeleteDropped(GitTree tree, bool withMaps) {
	ArrayList oldFiles = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	Files_Collect(tree, withMaps, oldFiles);
	for (int i = 0; i < oldFiles.Length; i++) {
		char name[CONFIG_NAME_LENGTH];
		oldFiles.GetString(i, name, sizeof(name));
		if (s_running.files.FindString(name) != -1) {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		Files_ServerPath(name, path, sizeof(path));
		if (!FileExists(path)) {
			continue;
		}
		if (DeleteFile(path)) {
			NoteChange(s_running.deleted, s_running.written, name);
		} else {
			char escapedPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
			ETF2L_Escape(path, escapedPath, sizeof(escapedPath));
			ETF2L_LogError("Cannot delete %s, which the ETF2L configs no longer have", escapedPath);
		}
	}
	delete oldFiles;
}

/** Notes a file as changed one way, once, and no longer as changed the other way. */
static void NoteChange(ArrayList changed, ArrayList undone, const char[] name) {
	Names_Remove(undone, name);
	if (changed.FindString(name) == -1) {
		changed.PushString(name);
	}
}

/**
 * Writes the managed files of the target one after the other, so that a
 * match that starts in between stops the deployment before the next file. A
 * file that fails is noted and the others are written still.
 */
static void WriteNextFile(int index) {
	if (index == 0) {
		s_running.failures.Clear();
	}
	if (index == s_running.files.Length) {
		FinishDeployment();
		return;
	}
	if (WaitIfInMatch()) {
		return;
	}
	char name[CONFIG_NAME_LENGTH];
	s_running.files.GetString(index, name, sizeof(name));
	char source[PLATFORM_MAX_PATH];
	Files_RepoPath(name, source, sizeof(source));
	char dest[PLATFORM_MAX_PATH];
	Files_ServerPath(name, dest, sizeof(dest));
	g_repo.WriteFile(s_running.target, source, dest, OnFileWritten, index);
}

void OnFileWritten(GitStatus status, GitChanges changes, const char[] error, any index) {
	char name[CONFIG_NAME_LENGTH];
	s_running.files.GetString(index, name, sizeof(name));
	// The changes come also with a failure and are always deleted.
	if (status != Git_OK) {
		char failure[FAILURE_LENGTH];
		FormatEx(failure, sizeof(failure), "%s: %s", name, error);
		s_running.failures.PushString(failure);
	} else if (changes.Length > 0) {
		NoteChange(s_running.written, s_running.deleted, name);
	}
	delete changes;
	WriteNextFile(index + 1);
}

/**
 * Ends a deployment some of whose files could not be written: the others
 * stay written, the target is not recorded as deployed, nothing is executed
 * again and the next sync tries again. The files are logged once per target.
 */
static void FailDeployment() {
	if (!StrEqual(s_failureLogged, s_running.target)) {
		ETF2L_LogError("Cannot write %d of the ETF2L configs at %s, the others are written: the server has files of "
		               ... "two revisions until a sync writes them all, tried at every sync (logged once for this "
		               ... "revision)",
		               s_running.failures.Length, s_running.target);
		for (int i = 0; i < s_running.failures.Length; i++) {
			char failure[FAILURE_LENGTH];
			s_running.failures.GetString(i, failure, sizeof(failure));
			char escapedFailure[ESCAPED_ERROR_LENGTH];
			ETF2L_Escape(failure, escapedFailure, sizeof(escapedFailure));
			ETF2L_LogError("  not written: %s", escapedFailure);
		}
		strcopy(s_failureLogged, sizeof(s_failureLogged), s_running.target);
	}
	char first[FAILURE_LENGTH];
	s_running.failures.GetString(0, first, sizeof(first));
	FailSync(first);
}

/** Ends a deployment whose files are all written: its outcome is recorded, logged, told and applied. */
static void FinishDeployment() {
	if (s_running.failures.Length > 0) {
		FailDeployment();
		return;
	}
	if (WaitIfInMatch()) {
		return;
	}
	if (s_failureLogged[0] != '\0') {
		ETF2L_LogInfo("Writing the ETF2L configs works again");
		s_failureLogged[0] = '\0';
	}
	s_unfinished[0] = '\0';
	g_syncing = false;

	int changes = s_running.written.Length + s_running.deleted.Length;
	DeploymentOutcome outcome = Deployment_Outcome(g_deployed, g_mapsDeployed, s_running.target, s_running.withMaps,
	                                               changes);
	// Admins are told about an update that changed a file.
	bool isAnnounced = outcome == DeploymentOutcome_Update && changes > 0;
	char oldRevision[SHA_LENGTH];
	strcopy(oldRevision, sizeof(oldRevision), g_deployed);
	char oldAnnounced[SHA_LENGTH];
	strcopy(oldAnnounced, sizeof(oldAnnounced), g_announced);

	State_RecordDeployment(s_running.target, s_running.withMaps, outcome, isAnnounced, s_running.written);
	LogDeployment(outcome, oldRevision);
	CheckMounted();
	RequestDeployedTime();

	if (isAnnounced) {
		RequestCommits(oldAnnounced, s_running.target, LogUpdateCommits, 0);
	} else if (outcome == DeploymentOutcome_Repair) {
		NotifyAdmins();
	}

	if (changes > 0) {
		ApplyDeployment();
	}
	if (changes > 0) {
		SyncAnswer("%t", "Update done", s_running.written.Length, s_running.deleted.Length);
	} else {
		SyncAnswer("%t", "Update no changes");
	}
}

static void LogDeployment(DeploymentOutcome outcome, const char[] oldRevision) {
	switch (outcome) {
		case DeploymentOutcome_First: {
			ETF2L_LogInfo("First deployment of the ETF2L configs at %s to %s: %d of %d files written",
			              s_running.target, DEST_DIR, s_running.written.Length, s_running.files.Length);
		}
		case DeploymentOutcome_Update: {
			ETF2L_LogInfo("ETF2L configs updated from %s to %s: %d files written, %d deleted",
			              oldRevision, s_running.target, s_running.written.Length, s_running.deleted.Length);
		}
		case DeploymentOutcome_Repair: {
			ETF2L_LogInfo("ETF2L configs repaired: %d files differed from %s and were replaced",
			              s_running.written.Length, s_running.target);
		}
		case DeploymentOutcome_MapsSwitch: {
			ETF2L_LogInfo("ETF2L map configs %s: %d files written, %d deleted",
			              s_running.withMaps ? "turned on" : "turned off", s_running.written.Length,
			              s_running.deleted.Length);
		}
	}

	char name[CONFIG_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
	for (int i = 0; i < s_running.written.Length; i++) {
		s_running.written.GetString(i, name, sizeof(name));
		ETF2L_Escape(name, name, sizeof(name));
		ETF2L_LogInfo("  written: %s", name);
	}
	for (int i = 0; i < s_running.deleted.Length; i++) {
		s_running.deleted.GetString(i, name, sizeof(name));
		ETF2L_Escape(name, name, sizeof(name));
		ETF2L_LogInfo("  deleted: %s", name);
	}
}

/** Notes whether the game finds the deployed files through its search paths. */
static void CheckMounted() {
	char name[CONFIG_NAME_LENGTH];
	s_running.files.GetString(0, name, sizeof(name));
	bool isUnmounted = !Files_IsMounted(name);
	if (isUnmounted && !g_isUnmounted) {
		ETF2L_LogError("The game does not find the ETF2L configs in %s: the directory tf/custom/etf2l/ did not exist "
		               ... "when the server started. Restart the server once.", DEST_DIR);
	}
	g_isUnmounted = isUnmounted;
}

/** Makes the server use the files just deployed. */
static void ApplyDeployment() {
	bool hasRunConfig = g_lastExec[0] != '\0';
	// The game does not see the files until a restart (CheckMounted logged it).
	if (!hasRunConfig || g_isUnmounted) {
		return;
	}
	if (g_cause == Sync_Command || CountHumans() > 0) {
		ETF2L_LogInfo("Executing %s again", g_lastExec);
		ServerCommand("exec %s", g_lastExec);
		return;
	}
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	char escapedMap[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(map, escapedMap, sizeof(escapedMap));
	ETF2L_LogInfo("No players on the server, reloading %s", escapedMap);
	ForceChangeLevel(map, "ETF2L configs updated");
}
