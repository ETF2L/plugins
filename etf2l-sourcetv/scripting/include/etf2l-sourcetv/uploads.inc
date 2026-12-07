/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The uploads to demos.tf, each in up to UPLOAD_MAX_ATTEMPTS upload attempts.
 * An upload is queued with a delay; each attempt sends the demo, or for a
 * compressed demo a temporary .dem smarchive decompresses it to, through the
 * demos.tf adapter (demostf.inc), which answers once with the demo's URL or
 * a problem. A failed attempt is tried again after UPLOAD_RETRY_SECONDS
 * (without an API key or the demo file an upload fails at once); a
 * successful upload is stored with its URL and compressed (compress.inc).
 *
 * An automatic attempt (the first of a match demo's upload, and every
 * retry) that becomes due during a match is parked until
 * ETF2LTournament_OnEnd or ETF2LTournament_OnReset, so that it does not
 * disturb the match; the first attempt of an upload an admin starts is not.
 *
 * This module owns UPLOAD_TEMP_DIRECTORY: the decompressed copies, deleted
 * after their attempt, and the adapter's form and answer files, which it
 * deletes itself. What an unloaded plugin left there is removed at the start.
 */

#if defined _etf2l_sourcetv_uploads_included
#endinput
#endif
#define _etf2l_sourcetv_uploads_included

#include <etf2l-common/tempfiles>

#define UPLOAD_RETRY_SECONDS 30.0
#define UPLOAD_MAX_ATTEMPTS 2
// What went wrong with an upload, escaped for a message or the log.
#define SHOWN_PROBLEM_LENGTH (DEMOSTF_PROBLEM_LENGTH + ETF2L_ESCAPE_BYTES)
#define UPLOAD_TEMP_DIRECTORY "data/etf2l-sourcetv-upload"

// One upload from its queueing until it succeeded or failed for good.
enum struct QueuedUpload {
	char demo[PLATFORM_MAX_PATH];
	// The number of the attempt running or waiting, from 1.
	int attempt;
	// Whether the first attempt waits for a running match: a match demo's
	// upload, not one an admin started.
	bool isAutomatic;
	// The decompressed copy of a compressed demo the attempt sends, below
	// UPLOAD_TEMP_DIRECTORY; empty while it has none.
	char temporary[PLATFORM_MAX_PATH];
}

// The uploads by their id, and their ids by demo path.
StringMap g_QueuedUploads = null;
StringMap g_UploadIdsByDemo = null;
int g_LastUploadId = 0;
int g_TemporaryDemoSequence = 0;
// The ids of the uploads whose attempt waits for the running match to end.
ArrayList g_ParkedUploads = null;

/**
 * Creates the upload queues and removes the temp files an earlier run
 * left.
 */
void Uploads_Init() {
	g_QueuedUploads = new StringMap();
	g_UploadIdsByDemo = new StringMap();
	g_ParkedUploads = new ArrayList();
	RemoveTemporaryFiles();
}

/**
 * Whether the demo is being uploaded.
 */
bool Uploads_IsUploading(const char[] demo) {
	return g_UploadIdsByDemo.ContainsKey(demo);
}

/**
 * Whether any upload runs or waits.
 */
bool Uploads_IsAnyRunning() {
	return g_QueuedUploads.Size > 0;
}

/**
 * Queues the demo's upload; its first attempt starts after delay seconds,
 * for an automatic upload not before the running match is over.
 */
void Uploads_Queue(const char[] demo, float delay, bool isAutomatic) {
	int id = ++g_LastUploadId;
	QueuedUpload upload;
	strcopy(upload.demo, sizeof(upload.demo), demo);
	upload.attempt = 1;
	upload.isAutomatic = isAutomatic;
	WriteQueuedUpload(id, upload);
	g_UploadIdsByDemo.SetValue(demo, id);
	CreateTimer(delay, Timer_StartAttempt, id);
}

/**
 * The match is over (etf2l-tournament-state still shows it as running
 * during its forwards): the parked attempts start.
 */
void Uploads_OnMatchOver() {
	for (int index = 0; index < g_ParkedUploads.Length; index++) {
		int id = g_ParkedUploads.Get(index);
		QueuedUpload upload;
		ReadQueuedUpload(id, upload);
		char shownDemo[SHOWN_PATH_LENGTH];
		ETF2L_Escape(upload.demo, shownDemo, sizeof(shownDemo));
		ETF2L_LogInfo("Match over, starting the waiting upload of %s", shownDemo);
		BeginAttempt(id, upload);
	}
	g_ParkedUploads.Clear();
}

