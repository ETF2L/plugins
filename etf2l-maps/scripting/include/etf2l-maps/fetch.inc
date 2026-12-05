/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Fetches a file over HTTP into a local file with the SteamWorks extension,
 * one fetch at a time, so that no more than FETCH_CHUNK_BYTES of it is held
 * in memory:
 *
 *   1. probe: a request for the file's first byte tells whether the server
 *      has it (404 and 403: FetchResult_NotFound), its size and whether it
 *      serves ranges. A server that serves no ranges answers the probe with
 *      the whole file, held in memory by Steam's HTTP client: that answer is
 *      the fetch, written into the file, and the probe's time limit is sized
 *      for a file of the size limit at FETCH_MIN_BYTES_PER_SECOND;
 *   2. ranges of FETCH_CHUNK_BYTES, each held by Steam's HTTP client until it
 *      is complete, then written into the chunk file, which becomes the file
 *      (the first) or is appended to it COPY_BYTES_PER_FRAME per frame
 *      (copy.inc).
 *
 * A file larger than the size limit is not fetched (FetchResult_TooLarge);
 * every other failure is logged and ends the fetch as FetchResult_Failed,
 * also a write that SteamWorks throws a native error for. The file is
 * complete only with FetchResult_Done; after any other result or an abort it
 * may hold a part and is the caller's to delete. The chunk file is the
 * fetch's own and deleted when it ends.
 */

#if defined _etf2l_maps_fetch_included
#endinput
#endif
#define _etf2l_maps_fetch_included

#include <SteamWorks>
#include <etf2l-maps/copy>
#include <etf2l-maps/mapfiles>

#define FETCH_URL_LENGTH 512
// The URL of the fetch, escaped for the log (GetShownUrl).
#define SHOWN_URL_LENGTH (FETCH_URL_LENGTH + ETF2L_ESCAPE_BYTES)
#define FETCH_CHUNK_BYTES 8388608
#define FETCH_PROBE_TIMEOUT 30
#define FETCH_CHUNK_TIMEOUT 300
// Seconds without data after which a request fails, whatever its time limit.
#define FETCH_STALL_TIMEOUT 30
// The slowest server a probe answered with the whole file (no ranges) is
// given time for: 256 KB/s, 34 minutes for 512 MB.
#define FETCH_MIN_BYTES_PER_SECOND 262144

/** How a fetch ended. */
enum FetchResult {
	FetchResult_Done = 0, /**< the file is complete */
	FetchResult_NotFound, /**< the server has no such file */
	FetchResult_TooLarge, /**< larger than the size limit */
	FetchResult_Failed    /**< network, HTTP or file error; logged */
}

/** Called once a fetch ended, not after Fetch_Abort. */
typedef FetchDone = function void(FetchResult result);

/** How far the running or the last fetch got. */
enum struct FetchProgress {
	int bytesDone;
	int bytesTotal; /**< 0 until the server told the size: while the probe runs */
	int percent;    /**< also while a probe without ranges brings the whole file and bytesTotal is 0 */
}

static bool s_isFetching;
// Answers carry the generation of their fetch; an aborted one's do not match
// and are dropped.
static int s_generation;
static FetchDone s_onDone;
static char s_url[FETCH_URL_LENGTH];
static char s_path[PLATFORM_MAX_PATH];
static char s_chunkPath[PLATFORM_MAX_PATH];
static int s_maxBytes;

static bool s_isProbing;
static int s_bytesTotal;
static int s_bytesDone;
static int s_chunkBytes;
static bool s_isAppending;
// The running probe or range; deleting it aborts it.
static SteamWorksHTTPRequest s_request;
// The answer WriteBody is writing into a file; still set on the next frame
// when SteamWorks threw a native error and ended the callback.
static SteamWorksHTTPRequest s_writingResponse;
static char s_writingPath[PLATFORM_MAX_PATH];

/**
 * Starts fetching a URL into a file; onDone gets the result, at once or on a
 * later frame.
 *
 * @param path        The file, replaced.
 * @param chunkPath   The file each range is written into first, next to path.
 * @param maxBytes    The largest file to fetch.
 * @error             A fetch is running already.
 */
