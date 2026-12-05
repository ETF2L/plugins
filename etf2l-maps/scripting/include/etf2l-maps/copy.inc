/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Copies a file onto another a slice per frame, so that a large map costs
 * no frame more than COPY_BYTES_PER_FRAME: a fetch (fetch.inc) appends its
 * ranges to the file with it, the local fast download (fastdl.inc) writes
 * its temp file. One copy runs at a time; its callback
 * gets whether the copy is complete. Paths outside the game directory are
 * file:// paths and are logged without the prefix.
 */

#if defined _etf2l_maps_copy_included
#endinput
#endif
#define _etf2l_maps_copy_included

#define COPY_BUFFER_CELLS 16384
// A path for the log, from Copy_GetShownPath.
#define SHOWN_PATH_LENGTH (PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES)
// The bytes a copy moves per frame. Copied four bytes per cell, a megabyte
// took 0.3 ms on the test server (one byte per cell: 95 ms), so 1 MB keeps
// a frame of a 66 tick server (15 ms) cheap.
#define COPY_BYTES_PER_FRAME 1048576
#define FILE_URL_PREFIX "file://"
#define FILE_URL_PREFIX_LENGTH 7

/** Called once a copy ended, not after SlicedCopy_Abort. */
typedef SlicedCopyDone = function void(bool isCopied);

static bool s_isCopying;
// Slices carry the generation of their copy; an aborted one's do not match
// and stop.
static int s_generation;
static SlicedCopyDone s_onDone;
static File s_source;
static File s_target;
static char s_sourcePath[PLATFORM_MAX_PATH];
static char s_targetPath[PLATFORM_MAX_PATH];
static int s_bytesLeft;
static int s_buffer[COPY_BUFFER_CELLS];

/**
 * Starts copying a file onto another, a slice per frame from the next frame
 * on. A file that cannot be opened ends the copy at once, logged.
 *
 * @param mode        "wb" to replace the target, "ab" to append to it.
 * @param onDone      Called with whether the whole file was copied.
 * @error             A copy is running already.
 */
stock void SlicedCopy_Start(const char[] source, const char[] target, const char[] mode, SlicedCopyDone onDone) {
	if (s_isCopying) {
		ThrowError("Cannot copy %s: the copy of %s is still running", source, s_sourcePath);
	}
	s_isCopying = true;
	s_onDone = onDone;
	strcopy(s_sourcePath, sizeof(s_sourcePath), source);
	strcopy(s_targetPath, sizeof(s_targetPath), target);
	s_bytesLeft = FileSize(source);
	s_source = OpenFile(source, "rb");
	if (s_source == null || s_bytesLeft < 0) {
		char shownSource[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(source, shownSource, sizeof(shownSource));
		ETF2L_LogError("Cannot read %s to copy it", shownSource);
		EndCopy(false);
		return;
	}
	s_target = OpenFile(target, mode);
	if (s_target == null) {
		char shownTarget[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(target, shownTarget, sizeof(shownTarget));
		ETF2L_LogError("Cannot write %s; check the directory's permissions", shownTarget);
		EndCopy(false);
		return;
	}
	RequestFrame(CopySlice, s_generation);
}

/** Stops the running copy, if any, and closes its files; its callback is not called. */
stock void SlicedCopy_Abort() {
	CloseFiles();
	s_isCopying = false;
	s_generation++;
}

/** Where a path starts for the log: file:// paths without their prefix. */
stock int Copy_DisplayOffset(const char[] path) {
	return StrContains(path, FILE_URL_PREFIX) == 0 ? FILE_URL_PREFIX_LENGTH : 0;
}

/**
 * A path for the log from where Copy_DisplayOffset starts it, escaped: the
 * fast download directory comes from a cvar. The buffer is SHOWN_PATH_LENGTH.
 */
stock void Copy_GetShownPath(const char[] path, char[] shown, int maxlength) {
	ETF2L_Escape(path[Copy_DisplayOffset(path)], shown, maxlength);
}

static void CopySlice(int generation) {
	if (generation != s_generation) {
		return;
	}
	int sliceEnd = s_bytesLeft > COPY_BYTES_PER_FRAME ? s_bytesLeft - COPY_BYTES_PER_FRAME : 0;
	while (s_bytesLeft > sliceEnd) {
		if (!CopyPiece()) {
			EndCopy(false);
			return;
		}
	}
	if (s_bytesLeft > 0) {
		RequestFrame(CopySlice, generation);
		return;
	}
	EndCopy(true);
}

// Copies the next piece, four bytes per cell while at least four are left,
// the last ones a byte per cell: File.Read with one byte per cell reads them
// one at a time.
static bool CopyPiece() {
	int cellBytes = s_bytesLeft >= 4 ? 4 : 1;
	int cells = s_bytesLeft / cellBytes;
	if (cells > sizeof(s_buffer)) {
		cells = sizeof(s_buffer);
	}
	int read = s_source.Read(s_buffer, cells, cellBytes);
	if (read <= 0) {
		char shownSource[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_sourcePath, shownSource, sizeof(shownSource));
		char shownTarget[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_targetPath, shownTarget, sizeof(shownTarget));
		ETF2L_LogError("Cannot read %s to copy it onto %s", shownSource, shownTarget);
		return false;
	}
	if (!s_target.Write(s_buffer, read, cellBytes)) {
		char shownTarget[SHOWN_PATH_LENGTH];
		Copy_GetShownPath(s_targetPath, shownTarget, sizeof(shownTarget));
		ETF2L_LogError("Cannot write %s; the disk may be full", shownTarget);
		return false;
	}
	s_bytesLeft -= read * cellBytes;
	return true;
}

// Closes the files and hands the outcome on; the callback may start the
// next copy.
static void EndCopy(bool isCopied) {
	CloseFiles();
	s_isCopying = false;
	Call_StartFunction(null, s_onDone);
	Call_PushCell(isCopied);
	Call_Finish();
}

static void CloseFiles() {
	delete s_source;
	delete s_target;
}
