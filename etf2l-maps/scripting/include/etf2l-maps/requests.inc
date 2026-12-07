/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The plugin's side of the map downloads (download.inc): who may download,
 * queuing and cancelling for a client with what is told and logged, and
 * every result told to who asked for it and who holds a command for it
 * (Downloads_OnFinished, Downloads_OnIdle). Messages about a map show it in
 * the highlight color (Requests_TellMap, Requests_TellRequester).
 *
 * Part of etf2l-maps.sp, included at its end: it reads the plugin's cvar
 * sm_etf2l_maps_download and calls holds.inc and progress.inc.
 */

#if defined _etf2l_maps_requests_included
#endinput
#endif
#define _etf2l_maps_requests_included

#include <etf2l-maps/download>

/** Whether a client may download maps: downloads are on and they have the flag; the console always may. */
bool Requests_CanDownload(int client) {
	if (!g_CvarDownload.BoolValue) {
		return false;
	}
	return client == 0 || CheckCommandAccess(client, DOWNLOAD_OVERRIDE, ADMFLAG_CHANGEMAP, true);
}

/** Requests_CanDownload, telling the client why not. */
bool Requests_IsDownloadAllowed(int client) {
	if (!g_CvarDownload.BoolValue) {
		Tell(client, "{warning}", "ETF2L maps: Downloads disabled");
		return false;
	}
	if (!Requests_CanDownload(client)) {
		Tell(client, "{error}", "ETF2L maps: No download access");
		return false;
	}
	return true;
}

/**
 * Queues a map's download for a client (0 for the console), told in the
 * chat or console and logged. Checks the access and the name again: a menu
 * may have been open for a while.
 *
 * @return            The download job's id, 0 when nothing was queued (told
 *                    why).
 */
int Requests_Download(int client, const char[] map, bool isForced) {
	if (!Requests_IsDownloadAllowed(client)) {
		return 0;
	}
	int jobId = QueueDownload(client, map, isForced);
	if (jobId != 0) {
		Requests_TellMap(client, "{success}", "ETF2L maps: Download queued", map);
		return jobId;
	}
	if (Downloads_IsQueued(map)) {
		Requests_TellMap(client, "{warning}", "ETF2L maps: Already queued", map);
	}
	return 0;
}

/**
 * Queues the downloads of maps for a client (0 for the console), told in one
 * line: the map's name when one was queued, the count when more were, and that
 * they are downloading already when none was (another admin may have queued
 * them since the menu was drawn). The access is checked once.
 */
void Requests_DownloadAll(int client, ArrayList maps) {
	if (!Requests_IsDownloadAllowed(client)) {
		return;
	}
	int queued = 0;
	char queuedMap[MAP_NAME_LENGTH];
	for (int i = 0; i < maps.Length; i++) {
		char map[MAP_NAME_LENGTH];
		maps.GetString(i, map, sizeof(map));
		if (QueueDownload(client, map, false) != 0) {
			queued++;
			strcopy(queuedMap, sizeof(queuedMap), map);
		}
	}
	if (queued == 0) {
		Tell(client, "{warning}", "ETF2L maps: All queued already");
		return;
	}
	if (queued == 1) {
		Requests_TellMap(client, "{success}", "ETF2L maps: Download queued", queuedMap);
		return;
	}
	Tell(client, "{success}", "ETF2L maps: Downloads queued", queued);
}

// Queues and logs a download and returns its job's id; 0 for a name that is
// no map's, which is told, or a map that is downloading or queued already.
static int QueueDownload(int client, const char[] map, bool isForced) {
	if (!MapFiles_IsValidName(map)) {
		Requests_TellMap(client, "{error}", "ETF2L maps: Invalid map name", map);
		return 0;
	}
	int jobId = Downloads_Enqueue(map, isForced, Requests_UserIdOf(client));
	if (jobId != 0) {
		LogAction(client, -1, "\"%L\" queued the download of \"%s\"%s", client, map, isForced ? " (forced)" : "");
	}
	return jobId;
}

/** The user id of a client, 0 for the server console. */
int Requests_UserIdOf(int client) {
	return client == 0 ? 0 : GetClientUserId(client);
}

/**
 * Tells a client (0: the console that gave the command) a phrase in the
 * color of a role in chat, also from a menu, where no command reply goes.
 */
static void Tell(int client, const char[] color, const char[] phrase, any argument = 0) {
	if (client == 0) {
		ETF2L_PrintToServer("%s%t", color, phrase, argument);
		return;
	}
	ETF2L_PrintToChat(client, "%s%t", color, phrase, argument);
}

/** Tells a client (0: the console) a phrase about a map, the map highlighted. */
void Requests_TellMap(int client, const char[] color, const char[] phrase, const char[] map) {
	char shown[SHOWN_MAP_LENGTH];
	Requests_HighlightMap(map, shown, sizeof(shown));
	if (client == 0) {
		ETF2L_PrintToServer("%s%t", color, phrase, shown);
		return;
	}
	ETF2L_PrintToChat(client, "%s%t", color, phrase, shown);
}

/**
 * The map in the highlight color, for an argument of a phrase: escaped, as
 * it may be a name a command was given.
 */
