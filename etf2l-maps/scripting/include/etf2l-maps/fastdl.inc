/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The local fast download: the maps directory of a fast download served from
 * this server's own host, which every download (download.inc) puts its
 * installed map into as well. With the smarchive extension loaded the map
 * goes there as <map>.bsp.bz2 (the .bz2 the download server sent, or the
 * installed map compressed at level FASTDL_COMPRESSION_LEVEL), without it as
 * <map>.bsp, and the other of the two files is deleted. A put of a normal
 * download keeps a file the directory has, a forced one replaces it.
 *
 * The file is copied a slice per frame (copy.inc) into a temp file in the
 * directory, whose name carries this server's temp mark
 * (MapFiles_FormatTempMark), given mode
 * FASTDL_FILE_MODE and renamed onto its name, so the web server never
 * serves a half-written map. A put runs to its end once started.
 *
 * A download takes the directory as configured when it starts
 * (Fastdl_GetDirectory) and hands it to Fastdl_Put after the install.
 */

#if defined _etf2l_maps_fastdl_included
#endinput
#endif
#define _etf2l_maps_fastdl_included

#undef REQUIRE_EXTENSIONS
#include <smarchive>
#define REQUIRE_EXTENSIONS
#include <etf2l-maps/pools>
#include <etf2l-maps/mapfiles>
#include <etf2l-maps/copy>

#define FASTDL_COMPRESSION_LEVEL 9
#define FASTDL_FILE_MODE (FPERM_U_READ | FPERM_U_WRITE | FPERM_G_READ | FPERM_G_WRITE | FPERM_O_READ)
// The longest name a put writes in the directory, its temp file's: "/", a
// map name, ".bsp.bz2", DOWNLOAD_TEMP_MARK, a port and "-", a download id
// and ".new".
#define FASTDL_LONGEST_NAME (1 + (MAP_NAME_LENGTH - 1) + 8 + 12 + 6 + 10 + 4)
// The longest directory path whose files' file:// paths fit PLATFORM_MAX_PATH.
#define FASTDL_MAX_PATH_LENGTH (PLATFORM_MAX_PATH - 1 - FILE_URL_PREFIX_LENGTH - FASTDL_LONGEST_NAME)

/** What became of the fast download copy of a download. */
enum FastdlResult {
	FastdlResult_None = 0,     /**< no local fast download directory, or the map was not installed */
	FastdlResult_Copied,       /**< the map is in the fast download directory */
	FastdlResult_AlreadyThere, /**< the directory has the file, kept by a normal download */
	FastdlResult_Failed        /**< file or compression error; logged */
}

/** The local fast download directory as configured at one moment (Fastdl_GetDirectory). */
enum struct FastdlDirectory {
	char path[PLATFORM_MAX_PATH]; /**< absolute, without trailing "/"; empty: none */

	bool IsSet() {
		return this.path[0] != '\0';
	}
}

/** Called once a put ended. */
typedef FastdlPutDone = function void(FastdlResult result);

static FastdlDirectory s_directory; // as configured, for the next download
static bool s_areTempFilesRemoved;

// The running put.
static bool s_isPutting;
static FastdlPutDone s_onDone;
static char s_map[MAP_NAME_LENGTH];
static char s_installedPath[PLATFORM_MAX_PATH];
static char s_compressedPath[PLATFORM_MAX_PATH]; // the installed map compressed for the put, next to it
static char s_filePath[PLATFORM_MAX_PATH];       // file://, the file in the fast download directory
static char s_tempPath[PLATFORM_MAX_PATH];       // file://, the copy being written there

/**
 * Sets the local fast download directory, used by the downloads that start
 * after it.
 *
 * @param path        The absolute path of the fast download's maps
 *                    directory, empty for none. A relative path, and one
 *                    longer than FASTDL_MAX_PATH_LENGTH, is logged and
 *                    taken as none.
 */
