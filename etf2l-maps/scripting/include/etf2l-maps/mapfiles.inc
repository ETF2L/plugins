/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The map files on this server's disk: which names are safe in paths and
 * URLs (every map of a pool, every name a command or a held sm_map gives),
 * the directories maps are in (MAPS_DIR) and downloaded to
 * (DOWNLOADED_MAPS_DIR), whether a file can be written, and the temp files
 * of the downloads: their names carry DOWNLOAD_TEMP_MARK and the server's
 * port (MapFiles_FormatTempMark), so that servers sharing a directory never
 * write the same one, and those an interrupted download left behind are
 * deleted (in the local fast download directory too, given as a file://
 * path).
 */

#if defined _etf2l_maps_mapfiles_included
#endinput
#endif
#define _etf2l_maps_mapfiles_included

#include <etf2l-maps/pools>

// The server's own maps, searched first.
#define MAPS_DIR "maps"
// Where a TF2 client puts the maps it downloads, searched last; the
// downloads put new maps there.
#define DOWNLOADED_MAPS_DIR "download/maps"
#define DOWNLOAD_TEMP_MARK ".etf2l-maps-"
// DOWNLOAD_TEMP_MARK, a port and "-".
#define TEMP_MARK_LENGTH 32
// A temp file of another server sharing a directory is deleted only this old.
#define STALE_TEMP_SECONDS 86400

/**
 * Whether a name is a map name safe in paths and URLs, which then stay in
 * the maps directory: letters, digits, "_", "-" and "." (not first, never
 * "..") with at most MAP_NAME_LENGTH - 1 characters.
 */
stock bool MapFiles_IsValidName(const char[] map) {
	int length = strlen(map);
	if (length == 0 || length >= MAP_NAME_LENGTH || map[0] == '.') {
		return false;
	}
	for (int i = 0; i < length; i++) {
		int c = map[i];
		bool isAllowed = IsCharAlpha(c) || IsCharNumeric(c) || c == '_' || c == '-' || c == '.';
		if (!isAllowed) {
			return false;
		}
	}
	return StrContains(map, "..") == -1;
}

/** Removes the trailing "/" of a path or URL, keeping a single "/" as the root. */
stock void MapFiles_TrimTrailingSlashes(char[] path) {
	int length = strlen(path);
	while (length > 1 && path[length - 1] == '/') {
		path[--length] = '\0';
	}
}

/** Creates the directory, and download/ above it, when missing. */
stock bool MapFiles_EnsureDirectory(const char[] path) {
	if (DirExists(path)) {
		return true;
	}
	int mode = FPERM_U_READ | FPERM_U_WRITE | FPERM_U_EXEC | FPERM_G_READ | FPERM_G_WRITE | FPERM_G_EXEC |
		FPERM_O_READ | FPERM_O_EXEC;
	if (!DirExists("download") && !CreateDirectory("download", mode)) {
		return false;
	}
	return CreateDirectory(path, mode);
}

/** Whether a file can be created or replaced; leaves it empty. */
stock bool MapFiles_CanWrite(const char[] path) {
	File file = OpenFile(path, "wb");
	if (file == null) {
		return false;
	}
	delete file;
	return true;
}

/**
 * ".etf2l-maps-27015-": the mark of this server's temp files, by its port,
 * which no other server on the host has.
 */
stock void MapFiles_FormatTempMark(char[] mark, int maxlength) {
	FormatEx(mark, maxlength, "%s%d-", DOWNLOAD_TEMP_MARK, FindConVar("hostport").IntValue);
}

/** Deletes the temp files a previous run left in the map directories (MapFiles_RemoveTempFilesIn). */
stock void MapFiles_RemoveTempFiles() {
	MapFiles_RemoveTempFilesIn(DOWNLOADED_MAPS_DIR);
	MapFiles_RemoveTempFilesIn(MAPS_DIR);
}

/**
 * Deletes the temp files a previous run of this server left in a directory,
 * and those of other servers sharing it once they are older than
 * STALE_TEMP_SECONDS, which no download of theirs takes any more.
 */
stock void MapFiles_RemoveTempFilesIn(const char[] directory) {
	DirectoryListing listing = OpenDirectory(directory);
	if (listing == null) {
		return;
	}
	char ownMark[TEMP_MARK_LENGTH];
	MapFiles_FormatTempMark(ownMark, sizeof(ownMark));
	char name[PLATFORM_MAX_PATH];
	FileType type;
	while (listing.GetNext(name, sizeof(name), type)) {
		if (type != FileType_File || StrContains(name, DOWNLOAD_TEMP_MARK) == -1) {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		FormatEx(path, sizeof(path), "%s/%s", directory, name);
		bool isOwn = StrContains(name, ownMark) != -1;
		bool isStale = GetTime() - GetFileTime(path, FileTime_LastChange) > STALE_TEMP_SECONDS;
		if ((isOwn || isStale) && DeleteFile(path)) {
			char shownPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
			ETF2L_Escape(path, shownPath, sizeof(shownPath));
			ETF2L_LogInfo("Deleted %s, left by an interrupted download", shownPath);
		}
	}
	delete listing;
}