void Requests_HighlightMap(const char[] map, char[] shown, int maxlength) {
	char escaped[MAP_NAME_LENGTH + 1 + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(map, escaped, sizeof(escaped));
	FormatEx(shown, maxlength, "{highlight}%s{default}", escaped);
}

/** Cancels every download for a client (0 for the console), told to everyone. */
void Requests_CancelDownloads(int client) {
	if (!Requests_IsDownloadAllowed(client)) {
		return;
	}
	int cancelled = Downloads_CancelAll();
	DownloadProgress progress;
	if (cancelled == 0 && Downloads_IsFinishingFastdl() && Downloads_GetProgress(progress)) {
		Requests_TellMap(client, "{warning}", "ETF2L maps: Fastdl finishing", progress.map);
		return;
	}
	if (cancelled == 0) {
		Tell(client, "{muted}", "ETF2L maps: Nothing to cancel");
		return;
	}
	ETF2L_ShowActivity(client, "{warning}%t", "ETF2L maps: Downloads cancelled", cancelled);
	LogAction(client, -1, "\"%L\" cancelled %d map downloads", client, cancelled);
}

/**
 * download.inc's hook: a download job finished; tells its requester and
 * who holds a command for it.
 */
void Downloads_OnFinished(DownloadJob job, DownloadResult result, FastdlResult fastdl) {
	char color[16];
	char phrase[64];
	DescribeDownloadResult(result, fastdl, color, sizeof(color), phrase, sizeof(phrase));
	TellJob(job, color, phrase);
	if (fastdl == FastdlResult_Failed) {
		TellJob(job, "{warning}", "ETF2L maps: Fastdl failed");
	}
	Holds_OnDownloadFinished(job, result == DownloadResult_Done || result == DownloadResult_AlreadyThere);
	Progress_Refresh();
}

// The color and the phrase a download's result is told in: what worked, what
// is to look at, what failed. A failed fast download copy has a line of its
// own.
static void DescribeDownloadResult(DownloadResult result, FastdlResult fastdl, char[] color, int colorLength,
                                   char[] phrase, int phraseLength) {
	strcopy(color, colorLength, "{error}");
	switch (result) {
		case DownloadResult_Done: {
			strcopy(color, colorLength, "{success}");
			DescribeDone(fastdl, phrase, phraseLength);
		}
		case DownloadResult_AlreadyThere: {
			strcopy(color, colorLength, "{success}");
			strcopy(phrase, phraseLength, "ETF2L maps: Download already there");
		}
		case DownloadResult_NotReplaceable: {
			strcopy(phrase, phraseLength, "ETF2L maps: Download not replaceable");
		}
		case DownloadResult_IsCurrentMap: {
			strcopy(color, colorLength, "{warning}");
			strcopy(phrase, phraseLength, "ETF2L maps: Download is current map");
		}
		case DownloadResult_NotFound: {
			strcopy(phrase, phraseLength, "ETF2L maps: Download not found");
		}
		case DownloadResult_TooLarge: {
			strcopy(phrase, phraseLength, "ETF2L maps: Download too large");
		}
		case DownloadResult_NotAMap: {
			strcopy(phrase, phraseLength, "ETF2L maps: Download not a map");
		}
		case DownloadResult_Failed: {
			strcopy(phrase, phraseLength, "ETF2L maps: Download failed");
		}
	}
}

// The phrase of an installed map, by what became of its fast download copy.
static void DescribeDone(FastdlResult fastdl, char[] phrase, int maxlength) {
	switch (fastdl) {
		case FastdlResult_Copied: {
			strcopy(phrase, maxlength, "ETF2L maps: Download done fastdl");
		}
		case FastdlResult_AlreadyThere: {
			strcopy(phrase, maxlength, "ETF2L maps: Download done fastdl there");
		}
		default: {
			strcopy(phrase, maxlength, "ETF2L maps: Download done");
		}
	}
}

/**
 * download.inc's hook: no download runs or waits any more.
 */
void Downloads_OnIdle() {
	Holds_OnIdle();
	Progress_OnIdle();
}

// Tells the requester, and who holds a command for the download when that is
// someone else.
static void TellJob(DownloadJob job, const char[] color, const char[] phrase) {
	int maxMegabytes = job.maxBytes / BYTES_PER_MEGABYTE_INT;
	Requests_TellRequester(job.requester, color, phrase, job.map, maxMegabytes);
	int holder = Holds_HolderOf(job.id);
	if (holder != -1 && holder != job.requester) {
		Requests_TellRequester(holder, color, phrase, job.map, maxMegabytes);
	}
}

/**
 * Tells a user (by user id, 0 for the server console) a phrase about a map,
 * if still there; maxMegabytes is the size limit of a download too large.
 */
void Requests_TellRequester(int requester, const char[] color, const char[] phrase, const char[] map,
                            int maxMegabytes = 0) {
	char shown[SHOWN_MAP_LENGTH];
	Requests_HighlightMap(map, shown, sizeof(shown));
	if (requester == 0) {
		ETF2L_PrintToServer("%s%t", color, phrase, shown, maxMegabytes);
		return;
	}
	int client = GetClientOfUserId(requester);
	if (client != 0) {
		ETF2L_PrintToChat(client, "%s%t", color, phrase, shown, maxMegabytes);
	}
}