stock void Fastdl_Configure(const char[] path) {
	strcopy(s_directory.path, sizeof(s_directory.path), path);
	MapFiles_TrimTrailingSlashes(s_directory.path);
	char shownPath[SHOWN_PATH_LENGTH];
	ETF2L_Escape(path, shownPath, sizeof(shownPath));
	if (path[0] != '\0' && path[0] != '/') {
		ETF2L_LogWarning("The fast download path \"%s\" is not absolute; maps are not put on the fast download",
		                 shownPath);
		s_directory.path[0] = '\0';
		return;
	}
	if (strlen(s_directory.path) > FASTDL_MAX_PATH_LENGTH) {
		ETF2L_LogWarning("The fast download path \"%s\" is longer than %d characters; maps are not put on the fast "
		                 ... "download", shownPath, FASTDL_MAX_PATH_LENGTH);
		s_directory.path[0] = '\0';
	}
}

/** The directory as configured now, for a download that starts. */
stock void Fastdl_GetDirectory(FastdlDirectory directory) {
	directory = s_directory;
}

/**
 * Deletes, once per load of the plugin, the temp files a previous run of
 * this server left in the configured directory, and the stale ones of other
 * servers sharing it (MapFiles_RemoveTempFilesIn). Call it while no
 * download runs.
 */
stock void Fastdl_RemoveTempFiles() {
	if (s_areTempFilesRemoved) {
		return;
	}
	s_areTempFilesRemoved = true;
	if (!s_directory.IsSet()) {
		return;
	}
	char directory[PLATFORM_MAX_PATH];
	FormatEx(directory, sizeof(directory), "%s%s", FILE_URL_PREFIX, s_directory.path);
	MapFiles_RemoveTempFilesIn(directory);
}

/**
 * Puts an installed map into the fast download directory; onDone gets the
 * result, at once or on a later frame.
 *
 * @param directory      The directory as the download started with; must be set.
 * @param downloadId     Unique among the downloads of this run, for the temp files' names.
 * @param installedPath  The installed map.
 * @param bz2Path        The .bz2 the map was decompressed from, empty when the
 *                       download server sent the .bsp.
 * @param isForced       Replace a file the directory has.
 * @error                No directory, or a put is running already.
 */
stock void Fastdl_Put(FastdlDirectory directory, const char[] map, int downloadId, const char[] installedPath,
                      const char[] bz2Path, bool isForced, FastdlPutDone onDone) {
	if (!directory.IsSet()) {
		ThrowError("Cannot put %s on the fast download: no directory", map);
	}
	if (s_isPutting) {
		ThrowError("Cannot put %s on the fast download: %s is still being put there", map, s_map);
	}
	s_isPutting = true;
	s_onDone = onDone;
	strcopy(s_map, sizeof(s_map), map);
	strcopy(s_installedPath, sizeof(s_installedPath), installedPath);
	FormatCompressedPath(downloadId);

	char url[PLATFORM_MAX_PATH];
	FormatEx(url, sizeof(url), "%s%s", FILE_URL_PREFIX, directory.path);
	if (!DirExists(url)) {
		char shownDirectory[SHOWN_PATH_LENGTH];
		ETF2L_Escape(directory.path, shownDirectory, sizeof(shownDirectory));
		ETF2L_LogWarning("The fast download directory %s does not exist; %s is not put there", shownDirectory, map);
		EndPut(FastdlResult_Failed);
		return;
	}

	bool hasBz2 = bz2Path[0] != '\0';
	bool isBz2 = hasBz2 || CanCompress();
	char extension[16];
	strcopy(extension, sizeof(extension), isBz2 ? ".bsp.bz2" : ".bsp");
	FormatEx(s_filePath, sizeof(s_filePath), "%s/%s%s", url, map, extension);
	char ownMark[TEMP_MARK_LENGTH];
	MapFiles_FormatTempMark(ownMark, sizeof(ownMark));
	FormatEx(s_tempPath, sizeof(s_tempPath), "%s/%s%s%s%d.new", url, map, extension, ownMark, downloadId);
	if (!isForced && FileExists(s_filePath)) {
		EndPut(FastdlResult_AlreadyThere);
		return;
	}

	if (!isBz2) {
		StartCopy(installedPath);
		return;
	}
	if (hasBz2) {
		StartCopy(bz2Path);
		return;
	}
	Bzip2Options options = new Bzip2Options();
	options.Level = FASTDL_COMPRESSION_LEVEL;
	Compression.CompressFile(installedPath, s_compressedPath, options, OnCompressed, _, true, false);
	delete options;
}

