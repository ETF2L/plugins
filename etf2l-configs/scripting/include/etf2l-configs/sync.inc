/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Syncing: fetching the repository, picking the target revision and
 * handing it to the deployment (deployment.inc), which checks for a match.
 * A sync cut short by a match waits for it to end: it starts again at the
 * next map start, at the next regular sync, or when the match ended or was
 * reset and nobody is left.
 *
 * Part of etf2l-configs.sp, included at its end: it uses the plugin's
 * defines and globals.
 */

#if defined _etf2l_configs_sync_included
#endinput
#endif
#define _etf2l_configs_sync_included

#define RELEASE_MAX_PARTS   8 // numbers of a release name, such as the 3 of "1.0.30"
#define RELEASE_MAX_DIGITS  9 // digits of each number, so that it fits a cell
// The longest release name and its terminator, and one more byte so that a
// longer tag name does not fit and is no release.
#define RELEASE_NAME_LENGTH (RELEASE_MAX_PARTS * (RELEASE_MAX_DIGITS + 1) + 1)

// ------------------------------------------------------------------- sync

/** Starts a sync unless one runs or the repository is not open. */
bool Sync_Start(SyncCause cause) {
	if (g_Syncing || g_Repo == null) {
		return false;
	}
	g_Syncing = true;
	g_Cause = cause;
	g_SyncTarget[0] = '\0';
	g_Repo.Fetch(OnFetched);
	return true;
}

/** Answers the asker of sm_etf2l_configs update when the running sync is theirs; nothing for any other sync. */
void Sync_Answer(const char[] format, any ...) {
	if (g_Cause != Sync_Command || !ETF2L_BeginAnswer(g_SyncAsker)) {
		return;
	}
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 2);
	ETF2L_PrintToAsker(g_SyncAsker, text);
}

/** Ends the sync with an error of git, which the asker of a command is told. */
void Sync_Fail(const char[] error) {
	g_Syncing = false;
	char escapedError[ESCAPED_ERROR_LENGTH];
	ETF2L_Escape(error, escapedError, sizeof(escapedError));
	Sync_Answer("%t", "Update failed", escapedError);
	Sync_TellDone(ETF2LConfigsSync_Failed);
}

/** Ends the sync for a reason of the plugin's own, a phrase without arguments told to the asker of a command. */
void Sync_FailFor(const char[] reason) {
	g_Syncing = false;
	Sync_Answer("%t", reason);
	Sync_TellDone(ETF2LConfigsSync_Failed);
}

/**
 * Tells other plugins how the sync that just ended ended
 * (ETF2LConfigs_OnSyncDone) and keeps it for ETF2LConfigs_GetLastSync.
 */
void Sync_TellDone(ETF2LConfigsSync result) {
	Api_RecordSync(result, g_SyncTarget);
	Call_StartForward(g_OnSyncDone);
	Call_PushCell(result);
	Call_PushString(g_SyncTarget);
	Call_Finish();
}

static void OnFetched(GitStatus status, bool changed, const char[] error, any data) {
	if (status != Git_OK) {
		if (!g_IsFetchFailing) {
			char escapedError[ESCAPED_ERROR_LENGTH];
			ETF2L_Escape(error, escapedError, sizeof(escapedError));
			ETF2L_LogError("Cannot fetch the ETF2L configs (logged once until a fetch works again): %s", escapedError);
		}
		g_IsFetchFailing = true;
		Sync_Fail(error);
		return;
	}
	if (g_IsFetchFailing) {
		ETF2L_LogInfo("Fetching the ETF2L configs works again");
	}
	g_IsFetchFailing = false;
	g_LastFetch = GetTime();

	if (g_CvarReleaseOnly.BoolValue) {
		g_Repo.ListRefs(OnRefs);
	} else {
		g_Repo.Resolve("HEAD", OnHeadResolved);
	}
}

static void OnHeadResolved(GitStatus status, const char[] sha, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot tell the default branch of the ETF2L configs: %s", escapedError);
		Sync_Fail(error);
		return;
	}
	OnTarget(sha);
}