// An automatic attempt due during a match is parked; any other waits until
// the demo is final (waiting.inc).
public Action Timer_StartAttempt(Handle timer, int id) {
	QueuedUpload upload;
	ReadQueuedUpload(id, upload);
	if (IsAutomaticAttempt(upload) && ETF2LTournament.IsInMatch()) {
		g_ParkedUploads.Push(id);
		char shownDemo[SHOWN_PATH_LENGTH];
		ETF2L_Escape(upload.demo, shownDemo, sizeof(shownDemo));
		ETF2L_LogInfo("A match runs, the upload of %s waits until it is over", shownDemo);
		return Plugin_Stop;
	}
	BeginAttempt(id, upload);
	return Plugin_Stop;
}

static bool IsAutomaticAttempt(const QueuedUpload upload) {
	return upload.isAutomatic || upload.attempt > 1;
}

static void BeginAttempt(int id, const QueuedUpload upload) {
	Waiting_WhenDemoIsFinal(upload.demo, StartAttempt, id);
}

static void StartAttempt(const char[] demo, any id) {
	QueuedUpload upload;
	ReadQueuedUpload(id, upload);
	char apiKey[128];
	g_CvarApiKey.GetString(apiKey, sizeof(apiKey));
	if (apiKey[0] == '\0') {
		FailUpload(id, upload, "sm_etf2l_sourcetv_demostf_apikey is not set");
		return;
	}
	if (!FileExists(upload.demo)) {
		FailUpload(id, upload, "the demo file does not exist");
		return;
	}

	if (upload.attempt == 1) {
		char name[PLATFORM_MAX_PATH];
		UploadName(upload.demo, name, sizeof(name));
		char shownName[SHOWN_PATH_LENGTH];
		ETF2L_Escape(name, shownName, sizeof(shownName));
		ETF2L_PrintToChatAll("%t", "Uploading", shownName);
	}
	if (IsCompressedDemo(upload.demo)) {
		DecompressForAttempt(id, upload);
		return;
	}
	SendAttempt(id, upload);
}

// Decompresses the compressed demo into a new temporary .dem, which the
// attempt then sends; a failure ends the attempt.
static void DecompressForAttempt(int id, QueuedUpload upload) {
	if (!Compress_IsDecompressionAvailable()) {
		FinishAttempt(id, false, "the smarchive extension, which decompresses it, is not loaded");
		return;
	}
	if (!IsPathForSmarchive(upload.demo)) {
		FinishAttempt(id, false, SMARCHIVE_PATH_REFUSAL);
		return;
	}

	char mark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark(TEMP_OWNER, mark, sizeof(mark));
	BuildPath(Path_SM, upload.temporary, sizeof(upload.temporary), "%s/%s%d.dem", UPLOAD_TEMP_DIRECTORY, mark,
	          ++g_TemporaryDemoSequence);
	WriteQueuedUpload(id, upload);
	Compression.DecompressFile(upload.demo, upload.temporary, OnAttemptDecompressed, id,
	                           Compress_ToCodecFormat(CompressedDemoCodec(upload.demo)), true, true);
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(upload.demo, shownDemo, sizeof(shownDemo));
	ETF2L_LogInfo("Decompressing %s to %s for its upload", shownDemo, upload.temporary);
}

public void OnAttemptDecompressed(ArchiveError error, ArchiveResult result, any id) {
	QueuedUpload upload;
	ReadQueuedUpload(id, upload);
	if (error != ArchiveError_None) {
		// smarchive writes its output only on success.
		upload.temporary[0] = '\0';
		WriteQueuedUpload(id, upload);
		char message[256];
		result.GetMessage(message, sizeof(message));
		char problem[300];
		FormatEx(problem, sizeof(problem), "decompression failed: %s", message);
		FinishAttempt(id, false, problem);
		return;
	}
	SendAttempt(id, upload);
}

// Hands the demo, or its decompressed copy, to the demos.tf adapter.
static void SendAttempt(int id, const QueuedUpload upload) {
	DemosTFRequest request;
	g_CvarApiUrl.GetString(request.url, sizeof(request.url));
	request.timeoutSeconds = g_CvarUploadTimeout.IntValue;
	g_CvarRedTeamName.GetString(request.red, sizeof(request.red));
	g_CvarBlueTeamName.GetString(request.blu, sizeof(request.blu));
	strcopy(request.file, sizeof(request.file), upload.temporary[0] == '\0' ? upload.demo : upload.temporary);
	UploadName(upload.demo, request.name, sizeof(request.name));
	g_CvarApiKey.GetString(request.apiKey, sizeof(request.apiKey));
	BuildPath(Path_SM, request.workDirectory, sizeof(request.workDirectory), UPLOAD_TEMP_DIRECTORY);
	strcopy(request.demo, sizeof(request.demo), upload.demo);
	request.attempt = upload.attempt;
	DemosTF_Upload(request, OnAttemptAnswered, id);
}