// Whether the map can be compressed: the smarchive extension is loaded.
static bool CanCompress() {
	return GetFeatureStatus(FeatureType_Native, "Compression.CompressFile") == FeatureStatus_Available;
}

// Next to the installed map, a temp file of the downloads.
static void FormatCompressedPath(int downloadId) {
	char directory[PLATFORM_MAX_PATH];
	strcopy(directory, sizeof(directory), s_installedPath);
	directory[FindCharInString(directory, '/', true)] = '\0';
	char ownMark[TEMP_MARK_LENGTH];
	MapFiles_FormatTempMark(ownMark, sizeof(ownMark));
	FormatEx(s_compressedPath, sizeof(s_compressedPath), "%s/%s.bsp%s%d.bz2", directory, s_map, ownMark, downloadId);
}

// A put is never aborted, so this is the running put's unless the plugin was
// reloaded, which kills the callback.
static void OnCompressed(ArchiveError error, ArchiveResult result, any data) {
	if (error != ArchiveError_None) {
		char message[256];
		result.GetMessage(message, sizeof(message));
		char shownMessage[sizeof(message) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(message, shownMessage, sizeof(shownMessage));
		ETF2L_LogError("Cannot compress %s for the fast download: %s", s_installedPath, shownMessage);
		EndPut(FastdlResult_Failed);
		return;
	}
	StartCopy(s_compressedPath);
}

static void StartCopy(const char[] source) {
	SlicedCopy_Start(source, s_tempPath, "wb", OnCopied);
}

static void OnCopied(bool isCopied) {
	if (!isCopied) {
		DeleteFile(s_tempPath);
		EndPut(FastdlResult_Failed);
		return;
	}
	MoveCopyIntoPlace();
}

static void MoveCopyIntoPlace() {
	if (!SetFilePermissions(s_tempPath, FASTDL_FILE_MODE)) {
		char shownTemp[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_tempPath, shownTemp, sizeof(shownTemp));
		ETF2L_LogError("Cannot set the mode of %s", shownTemp);
		DeleteFile(s_tempPath);
		EndPut(FastdlResult_Failed);
		return;
	}
	if (!RenameFile(s_filePath, s_tempPath)) {
		char shownTemp[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_tempPath, shownTemp, sizeof(shownTemp));
		char shownFile[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_filePath, shownFile, sizeof(shownFile));
		ETF2L_LogError("Cannot move %s onto %s", shownTemp, shownFile);
		DeleteFile(s_tempPath);
		EndPut(FastdlResult_Failed);
		return;
	}
	char shownFile[SHOWN_PATH_LENGTH];
	Copy_GetShownPath(s_filePath, shownFile, sizeof(shownFile));
	ETF2L_LogInfo("Put %s on the fast download", shownFile);
	DeleteOtherForm();
	EndPut(FastdlResult_Copied);
}

// <map>.bsp next to a new <map>.bsp.bz2, or the other way round.
static void DeleteOtherForm() {
	char other[PLATFORM_MAX_PATH];
	strcopy(other, sizeof(other), s_filePath);
	if (StrEndsWith(other, ".bz2")) {
		other[strlen(other) - 4] = '\0';
	} else {
		StrCat(other, sizeof(other), ".bz2");
	}
	if (FileExists(other) && !DeleteFile(other)) {
		char shownOther[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(other, shownOther, sizeof(shownOther));
		char shownFile[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_filePath, shownFile, sizeof(shownFile));
		ETF2L_LogError("Cannot delete %s, which the fast download serves next to %s", shownOther, shownFile);
	}
}

static bool StrEndsWith(const char[] text, const char[] suffix) {
	int offset = strlen(text) - strlen(suffix);
	return offset >= 0 && StrEqual(text[offset], suffix);
}

// Deletes the compressed copy and hands the result on.
static void EndPut(FastdlResult result) {
	DeleteFile(s_compressedPath);
	s_isPutting = false;
	Call_StartFunction(null, s_onDone);
	Call_PushCell(result);
	Call_Finish();
}