static void OnRefs(GitStatus status, GitRefList refs, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot list the tags of the ETF2L configs: %s", escapedError);
		Sync_Fail(error);
		return;
	}

	int newest = -1;
	char newestName[RELEASE_NAME_LENGTH];
	for (int i = 0; i < refs.Length; i++) {
		if (!refs.IsTag(i)) {
			continue;
		}
		char name[RELEASE_NAME_LENGTH];
		refs.GetName(i, name, sizeof(name));
		if (!IsReleaseName(name)) {
			continue;
		}
		if (newest == -1 || CompareReleases(name, newestName) > 0) {
			newest = i;
			strcopy(newestName, sizeof(newestName), name);
		}
	}
	if (newest == -1) {
		delete refs;
		ETF2L_LogError("The repository of the ETF2L configs has no release tag (sm_etf2l_configs_release_only 1)");
		Sync_FailFor("Update failed no release");
		return;
	}

	char sha[SHA_LENGTH];
	refs.GetSha(newest, sha, sizeof(sha));
	delete refs;
	OnTarget(sha);
}

/**
 * Whether a tag is a release: dotted numbers such as "1.0.30", at most
 * RELEASE_MAX_PARTS of them with at most RELEASE_MAX_DIGITS digits each, so
 * that CompareReleases compares them exactly.
 */
static bool IsReleaseName(const char[] name) {
	int parts = 1;
	int digits = 0;
	for (int i = 0; name[i] != '\0'; i++) {
		if (name[i] != '.') {
			if (!IsCharNumeric(name[i]) || ++digits > RELEASE_MAX_DIGITS) {
				return false;
			}
			continue;
		}
		if (digits == 0 || ++parts > RELEASE_MAX_PARTS) {
			return false;
		}
		digits = 0;
	}
	return digits > 0;
}

/** Compares two release names (IsReleaseName) number by number; a missing number is 0. */
static int CompareReleases(const char[] release, const char[] other) {
	char releaseParts[RELEASE_MAX_PARTS][RELEASE_MAX_DIGITS + 1];
	int releaseCount = ExplodeString(release, ".", releaseParts, sizeof(releaseParts), sizeof(releaseParts[]));
	char otherParts[RELEASE_MAX_PARTS][RELEASE_MAX_DIGITS + 1];
	int otherCount = ExplodeString(other, ".", otherParts, sizeof(otherParts), sizeof(otherParts[]));
	int count = releaseCount > otherCount ? releaseCount : otherCount;
	for (int i = 0; i < count; i++) {
		int releaseNumber = i < releaseCount ? StringToInt(releaseParts[i]) : 0;
		int otherNumber = i < otherCount ? StringToInt(otherParts[i]) : 0;
		if (releaseNumber != otherNumber) {
			return releaseNumber > otherNumber ? 1 : -1;
		}
	}
	return 0;
}

static void OnTarget(const char[] sha) {
	strcopy(g_KnownTarget, sizeof(g_KnownTarget), sha);
	strcopy(g_SyncTarget, sizeof(g_SyncTarget), sha);
	Deployment_Start(sha);
}

// ---------------------------------------------------------------- helpers

// ---------------------------------------------------------- waiting syncs

public void ETF2LTournament_OnEnd(bool endedMidgame) {
	CreateTimer(1.0, Timer_SyncIfEmpty, _, TIMER_FLAG_NO_MAPCHANGE);
}

public void ETF2LTournament_OnReset() {
	CreateTimer(1.0, Timer_SyncIfEmpty, _, TIMER_FLAG_NO_MAPCHANGE);
}

public void OnClientDisconnect_Post(int client) {
	SyncIfEmpty();
}

static Action Timer_SyncIfEmpty(Handle timer) {
	SyncIfEmpty();
	return Plugin_Stop;
}

/** Deploys what waited for a match as soon as nobody is left on the server. */
static void SyncIfEmpty() {
	if (!g_IsWaiting || ClientInfo_CountHumans(ClientPresence_Connected) > 0 || ETF2LTournament.IsInMatch()) {
		return;
	}
	Sync_Start(Sync_Timer);
}
