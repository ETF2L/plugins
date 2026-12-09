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

static Deployment s_Running;

// A deployment that touched the disk and did not finish (cut short by a
// match or a failed write): its written and deleted files carry over to the
// next deployment, and when that one has another target the files of the
// unfinished one that it has not are deleted too (the leftover).
static char s_Unfinished[SHA_LENGTH];
static bool s_UnfinishedMaps;
static char s_Leftover[SHA_LENGTH];
static bool s_LeftoverMaps;
static char s_FailureLogged[SHA_LENGTH];    // the target whose failed writes were logged
static char s_UnwritableLogged[SHA_LENGTH]; // the target whose unwritable names were logged

/**
 * Creates the lists of a deployment.
 */
void Deployment_Init() {
	s_Running.files = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	s_Running.written = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	s_Running.deleted = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	s_Running.failures = new ArrayList(ByteCountToCells(FAILURE_LENGTH));
}

/**
 * What a finished deployment was, from the revision and map configs on disk
 * before it and the number of files it wrote and deleted.
 */
DeploymentOutcome Deployment_Outcome(const char[] deployed, bool mapsDeployed, const char[] target,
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
	g_IsWaiting = false;
	strcopy(s_Running.target, sizeof(s_Running.target), target);
	s_Running.withMaps = g_CvarMaps.BoolValue;
	g_Repo.ListTree(s_Running.target, OnNewTree, _, REPO_DIR, false);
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
	g_IsWaiting = true;
	g_Syncing = false;
	Sync_Answer("%t", "Update interrupted");
	Sync_TellDone(ETF2LConfigsSync_Waiting);
	return true;
}

/** Warns once per target about the managed files whose names cannot be written. */
static void LogUnwritable(ArrayList unwritable) {
	if (unwritable.Length == 0 || StrEqual(s_UnwritableLogged, s_Running.target)) {
		return;
	}
	strcopy(s_UnwritableLogged, sizeof(s_UnwritableLogged), s_Running.target);
	ETF2L_LogWarning("The ETF2L configs at %s have %d files that are not written, as their names have a backslash "
	                 ... "or %d characters or more (logged once for this revision):",
	                 s_Running.target, unwritable.Length, CONFIG_NAME_LENGTH);
	for (int i = 0; i < unwritable.Length; i++) {
		char path[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		unwritable.GetString(i, path, sizeof(path));
		ETF2L_Escape(path, path, sizeof(path));
		ETF2L_LogWarning("  not written: %s", path);
	}
}

static void OnNewTree(GitStatus status, GitTree tree, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot list the ETF2L configs at %s: %s", s_Running.target, escapedError);
		Sync_Fail(error);
		return;
	}
	ArrayList unwritable = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	Files_Collect(tree, s_Running.withMaps, s_Running.files, unwritable);
	delete tree;
	LogUnwritable(unwritable);
	delete unwritable;
	if (s_Running.files.Length == 0) {
		ETF2L_LogError("The ETF2L configs have no managed file at %s", s_Running.target);
		Sync_FailFor("Update failed no files");
		return;
	}
	if (WaitIfInMatch()) {
		return;
	}
	BeginDeployment();

	bool mayHaveOldFiles = g_Deployed[0] != '\0'
		&& (!StrEqual(g_Deployed, s_Running.target) || g_MapsDeployed != s_Running.withMaps);
	if (mayHaveOldFiles) {
		g_Repo.ListTree(g_Deployed, OnDeployedTree, _, REPO_DIR, false);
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
	bool isResumed = s_Unfinished[0] != '\0';
	if (!isResumed) {
		s_Running.written.Clear();
		s_Running.deleted.Clear();
	}
	// A pending leftover is kept: files are only written once it is deleted,
	// so the unfinished deployment after it wrote nothing.
	bool isOtherTarget = !StrEqual(s_Unfinished, s_Running.target) || s_UnfinishedMaps != s_Running.withMaps;
	bool isLeftoverPending = s_Leftover[0] != '\0';
	if (isResumed && isOtherTarget && !isLeftoverPending) {
		strcopy(s_Leftover, sizeof(s_Leftover), s_Unfinished);
		s_LeftoverMaps = s_UnfinishedMaps;
	}
	strcopy(s_Unfinished, sizeof(s_Unfinished), s_Running.target);
	s_UnfinishedMaps = s_Running.withMaps;
}

/** Deletes what the deployed revision had as managed files and the target has not. */
static void OnDeployedTree(GitStatus status, GitTree tree, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot list the ETF2L configs at the deployed revision %s, no old file is deleted: %s",
		               g_Deployed, escapedError);
		DeleteLeftoverFiles();
		return;
	}
	if (WaitIfInMatch()) {
		delete tree;
		return;
	}
	DeleteDropped(tree, g_MapsDeployed);
	delete tree;
	DeleteLeftoverFiles();
}

