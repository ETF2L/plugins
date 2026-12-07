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
 * Temp files carry this server's temp mark (TempFiles_FormatMark) in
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
#include <etf2l-common/directories>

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

static ArrayList s_Queue; // DownloadJob, waiting
static int s_NextJobId;
static bool s_IsRunning;
static DownloadJob s_Job;
// Callbacks of a decompression carry the generation of their download; a
// cancelled one's do not match and only clean up.
static int s_Generation;

// As configured, for the next download.
static char s_BaseUrl[DOWNLOAD_URL_LENGTH];
static int s_MaxBytes;
// As the running download started with; its size limit is in s_Job.
static char s_JobBaseUrl[DOWNLOAD_URL_LENGTH];
static FastdlDirectory s_JobFastdlDirectory;
static int s_JobsDone; // of the current run of the queue, for the position

static DownloadStage s_Stage;
static bool s_IsCompressed;
static float s_StartTime;
static char s_Url[DOWNLOAD_URL_LENGTH];
static char s_TargetPath[PLATFORM_MAX_PATH];
static char s_PartPath[PLATFORM_MAX_PATH];
static char s_ChunkPath[PLATFORM_MAX_PATH];
static char s_StagingPath[PLATFORM_MAX_PATH];
static FastdlResult s_FastdlResult;

/**
 * Creates the queue of the downloads.
 */
