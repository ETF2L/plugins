/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The progress panel of the map downloads, an ETF2L panel: the running
 * download with its position in the queue, bytes, speed and a bar, redrawn
 * every second, with cancel; its 0 goes back to the menu the watcher came
 * from, or closes it (the downloads go on). Whoever watches it is taken back
 * to that menu once the queue ran empty or was cancelled.
 *
 * Part of etf2l-maps.sp, included at its end: it calls the download
 * requests' Requests_CanDownload and Requests_CancelDownloads (requests.inc) and the menu's
 * Menus_Return.
 */

#if defined _etf2l_maps_progress_included
#endinput
#endif
#define _etf2l_maps_progress_included

#define PROGRESS_INTERVAL 1.0
#define PROGRESS_BAR_CELLS 20
#define PROGRESS_LINE_LENGTH 128
#define BYTES_PER_MEGABYTE 1048576.0
#define PANEL_PROGRESS "progress"
#define ITEM_CANCEL "cancel"

static bool s_IsWatching[MAXPLAYERS + 1];
static int s_ReturnTo[MAXPLAYERS + 1];
static Handle s_RedrawTimer;

/**
 * Shows the progress panel to a client until the downloads end or the client
 * closes it.
 *
 * @param returnTo  What opens afterwards: MenuReturn_* or a group's index.
 */
void Progress_Watch(int client, int returnTo) {
	s_ReturnTo[client] = returnTo;
	if (!Downloads_IsBusy()) {
		StopWatching(client, true);
		return;
	}
	// Showing it closes the panels the client has open, a progress panel
	// watched before among them, whose close ends that watching: the
	// watching starts after it.
	BuildPanel(client).Show(client, ETF2LPanelPlace_Root);
	s_IsWatching[client] = true;
	if (s_RedrawTimer == null) {
		s_RedrawTimer = CreateTimer(PROGRESS_INTERVAL, Timer_Redraw, _, TIMER_REPEAT);
	}
}

/** Redraws every watcher's panel, as when the next download started. */
void Progress_Refresh() {
	for (int client = 1; client <= MaxClients; client++) {
		if (s_IsWatching[client]) {
			Redraw(client);
		}
	}
}

/** Takes every watcher back to where they came from; the downloads are over. */
void Progress_OnIdle() {
	for (int client = 1; client <= MaxClients; client++) {
		if (s_IsWatching[client]) {
			StopWatching(client, true);
		}
	}
	delete s_RedrawTimer;
}

/** Ends a client's watching, with or without opening where they came from. */
static void StopWatching(int client, bool shouldReturn) {
	s_IsWatching[client] = false;
	if (shouldReturn && IsClientInGame(client)) {
		Menus_Return(client, s_ReturnTo[client]);
	}
}

/**
 * Stops showing a client who left the progress.
 */
void Progress_OnClientDisconnect(int client) {
	s_IsWatching[client] = false;
}

static Action Timer_Redraw(Handle timer) {
	if (!Downloads_IsBusy()) {
		s_RedrawTimer = null;
		return Plugin_Stop;
	}
	Progress_Refresh();
	return Plugin_Continue;
}

// A watcher whose panel is no longer open, closed or replaced by another
// menu, stops watching.
static void Redraw(int client) {
	ETF2LPanel panel = BuildPanel(client);
	if (panel != null && !panel.Redraw(client)) {
		s_IsWatching[client] = false;
	}
}

// The panel of the running download, null while none runs.
static ETF2LPanel BuildPanel(int client) {
	DownloadProgress progress;
	if (!Downloads_GetProgress(progress)) {
		return null;
	}
	ETF2LPanel panel = new ETF2LPanel(PANEL_PROGRESS, OnProgressSelect);
	panel.SetTitle("%T", "ETF2L maps: Progress title", client, progress.position, progress.count);
	panel.AddText("%s.bsp%s", progress.map, progress.isCompressed ? ".bz2" : "");
	char line[PROGRESS_LINE_LENGTH];
	FormatStage(client, progress, line, sizeof(line));
	panel.AddText("%s", line);
	FormatBar(progress, line, sizeof(line));
	panel.AddText("%s", line);
	panel.AddText(" ");

	FormatEx(line, sizeof(line), "%T", progress.remaining > 1 ? "ETF2L maps: Cancel all" : "ETF2L maps: Cancel",
	         client, progress.remaining);
	panel.AddItem(ITEM_CANCEL, line, !Requests_CanDownload(client));
	if (s_ReturnTo[client] != MenuReturn_Nothing) {
		panel.OnBack(OnProgressBack);
	}
	panel.OnClose(OnProgressClose);
	return panel;
}

static void FormatStage(int client, DownloadProgress progress, char[] line, int maxlength) {
	switch (progress.stage) {
		case DownloadStage_Fetch: {
			FormatFetch(client, progress, line, maxlength);
		}
		case DownloadStage_Decompress: {
			FormatEx(line, maxlength, "%T", "ETF2L maps: Stage decompress", client);
		}
		case DownloadStage_Fastdl: {
			FormatEx(line, maxlength, "%T", "ETF2L maps: Stage fastdl", client);
		}
	}
}

// The transfer in megabytes once the size is known; before, the probe, which
// a server without ranges answers with the whole file.
static void FormatFetch(int client, DownloadProgress progress, char[] line, int maxlength) {
	if (progress.bytesTotal > 0) {
		FormatEx(line, maxlength, "%T", "ETF2L maps: Stage transfer", client,
		         float(progress.bytesDone) / BYTES_PER_MEGABYTE, float(progress.bytesTotal) / BYTES_PER_MEGABYTE,
		         float(progress.bytesPerSecond) / BYTES_PER_MEGABYTE);
		return;
	}
	if (progress.percent > 0) {
		FormatEx(line, maxlength, "%T", "ETF2L maps: Stage whole", client, progress.percent);
		return;
	}
	FormatEx(line, maxlength, "%T", "ETF2L maps: Stage probe", client);
}

// "[||||||||............] 40%"
static void FormatBar(DownloadProgress progress, char[] line, int maxlength) {
	int percent = progress.percent;
	if (progress.stage == DownloadStage_Decompress || progress.stage == DownloadStage_Fastdl) {
		percent = 100;
	}
	int filled = percent * PROGRESS_BAR_CELLS / 100;
	char bar[PROGRESS_BAR_CELLS + 1];
	for (int i = 0; i < PROGRESS_BAR_CELLS; i++) {
		bar[i] = i < filled ? '|' : '.';
	}
	bar[PROGRESS_BAR_CELLS] = '\0';
	FormatEx(line, maxlength, "[%s] %d%%", bar, percent);
}

// Cancel keeps the panel while something is left to watch; the end of the
// downloads takes the watcher back.
static void OnProgressSelect(int client, const char[] panelId, const char[] itemId) {
	Requests_CancelDownloads(client);
	if (s_IsWatching[client]) {
		Redraw(client);
	}
}

static void OnProgressBack(int client, const char[] panelId) {
	StopWatching(client, true);
}

// Closed by 0 as Exit, another menu or a timeout: the downloads go on unwatched.
static void OnProgressClose(int client, const char[] panelId, ETF2LPanelCloseReason reason) {
	if (reason != ETF2LPanelClose_Selected) {
		s_IsWatching[client] = false;
	}
}