/** Deletes what an unfinished deployment to another target wrote and the target has not. */
static void DeleteLeftoverFiles() {
	if (s_Leftover[0] == '\0') {
		WriteNextFile(0);
		return;
	}
	g_Repo.ListTree(s_Leftover, OnLeftoverTree, _, REPO_DIR, false);
}

static void OnLeftoverTree(GitStatus status, GitTree tree, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot list the ETF2L configs at %s, which a deployment did not finish, none of its files is "
		               ... "deleted: %s", s_Leftover, escapedError);
		s_Leftover[0] = '\0';
		WriteNextFile(0);
		return;
	}
	if (WaitIfInMatch()) {
		delete tree;
		return;
	}
	DeleteDropped(tree, s_LeftoverMaps);
	delete tree;
	s_Leftover[0] = '\0';
	WriteNextFile(0);
}

/** Deletes the managed files of a listing of configs/ that the target has not. */
static void DeleteDropped(GitTree tree, bool withMaps) {
	ArrayList oldFiles = new ArrayList(ByteCountToCells(CONFIG_NAME_LENGTH));
	Files_Collect(tree, withMaps, oldFiles);
	for (int i = 0; i < oldFiles.Length; i++) {
		char name[CONFIG_NAME_LENGTH];
		oldFiles.GetString(i, name, sizeof(name));
		if (s_Running.files.FindString(name) != -1) {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		Files_ServerPath(name, path, sizeof(path));
		if (!FileExists(path)) {
			continue;
		}
		if (DeleteFile(path)) {
			NoteChange(s_Running.deleted, s_Running.written, name);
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
		s_Running.failures.Clear();
	}
	if (index == s_Running.files.Length) {
		FinishDeployment();
		return;
	}
	if (WaitIfInMatch()) {
		return;
	}
	char name[CONFIG_NAME_LENGTH];
	s_Running.files.GetString(index, name, sizeof(name));
	char source[PLATFORM_MAX_PATH];
	Files_RepoPath(name, source, sizeof(source));
	char dest[PLATFORM_MAX_PATH];
	Files_ServerPath(name, dest, sizeof(dest));
	g_Repo.WriteFile(s_Running.target, source, dest, OnFileWritten, index);
}

static void OnFileWritten(GitStatus status, GitChanges changes, const char[] error, any index) {
	char name[CONFIG_NAME_LENGTH];
	s_Running.files.GetString(index, name, sizeof(name));
	// The changes come also with a failure and are always deleted.
	if (status != Git_OK) {
		char failure[FAILURE_LENGTH];
		FormatEx(failure, sizeof(failure), "%s: %s", name, error);
		s_Running.failures.PushString(failure);
	} else if (changes.Length > 0) {
		NoteChange(s_Running.written, s_Running.deleted, name);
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
	if (!StrEqual(s_FailureLogged, s_Running.target)) {
		ETF2L_LogError("Cannot write %d of the ETF2L configs at %s, the others are written: the server has files of "
		               ... "two revisions until a sync writes them all, tried at every sync (logged once for this "
		               ... "revision)",
		               s_Running.failures.Length, s_Running.target);
		for (int i = 0; i < s_Running.failures.Length; i++) {
			char failure[FAILURE_LENGTH];
			s_Running.failures.GetString(i, failure, sizeof(failure));
			char escapedFailure[ESCAPED_ERROR_LENGTH];
			ETF2L_Escape(failure, escapedFailure, sizeof(escapedFailure));
			ETF2L_LogError("  not written: %s", escapedFailure);
		}
		strcopy(s_FailureLogged, sizeof(s_FailureLogged), s_Running.target);
	}
	char first[FAILURE_LENGTH];
	s_Running.failures.GetString(0, first, sizeof(first));
	Sync_Fail(first);
}

/** Ends a deployment whose files are all written: its outcome is recorded, logged, told and applied. */
static void FinishDeployment() {
	if (s_Running.failures.Length > 0) {
		FailDeployment();
		return;
	}
	if (WaitIfInMatch()) {
		return;
	}
	if (s_FailureLogged[0] != '\0') {
		ETF2L_LogInfo("Writing the ETF2L configs works again");
		s_FailureLogged[0] = '\0';
	}
	s_Unfinished[0] = '\0';
	g_Syncing = false;

	int changes = s_Running.written.Length + s_Running.deleted.Length;
	DeploymentOutcome outcome = Deployment_Outcome(g_Deployed, g_MapsDeployed, s_Running.target, s_Running.withMaps,
	                                               changes);
	// Admins are told about an update that changed a file.
	bool isAnnounced = outcome == DeploymentOutcome_Update && changes > 0;
	char oldRevision[SHA_LENGTH];
	strcopy(oldRevision, sizeof(oldRevision), g_Deployed);
	char oldAnnounced[SHA_LENGTH];
	strcopy(oldAnnounced, sizeof(oldAnnounced), g_Announced);

	State_RecordDeployment(s_Running.target, s_Running.withMaps, outcome, isAnnounced, s_Running.written);
	LogDeployment(outcome, oldRevision);
	CheckMounted();
	Updates_RequestDeployedTime();

	if (isAnnounced) {
		Updates_RequestCommits(oldAnnounced, s_Running.target, Updates_LogCommits, 0);
	} else if (outcome == DeploymentOutcome_Repair) {
		Updates_NotifyAdmins();
	}

	if (changes > 0) {
		ApplyDeployment();
	}
	if (changes > 0) {
		Sync_Answer("%t", "Update done", s_Running.written.Length, s_Running.deleted.Length);
	} else {
		Sync_Answer("%t", "Update no changes");
	}
	Sync_TellDone(ETF2LConfigsSync_Synced);
}

static void LogDeployment(DeploymentOutcome outcome, const char[] oldRevision) {
	switch (outcome) {
		case DeploymentOutcome_First: {
			ETF2L_LogInfo("First deployment of the ETF2L configs at %s to %s: %d of %d files written",
			              s_Running.target, DEST_DIR, s_Running.written.Length, s_Running.files.Length);
		}
		case DeploymentOutcome_Update: {
			ETF2L_LogInfo("ETF2L configs updated from %s to %s: %d files written, %d deleted",
			              oldRevision, s_Running.target, s_Running.written.Length, s_Running.deleted.Length);
		}
		case DeploymentOutcome_Repair: {
			ETF2L_LogInfo("ETF2L configs repaired: %d files differed from %s and were replaced",
			              s_Running.written.Length, s_Running.target);
		}
		case DeploymentOutcome_MapsSwitch: {
			ETF2L_LogInfo("ETF2L map configs %s: %d files written, %d deleted",
			              s_Running.withMaps ? "turned on" : "turned off", s_Running.written.Length,
			              s_Running.deleted.Length);
		}
	}

	char name[CONFIG_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
	for (int i = 0; i < s_Running.written.Length; i++) {
		s_Running.written.GetString(i, name, sizeof(name));
		ETF2L_Escape(name, name, sizeof(name));
		ETF2L_LogInfo("  written: %s", name);
	}
	for (int i = 0; i < s_Running.deleted.Length; i++) {
		s_Running.deleted.GetString(i, name, sizeof(name));
		ETF2L_Escape(name, name, sizeof(name));
		ETF2L_LogInfo("  deleted: %s", name);
	}
}

/** Notes whether the game finds the deployed files through its search paths. */
static void CheckMounted() {
	char name[CONFIG_NAME_LENGTH];
	s_Running.files.GetString(0, name, sizeof(name));
	bool isUnmounted = !Files_IsMounted(name);
	if (isUnmounted && !g_IsUnmounted) {
		ETF2L_LogError("The game does not find the ETF2L configs in %s: the directory tf/custom/etf2l/ did not exist "
		               ... "when the server started. Restart the server once.", DEST_DIR);
	}
	g_IsUnmounted = isUnmounted;
}

/** Makes the server use the files just deployed. */
static void ApplyDeployment() {
	bool hasRunConfig = g_LastExec[0] != '\0';
	// The game does not see the files until a restart (CheckMounted logged it).
	if (!hasRunConfig || g_IsUnmounted) {
		return;
	}
	if (g_Cause == Sync_Command || ClientInfo_CountHumans(ClientPresence_Connected) > 0) {
		ETF2L_LogInfo("Executing %s again", g_LastExec);
		ServerCommand("exec %s", g_LastExec);
		return;
	}
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	char escapedMap[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(map, escapedMap, sizeof(escapedMap));
	ETF2L_LogInfo("No players on the server, reloading %s", escapedMap);
	ForceChangeLevel(map, "ETF2L configs updated");
}
