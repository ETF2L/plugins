/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The demo files: the path of a new demo from the record path and the file
 * name templates, the list of the demos on the server and the upload state
 * of each. A listing reads the upload state file once for all the demos it
 * shows (Demos_List), a single demo's state reads it for that demo alone
 * (Demos_GetState): either way once per question, so hand edits count at the
 * next command or menu.
 */

#if defined _etf2l_sourcetv_demos_included
#endinput
#endif
#define _etf2l_sourcetv_demos_included

#include <etf2l-common/directories>

#define LIST_MAX_DEPTH 8

// A demo of the list with its upload state, as one reading of the upload
// state file gave it.
enum struct ListedDemo {
	ETF2LSourceTVDemo file;
	ETF2LSourceTVDemoState state;
	// Its demos.tf URL while uploaded; empty when set as uploaded without one
	// or not uploaded.
	char url[256];
}

// -----------------------------------------------------------------------
// New demos
// -----------------------------------------------------------------------

/**
 * The path of a new demo, without .dem: sm_etf2l_sourcetv_path and the
 * template with their placeholders filled in for the time timestamp, the
 * file name lowercased and made unique.
 */
void Demos_BuildPath(ConVar template, int timestamp, char[] path, int maxlength) {
	char directory[PLATFORM_MAX_PATH];
	g_CvarPath.GetString(directory, sizeof(directory));
	FillPlaceholders(directory, sizeof(directory), timestamp);
	Strings_NormalizeDirectory(directory, sizeof(directory));

	char name[PLATFORM_MAX_PATH];
	template.GetString(name, sizeof(name));
	FillPlaceholders(name, sizeof(name), timestamp);
	Strings_ToLowerAscii(name);

	char base[PLATFORM_MAX_PATH];
	if (directory[0] == '\0') {
		strcopy(base, sizeof(base), name);
	} else {
		FormatEx(base, sizeof(base), "%s/%s", directory, name);
	}

	strcopy(path, maxlength, base);
	for (int suffix = 2; DemoExists(path); suffix++) {
		FormatEx(path, maxlength, "%s-%d", base, suffix);
	}
}

/**
 * Whether the .dem or a compressed demo of it in any format exists: with
 * sm_etf2l_sourcetv_compress_keep off only the compressed demo is left, and
 * a new demo of its name would overwrite it when compressed.
 */
static bool DemoExists(const char[] pathWithoutExtension) {
	char demo[PLATFORM_MAX_PATH];
	FormatEx(demo, sizeof(demo), "%s.dem", pathWithoutExtension);
	char compressed[PLATFORM_MAX_PATH];
	return FileExists(demo) || FindCompressedDemo(demo, compressed, sizeof(compressed));
}

/**
 * The file a .dem is now: the .dem itself, or its compressed demo once only
 * that is left (sm_etf2l_sourcetv_compress_keep off). A demo with neither, or
 * one compressed already, stays as it is.
 */
void Demos_CurrentFile(const char[] demo, char[] path, int maxlength) {
	strcopy(path, maxlength, demo);
	if (FileExists(demo) || IsCompressedDemo(demo)) {
		return;
	}
	char compressed[PLATFORM_MAX_PATH];
	if (FindCompressedDemo(demo, compressed, sizeof(compressed))) {
		strcopy(path, maxlength, compressed);
	}
}

// The compressed demo of a .dem in any format; false when there is none.
static bool FindCompressedDemo(const char[] demo, char[] compressed, int maxlength) {
	for (DemoCodec codec = DemoCodec_Bzip2; codec < DemoCodec_Count; codec++) {
		FormatEx(compressed, maxlength, "%s.%s", demo, DEMO_CODEC_SUFFIXES[codec]);
		if (FileExists(compressed)) {
			return true;
		}
	}
	return false;
}

/**
 * The time placeholders all show the one timestamp, so that no second or
 * month rolls over between them.
 */
static void FillPlaceholders(char[] text, int maxlength, int timestamp) {
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	char value[PLATFORM_MAX_PATH];
	GetMapDisplayName(map, value, sizeof(value));
	ReplaceString(text, maxlength, "#map", value, false);

	g_CvarRedTeamName.GetString(value, sizeof(value));
	CleanTeamName(value, sizeof(value), "red");
	ReplaceString(text, maxlength, "#red", value, false);

	g_CvarBlueTeamName.GetString(value, sizeof(value));
	CleanTeamName(value, sizeof(value), "blu");
	ReplaceString(text, maxlength, "#blue", value, false);
	ReplaceString(text, maxlength, "#blu", value, false);

	static const char timeTokens[][] = {"Y", "m", "d", "H", "M", "S"};
	for (int i = 0; i < sizeof(timeTokens); i++) {
		char token[4];
		FormatEx(token, sizeof(token), "#%s", timeTokens[i]);
		char format[4];
		FormatEx(format, sizeof(format), "%%%s", timeTokens[i]);
		FormatTime(value, sizeof(value), format, timestamp);
		ReplaceString(text, maxlength, token, value, true);
	}
}