stock void Fetch_Start(const char[] url, const char[] path, const char[] chunkPath, int maxBytes, FetchDone onDone) {
	if (s_isFetching) {
		ThrowError("Cannot fetch %s: the fetch of %s is still running", url, s_url);
	}
	s_isFetching = true;
	s_generation++;
	s_onDone = onDone;
	strcopy(s_url, sizeof(s_url), url);
	strcopy(s_path, sizeof(s_path), path);
	strcopy(s_chunkPath, sizeof(s_chunkPath), chunkPath);
	s_maxBytes = maxBytes;
	s_isProbing = true;
	s_bytesTotal = 0;
	s_bytesDone = 0;
	s_chunkBytes = 0;
	DeleteFile(s_path);

	// A server without ranges answers with the whole file.
	int timeoutSeconds = Max(FETCH_PROBE_TIMEOUT, s_maxBytes / FETCH_MIN_BYTES_PER_SECOND);
	if (!SendRequest("bytes=0-0", timeoutSeconds, OnProbed)) {
		EndFetch(FetchResult_Failed);
	}
}

/** Stops the running fetch, if any, at once; its callback is not called. */
stock void Fetch_Abort() {
	if (!s_isFetching) {
		return;
	}
	delete s_request;
	if (s_isAppending) {
		SlicedCopy_Abort();
		s_isAppending = false;
	}
	DeleteFile(s_chunkPath);
	s_generation++;
	s_isFetching = false;
}

/** The progress of the running fetch, or how far the last one got. */
stock void Fetch_GetProgress(FetchProgress progress) {
	progress.bytesTotal = s_bytesTotal;
	progress.bytesDone = s_bytesDone + RunningChunkBytes();
	if (s_bytesTotal == 0) {
		progress.percent = RunningProbePercent();
		return;
	}
	progress.percent = RoundToFloor(100.0 * float(progress.bytesDone) / float(s_bytesTotal));
}

// The bytes of the running range received so far, from Steam's progress,
// which stays 0 until the answer's headers are in.
static int RunningChunkBytes() {
	if (s_isProbing || s_request == null) {
		return 0;
	}
	float percent;
	if (!s_request.GetDownloadProgressPct(percent)) {
		return 0;
	}
	int bytes = RoundToFloor(float(s_chunkBytes) * percent / 100.0);
	return bytes < 0 ? 0 : Min(bytes, s_chunkBytes);
}

// Steam's progress of a running probe: 0 for a range server's one byte, the
// whole file's progress for a server without ranges.
static int RunningProbePercent() {
	if (!s_isProbing || s_request == null) {
		return 0;
	}
	float percent;
	if (!s_request.GetDownloadProgressPct(percent)) {
		return 0;
	}
	return RoundToFloor(percent);
}

// ----------------------------------------------------------------- requests

// Sends a GET of the URL as the running request, with a range unless it is
// empty; false when it cannot be created or sent, which is logged.
static bool SendRequest(const char[] range, int timeoutSeconds, SteamWorksHTTPRequestCompleted onDone) {
	SteamWorksHTTPRequest request = new SteamWorksHTTPRequest(k_EHTTPMethodGET, s_url);
	if (request == null) {
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("The request for %s could not be created (is the server connected to Steam?)", shownUrl);
		return false;
	}
	if (range[0] != '\0') {
		request.SetHeaderValue("Range", range);
	}
	request.SetAbsoluteTimeoutMS(timeoutSeconds * 1000);
	request.SetNetworkActivityTimeout(FETCH_STALL_TIMEOUT);
	request.SetContextValue(s_generation);
	request.SetCallbacks(onDone);
	if (!request.Send()) {
		delete request;
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("The request for %s could not be sent", shownUrl);
		return false;
	}
	s_request = request;
	return true;
}

// Whether a finished request belongs to the running fetch, which then lets go
// of it; an aborted fetch deleted its request already.
static bool IsRunningRequest(Handle request, any generation) {
	if (generation != s_generation || request != s_request) {
		return false;
	}
	s_request = null;
	return true;
}

// The URL of the fetch, escaped for the log: its server part comes from a
// cvar.
static void GetShownUrl(char[] shown, int maxlength) {
	ETF2L_Escape(s_url, shown, maxlength);
}

