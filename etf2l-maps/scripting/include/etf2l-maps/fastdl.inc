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
 * (TempFiles_FormatMark), given mode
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
#include <etf2l-common/strings>

#define FASTDL_COMPRESSION_LEVEL 9
#define FASTDL_FILE_MODE (FPERM_U_READ | FPERM_U_WRITE | FPERM_G_READ | FPERM_G_WRITE | FPERM_O_READ)
// The longest name a put writes in the directory, its temp file's: "/", a
// map name, ".bsp.bz2", the temp mark (TEMPFILES_MARK_LENGTH), a download id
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

static FastdlDirectory s_Directory; // as configured, for the next download
static bool s_AreTempFilesRemoved;

// The running put.
static bool s_IsPutting;
static FastdlPutDone s_OnDone;
static char s_Map[MAP_NAME_LENGTH];
static char s_InstalledPath[PLATFORM_MAX_PATH];
static char s_CompressedPath[PLATFORM_MAX_PATH]; // the installed map compressed for the put, next to it
static char s_FilePath[PLATFORM_MAX_PATH];       // file://, the file in the fast download directory
static char s_TempPath[PLATFORM_MAX_PATH];       // file://, the copy being written there

/**
 * Sets the local fast download directory, used by the downloads that start
 * after it.
 *
 * @param path        The absolute path of the fast download's maps
 *                    directory, empty for none. A relative path, and one
 *                    longer than FASTDL_MAX_PATH_LENGTH, is logged and
 *                    taken as none.
 */
void Fastdl_Configure(const char[] path) {
	strcopy(s_Directory.path, sizeof(s_Directory.path), path);
	MapFiles_TrimTrailingSlashes(s_Directory.path);
	char shownPath[SHOWN_PATH_LENGTH];
	ETF2L_Escape(path, shownPath, sizeof(shownPath));
	if (path[0] != '\0' && path[0] != '/') {
		ETF2L_LogWarning("The fast download path \"%s\" is not absolute; maps are not put on the fast download",
		                 shownPath);
		s_Directory.path[0] = '\0';
		return;
	}
	if (strlen(s_Directory.path) > FASTDL_MAX_PATH_LENGTH) {
		ETF2L_LogWarning("The fast download path \"%s\" is longer than %d characters; maps are not put on the fast "
		                 ... "download", shownPath, FASTDL_MAX_PATH_LENGTH);
		s_Directory.path[0] = '\0';
	}
}

/** The directory as configured now, for a download that starts. */
void Fastdl_GetDirectory(FastdlDirectory directory) {
	directory = s_Directory;
}

/**
 * Deletes, once per load of the plugin, the temp files a previous run of
 * this server left in the configured directory, and the stale ones of other
 * servers sharing it (TempFiles_RemoveIn). Call it while no
 * download runs.
 */
