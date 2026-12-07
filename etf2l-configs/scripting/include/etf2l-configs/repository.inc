/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The repository of the ETF2L configs: opening it, again and again less
 * often while that fails, and the timer of the syncs.
 */

#if defined _etf2l_configs_repository_included
#endinput
#endif
#define _etf2l_configs_repository_included

/**
 * Restarts the sync timer when its interval changes.
 */
void Repository_Init() {
	g_CvarInterval.AddChangeHook(OnIntervalChanged);
}

static void OnIntervalChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (g_Repo != null) {
		StartTimer();
	}
}

static void StartTimer() {
	delete g_Timer;
	g_Timer = CreateTimer(g_CvarInterval.FloatValue, Timer_Sync, _, TIMER_REPEAT);
}

/**
 * Opens the repository, cloning it on the first run; answered on a later
 * frame.
 */
void Repository_Open() {
	delete g_OpenTimer;
	g_IsOpening = true;
	char url[URL_LENGTH];
	g_CvarUrl.GetString(url, sizeof(url));
	GitRepo.Open(url, OnOpened);
}

static void OnOpened(GitStatus status, GitRepo repo, bool cloned, const char[] error, any data) {
	g_IsOpening = false;
	if (status != Git_OK) {
		float delay = NextOpenRetryDelay();
		if (!g_IsOpenFailing) {
			char escapedError[ESCAPED_ERROR_LENGTH];
			ETF2L_Escape(error, escapedError, sizeof(escapedError));
			ETF2L_LogError("Cannot open the repository of the ETF2L configs, trying again in %.0f seconds and then "
			               ... "less often (logged once until it opens): %s", delay, escapedError);
		}
		g_IsOpenFailing = true;
		g_OpenTimer = CreateTimer(delay, Timer_OpenRepository);
		return;
	}
	if (g_IsOpenFailing) {
		ETF2L_LogInfo("The repository of the ETF2L configs is open now");
	}
	g_IsOpenFailing = false;
	g_OpenRetryDelay = OPEN_RETRY_FIRST;
	g_Repo = repo;
	Updates_RequestDeployedTime();
	Updates_NotifyAdmins();
	StartTimer();
	Sync_Start(Sync_Timer);
}

/** The delay before the next attempt to open: a minute, doubled each time, at most the sync interval. */
static float NextOpenRetryDelay() {
	float interval = g_CvarInterval.FloatValue;
	float delay = g_OpenRetryDelay < interval ? g_OpenRetryDelay : interval;
	g_OpenRetryDelay = delay * 2.0;
	return delay;
}

static Action Timer_OpenRepository(Handle timer) {
	g_OpenTimer = null;
	if (g_Repo == null && !g_IsOpening) {
		Repository_Open();
	}
	return Plugin_Stop;
}

static Action Timer_Sync(Handle timer) {
	Sync_Start(Sync_Timer);
	return Plugin_Continue;
}