/**
 * Creates the directories of a file's path that are missing.
 */
void Demos_CreateParentDirectories(const char[] path) {
	char directory[PLATFORM_MAX_PATH];
	strcopy(directory, sizeof(directory), path);
	int slash = FindCharInString(directory, '/', true);
	if (slash <= 0) {
		return;
	}
	directory[slash] = '\0';
	Directories_Create(directory, DIRECTORIES_MODE_PRIVATE);
}

// -----------------------------------------------------------------------
// The demo list
// -----------------------------------------------------------------------

/**
 * The demos of Demos_Collect with their upload states, newest first, as a new
 * ArrayList of ListedDemo, the upload state file read once for all of them.
 */
ArrayList Demos_List() {
	ArrayList files = Demos_Collect();
	ArrayList demos = new ArrayList(sizeof(ListedDemo));
	KeyValues uploads = UploadState_Load();
	ListedDemo demo;
	for (int i = 0; i < files.Length; i++) {
		files.GetArray(i, demo.file);
		demo.state = DemoStateIn(uploads, demo.file.path, demo.url, sizeof(demo.url));
		demos.PushArray(demo);
	}
	delete uploads;
	delete files;
	return demos;
}

/**
 * The demos below the fixed part of sm_etf2l_sourcetv_path (up to its first
 * placeholder), newest first, as a new ArrayList of ETF2LSourceTVDemo. An
 * empty fixed part is the game directory itself, whose subdirectories (maps,
 * materials, custom, ...) are not searched: only its own demos are listed.
 */
ArrayList Demos_Collect() {
	char path[PLATFORM_MAX_PATH];
	g_CvarPath.GetString(path, sizeof(path));
	char directory[PLATFORM_MAX_PATH];
	ListRootOf(path, directory, sizeof(directory));
	int maxDepth = directory[0] == '\0' ? 0 : LIST_MAX_DEPTH;

	ArrayList demos = new ArrayList(sizeof(ETF2LSourceTVDemo));
	CollectDemosIn(directory, demos, 0, maxDepth);
	demos.SortCustom(SortDemosNewestFirst);
	return demos;
}