public void OnAttemptAnswered(bool succeeded, const char[] urlOrProblem, any id) {
	FinishAttempt(id, succeeded, urlOrProblem);
}

/**
 * The name demos.tf gets: the file name, without its compression suffix.
 */
static void UploadName(const char[] demo, char[] name, int maxlength) {
	int slash = FindCharInString(demo, '/', true);
	UncompressedDemoName(demo[slash + 1], name, maxlength);
}

// The outcome of an attempt: the URL of the uploaded demo, or what went
// wrong. The attempt's temporary copy is deleted, the demo never is.
static void FinishAttempt(int id, bool succeeded, const char[] urlOrProblem) {
	QueuedUpload upload;
	ReadQueuedUpload(id, upload);
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(upload.demo, shownDemo, sizeof(shownDemo));
	if (upload.temporary[0] != '\0' && !DeleteFile(upload.temporary)) {
		ETF2L_LogError("Could not delete the temporary %s of the upload of %s", upload.temporary, shownDemo);
	}
	upload.temporary[0] = '\0';

	if (succeeded) {
		CompleteUpload(id, upload, urlOrProblem);
		return;
	}
	if (upload.attempt < UPLOAD_MAX_ATTEMPTS) {
		char shownProblem[SHOWN_PROBLEM_LENGTH];
		ETF2L_Escape(urlOrProblem, shownProblem, sizeof(shownProblem));
		ETF2L_LogInfo("Upload of %s failed, retrying in %.0f seconds: %s", shownDemo, UPLOAD_RETRY_SECONDS,
		              shownProblem);
		upload.attempt++;
		WriteQueuedUpload(id, upload);
		CreateTimer(UPLOAD_RETRY_SECONDS, Timer_StartAttempt, id);
		return;
	}
	FailUpload(id, upload, urlOrProblem);
}

static void CompleteUpload(int id, const QueuedUpload upload, const char[] url) {
	ForgetQueuedUpload(id, upload);
	UploadState_Store(upload.demo, url);

	char shownUrl[SHOWN_PATH_LENGTH];
	ETF2L_Escape(url, shownUrl, sizeof(shownUrl));
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(upload.demo, shownDemo, sizeof(shownDemo));
	ETF2L_PrintToChatAll("{success}%t", "Uploaded", shownUrl);
	ETF2L_LogInfo("Uploaded %s: %s", shownDemo, shownUrl);
	Compress_AfterUpload(upload.demo);
}

static void FailUpload(int id, const QueuedUpload upload, const char[] problem) {
	ForgetQueuedUpload(id, upload);
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(upload.demo, shownDemo, sizeof(shownDemo));
	char shownProblem[SHOWN_PROBLEM_LENGTH];
	ETF2L_Escape(problem, shownProblem, sizeof(shownProblem));
	ETF2L_LogError("Upload of %s failed: %s", shownDemo, shownProblem);
	Messages_PrintToAdmins("{error}", "Upload failed");
	Messages_PrintDetailsToAdmins("Upload of %s failed: %s", shownDemo, shownProblem);
}

// -----------------------------------------------------------------------
// The queued uploads by id
// -----------------------------------------------------------------------

static void UploadIdKey(int id, char[] key, int maxlength) {
	IntToString(id, key, maxlength);
}

// The upload of a running or waiting attempt; every id handed to a timer or
// a callback is one, until its upload is forgotten.
static void ReadQueuedUpload(int id, QueuedUpload upload) {
	char key[16];
	UploadIdKey(id, key, sizeof(key));
	if (!g_QueuedUploads.GetArray(key, upload, sizeof(upload))) {
		ThrowError("No queued upload with id %d", id);
	}
}

static void WriteQueuedUpload(int id, const QueuedUpload upload) {
	char key[16];
	UploadIdKey(id, key, sizeof(key));
	g_QueuedUploads.SetArray(key, upload, sizeof(upload));
}

static void ForgetQueuedUpload(int id, const QueuedUpload upload) {
	char key[16];
	UploadIdKey(id, key, sizeof(key));
	g_QueuedUploads.Remove(key);
	g_UploadIdsByDemo.Remove(upload.demo);
}

// -----------------------------------------------------------------------
// The temporary directory
// -----------------------------------------------------------------------

// Removes the temporary files (decompressed demos, upload forms, demos.tf's
// answers) an unloaded plugin left behind.
static void RemoveTemporaryFiles() {
	char directory[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, directory, sizeof(directory), UPLOAD_TEMP_DIRECTORY);
	TempFiles_RemoveIn(directory, TEMP_OWNER);
}
