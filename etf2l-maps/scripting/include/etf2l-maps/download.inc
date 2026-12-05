/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Downloads maps from a fast download server, one after the other, with the
 * SteamWorks extension. A map goes where a game client puts maps it got
 * from a server, download/maps/, which the server searches last; a forced
 * download of a map that is already there replaces its file in maps/ or
 * download/maps/ instead.
 *
 * A download runs in steps, each waiting for the one before:
 *
 *   1. fetch: the file is fetched into the part file (fetch.inc): a probe
 *      for its size, then ranges, or the whole file from a server without
 *      ranges. With the smarchive extension loaded, <map>.bsp.bz2 is asked
 *      for first and <map>.bsp only when the server has no .bz2;
 *   2. decompress (only .bz2): smarchive writes the map next to the target,
 *      stopped at the size limit;
 *   3. install: the map is checked (size limit, "VBSP" header) and renamed
 *      onto its target, so the server never sees a half-written map;
 *   4. fast download (only with a local fast download directory): the
 *      installed map and the downloaded .bz2 are handed to Fastdl_Put
 *      (fastdl.inc), which puts the map there. A cancel lets this step
 *      finish.
 *
 * A download keeps the settings (Downloads_Configure) and the local fast
 * download directory (Fastdl_Configure) it started with.
 *
 * The including plugin defines what happens around a download:
 *
 *     void Downloads_OnFinished(DownloadJob job, DownloadResult result, FastdlResult fastdl)
 *     void Downloads_OnIdle()
 *
 * The first is called when a download ended (not when it was cancelled),
 * with the next download already running, the second when the queue ran
 * empty after a download or a cancel. A download begins on the frame after
 * it was taken off the queue, so that its result never comes before
 * Downloads_Enqueue returned. A cancel aborts the running fetch at once.
 *
 * Temp files carry this server's temp mark (MapFiles_FormatTempMark) in
 * their names; MapFiles_RemoveTempFiles and Fastdl_RemoveTempFiles delete
 * those a previous run left behind.
 */

#if defined _etf2l_maps_download_included
#endinput
#endif
#define _etf2l_maps_download_included

#undef REQUIRE_EXTENSIONS
#include <smarchive>
#define REQUIRE_EXTENSIONS
#include <etf2l-maps/pools>
#include <etf2l-maps/mapfiles>
#include <etf2l-maps/availability>
#include <etf2l-maps/fetch>
#include <etf2l-maps/fastdl>

#define DOWNLOAD_URL_LENGTH FETCH_URL_LENGTH
// The longest base URL whose map URLs, "/", a map name and ".bsp.bz2" on top,
// fit DOWNLOAD_URL_LENGTH.
#define DOWNLOAD_MAX_BASE_URL_LENGTH (DOWNLOAD_URL_LENGTH - 1 - (1 + (MAP_NAME_LENGTH - 1) + 8))
// "VBSP" read as a little-endian 32-bit number.
#define BSP_MAGIC 0x50534256

/** How a download ended. */
enum DownloadResult {
	DownloadResult_Done = 0,       /**< the map is installed */
	DownloadResult_AlreadyThere,   /**< the map appeared on the server before its download started */
	DownloadResult_NotReplaceable, /**< forced, but the map is no file in maps/ or download/maps/ */
	DownloadResult_IsCurrentMap,   /**< forced for the map the server runs */
	DownloadResult_NotFound,       /**< the download server has no such map */
	DownloadResult_TooLarge,       /**< larger than the size limit */
	DownloadResult_NotAMap,        /**< the file is no BSP */
	DownloadResult_Failed          /**< network, HTTP, decompression or file error; logged */
}

/** Where a download stands. */
enum DownloadStage {
	DownloadStage_Fetch = 0, /**< the probe, then the transfer (fetch.inc) */
	DownloadStage_Decompress,
	DownloadStage_Fastdl
}

/** A map to download, as queued. */
enum struct DownloadJob {
	int id;
	char map[MAP_NAME_LENGTH];
	bool isForced;
	int requester; /**< user id, 0 for the server console */
	int maxBytes;  /**< the size limit it runs with, set when it starts */
}

