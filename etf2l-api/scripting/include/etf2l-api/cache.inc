/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The stored answers: every answer of the API is kept as a file in
 * data/etf2l-api/cache/, as the API sent it, in an envelope with the request it
 * answers, the time and the status (200 or 404). Asked for a request, this
 * module tells what it has, an answer or a 404 or nothing, and how old it
 * is; answers.inc judges whether that is young enough and reads the answer.
 *
 * The file name is made from the request; requests that differ only in
 * characters a file name cannot have share one. The envelope names its
 * request, so the wrong one is never used: it counts as not stored and is
 * overwritten, as does an envelope that is not one this module writes.
 */

#if defined _etf2l_api_cache_included
#endinput
#endif
#define _etf2l_api_cache_included

#include <smjansson-ng>
#include <etf2l-api/util>

#define CACHE_SUBDIRECTORY "cache"
// The longest request, path and query, that can be stored.
#define CACHE_REQUEST_LENGTH 512
#define CACHE_FILE_NAME_LENGTH 200
#define CACHE_STATUS_OK 200
#define CACHE_STATUS_NOT_FOUND 404
#define SECONDS_PER_DAY 86400
// The most days a stored answer is kept, ten years; more would overflow
// the seconds Cache_Prune counts back from now.
#define CACHE_MAX_DAYS 3650

// What is stored for a request.
enum StoredAnswer {
	Stored_None,    // nothing that can be read
	Stored_Answer,  // an answer, with its body
	Stored_NotFound // a 404
}

static char s_Directory[PLATFORM_MAX_PATH];

/**
 * Prepares the directory of the stored answers; without it every request
 * goes to the API, which is logged.
 */