// Why a request brought no answer, for the log.
static void DescribeFailure(SteamWorksHTTPRequest request, char[] reason, int maxlength) {
	bool isTimedOut = false;
	request.GetWasTimedOut(isTimedOut);
	strcopy(reason, maxlength, isTimedOut ? "no answer in time" : "no answer");
}

/**
 * Writes an answer's body into a file and deletes the answer. SteamWorks
 * throws a native error when it cannot open the file, which would end the
 * callback here: the file is tried first, and the next frame ends the fetch
 * as failed when the call still did not return.
 *
 * @return            False when it was not written, which is logged.
 */
static bool WriteBody(SteamWorksHTTPRequest response, const char[] path) {
	if (!MapFiles_CanWrite(path)) {
		delete response;
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("Cannot write %s for %s; check the directory's permissions", path, shownUrl);
		return false;
	}
	s_writingResponse = response;
	strcopy(s_writingPath, sizeof(s_writingPath), path);
	RequestFrame(CheckBodyWritten, s_generation);
	bool isWritten = response.WriteResponseBodyToFile(path);
	s_writingResponse = null;
	delete response;
	if (!isWritten) {
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("Cannot write the answer of %s to %s", shownUrl, path);
	}
	return isWritten;
}

static void CheckBodyWritten(int generation) {
	if (s_writingResponse == null) {
		return;
	}
	SteamWorksHTTPRequest response = s_writingResponse;
	s_writingResponse = null;
	delete response;
	if (generation != s_generation || !s_isFetching) {
		return;
	}
	char shownUrl[SHOWN_URL_LENGTH];
	GetShownUrl(shownUrl, sizeof(shownUrl));
	ETF2L_LogError("Writing the answer of %s to %s failed with an error", shownUrl, s_writingPath);
	EndFetch(FetchResult_Failed);
}

// -------------------------------------------------------------------- probe

static void OnProbed(Handle requestHandle, bool isFailure, bool isAnswered, EHTTPStatusCode status, any generation) {
	if (!IsRunningRequest(requestHandle, generation)) {
		return;
	}
	SteamWorksHTTPRequest response = view_as<SteamWorksHTTPRequest>(requestHandle);
	if (isFailure || !isAnswered) {
		char reason[32];
		DescribeFailure(response, reason, sizeof(reason));
		delete response;
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("Cannot reach %s: %s", shownUrl, reason);
		EndFetch(FetchResult_Failed);
		return;
	}
	switch (status) {
		case k_EHTTPStatusCode206PartialContent: {
			int total = TotalFromContentRange(response);
			delete response;
			TakeSize(total);
		}
		case k_EHTTPStatusCode200OK: {
			TakeWholeFile(response);
		}
		case k_EHTTPStatusCode404NotFound, k_EHTTPStatusCode403Forbidden: {
			delete response;
			EndFetch(FetchResult_NotFound);
		}
		default: {
			delete response;
			char shownUrl[SHOWN_URL_LENGTH];
			GetShownUrl(shownUrl, sizeof(shownUrl));
			ETF2L_LogError("%s answered HTTP %d", shownUrl, status);
			EndFetch(FetchResult_Failed);
		}
	}
}

// "bytes 0-0/18558778" -> 18558778; 0 without a usable header.
static int TotalFromContentRange(SteamWorksHTTPRequest response) {
	char range[64];
	if (!response.GetResponseHeaderValue("Content-Range", range, sizeof(range))) {
		return 0;
	}
	int slash = FindCharInString(range, '/');
	return slash == -1 ? 0 : StringToInt(range[slash + 1]);
}

// The size a range server told: the ranges follow unless it is unusable.
static void TakeSize(int total) {
	if (total <= 0) {
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("%s tells no size", shownUrl);
		EndFetch(FetchResult_Failed);
		return;
	}
	if (total > s_maxBytes) {
		EndFetch(FetchResult_TooLarge);
		return;
	}
	char shownUrl[SHOWN_URL_LENGTH];
	GetShownUrl(shownUrl, sizeof(shownUrl));
	ETF2L_LogInfo("Downloading %s (%d bytes)", shownUrl, total);
	s_isProbing = false;
	s_bytesTotal = total;
	FetchNextChunk();
}