/** What a progress display needs of the running download. */
enum struct DownloadProgress {
	char map[MAP_NAME_LENGTH];
	bool isCompressed;
	DownloadStage stage;
	int bytesDone;
	int bytesTotal; /**< 0 until the download server told the size: while the probe runs */
	int percent;    /**< of the transfer, also while a probe without ranges brings the whole file and bytesTotal is 0 */
	int bytesPerSecond;
	int position;  /**< of the running download among those of this run of the queue, from 1 */
	int count;     /**< downloads of this run of the queue, done, running and queued */
	int remaining; /**< running and queued downloads */
}

static ArrayList s_queue; // DownloadJob, waiting
static int s_nextJobId;
static bool s_isRunning;
static DownloadJob s_job;
// Callbacks of a decompression carry the generation of their download; a
// cancelled one's do not match and only clean up.
static int s_generation;

// As configured, for the next download.
static char s_baseUrl[DOWNLOAD_URL_LENGTH];
static int s_maxBytes;
// As the running download started with; its size limit is in s_job.
static char s_jobBaseUrl[DOWNLOAD_URL_LENGTH];
static FastdlDirectory s_jobFastdlDirectory;
static int s_jobsDone; // of the current run of the queue, for the position

static DownloadStage s_stage;
static bool s_isCompressed;
static float s_startTime;
static char s_url[DOWNLOAD_URL_LENGTH];
static char s_targetPath[PLATFORM_MAX_PATH];
static char s_partPath[PLATFORM_MAX_PATH];
static char s_chunkPath[PLATFORM_MAX_PATH];
static char s_stagingPath[PLATFORM_MAX_PATH];
static FastdlResult s_fastdlResult;

stock void Downloads_Init() {
	s_queue = new ArrayList(sizeof(DownloadJob));
}

/**
 * Sets where maps come from and how large they may be; used from the next
 * download on, the running one keeps those it started with.
 *
 * @param baseUrl     The URL of the maps directory, without the map's file
 *                    name. One longer than DOWNLOAD_MAX_BASE_URL_LENGTH is
 *                    logged and taken as none, which fails every download.
 * @param maxBytes    The largest map, compressed and uncompressed.
 */
stock void Downloads_Configure(const char[] baseUrl, int maxBytes) {
	strcopy(s_baseUrl, sizeof(s_baseUrl), baseUrl);
	MapFiles_TrimTrailingSlashes(s_baseUrl);
	s_maxBytes = maxBytes;
	if (strlen(s_baseUrl) > DOWNLOAD_MAX_BASE_URL_LENGTH) {
		char shownUrl[SHOWN_URL_LENGTH];
		ETF2L_Escape(baseUrl, shownUrl, sizeof(shownUrl));
		ETF2L_LogError("The download URL \"%s\" is longer than %d characters; maps cannot be downloaded", shownUrl,
		               DOWNLOAD_MAX_BASE_URL_LENGTH);
		s_baseUrl[0] = '\0';
	}
}

/** Whether maps are asked for as .bz2 first: the smarchive extension is loaded. */
stock bool Downloads_CanDecompress() {
	return GetFeatureStatus(FeatureType_Native, "Compression.DecompressFile") == FeatureStatus_Available;
}

/**
 * Queues a download.
 *
 * @return            The job's id, 0 when the map is queued or downloading
 *                    already.
 */
stock int Downloads_Enqueue(const char[] map, bool isForced, int requester) {
	if (Downloads_IsQueued(map)) {
		return 0;
	}
	DownloadJob job;
	job.id = ++s_nextJobId;
	strcopy(job.map, sizeof(job.map), map);
	job.isForced = isForced;
	job.requester = requester;
	s_queue.PushArray(job);

	if (!s_isRunning) {
		s_jobsDone = 0;
		StartNext();
	}
	return job.id;
}

/**
 * The job of a map that is downloading or waiting for its download.
 *
 * @return            The job's id, 0 when the map is neither.
 */
stock int Downloads_FindJob(const char[] map) {
	if (s_isRunning && StrEqual(s_job.map, map, false)) {
		return s_job.id;
	}
	DownloadJob job;
	for (int i = 0; i < s_queue.Length; i++) {
		s_queue.GetArray(i, job);
		if (StrEqual(job.map, map, false)) {
			return job.id;
		}
	}
	return 0;
}

/** Whether a map is downloading or waiting for its download. */
stock bool Downloads_IsQueued(const char[] map) {
	return Downloads_FindJob(map) != 0;
}

