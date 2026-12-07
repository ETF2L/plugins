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
#include <etf2l-common/math>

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

static bool s_IsFetching;
// Answers carry the generation of their fetch; an aborted one's do not match
// and are dropped.
static int s_Generation;
static FetchDone s_OnDone;
static char s_Url[FETCH_URL_LENGTH];
static char s_Path[PLATFORM_MAX_PATH];
static char s_ChunkPath[PLATFORM_MAX_PATH];
static int s_MaxBytes;

static bool s_IsProbing;
static int s_BytesTotal;
static int s_BytesDone;
static int s_ChunkBytes;
static bool s_IsAppending;
// The running probe or range; deleting it aborts it.
static SteamWorksHTTPRequest s_Request;
// The answer WriteBody is writing into a file; still set on the next frame
// when SteamWorks threw a native error and ended the callback.
static SteamWorksHTTPRequest s_WritingResponse;
static char s_WritingPath[PLATFORM_MAX_PATH];

/**
 * Starts fetching a URL into a file; onDone gets the result, at once or on a
 * later frame.
 *
 * @param path        The file, replaced.
 * @param chunkPath   The file each range is written into first, next to path.
 * @param maxBytes    The largest file to fetch.
 * @error             A fetch is running already.
 */
void Fetch_Start(const char[] url, const char[] path, const char[] chunkPath, int maxBytes, FetchDone onDone) {
	if (s_IsFetching) {
		ThrowError("Cannot fetch %s: the fetch of %s is still running", url, s_Url);
	}
	s_IsFetching = true;
	s_Generation++;
	s_OnDone = onDone;
	strcopy(s_Url, sizeof(s_Url), url);
	strcopy(s_Path, sizeof(s_Path), path);
	strcopy(s_ChunkPath, sizeof(s_ChunkPath), chunkPath);
	s_MaxBytes = maxBytes;
	s_IsProbing = true;
	s_BytesTotal = 0;
	s_BytesDone = 0;
	s_ChunkBytes = 0;
	DeleteFile(s_Path);

	// A server without ranges answers with the whole file.
	int timeoutSeconds = Math_Max(FETCH_PROBE_TIMEOUT, s_MaxBytes / FETCH_MIN_BYTES_PER_SECOND);
	if (!SendRequest("bytes=0-0", timeoutSeconds, OnProbed)) {
		EndFetch(FetchResult_Failed);
	}
}

/** Stops the running fetch, if any, at once; its callback is not called. */
void Fetch_Abort() {
	if (!s_IsFetching) {
		return;
	}
	delete s_Request;
	if (s_IsAppending) {
		Copy_Abort();
		s_IsAppending = false;
	}
	DeleteFile(s_ChunkPath);
	s_Generation++;
	s_IsFetching = false;
}

/** The progress of the running fetch, or how far the last one got. */
void Fetch_GetProgress(FetchProgress progress) {
	progress.bytesTotal = s_BytesTotal;
	progress.bytesDone = s_BytesDone + RunningChunkBytes();
	if (s_BytesTotal == 0) {
		progress.percent = RunningProbePercent();
		return;
	}
	progress.percent = RoundToFloor(100.0 * float(progress.bytesDone) / float(s_BytesTotal));
}

// The bytes of the running range received so far, from Steam's progress,
// which stays 0 until the answer's headers are in.
static int RunningChunkBytes() {
	if (s_IsProbing || s_Request == null) {
		return 0;
	}
	float percent;
	if (!s_Request.GetDownloadProgressPct(percent)) {
		return 0;
	}
	int bytes = RoundToFloor(float(s_ChunkBytes) * percent / 100.0);
	return bytes < 0 ? 0 : Math_Min(bytes, s_ChunkBytes);
}

// Steam's progress of a running probe: 0 for a range server's one byte, the
// whole file's progress for a server without ranges.
static int RunningProbePercent() {
	if (!s_IsProbing || s_Request == null) {
		return 0;
	}
	float percent;
	if (!s_Request.GetDownloadProgressPct(percent)) {
		return 0;
	}
	return RoundToFloor(percent);
}

// ----------------------------------------------------------------- requests

// Sends a GET of the URL as the running request, with a range unless it is
// empty; false when it cannot be created or sent, which is logged.
static bool SendRequest(const char[] range, int timeoutSeconds, SteamWorksHTTPRequestCompleted onDone) {
	SteamWorksHTTPRequest request = new SteamWorksHTTPRequest(k_EHTTPMethodGET, s_Url);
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
	request.SetContextValue(s_Generation);
	request.SetCallbacks(onDone);
	if (!request.Send()) {
		delete request;
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("The request for %s could not be sent", shownUrl);
		return false;
	}
	s_Request = request;
	return true;
}

// Whether a finished request belongs to the running fetch, which then lets go
// of it; an aborted fetch deleted its request already.
static bool IsRunningRequest(Handle request, any generation) {
	if (generation != s_Generation || request != s_Request) {
		return false;
	}
	s_Request = null;
	return true;
}

