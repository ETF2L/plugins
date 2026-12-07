/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The status as the command and the SourceTV menu show it: the recording
 * with its size, start and rounds, or, when idle, a foreign recording and
 * the last demo with its upload state; and a map change waiting for
 * SourceTV.
 */

#if defined _etf2l_sourcetv_status_included
#endinput
#endif
#define _etf2l_sourcetv_status_included

#define STATUS_LINE_LENGTH 384
// The status for a panel (the SourceTV menu's title) cuts every path and map
// name to this many bytes, keeping its last STATUS_SHORT_TAIL_BYTES.
#define STATUS_SHORT_NAME_BYTES 48
#define STATUS_SHORT_TAIL_BYTES 20

/**
 * The status in the target's language (LANG_SERVER for the server
 * console), as a new ArrayList of its lines, each up to STATUS_LINE_LENGTH
 * bytes; the caller deletes it. isForPanel cuts the paths and map names in
 * their middle, for the SourceTV menu; without it they are whole and
 * escaped, for the message stocks.
 */
ArrayList Status_Lines(int target, bool isForPanel = false) {
	ArrayList lines = new ArrayList(ByteCountToCells(STATUS_LINE_LENGTH));
	if (g_Recording.kind == ETF2LSourceTVKind_None) {
		AddIdleStatus(lines, target, isForPanel);
	} else {
		AddRecordingStatus(lines, target, isForPanel);
	}
	if (MapChange_IsWaiting()) {
		char map[SHOWN_PATH_LENGTH];
		StatusName(g_PendingMap, isForPanel, map, sizeof(map));
		AddStatusLine(lines, "%T", "Map change waiting", target, map, g_MapChangeSecondsLeft);
	}
	return lines;
}

// A path or map name whole and escaped for a message, or for a panel cut to
// STATUS_SHORT_NAME_BYTES.
static void StatusName(const char[] name, bool isForPanel, char[] buffer, int maxlength) {
	if (!isForPanel) {
		StatusText(name, false, buffer, maxlength);
		return;
	}
	int bytes = maxlength < STATUS_SHORT_NAME_BYTES + 1 ? maxlength : STATUS_SHORT_NAME_BYTES + 1;
	Strings_ShortenInMiddle(name, STATUS_SHORT_TAIL_BYTES, buffer, bytes);
}

// Outside text as it is for a panel, escaped for a message.
static void StatusText(const char[] text, bool isForPanel, char[] buffer, int maxlength) {
	if (isForPanel) {
		strcopy(buffer, maxlength, text);
		return;
	}
	ETF2L_Escape(text, buffer, maxlength);
}

static void AddRecordingStatus(ArrayList lines, int target, bool isForPanel) {
	char kind[32];
	Format(kind, sizeof(kind), "%T", g_Recording.kind == ETF2LSourceTVKind_Match ? "Kind match" : "Kind manual",
	       target);
	char demo[SHOWN_PATH_LENGTH];
	StatusName(g_Recording.path, isForPanel, demo, sizeof(demo));
	AddStatusLine(lines, "%T", "Status recording", target, kind, demo);

	char size[32];
	FormatFileSize(FileSize(g_Recording.path), size, sizeof(size));
	char start[16];
	FormatTime(start, sizeof(start), "%H:%M:%S", g_Recording.startTimestamp);
	char elapsed[16];
	Duration_Format(GetTime() - g_Recording.startTimestamp, elapsed, sizeof(elapsed));
	AddStatusLine(lines, "%T", "Status details", target, size, start, elapsed, Recording_CurrentRounds());

	if (g_Recording.isStopping) {
		AddStatusLine(lines, "%T", "Status stopping", target);
	}
}

static void AddIdleStatus(ArrayList lines, int target, bool isForPanel) {
	if (g_ForeignDemo[0] == '\0') {
		AddStatusLine(lines, "%T", "Status idle", target);
	} else {
		char foreign[SHOWN_PATH_LENGTH];
		StatusName(g_ForeignDemo, isForPanel, foreign, sizeof(foreign));
		AddStatusLine(lines, "%T", "Status idle foreign", target, foreign);
	}

	char lastDemo[PLATFORM_MAX_PATH];
	if (!Recording_GetLastDemo(lastDemo, sizeof(lastDemo))) {
		return;
	}
	char last[SHOWN_PATH_LENGTH];
	StatusName(lastDemo, isForPanel, last, sizeof(last));
	char url[256];
	if (!UploadState_GetUrl(lastDemo, url, sizeof(url))) {
		AddStatusLine(lines, "%T", "Status last not uploaded", target, last);
	} else if (url[0] == '\0') {
		AddStatusLine(lines, "%T", "Status last uploaded without url", target, last);
	} else {
		char shownUrl[sizeof(url) + ETF2L_ESCAPE_BYTES];
		StatusText(url, isForPanel, shownUrl, sizeof(shownUrl));
		AddStatusLine(lines, "%T", "Status last uploaded", target, last, shownUrl);
	}
}

static void AddStatusLine(ArrayList lines, const char[] format, any ...) {
	char line[STATUS_LINE_LENGTH];
	VFormat(line, sizeof(line), format, 3);
	lines.PushString(line);
}