/** Whether a map is the one downloading right now. */
stock bool Downloads_IsRunning(const char[] map) {
	return s_isRunning && StrEqual(s_job.map, map, false);
}

/** Whether any download runs. */
stock bool Downloads_IsBusy() {
	return s_isRunning;
}

/** Whether the running download is installed and only its fast download copy runs, which a cancel lets finish. */
stock bool Downloads_IsFinishingFastdl() {
	return s_isRunning && s_stage == DownloadStage_Fastdl;
}

/**
 * The progress of the running download.
 *
 * @return            False when none runs.
 */
stock bool Downloads_GetProgress(DownloadProgress progress) {
	if (!s_isRunning) {
		return false;
	}
	strcopy(progress.map, sizeof(progress.map), s_job.map);
	progress.isCompressed = s_isCompressed;
	progress.stage = s_stage;
	FetchProgress fetch;
	Fetch_GetProgress(fetch);
	progress.bytesTotal = fetch.bytesTotal;
	progress.bytesDone = fetch.bytesDone;
	progress.percent = fetch.percent;
	float seconds = GetEngineTime() - s_startTime;
	progress.bytesPerSecond = seconds > 0.5 ? RoundToFloor(float(progress.bytesDone) / seconds) : 0;
	progress.position = s_jobsDone + 1;
	progress.count = s_jobsDone + 1 + s_queue.Length;
	progress.remaining = 1 + s_queue.Length;
	return true;
}

/**
 * Cancels the running download and empties the queue. A running request is
 * aborted at once; a running decompression ends in the background and its
 * files are deleted then.
 *
 * @return            The number of downloads cancelled, running and queued.
 */
stock int Downloads_CancelAll() {
	int cancelled = s_queue.Length;
	s_queue.Clear();
	if (s_isRunning && s_stage == DownloadStage_Fastdl) {
		// The map is installed; its fast download copy finishes, then the
		// empty queue ends the run.
		return cancelled;
	}
	if (s_isRunning) {
		cancelled++;
		AbandonRunning();
		ETF2L_LogInfo("Cancelled the download of %s", s_job.map);
		s_isRunning = false;
	}
	if (cancelled > 0) {
		Downloads_OnIdle();
	}
	return cancelled;
}

// Aborts the running fetch and deletes its file, or leaves a running
// decompression's files to its callback, which is now stale.
static void AbandonRunning() {
	switch (s_stage) {
		case DownloadStage_Fetch: {
			Fetch_Abort();
			DeleteTempFile(s_partPath);
		}
		case DownloadStage_Decompress: {
			// OnDecompressed deletes the part file and the output.
		}
		case DownloadStage_Fastdl: {
			// Downloads_CancelAll lets this stage finish.
		}
	}
	s_generation++;
}

// ------------------------------------------------------------------- start

// Takes the next job off the queue as the running one, which begins on the
// next frame (BeginRunning); false when the queue is empty.
static bool StartNext() {
	if (s_queue.Length == 0) {
		return false;
	}
	s_queue.GetArray(0, s_job);
	s_queue.Erase(0);
	s_isRunning = true;
	s_generation++;
	s_fastdlResult = FastdlResult_None;
	s_stage = DownloadStage_Fetch;
	s_isCompressed = Downloads_CanDecompress();
	s_startTime = GetEngineTime();
	s_partPath[0] = '\0';
	s_chunkPath[0] = '\0';
	s_stagingPath[0] = '\0';
	strcopy(s_jobBaseUrl, sizeof(s_jobBaseUrl), s_baseUrl);
	s_job.maxBytes = s_maxBytes;
	Fastdl_GetDirectory(s_jobFastdlDirectory);
	RequestFrame(BeginRunning, s_generation);
	return true;
}

// Chooses the running job's files and starts its fetch, unless a cancel
// since its start changed the generation.
static void BeginRunning(int generation) {
	if (generation != s_generation) {
		return;
	}
	DownloadResult refusal;
	if (!ChooseTarget(refusal)) {
		Finish(refusal);
		return;
	}
	if (s_jobBaseUrl[0] == '\0') {
		ETF2L_LogError("No download URL for the download of %s; set sm_etf2l_maps_download_url", s_job.map);
		Finish(DownloadResult_Failed);
		return;
	}
	if (!MapFiles_EnsureDirectory(DOWNLOADED_MAPS_DIR)) {
		ETF2L_LogError("Cannot create %s for the download of %s", DOWNLOADED_MAPS_DIR, s_job.map);
		Finish(DownloadResult_Failed);
		return;
	}
	SetTempPaths();
	if (!MapFiles_CanWrite(s_partPath)) {
		ETF2L_LogError("Cannot write %s for the download of %s; check the directory's permissions", s_partPath,
		               s_job.map);
		Finish(DownloadResult_Failed);
		return;
	}
	StartFetch();
}