// A server without ranges answered the probe with the whole file: it becomes
// the file, without a second request.
static void TakeWholeFile(SteamWorksHTTPRequest response) {
	int size = 0;
	response.GetResponseBodySize(size);
	if (size <= 0) {
		delete response;
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("%s sent an empty answer", shownUrl);
		EndFetch(FetchResult_Failed);
		return;
	}
	if (size > s_maxBytes) {
		delete response;
		EndFetch(FetchResult_TooLarge);
		return;
	}
	char shownUrl[SHOWN_URL_LENGTH];
	GetShownUrl(shownUrl, sizeof(shownUrl));
	ETF2L_LogInfo("Downloaded %s in one answer (%d bytes; the server serves no ranges)", shownUrl, size);
	s_bytesTotal = size;
	if (!WriteBody(response, s_path)) {
		EndFetch(FetchResult_Failed);
		return;
	}
	if (FileSize(s_path) != size) {
		ETF2L_LogError("%s sent %d bytes instead of %d", shownUrl, FileSize(s_path), size);
		EndFetch(FetchResult_Failed);
		return;
	}
	s_bytesDone = size;
	EndFetch(FetchResult_Done);
}

// ------------------------------------------------------------------- ranges

static void FetchNextChunk() {
	DeleteFile(s_chunkPath);
	s_chunkBytes = Min(FETCH_CHUNK_BYTES, s_bytesTotal - s_bytesDone);
	char range[64];
	FormatEx(range, sizeof(range), "bytes=%d-%d", s_bytesDone, s_bytesDone + s_chunkBytes - 1);
	if (!SendRequest(range, FETCH_CHUNK_TIMEOUT, OnChunkFetched)) {
		EndFetch(FetchResult_Failed);
	}
}

static void OnChunkFetched(Handle requestHandle, bool isFailure, bool isAnswered, EHTTPStatusCode status,
                           any generation) {
	if (!IsRunningRequest(requestHandle, generation)) {
		return;
	}
	SteamWorksHTTPRequest response = view_as<SteamWorksHTTPRequest>(requestHandle);
	if (isFailure || !isAnswered) {
		char reason[32];
		DescribeFailure(response, reason, sizeof(reason));
		delete response;
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("The download of %s broke off: %s", shownUrl, reason);
		EndFetch(FetchResult_Failed);
		return;
	}
	if (status != k_EHTTPStatusCode206PartialContent) {
		delete response;
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("%s answered HTTP %d to a range of the file", shownUrl, status);
		EndFetch(FetchResult_Failed);
		return;
	}
	if (!WriteBody(response, s_chunkPath)) {
		EndFetch(FetchResult_Failed);
		return;
	}
	int size = FileSize(s_chunkPath);
	if (size != s_chunkBytes) {
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("%s sent %d bytes instead of %d", shownUrl, size, s_chunkBytes);
		EndFetch(FetchResult_Failed);
		return;
	}
	AppendChunk();
}

// The first chunk becomes the file; later ones are copied onto its end, a
// slice per frame (OnChunkAppended). Their bytes count as done meanwhile.
static void AppendChunk() {
	bool isFirst = s_bytesDone == 0;
	s_bytesDone += s_chunkBytes;
	if (!isFirst) {
		s_isAppending = true;
		SlicedCopy_Start(s_chunkPath, s_path, "ab", OnChunkAppended);
		return;
	}
	if (!RenameFile(s_path, s_chunkPath)) {
		ETF2L_LogError("Cannot move %s onto %s", s_chunkPath, s_path);
		EndFetch(FetchResult_Failed);
		return;
	}
	OnChunkStored();
}

static void OnChunkAppended(bool isCopied) {
	s_isAppending = false;
	if (!isCopied) {
		EndFetch(FetchResult_Failed);
		return;
	}
	OnChunkStored();
}

static void OnChunkStored() {
	if (s_bytesDone < s_bytesTotal) {
		FetchNextChunk();
		return;
	}
	EndFetch(FetchResult_Done);
}

// ------------------------------------------------------------------- finish

// Deletes the chunk file and hands the result on; the callback may start the
// next fetch.
static void EndFetch(FetchResult result) {
	DeleteFile(s_chunkPath);
	s_isFetching = false;
	Call_StartFunction(null, s_onDone);
	Call_PushCell(result);
	Call_Finish();
}

static int Min(int a, int b) {
	return a < b ? a : b;
}

static int Max(int a, int b) {
	return a > b ? a : b;
}
