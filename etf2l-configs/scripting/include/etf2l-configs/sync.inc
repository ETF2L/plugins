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
bool Sync(SyncCause cause) {
	if (g_syncing || g_repo == null) {
		return false;
	}
	g_syncing = true;
	g_cause = cause;
	g_repo.Fetch(OnFetched);
	return true;
}

/** Answers the asker of sm_etf2l_configs update when the running sync is theirs; nothing for any other sync. */
void SyncAnswer(const char[] format, any ...) {
	if (g_cause != Sync_Command || !Asker_BeginAnswer(g_syncAsker)) {
		return;
	}
	char text[ETF2L_MESSAGE_LENGTH];
	VFormat(text, sizeof(text), format, 2);
	Asker_Print(g_syncAsker, text);
}

/** Ends the sync with an error of git, which the asker of a command is told. */
void FailSync(const char[] error) {
	g_syncing = false;
	char escapedError[ESCAPED_ERROR_LENGTH];
	ETF2L_Escape(error, escapedError, sizeof(escapedError));
	SyncAnswer("%t", "Update failed", escapedError);
}

/** Ends the sync for a reason of the plugin's own, a phrase without arguments told to the asker of a command. */
void FailSyncFor(const char[] reason) {
	g_syncing = false;
	SyncAnswer("%t", reason);
}

void OnFetched(GitStatus status, bool changed, const char[] error, any data) {
	if (status != Git_OK) {
		if (!g_isFetchFailing) {
			char escapedError[ESCAPED_ERROR_LENGTH];
			ETF2L_Escape(error, escapedError, sizeof(escapedError));
			ETF2L_LogError("Cannot fetch the ETF2L configs (logged once until a fetch works again): %s", escapedError);
		}
		g_isFetchFailing = true;
		FailSync(error);
		return;
	}
	if (g_isFetchFailing) {
		ETF2L_LogInfo("Fetching the ETF2L configs works again");
	}
	g_isFetchFailing = false;
	g_lastFetch = GetTime();

	if (g_cvReleaseOnly.BoolValue) {
		g_repo.ListRefs(OnRefs);
	} else {
		g_repo.Resolve("HEAD", OnHeadResolved);
	}
}

void OnHeadResolved(GitStatus status, const char[] sha, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot tell the default branch of the ETF2L configs: %s", escapedError);
		FailSync(error);
		return;
	}
	OnTarget(sha);
}

void OnRefs(GitStatus status, GitRefList refs, const char[] error, any data) {
	if (status != Git_OK) {
		char escapedError[ESCAPED_ERROR_LENGTH];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_LogError("Cannot list the tags of the ETF2L configs: %s", escapedError);
		FailSync(error);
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
		FailSyncFor("Update failed no release");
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
bool IsReleaseName(const char[] name) {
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
int CompareReleases(const char[] release, const char[] other) {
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

void OnTarget(const char[] sha) {
	strcopy(g_knownTarget, sizeof(g_knownTarget), sha);
	Deployment_Start(sha);
}

// ---------------------------------------------------------------- helpers

int CountHumans() {
	int humans = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientConnected(client) && !IsFakeClient(client)) {
			humans++;
		}
	}
	return humans;
}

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

Action Timer_SyncIfEmpty(Handle timer) {
	SyncIfEmpty();
	return Plugin_Stop;
}

/** Deploys what waited for a match as soon as nobody is left on the server. */
void SyncIfEmpty() {
	if (!g_isWaiting || CountHumans() > 0 || ETF2LTournament.IsInMatch()) {
		return;
	}
	Sync(Sync_Timer);
}