// The temp files of the running download, next to its target.
static void SetTempPaths() {
	char directory[PLATFORM_MAX_PATH];
	strcopy(directory, sizeof(directory), s_targetPath);
	directory[FindCharInString(directory, '/', true)] = '\0';
	char ownMark[TEMP_MARK_LENGTH];
	MapFiles_FormatTempMark(ownMark, sizeof(ownMark));
	FormatEx(s_partPath, sizeof(s_partPath), "%s/%s.bsp%s%d.part", directory, s_job.map, ownMark, s_job.id);
	FormatEx(s_chunkPath, sizeof(s_chunkPath), "%s/%s.bsp%s%d.chunk", directory, s_job.map, ownMark, s_job.id);
	FormatEx(s_stagingPath, sizeof(s_stagingPath), "%s/%s.bsp%s%d.new", directory, s_job.map, ownMark, s_job.id);
}

// The file the map goes to; false with the reason when it may not be
// downloaded (any more).
static bool ChooseTarget(DownloadResult &refusal) {
	MapAvailability availability;
	Availability_Find(s_job.map, availability);
	if (!s_job.isForced) {
		FormatEx(s_targetPath, sizeof(s_targetPath), "%s/%s.bsp", DOWNLOADED_MAPS_DIR, s_job.map);
		refusal = DownloadResult_AlreadyThere;
		return !availability.IsOnServer();
	}

	if (Availability_IsCurrentMap(s_job.map)) {
		refusal = DownloadResult_IsCurrentMap;
		return false;
	}
	if (availability.isReplaceable) {
		strcopy(s_targetPath, sizeof(s_targetPath), availability.replaceablePath);
		return true;
	}
	if (availability.IsOnServer()) {
		refusal = DownloadResult_NotReplaceable;
		return false;
	}
	FormatEx(s_targetPath, sizeof(s_targetPath), "%s/%s.bsp", DOWNLOADED_MAPS_DIR, s_job.map);
	return true;
}

// -------------------------------------------------------------------- fetch

// Fetches the map as .bsp.bz2 while it is compressed, else as .bsp.
static void StartFetch() {
	FormatEx(s_url, sizeof(s_url), "%s/%s.bsp%s", s_jobBaseUrl, s_job.map, s_isCompressed ? ".bz2" : "");
	Fetch_Start(s_url, s_partPath, s_chunkPath, s_job.maxBytes, OnFetched);
}

// A server without the .bz2 is asked for the .bsp.
static void OnFetched(FetchResult result) {
	switch (result) {
		case FetchResult_Done: {
			OnTransferred();
		}
		case FetchResult_NotFound: {
			if (!s_isCompressed) {
				Finish(DownloadResult_NotFound);
				return;
			}
			s_isCompressed = false;
			StartFetch();
		}
		case FetchResult_TooLarge: {
			Finish(DownloadResult_TooLarge);
		}
		default: {
			Finish(DownloadResult_Failed);
		}
	}
}

static void OnTransferred() {
	if (s_isCompressed) {
		Decompress();
		return;
	}
	Install(s_partPath);
}

// -------------------------------------------------------------- decompress

static void Decompress() {
	s_stage = DownloadStage_Decompress;
	// A cancel bumps the generation and leaves these files to the callback.
	DataPack pack = new DataPack();
	pack.WriteCell(s_generation);
	pack.WriteString(s_partPath);
	pack.WriteString(s_stagingPath);
	// Stops a .bz2 that unpacks to more than a map may have.
	ArchiveLimits limits = new ArchiveLimits();
	limits.MaxSize = s_job.maxBytes;
	Compression.DecompressFile(s_partPath, s_stagingPath, OnDecompressed, pack, CodecFormat_Bzip2, true, false, false,
	                           ArchivePriority_Normal, limits);
	delete limits;
}