static void CollectDemosIn(const char[] directory, ArrayList demos, int depth, int maxDepth) {
	DirectoryListing listing = OpenDirectory(directory[0] == '\0' ? "." : directory);
	if (listing == null) {
		return;
	}

	char entry[PLATFORM_MAX_PATH];
	FileType type;
	while (listing.GetNext(entry, sizeof(entry), type)) {
		if (entry[0] == '.') {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		if (directory[0] == '\0') {
			strcopy(path, sizeof(path), entry);
		} else {
			FormatEx(path, sizeof(path), "%s/%s", directory, entry);
		}

		if (type == FileType_Directory && depth < maxDepth) {
			CollectDemosIn(path, demos, depth + 1, maxDepth);
			continue;
		}
		if (type != FileType_File || !IsDemoFileName(entry)) {
			continue;
		}

		ETF2LSourceTVDemo demo;
		strcopy(demo.path, sizeof(demo.path), path);
		demo.modified = GetFileTime(path, FileTime_LastChange);
		demo.size = FileSize(path);
		demos.PushArray(demo);
	}
	delete listing;
}

static int SortDemosNewestFirst(int index1, int index2, Handle array, Handle hndl) {
	ArrayList demos = view_as<ArrayList>(array);
	ETF2LSourceTVDemo first;
	demos.GetArray(index1, first);
	ETF2LSourceTVDemo second;
	demos.GetArray(index2, second);
	return second.modified - first.modified;
}

/**
 * A demo by its number in the list (1 = newest, up to
 * sm_etf2l_sourcetv_list_max) or by its name, with or without directory and
 * .dem, with its upload state, the upload state file read for it alone. A
 * name without the compression suffix also finds the compressed demo,
 * unless the .dem of that name is there too. False, with an empty path, when
 * the argument is empty or names no demo.
 */
bool Demos_FindListed(const char[] argument, ListedDemo found) {
	found.file.path[0] = '\0';
	if (argument[0] == '\0') {
		return false;
	}
	ArrayList demos = Demos_Collect();
	int index = IsNumber(argument) ? StringToInt(argument) - 1 : -1;
	int listMax = g_CvarListMax.IntValue;
	int foundAt = -1;
	int compressedAt = -1;
	ETF2LSourceTVDemo file;
	for (int i = 0; i < demos.Length && foundAt == -1; i++) {
		demos.GetArray(i, file);
		if (index >= 0) {
			foundAt = i == index && i < listMax ? i : -1;
		} else if (IsDemoNamed(file.path, argument)) {
			foundAt = i;
		} else if (compressedAt == -1 && IsCompressedDemoNamed(file.path, argument)) {
			compressedAt = i;
		}
	}
	if (foundAt == -1) {
		foundAt = compressedAt;
	}
	if (foundAt == -1) {
		delete demos;
		return false;
	}
	demos.GetArray(foundAt, found.file);
	delete demos;
	found.state = Demos_GetState(found.file.path, found.url, sizeof(found.url));
	return true;
}

// -----------------------------------------------------------------------
// Upload states
// -----------------------------------------------------------------------

/**
 * The first state that applies to the demo, and its demos.tf URL when it is
 * uploaded (else empty), with the upload state file read for it alone.
 */
ETF2LSourceTVDemoState Demos_GetState(const char[] demo, char[] url, int maxlength) {
	KeyValues uploads = UploadState_Load();
	ETF2LSourceTVDemoState state = DemoStateIn(uploads, demo, url, maxlength);
	delete uploads;
	return state;
}

/**
 * Demos_GetState with the upload state file as UploadState_Load read it, for
 * Demos_List, which reads the file once and not once per demo. The first
 * state that applies: uploaded, compressed, recording, uploading. A
 * compressed demo is Compressed only while the smarchive extension, which
 * decompresses it for the upload, is not loaded.
 */
static ETF2LSourceTVDemoState DemoStateIn(KeyValues uploads, const char[] demo, char[] url, int maxlength) {
	if (UploadState_FindUrl(uploads, demo, url, maxlength)) {
		return ETF2LSourceTVDemo_Uploaded;
	}
	url[0] = '\0';
	if (IsCompressedDemo(demo) && !Compress_IsDecompressionAvailable()) {
		return ETF2LSourceTVDemo_Compressed;
	}
	if (Recording_IsRunning(demo)) {
		return ETF2LSourceTVDemo_Recording;
	}
	if (Uploads_IsUploading(demo)) {
		return ETF2LSourceTVDemo_Uploading;
	}
	return ETF2LSourceTVDemo_None;
}

/**
 * The state as the console list and the demo menu show it:
 * "[uploaded <url>]" or "[uploaded]" without a URL, "[compressed, ...]",
 * "[recording]", "[uploading]" or "".
 */
void Demos_DescribeState(ETF2LSourceTVDemoState state, const char[] url, int target, char[] buffer, int maxlength) {
	switch (state) {
		case ETF2LSourceTVDemo_Uploaded: {
			if (url[0] == '\0') {
				FormatEx(buffer, maxlength, "%T", "State uploaded without url", target);
			} else {
				FormatEx(buffer, maxlength, "%T", "State uploaded", target, url);
			}
		}
		case ETF2LSourceTVDemo_Compressed: {
			FormatEx(buffer, maxlength, "%T", "State compressed", target);
		}
		case ETF2LSourceTVDemo_Recording: {
			FormatEx(buffer, maxlength, "%T", "State recording", target);
		}
		case ETF2LSourceTVDemo_Uploading: {
			FormatEx(buffer, maxlength, "%T", "State uploading", target);
		}
		default: {
			buffer[0] = '\0';
		}
	}
}

/**
 * The short tag the demo menus lead a line with: "[up]", the compression
 * suffix such as "[bz2]", "[rec]", "[busy]" or "" for a demo that can be
 * uploaded.
 */
void Demos_DescribeTag(const char[] demo, ETF2LSourceTVDemoState state, int target, char[] buffer, int maxlength) {
	switch (state) {
		case ETF2LSourceTVDemo_Uploaded: {
			FormatEx(buffer, maxlength, "%T", "Tag uploaded", target);
		}
		case ETF2LSourceTVDemo_Compressed: {
			FormatEx(buffer, maxlength, "%T", "Tag compressed", target, DEMO_CODEC_SUFFIXES[CompressedDemoCodec(demo)]);
		}
		case ETF2LSourceTVDemo_Recording: {
			FormatEx(buffer, maxlength, "%T", "Tag recording", target);
		}
		case ETF2LSourceTVDemo_Uploading: {
			FormatEx(buffer, maxlength, "%T", "Tag uploading", target);
		}
		default: {
			buffer[0] = '\0';
		}
	}
}
