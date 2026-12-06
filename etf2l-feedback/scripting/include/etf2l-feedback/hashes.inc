/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The SHA-256 of the report's files, through the smcrypto extension, which
 * hashes on its worker thread: the digests arrive on later frames, and
 * Report_OnHashesDone gets them, by path, once every file is hashed, after
 * HASHES_TIMEOUT seconds at the latest or when smcrypto is unloaded. A file
 * that could not be hashed has no digest.
 */

#if defined _etf2l_feedback_hashes_included
#endinput
#endif
#define _etf2l_feedback_hashes_included

#define HASHES_TIMEOUT 15.0

static StringMap s_Digests;
static int s_Pending;
// Counts the runs; callbacks and timers of an earlier run find another
// number and are ignored.
static int s_Run;

// Whether files can be hashed: SourceMod binds the natives of an extension
// loaded after this plugin only when the plugin loads again.
stock bool Hashes_CanHash() {
	return GetFeatureStatus(FeatureType_Native, "Crypto.HashFile") == FeatureStatus_Available;
}

// Hashes the files, paths below the game directory; Hashes_CanHash must be
// true and the list must not be empty.
stock void Hashes_Start(ArrayList paths) {
	s_Run++;
	s_Digests = new StringMap();
	s_Pending = paths.Length;
	for (int i = 0; i < paths.Length; i++) {
		char path[PLATFORM_MAX_PATH];
		paths.GetString(i, path, sizeof(path));
		Crypto.HashFile(CryptoHash_SHA256, path, OnFileHashed, s_Run);
	}
	CreateTimer(HASHES_TIMEOUT, Timer_HashesTimeout, s_Run);
}

// Ends the running hashing with the digests that arrived: smcrypto is gone,
// and its jobs end without callbacks.
stock void Hashes_Abandon() {
	if (s_Digests == null) {
		return;
	}
	Finish();
}

static void OnFileHashed(int job, CryptoError error, const char[] path, const char[] digest, int digestLength,
                         any run) {
	if (run != s_Run || s_Digests == null) {
		return;
	}
	if (error == CryptoError_None) {
		s_Digests.SetString(path, digest);
	}
	s_Pending--;
	if (s_Pending == 0) {
		Finish();
	}
}

static Action Timer_HashesTimeout(Handle timer, any run) {
	if (run == s_Run && s_Digests != null) {
		ETF2L_LogWarning("Hashing the report's files took over %.0f seconds; %d have no SHA-256", HASHES_TIMEOUT,
		                 s_Pending);
		Finish();
	}
	return Plugin_Stop;
}

// Hands the digests over and forgets the run.
static void Finish() {
	StringMap digests = s_Digests;
	s_Digests = null;
	s_Run++;
	Report_OnHashesDone(digests);
}