void Fastdl_RemoveTempFiles() {
	if (s_AreTempFilesRemoved) {
		return;
	}
	s_AreTempFilesRemoved = true;
	if (!s_Directory.IsSet()) {
		return;
	}
	char directory[PLATFORM_MAX_PATH];
	FormatEx(directory, sizeof(directory), "%s%s", FILE_URL_PREFIX, s_Directory.path);
	TempFiles_RemoveIn(directory, TEMP_OWNER);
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
void Fastdl_Put(FastdlDirectory directory, const char[] map, int downloadId, const char[] installedPath,
                const char[] bz2Path, bool isForced, FastdlPutDone onDone) {
	if (!directory.IsSet()) {
		ThrowError("Cannot put %s on the fast download: no directory", map);
	}
	if (s_IsPutting) {
		ThrowError("Cannot put %s on the fast download: %s is still being put there", map, s_Map);
	}
	s_IsPutting = true;
	s_OnDone = onDone;
	strcopy(s_Map, sizeof(s_Map), map);
	strcopy(s_InstalledPath, sizeof(s_InstalledPath), installedPath);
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
	FormatEx(s_FilePath, sizeof(s_FilePath), "%s/%s%s", url, map, extension);
	char ownMark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark(TEMP_OWNER, ownMark, sizeof(ownMark));
	FormatEx(s_TempPath, sizeof(s_TempPath), "%s/%s%s%s%d.new", url, map, extension, ownMark, downloadId);
	if (!isForced && FileExists(s_FilePath)) {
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
	Compression.CompressFile(installedPath, s_CompressedPath, options, OnCompressed, _, true, false);
	delete options;
}

// Whether the map can be compressed: the smarchive extension is loaded.
static bool CanCompress() {
	return GetFeatureStatus(FeatureType_Native, "Compression.CompressFile") == FeatureStatus_Available;
}

// Next to the installed map, a temp file of the downloads.
static void FormatCompressedPath(int downloadId) {
	char directory[PLATFORM_MAX_PATH];
	strcopy(directory, sizeof(directory), s_InstalledPath);
	directory[FindCharInString(directory, '/', true)] = '\0';
	char ownMark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark(TEMP_OWNER, ownMark, sizeof(ownMark));
	FormatEx(s_CompressedPath, sizeof(s_CompressedPath), "%s/%s.bsp%s%d.bz2", directory, s_Map, ownMark, downloadId);
}

// A put is never aborted, so this is the running put's unless the plugin was
// reloaded, which kills the callback.
static void OnCompressed(ArchiveError error, ArchiveResult result, any data) {
	if (error != ArchiveError_None) {
		char message[256];
		result.GetMessage(message, sizeof(message));
		char shownMessage[sizeof(message) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(message, shownMessage, sizeof(shownMessage));
		ETF2L_LogError("Cannot compress %s for the fast download: %s", s_InstalledPath, shownMessage);
		EndPut(FastdlResult_Failed);
		return;
	}
	StartCopy(s_CompressedPath);
}

static void StartCopy(const char[] source) {
	Copy_Start(source, s_TempPath, "wb", OnCopied);
}

static void OnCopied(bool isCopied) {
	if (!isCopied) {
		DeleteFile(s_TempPath);
		EndPut(FastdlResult_Failed);
		return;
	}
	MoveCopyIntoPlace();
}

static void MoveCopyIntoPlace() {
	if (!SetFilePermissions(s_TempPath, FASTDL_FILE_MODE)) {
		char shownTemp[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_TempPath, shownTemp, sizeof(shownTemp));
		ETF2L_LogError("Cannot set the mode of %s", shownTemp);
		DeleteFile(s_TempPath);
		EndPut(FastdlResult_Failed);
		return;
	}
	if (!RenameFile(s_FilePath, s_TempPath)) {
		char shownTemp[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_TempPath, shownTemp, sizeof(shownTemp));
		char shownFile[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_FilePath, shownFile, sizeof(shownFile));
		ETF2L_LogError("Cannot move %s onto %s", shownTemp, shownFile);
		DeleteFile(s_TempPath);
		EndPut(FastdlResult_Failed);
		return;
	}
	char shownFile[SHOWN_PATH_LENGTH];
	Copy_GetShownPath(s_FilePath, shownFile, sizeof(shownFile));
	ETF2L_LogInfo("Put %s on the fast download", shownFile);
	DeleteOtherForm();
	EndPut(FastdlResult_Copied);
}

// <map>.bsp next to a new <map>.bsp.bz2, or the other way round.
static void DeleteOtherForm() {
	char other[PLATFORM_MAX_PATH];
	strcopy(other, sizeof(other), s_FilePath);
	if (Strings_EndsWith(other, ".bz2")) {
		other[strlen(other) - 4] = '\0';
	} else {
		StrCat(other, sizeof(other), ".bz2");
	}
	if (FileExists(other) && !DeleteFile(other)) {
		char shownOther[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(other, shownOther, sizeof(shownOther));
		char shownFile[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_FilePath, shownFile, sizeof(shownFile));
		ETF2L_LogError("Cannot delete %s, which the fast download serves next to %s", shownOther, shownFile);
	}
}

// Deletes the compressed copy and hands the result on.
static void EndPut(FastdlResult result) {
	DeleteFile(s_CompressedPath);
	s_IsPutting = false;
	Call_StartFunction(null, s_OnDone);
	Call_PushCell(result);
	Call_Finish();
}