// The URL of the fetch, escaped for the log: its server part comes from a
// cvar.
static void GetShownUrl(char[] shown, int maxlength) {
	ETF2L_Escape(s_Url, shown, maxlength);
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
	s_WritingResponse = response;
	strcopy(s_WritingPath, sizeof(s_WritingPath), path);
	RequestFrame(CheckBodyWritten, s_Generation);
	bool isWritten = response.WriteResponseBodyToFile(path);
	s_WritingResponse = null;
	delete response;
	if (!isWritten) {
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("Cannot write the answer of %s to %s", shownUrl, path);
	}
	return isWritten;
}

static void CheckBodyWritten(int generation) {
	if (s_WritingResponse == null) {
		return;
	}
	SteamWorksHTTPRequest response = s_WritingResponse;
	s_WritingResponse = null;
	delete response;
	if (generation != s_Generation || !s_IsFetching) {
		return;
	}
	char shownUrl[SHOWN_URL_LENGTH];
	GetShownUrl(shownUrl, sizeof(shownUrl));
	ETF2L_LogError("Writing the answer of %s to %s failed with an error", shownUrl, s_WritingPath);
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
	if (total > s_MaxBytes) {
		EndFetch(FetchResult_TooLarge);
		return;
	}
	char shownUrl[SHOWN_URL_LENGTH];
	GetShownUrl(shownUrl, sizeof(shownUrl));
	ETF2L_LogInfo("Downloading %s (%d bytes)", shownUrl, total);
	s_IsProbing = false;
	s_BytesTotal = total;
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
	if (size > s_MaxBytes) {
		delete response;
		EndFetch(FetchResult_TooLarge);
		return;
	}
	char shownUrl[SHOWN_URL_LENGTH];
	GetShownUrl(shownUrl, sizeof(shownUrl));
	ETF2L_LogInfo("Downloaded %s in one answer (%d bytes; the server serves no ranges)", shownUrl, size);
	s_BytesTotal = size;
	if (!WriteBody(response, s_Path)) {
		EndFetch(FetchResult_Failed);
		return;
	}
	if (FileSize(s_Path) != size) {
		ETF2L_LogError("%s sent %d bytes instead of %d", shownUrl, FileSize(s_Path), size);
		EndFetch(FetchResult_Failed);
		return;
	}
	s_BytesDone = size;
	EndFetch(FetchResult_Done);
}

// ------------------------------------------------------------------- ranges

static void FetchNextChunk() {
	DeleteFile(s_ChunkPath);
	s_ChunkBytes = Math_Min(FETCH_CHUNK_BYTES, s_BytesTotal - s_BytesDone);
	char range[64];
	FormatEx(range, sizeof(range), "bytes=%d-%d", s_BytesDone, s_BytesDone + s_ChunkBytes - 1);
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
	if (!WriteBody(response, s_ChunkPath)) {
		EndFetch(FetchResult_Failed);
		return;
	}
	int size = FileSize(s_ChunkPath);
	if (size != s_ChunkBytes) {
		char shownUrl[SHOWN_URL_LENGTH];
		GetShownUrl(shownUrl, sizeof(shownUrl));
		ETF2L_LogError("%s sent %d bytes instead of %d", shownUrl, size, s_ChunkBytes);
		EndFetch(FetchResult_Failed);
		return;
	}
	AppendChunk();
}

// The first chunk becomes the file; later ones are copied onto its end, a
// slice per frame (OnChunkAppended). Their bytes count as done meanwhile.
static void AppendChunk() {
	bool isFirst = s_BytesDone == 0;
	s_BytesDone += s_ChunkBytes;
	if (!isFirst) {
		s_IsAppending = true;
		Copy_Start(s_ChunkPath, s_Path, "ab", OnChunkAppended);
		return;
	}
	if (!RenameFile(s_Path, s_ChunkPath)) {
		ETF2L_LogError("Cannot move %s onto %s", s_ChunkPath, s_Path);
		EndFetch(FetchResult_Failed);
		return;
	}
	OnChunkStored();
}

static void OnChunkAppended(bool isCopied) {
	s_IsAppending = false;
	if (!isCopied) {
		EndFetch(FetchResult_Failed);
		return;
	}
	OnChunkStored();
}

static void OnChunkStored() {
	if (s_BytesDone < s_BytesTotal) {
		FetchNextChunk();
		return;
	}
	EndFetch(FetchResult_Done);
}

// ------------------------------------------------------------------- finish

// Deletes the chunk file and hands the result on; the callback may start the
// next fetch.
static void EndFetch(FetchResult result) {
	DeleteFile(s_ChunkPath);
	s_IsFetching = false;
	Call_StartFunction(null, s_OnDone);
	Call_PushCell(result);
	Call_Finish();
}
