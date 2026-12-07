/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The upload state of the demos, in data/etf2l-sourcetv-uploads.txt: per
 * demo path its demos.tf URL, id and upload time; both empty for a demo an
 * admin set as uploaded. Read from the file once per question, a command
 * or a menu shown (UploadState_Load, then UploadState_FindUrl per demo; demos.inc's
 * Demos_List for a listing), so hand edits count at once, and written through
 * a temporary file renamed onto it. A file that cannot be read, such as one
 * a hand edit broke, counts as empty, with an error in the log; the next
 * write moves it aside instead of writing over it, so its entries can be
 * repaired.
 */

#if defined _etf2l_sourcetv_uploadstate_included
#endinput
#endif
#define _etf2l_sourcetv_uploadstate_included

#define UPLOADS_FILE "data/etf2l-sourcetv-uploads.txt"

#define UPLOADS_SECTION "Uploads"

/**
 * The entries of the upload state file, for reading; empty while it cannot
 * be read.
 */
KeyValues UploadState_Load() {
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), UPLOADS_FILE);
	KeyValues uploads = new KeyValues(UPLOADS_SECTION);
	if (!FileExists(path) || ImportUploads(uploads, path)) {
		return uploads;
	}
	ETF2L_LogError("Cannot read %s, no demo counts as uploaded; fix or delete it", path);
	delete uploads;
	return new KeyValues(UPLOADS_SECTION);
}

// The entries of the upload state file, for a change that is written back.
// A file that cannot be read is moved aside first, so that the write does
// not destroy what a repair could get back.
static KeyValues LoadUploadsForWrite() {
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), UPLOADS_FILE);
	KeyValues uploads = new KeyValues(UPLOADS_SECTION);
	if (!FileExists(path) || ImportUploads(uploads, path)) {
		return uploads;
	}
	delete uploads;
	char aside[PLATFORM_MAX_PATH];
	FormatEx(aside, sizeof(aside), "%s.unreadable-%d", path, GetTime());
	if (RenameFile(aside, path)) {
		ETF2L_LogError("Cannot read %s, moved it to %s and started it anew; repair the entries from there", path,
		               aside);
	} else {
		ETF2L_LogError("Cannot read %s nor move it to %s, writing over it", path, aside);
	}
	return new KeyValues(UPLOADS_SECTION);
}

// Whether the file was read as an upload state file: SourceMod's KeyValues
// read a file with a syntax error as far as they get, so also the name of
// its root section is checked.
static bool ImportUploads(KeyValues uploads, const char[] path) {
	if (!uploads.ImportFromFile(path)) {
		return false;
	}
	char section[32];
	uploads.GetSectionName(section, sizeof(section));
	return StrEqual(section, UPLOADS_SECTION);
}

/**
 * Whether the demo has an entry in uploads, loaded by UploadState_Load; url gets
 * its URL, empty for a demo set as uploaded. uploads is left rewound.
 */
bool UploadState_FindUrl(KeyValues uploads, const char[] demo, char[] url, int maxlength) {
	char key[PLATFORM_MAX_PATH];
	UploadKey(demo, key, sizeof(key));
	if (!uploads.JumpToKey(key)) {
		return false;
	}
	uploads.GetString("url", url, maxlength);
	uploads.Rewind();
	return true;
}

/**
 * UploadState_FindUrl for a single demo, with the file read for it alone.
 */
bool UploadState_GetUrl(const char[] demo, char[] url, int maxlength) {
	KeyValues uploads = UploadState_Load();
	bool isUploaded = UploadState_FindUrl(uploads, demo, url, maxlength);
	delete uploads;
	return isUploaded;
}

/**
 * Notes the demo as uploaded to the URL, now.
 */
void UploadState_Store(const char[] demo, const char[] url) {
	KeyValues uploads = LoadUploadsForWrite();
	SetUpload(uploads, demo, url, GetTime());
	SaveUploads(uploads);
	delete uploads;
}

/**
 * Stores the demos as uploaded without a URL, in one write.
 */
void UploadState_StoreWithoutUrl(ArrayList demos) {
	KeyValues uploads = LoadUploadsForWrite();
	int now = GetTime();
	for (int i = 0; i < demos.Length; i++) {
		char demo[PLATFORM_MAX_PATH];
		demos.GetString(i, demo, sizeof(demo));
		SetUpload(uploads, demo, "", now);
	}
	SaveUploads(uploads);
	delete uploads;
}

/**
 * Forgets the demo's upload. False when it had none.
 */
bool UploadState_Remove(const char[] demo) {
	char key[PLATFORM_MAX_PATH];
	UploadKey(demo, key, sizeof(key));
	KeyValues uploads = LoadUploadsForWrite();
	bool hadUpload = uploads.JumpToKey(key);
	if (hadUpload) {
		uploads.DeleteThis();
		uploads.Rewind();
		SaveUploads(uploads);
	}
	delete uploads;
	return hadUpload;
}

/**
 * Gives the demo's upload state to another path (its compressed file),
 * moved or copied.
 */
void UploadState_Copy(const char[] from, const char[] to, bool removeFrom) {
	char key[PLATFORM_MAX_PATH];
	UploadKey(from, key, sizeof(key));
	KeyValues uploads = LoadUploadsForWrite();
	if (!uploads.JumpToKey(key)) {
		delete uploads;
		return;
	}
	char url[256];
	uploads.GetString("url", url, sizeof(url));
	int uploaded = uploads.GetNum("uploaded");
	if (removeFrom) {
		uploads.DeleteThis();
	}
	uploads.Rewind();

	SetUpload(uploads, to, url, uploaded);
	SaveUploads(uploads);
	delete uploads;
}

static void SetUpload(KeyValues uploads, const char[] demo, const char[] url, int uploaded) {
	char key[PLATFORM_MAX_PATH];
	UploadKey(demo, key, sizeof(key));
	uploads.JumpToKey(key, true);
	uploads.SetString("url", url);
	int slash = FindCharInString(url, '/', true);
	uploads.SetString("id", url[slash + 1]);
	uploads.SetNum("uploaded", uploaded);
	uploads.Rewind();
}

// Written to a temporary file first and renamed onto the file, so a crash
// or a full disk midway keeps the old state instead of losing it.
static void SaveUploads(KeyValues uploads) {
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), UPLOADS_FILE);
	char temporary[PLATFORM_MAX_PATH];
	FormatEx(temporary, sizeof(temporary), "%s.new", path);
	if (!uploads.ExportToFile(temporary)) {
		DeleteFile(temporary);
		ETF2L_LogError("Could not write %s, %s is unchanged", temporary, path);
		return;
	}
	if (!RenameFile(path, temporary)) {
		DeleteFile(temporary);
		ETF2L_LogError("Could not rename %s to %s, %s is unchanged", temporary, path, path);
	}
}