// The downloaded .bz2 stays until Finish, for the fast download.
static void OnDecompressed(ArchiveError error, ArchiveResult result, any data) {
	DataPack pack = view_as<DataPack>(data);
	pack.Reset();
	int generation = pack.ReadCell();
	char partPath[PLATFORM_MAX_PATH];
	pack.ReadString(partPath, sizeof(partPath));
	char stagingPath[PLATFORM_MAX_PATH];
	pack.ReadString(stagingPath, sizeof(stagingPath));
	delete pack;

	if (generation != s_generation) {
		DeleteFile(partPath);
		DeleteFile(stagingPath);
		return;
	}
	if (error == ArchiveError_LimitSize) {
		DeleteFile(s_stagingPath);
		Finish(DownloadResult_TooLarge);
		return;
	}
	if (error != ArchiveError_None) {
		char message[256];
		result.GetMessage(message, sizeof(message));
		char shownMessage[sizeof(message) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(message, shownMessage, sizeof(shownMessage));
		char shownUrl[SHOWN_URL_LENGTH];
		ETF2L_Escape(s_url, shownUrl, sizeof(shownUrl));
		ETF2L_LogError("Cannot decompress %s: %s", shownUrl, shownMessage);
		DeleteFile(s_stagingPath);
		Finish(DownloadResult_Failed);
		return;
	}
	Install(s_stagingPath);
}

// ----------------------------------------------------------------- install

// Checks the downloaded map and moves it onto its target.
static void Install(const char[] path) {
	DownloadResult refusal;
	if (!IsAcceptableMap(path, refusal)) {
		DeleteFile(path);
		Finish(refusal);
		return;
	}
	if (!RenameFile(s_targetPath, path)) {
		ETF2L_LogError("Cannot move %s onto %s", path, s_targetPath);
		DeleteFile(path);
		Finish(DownloadResult_Failed);
		return;
	}
	char shownUrl[SHOWN_URL_LENGTH];
	ETF2L_Escape(s_url, shownUrl, sizeof(shownUrl));
	ETF2L_LogInfo("Installed %s from %s", s_targetPath, shownUrl);
	PutOnFastdl();
}

static bool IsAcceptableMap(const char[] path, DownloadResult &refusal) {
	if (FileSize(path) > s_job.maxBytes) {
		refusal = DownloadResult_TooLarge;
		return false;
	}
	File file = OpenFile(path, "rb");
	if (file == null) {
		ETF2L_LogError("Cannot read %s", path);
		refusal = DownloadResult_Failed;
		return false;
	}
	int magic;
	bool isRead = file.ReadInt32(magic);
	delete file;
	refusal = DownloadResult_NotAMap;
	return isRead && magic == BSP_MAGIC;
}

// ------------------------------------------------------------ fast download

// Puts the installed map into the local fast download directory, if any;
// the downloaded .bz2 goes there as it is.
static void PutOnFastdl() {
	if (!s_jobFastdlDirectory.IsSet()) {
		Finish(DownloadResult_Done);
		return;
	}
	s_stage = DownloadStage_Fastdl;
	char bz2Path[PLATFORM_MAX_PATH];
	if (s_isCompressed) {
		strcopy(bz2Path, sizeof(bz2Path), s_partPath);
	}
	Fastdl_Put(s_jobFastdlDirectory, s_job.map, s_job.id, s_targetPath, bz2Path, s_job.isForced, OnPutOnFastdl);
}

static void OnPutOnFastdl(FastdlResult result) {
	s_fastdlResult = result;
	Finish(DownloadResult_Done);
}

// ------------------------------------------------------------------ finish

// The next job runs before the result is told, so that a progress display
// redrawn for the result shows it.
static void Finish(DownloadResult result) {
	DeleteTempFile(s_partPath);
	DeleteTempFile(s_stagingPath);
	DownloadJob job;
	job = s_job;
	FastdlResult fastdl = s_fastdlResult;
	s_isRunning = false;
	s_jobsDone++;

	bool hasNext = StartNext();
	Downloads_OnFinished(job, result, fastdl);
	if (!hasNext && !s_isRunning) {
		Downloads_OnIdle();
	}
}

// Deletes a temp file of the running download, once it has its paths.
static void DeleteTempFile(const char[] path) {
	if (path[0] != '\0') {
		DeleteFile(path);
	}
}
