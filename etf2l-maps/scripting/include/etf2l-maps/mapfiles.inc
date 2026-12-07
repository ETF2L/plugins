/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The map files on this server's disk: which names are safe in paths and
 * URLs (every map of a pool, every name a command or a held sm_map gives),
 * the directories maps are in (MAPS_DIR) and downloaded to
 * (DOWNLOADED_MAPS_DIR), whether a file can be written, and the temp files
 * of the downloads: their names carry the mark of etf2l-common/tempfiles.inc
 * with TEMP_OWNER and the server's port, so that servers sharing a
 * directory never write the same one, and those an interrupted download
 * left behind are deleted (in the local fast download directory too, given
 * as a file:// path).
 */

#if defined _etf2l_maps_mapfiles_included
#endinput
#endif
#define _etf2l_maps_mapfiles_included

#include <etf2l-maps/pools>
#include <etf2l-common/tempfiles>

// The server's own maps, searched first.
#define MAPS_DIR "maps"
// Where a TF2 client puts the maps it downloads, searched last; the
// downloads put new maps there.
#define DOWNLOADED_MAPS_DIR "download/maps"
// The owner of the temp files, in their mark (etf2l-common/tempfiles.inc).
#define TEMP_OWNER "etf2l-maps"

/**
 * Whether a name is a map name safe in paths and URLs, which then stay in
 * the maps directory: letters, digits, "_", "-" and "." (not first, never
 * "..") with at most MAP_NAME_LENGTH - 1 characters.
 */
bool MapFiles_IsValidName(const char[] map) {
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
void MapFiles_TrimTrailingSlashes(char[] path) {
	int length = strlen(path);
	while (length > 1 && path[length - 1] == '/') {
		path[--length] = '\0';
	}
}

/** Whether a file can be created or replaced; leaves it empty. */
bool MapFiles_CanWrite(const char[] path) {
	File file = OpenFile(path, "wb");
	if (file == null) {
		return false;
	}
	delete file;
	return true;
}

/** Deletes the temp files a previous run left in the map directories (TempFiles_RemoveIn). */
void MapFiles_RemoveTempFiles() {
	TempFiles_RemoveIn(DOWNLOADED_MAPS_DIR, TEMP_OWNER);
	TempFiles_RemoveIn(MAPS_DIR, TEMP_OWNER);
}
