/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The download settings: the cvars of the download URL, its size limit
 * and the fast download path, handed to the downloads and the fast download
 * whenever they change. The URL and the path are locked after the first
 * config execution (etf2l-common/cvarlock.inc).
 */

#if defined _etf2l_maps_download_settings_included
#endinput
#endif
#define _etf2l_maps_download_settings_included

/**
 * Watches the download cvars and guards the URL and the path for the lock.
 */
void DownloadSettings_Init() {
	g_CvarDownload.AddChangeHook(OnDownloadChanged);
	g_CvarDownloadUrl.AddChangeHook(OnDownloadSettingChanged);
	g_CvarDownloadMaxSize.AddChangeHook(OnDownloadSettingChanged);
	g_CvarFastdlPath.AddChangeHook(OnDownloadSettingChanged);
	CvarLock_Guard(g_CvarDownloadUrl);
	CvarLock_Guard(g_CvarFastdlPath);
}

/**
 * Hands the download settings to the downloads and the fast download.
 */
void DownloadSettings_Apply() {
	char url[DOWNLOAD_URL_LENGTH];
	g_CvarDownloadUrl.GetString(url, sizeof(url));
	char fastdlPath[PLATFORM_MAX_PATH];
	g_CvarFastdlPath.GetString(fastdlPath, sizeof(fastdlPath));
	Downloads_Configure(url, g_CvarDownloadMaxSize.IntValue * BYTES_PER_MEGABYTE_INT);
	Fastdl_Configure(fastdlPath);
}

static void OnDownloadSettingChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	DownloadSettings_Apply();
}

// Turning downloads off stops the running ones; an installed map's fast
// download copy finishes.
static void OnDownloadChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (convar.BoolValue || !Downloads_IsBusy()) {
		return;
	}
	int cancelled = Downloads_CancelAll();
	if (Downloads_IsFinishingFastdl()) {
		ETF2L_LogInfo("Downloads were turned off; cancelled %d queued map downloads, the running one finishes its "
		              ... "fast download copy", cancelled);
		return;
	}
	ETF2L_LogInfo("Downloads were turned off; cancelled %d map downloads", cancelled);
}