void Downloads_Init() {
	s_Queue = new ArrayList(sizeof(DownloadJob));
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
void Downloads_Configure(const char[] baseUrl, int maxBytes) {
	strcopy(s_BaseUrl, sizeof(s_BaseUrl), baseUrl);
	MapFiles_TrimTrailingSlashes(s_BaseUrl);
	s_MaxBytes = maxBytes;
	if (strlen(s_BaseUrl) > DOWNLOAD_MAX_BASE_URL_LENGTH) {
		char shownUrl[SHOWN_URL_LENGTH];
		ETF2L_Escape(baseUrl, shownUrl, sizeof(shownUrl));
		ETF2L_LogError("The download URL \"%s\" is longer than %d characters; maps cannot be downloaded", shownUrl,
		               DOWNLOAD_MAX_BASE_URL_LENGTH);
		s_BaseUrl[0] = '\0';
	}
}

/** Whether maps are asked for as .bz2 first: the smarchive extension is loaded. */
static bool CanDecompress() {
	return GetFeatureStatus(FeatureType_Native, "Compression.DecompressFile") == FeatureStatus_Available;
}

/**
 * Queues a download.
 *
 * @return            The job's id, 0 when the map is queued or downloading
 *                    already.
 */
int Downloads_Enqueue(const char[] map, bool isForced, int requester) {
	if (Downloads_IsQueued(map)) {
		return 0;
	}
	DownloadJob job;
	job.id = ++s_NextJobId;
	strcopy(job.map, sizeof(job.map), map);
	job.isForced = isForced;
	job.requester = requester;
	s_Queue.PushArray(job);

	if (!s_IsRunning) {
		s_JobsDone = 0;
		StartNext();
	}
	return job.id;
}

/**
 * The job of a map that is downloading or waiting for its download.
 *
 * @return            The job's id, 0 when the map is neither.
 */
int Downloads_FindJob(const char[] map) {
	if (s_IsRunning && StrEqual(s_Job.map, map, false)) {
		return s_Job.id;
	}
	DownloadJob job;
	for (int i = 0; i < s_Queue.Length; i++) {
		s_Queue.GetArray(i, job);
		if (StrEqual(job.map, map, false)) {
			return job.id;
		}
	}
	return 0;
}

/** Whether a map is downloading or waiting for its download. */
bool Downloads_IsQueued(const char[] map) {
	return Downloads_FindJob(map) != 0;
}

/** Whether a map is the one downloading right now. */
bool Downloads_IsRunning(const char[] map) {
	return s_IsRunning && StrEqual(s_Job.map, map, false);
}

/** Whether any download runs. */
bool Downloads_IsBusy() {
	return s_IsRunning;
}

/** Whether the running download is installed and only its fast download copy runs, which a cancel lets finish. */
bool Downloads_IsFinishingFastdl() {
	return s_IsRunning && s_Stage == DownloadStage_Fastdl;
}

/**
 * The progress of the running download.
 *
 * @return            False when none runs.
 */
bool Downloads_GetProgress(DownloadProgress progress) {
	if (!s_IsRunning) {
		return false;
	}
	strcopy(progress.map, sizeof(progress.map), s_Job.map);
	progress.isCompressed = s_IsCompressed;
	progress.stage = s_Stage;
	FetchProgress fetch;
	Fetch_GetProgress(fetch);
	progress.bytesTotal = fetch.bytesTotal;
	progress.bytesDone = fetch.bytesDone;
	progress.percent = fetch.percent;
	float seconds = GetEngineTime() - s_StartTime;
	progress.bytesPerSecond = seconds > 0.5 ? RoundToFloor(float(progress.bytesDone) / seconds) : 0;
	progress.position = s_JobsDone + 1;
	progress.count = s_JobsDone + 1 + s_Queue.Length;
	progress.remaining = 1 + s_Queue.Length;
	return true;
}

/**
 * Cancels the running download and empties the queue. A running request is
 * aborted at once; a running decompression ends in the background and its
 * files are deleted then.
 *
 * @return            The number of downloads cancelled, running and queued.
 */
int Downloads_CancelAll() {
	int cancelled = s_Queue.Length;
	s_Queue.Clear();
	if (s_IsRunning && s_Stage == DownloadStage_Fastdl) {
		// The map is installed; its fast download copy finishes, then the
		// empty queue ends the run.
		return cancelled;
	}
	if (s_IsRunning) {
		cancelled++;
		AbandonRunning();
		ETF2L_LogInfo("Cancelled the download of %s", s_Job.map);
		s_IsRunning = false;
	}
	if (cancelled > 0) {
		Downloads_OnIdle();
	}
	return cancelled;
}

// Aborts the running fetch and deletes its file, or leaves a running
// decompression's files to its callback, which is now stale.
static void AbandonRunning() {
	switch (s_Stage) {
		case DownloadStage_Fetch: {
			Fetch_Abort();
			DeleteTempFile(s_PartPath);
		}
		case DownloadStage_Decompress: {
			// OnDecompressed deletes the part file and the output.
		}
		case DownloadStage_Fastdl: {
			// Downloads_CancelAll lets this stage finish.
		}
	}
	s_Generation++;
}

// ------------------------------------------------------------------- start

// Takes the next job off the queue as the running one, which begins on the
// next frame (BeginRunning); false when the queue is empty.
static bool StartNext() {
	if (s_Queue.Length == 0) {
		return false;
	}
	s_Queue.GetArray(0, s_Job);
	s_Queue.Erase(0);
	s_IsRunning = true;
	s_Generation++;
	s_FastdlResult = FastdlResult_None;
	s_Stage = DownloadStage_Fetch;
	s_IsCompressed = CanDecompress();
	s_StartTime = GetEngineTime();
	s_PartPath[0] = '\0';
	s_ChunkPath[0] = '\0';
	s_StagingPath[0] = '\0';
	strcopy(s_JobBaseUrl, sizeof(s_JobBaseUrl), s_BaseUrl);
	s_Job.maxBytes = s_MaxBytes;
	Fastdl_GetDirectory(s_JobFastdlDirectory);
	RequestFrame(BeginRunning, s_Generation);
	return true;
}

// Chooses the running job's files and starts its fetch, unless a cancel
// since its start changed the generation.
static void BeginRunning(int generation) {
	if (generation != s_Generation) {
		return;
	}
	DownloadResult refusal;
	if (!ChooseTarget(refusal)) {
		Finish(refusal);
		return;
	}
	if (s_JobBaseUrl[0] == '\0') {
		ETF2L_LogError("No download URL for the download of %s; set sm_etf2l_maps_download_url", s_Job.map);
		Finish(DownloadResult_Failed);
		return;
	}
	if (!Directories_Create(DOWNLOADED_MAPS_DIR, DIRECTORIES_MODE_SHARED)) {
		ETF2L_LogError("Cannot create %s for the download of %s", DOWNLOADED_MAPS_DIR, s_Job.map);
		Finish(DownloadResult_Failed);
		return;
	}
	SetTempPaths();
	if (!MapFiles_CanWrite(s_PartPath)) {
		ETF2L_LogError("Cannot write %s for the download of %s; check the directory's permissions", s_PartPath,
		               s_Job.map);
		Finish(DownloadResult_Failed);
		return;
	}
	StartFetch();
}

// The temp files of the running download, next to its target.
static void SetTempPaths() {
	char directory[PLATFORM_MAX_PATH];
	strcopy(directory, sizeof(directory), s_TargetPath);
	directory[FindCharInString(directory, '/', true)] = '\0';
	char ownMark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark(TEMP_OWNER, ownMark, sizeof(ownMark));
	FormatEx(s_PartPath, sizeof(s_PartPath), "%s/%s.bsp%s%d.part", directory, s_Job.map, ownMark, s_Job.id);
	FormatEx(s_ChunkPath, sizeof(s_ChunkPath), "%s/%s.bsp%s%d.chunk", directory, s_Job.map, ownMark, s_Job.id);
	FormatEx(s_StagingPath, sizeof(s_StagingPath), "%s/%s.bsp%s%d.new", directory, s_Job.map, ownMark, s_Job.id);
}

// The file the map goes to; false with the reason when it may not be
// downloaded (any more).
static bool ChooseTarget(DownloadResult &refusal) {
	MapAvailability availability;
	Availability_Find(s_Job.map, availability);
	if (!s_Job.isForced) {
		FormatEx(s_TargetPath, sizeof(s_TargetPath), "%s/%s.bsp", DOWNLOADED_MAPS_DIR, s_Job.map);
		refusal = DownloadResult_AlreadyThere;
		return !availability.IsOnServer();
	}

	if (Availability_IsCurrentMap(s_Job.map)) {
		refusal = DownloadResult_IsCurrentMap;
		return false;
	}
	if (availability.isReplaceable) {
		strcopy(s_TargetPath, sizeof(s_TargetPath), availability.replaceablePath);
		return true;
	}
	if (availability.IsOnServer()) {
		refusal = DownloadResult_NotReplaceable;
		return false;
	}
	FormatEx(s_TargetPath, sizeof(s_TargetPath), "%s/%s.bsp", DOWNLOADED_MAPS_DIR, s_Job.map);
	return true;
}

// -------------------------------------------------------------------- fetch

// Fetches the map as .bsp.bz2 while it is compressed, else as .bsp.
static void StartFetch() {
	FormatEx(s_Url, sizeof(s_Url), "%s/%s.bsp%s", s_JobBaseUrl, s_Job.map, s_IsCompressed ? ".bz2" : "");
	Fetch_Start(s_Url, s_PartPath, s_ChunkPath, s_Job.maxBytes, OnFetched);
}

// A server without the .bz2 is asked for the .bsp.
static void OnFetched(FetchResult result) {
	switch (result) {
		case FetchResult_Done: {
			OnTransferred();
		}
		case FetchResult_NotFound: {
			if (!s_IsCompressed) {
				Finish(DownloadResult_NotFound);
				return;
			}
			s_IsCompressed = false;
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
	if (s_IsCompressed) {
		Decompress();
		return;
	}
	Install(s_PartPath);
}

// -------------------------------------------------------------- decompress

static void Decompress() {
	s_Stage = DownloadStage_Decompress;
	// A cancel bumps the generation and leaves these files to the callback.
	DataPack pack = new DataPack();
	pack.WriteCell(s_Generation);
	pack.WriteString(s_PartPath);
	pack.WriteString(s_StagingPath);
	// Stops a .bz2 that unpacks to more than a map may have.
	ArchiveLimits limits = new ArchiveLimits();
	limits.MaxSize = s_Job.maxBytes;
	Compression.DecompressFile(s_PartPath, s_StagingPath, OnDecompressed, pack, CodecFormat_Bzip2, true, false, false,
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

	if (generation != s_Generation) {
		DeleteFile(partPath);
		DeleteFile(stagingPath);
		return;
	}
	if (error == ArchiveError_LimitSize) {
		DeleteFile(s_StagingPath);
		Finish(DownloadResult_TooLarge);
		return;
	}
	if (error != ArchiveError_None) {
		char message[256];
		result.GetMessage(message, sizeof(message));
		char shownMessage[sizeof(message) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(message, shownMessage, sizeof(shownMessage));
		char shownUrl[SHOWN_URL_LENGTH];
		ETF2L_Escape(s_Url, shownUrl, sizeof(shownUrl));
		ETF2L_LogError("Cannot decompress %s: %s", shownUrl, shownMessage);
		DeleteFile(s_StagingPath);
		Finish(DownloadResult_Failed);
		return;
	}
	Install(s_StagingPath);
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
	if (!RenameFile(s_TargetPath, path)) {
		ETF2L_LogError("Cannot move %s onto %s", path, s_TargetPath);
		DeleteFile(path);
		Finish(DownloadResult_Failed);
		return;
	}
	char shownUrl[SHOWN_URL_LENGTH];
	ETF2L_Escape(s_Url, shownUrl, sizeof(shownUrl));
	ETF2L_LogInfo("Installed %s from %s", s_TargetPath, shownUrl);
	PutOnFastdl();
}

static bool IsAcceptableMap(const char[] path, DownloadResult &refusal) {
	if (FileSize(path) > s_Job.maxBytes) {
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
	if (!s_JobFastdlDirectory.IsSet()) {
		Finish(DownloadResult_Done);
		return;
	}
	s_Stage = DownloadStage_Fastdl;
	char bz2Path[PLATFORM_MAX_PATH];
	if (s_IsCompressed) {
		strcopy(bz2Path, sizeof(bz2Path), s_PartPath);
	}
	Fastdl_Put(s_JobFastdlDirectory, s_Job.map, s_Job.id, s_TargetPath, bz2Path, s_Job.isForced, OnPutOnFastdl);
}

static void OnPutOnFastdl(FastdlResult result) {
	s_FastdlResult = result;
	Finish(DownloadResult_Done);
}

// ------------------------------------------------------------------ finish

// The next job runs before the result is told, so that a progress display
// redrawn for the result shows it.
static void Finish(DownloadResult result) {
	DeleteTempFile(s_PartPath);
	DeleteTempFile(s_StagingPath);
	DownloadJob job;
	job = s_Job;
	FastdlResult fastdl = s_FastdlResult;
	s_IsRunning = false;
	s_JobsDone++;

	bool hasNext = StartNext();
	Downloads_OnFinished(job, result, fastdl);
	if (!hasNext && !s_IsRunning) {
		Downloads_OnIdle();
	}
}

// Deletes a temp file of the running download, once it has its paths.
static void DeleteTempFile(const char[] path) {
	if (path[0] != '\0') {
		DeleteFile(path);
	}
}