void Cache_Init() {
	if (!Util_PrepareDataDirectory(CACHE_SUBDIRECTORY, s_Directory, sizeof(s_Directory))) {
		char directory[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(s_Directory, directory, sizeof(directory));
		ETF2L_LogError("Cannot create %s: answers of the ETF2L API are not stored, every request goes to the API",
		               directory);
	}
}

/**
 * What is stored for the request and its age in seconds. body is the
 * stored answer for Stored_Answer, which the caller deletes, and null for
 * everything else.
 */
StoredAnswer Cache_Find(const char[] request, JsonObject &body, int &age) {
	body = null;
	JsonObject envelope = Load(request);
	if (envelope == null) {
		return Stored_None;
	}
	age = GetTime() - envelope.GetInt("fetched");
	bool isNotFound = envelope.GetInt("status") == CACHE_STATUS_NOT_FOUND;
	if (!isNotFound) {
		body = envelope.GetObject("body");
	}
	delete envelope;
	return isNotFound ? Stored_NotFound : Stored_Answer;
}

/**
 * Stores the answer of the request, a 200 with this body.
 */
void Cache_StoreAnswer(const char[] request, JsonObject body) {
	JsonObject envelope = NewEnvelope(request, CACHE_STATUS_OK);
	envelope.Set("body", body);
	Cache_Write(request, envelope);
	delete envelope;
}

/**
 * Stores that the API knows nothing of the request, a 404.
 */
void Cache_StoreNotFound(const char[] request) {
	JsonObject envelope = NewEnvelope(request, CACHE_STATUS_NOT_FOUND);
	Cache_Write(request, envelope);
	delete envelope;
}

/**
 * Deletes the stored answers that were not fetched again for this many days.
 */
void Cache_Prune(int days) {
	DirectoryListing directory = OpenDirectory(s_Directory);
	if (directory == null) {
		return;
	}
	int oldest = GetTime() - days * SECONDS_PER_DAY;
	int deleted = 0;
	char name[PLATFORM_MAX_PATH];
	FileType type;
	while (directory.GetNext(name, sizeof(name), type)) {
		if (type != FileType_File) {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		FormatEx(path, sizeof(path), "%s/%s", s_Directory, name);
		if (GetFileTime(path, FileTime_LastChange) < oldest && DeleteFile(path)) {
			deleted++;
		}
	}
	delete directory;
	if (deleted > 0) {
		ETF2L_LogInfo("Deleted %d stored answers of the ETF2L API that were older than %d days", deleted, days);
	}
}

/**
 * How many answers are stored.
 */
int Cache_CountStored() {
	DirectoryListing directory = OpenDirectory(s_Directory);
	if (directory == null) {
		return 0;
	}
	int count = 0;
	char name[PLATFORM_MAX_PATH];
	FileType type;
	while (directory.GetNext(name, sizeof(name), type)) {
		if (type == FileType_File) {
			count++;
		}
	}
	delete directory;
	return count;
}

// The stored envelope of the request, null when there is none that can be
// read or it is not one for the request. The caller deletes it.
static JsonObject Load(const char[] request) {
	char path[PLATFORM_MAX_PATH];
	Path(request, path, sizeof(path));
	if (!FileExists(path)) {
		return null;
	}

	JsonObject envelope = JsonObject.FromFile(path);
	if (envelope == null) {
		char escapedPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(path, escapedPath, sizeof(escapedPath));
		ETF2L_LogError("The stored answer %s cannot be read, ignoring it", escapedPath);
		return null;
	}
	if (!IsEnvelopeOf(envelope, request)) {
		delete envelope;
		return null;
	}
	return envelope;
}

// Whether the envelope is one this module writes for the request: a 404,
// or a 200 with a body.
static bool IsEnvelopeOf(JsonObject envelope, const char[] request) {
	char storedRequest[CACHE_REQUEST_LENGTH];
	bool isForRequest = envelope.GetString("request", storedRequest, sizeof(storedRequest)) != -1
		&& StrEqual(storedRequest, request)
		&& envelope.HasValue("fetched");
	if (!isForRequest) {
		return false;
	}
	switch (envelope.GetInt("status")) {
		case CACHE_STATUS_NOT_FOUND: {
			return true;
		}
		case CACHE_STATUS_OK: {
			JsonObject body = envelope.GetObject("body");
			bool hasBody = body != null;
			delete body;
			return hasBody;
		}
	}
	return false;
}

static JsonObject NewEnvelope(const char[] request, int status) {
	JsonObject envelope = new JsonObject();
	envelope.SetString("request", request);
	envelope.SetInt("fetched", GetTime());
	envelope.SetInt("status", status);
	return envelope;
}

// Writes the envelope into the request's file, replaced in one step, so a
// crash never leaves half of one.
static void Cache_Write(const char[] request, JsonObject envelope) {
	char path[PLATFORM_MAX_PATH];
	Path(request, path, sizeof(path));
	char temporaryPath[PLATFORM_MAX_PATH];
	FormatEx(temporaryPath, sizeof(temporaryPath), "%s.tmp", path);
	if (!envelope.ToFile(temporaryPath, JSON_COMPACT) || !RenameFile(path, temporaryPath)) {
		char escapedPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(path, escapedPath, sizeof(escapedPath));
		ETF2L_LogError("Cannot store the answer of the ETF2L API in %s", escapedPath);
		DeleteFile(temporaryPath);
	}
}

// The file of a request: its characters that are safe in a file name, "_"
// for every other one, cut to a length every file system takes.
static void Path(const char[] request, char[] path, int maxlength) {
	char name[CACHE_FILE_NAME_LENGTH];
	int length = 0;
	for (int i = 0; request[i] != '\0' && length < sizeof(name) - 1; i++) {
		bool isSafe = (request[i] >= 'a' && request[i] <= 'z') || (request[i] >= 'A' && request[i] <= 'Z') ||
			IsCharNumeric(request[i])
			|| request[i] == '-' || request[i] == '.' || request[i] == '=';
		name[length++] = isSafe ? request[i] : view_as<char>('_');
	}
	name[length] = '\0';
	FormatEx(path, maxlength, "%s/%s.json", s_Directory, name);
}
