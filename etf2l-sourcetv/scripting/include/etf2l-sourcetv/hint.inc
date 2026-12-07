/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The upload hint of a finished manual recording, which is never uploaded on
 * its own: to its starter, or to the online admins when the starter left or
 * was the server console. A recording that a map change ended has its hint
 * held for the next map, until the starter is back or
 * HINT_STARTER_WAIT_SECONDS passed; then the online admins get it, or the
 * first admin joining on that map. A held hint ends with that map.
 */

#if defined _etf2l_sourcetv_hint_included
#endinput
#endif
#define _etf2l_sourcetv_hint_included

#define HINT_STARTER_WAIT_SECONDS 60.0

char g_PendingHintDemo[PLATFORM_MAX_PATH];
char g_PendingHintAuth[32]; // empty when the server console started it
// The held hint waits for the next map to start; false once it has.
bool g_PendingHintForNextMap = false;
bool g_PendingHintToAdmins = false;
Handle g_PendingHintTimer = null;

/**
 * Tells the starter (by user id and SteamID, 0 and empty for the server
 * console) how to upload the demo of their finished manual recording;
 * atMapEnd holds the hint for the next map.
 */
void Hint_ManualRecordingFinished(const char[] demo, int starterUserId, const char[] starterAuth, bool atMapEnd) {
	if (atMapEnd) {
		HoldHintForNextMap(demo, starterAuth);
		return;
	}
	int starter = GetClientOfUserId(starterUserId);
	if (starter > 0) {
		PrintUploadHint(starter, demo);
		return;
	}
	PrintUploadHintToAdmins(demo);
}

static void PrintUploadHint(int client, const char[] demo) {
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	ETF2L_PrintToChat(client, "{admin}%t", "Upload hint", shownDemo);
}

// Tells the online admins how to upload the demo; false when none is online.
static bool PrintUploadHintToAdmins(const char[] demo) {
	bool anyAdmin = false;
	for (int client = 1; client <= MaxClients; client++) {
		if (!Messages_IsAdminInGame(client)) {
			continue;
		}
		PrintUploadHint(client, demo);
		anyAdmin = true;
	}
	if (!anyAdmin) {
		char shownDemo[SHOWN_PATH_LENGTH];
		ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
		ETF2L_LogInfo("No admin online to upload %s", shownDemo);
	}
	return anyAdmin;
}

// Replaces a hint still held on the ending map.
static void HoldHintForNextMap(const char[] demo, const char[] starterAuth) {
	delete g_PendingHintTimer;
	strcopy(g_PendingHintDemo, sizeof(g_PendingHintDemo), demo);
	strcopy(g_PendingHintAuth, sizeof(g_PendingHintAuth), starterAuth);
	g_PendingHintForNextMap = true;
	g_PendingHintToAdmins = false;
}

/**
 * Shows the upload hint held for the next map.
 */
void Hint_OnMapStart() {
	if (!g_PendingHintForNextMap) {
		return;
	}
	g_PendingHintForNextMap = false;
	g_PendingHintToAdmins = g_PendingHintAuth[0] == '\0';
	g_PendingHintTimer = CreateTimer(HINT_STARTER_WAIT_SECONDS, Timer_PendingHintToAdmins, _, TIMER_FLAG_NO_MAPCHANGE);
}

/**
 * A hint held for this map ends with it; one held for the next map, whether
 * before or after this call, stays.
 */
void Hint_OnMapEnd() {
	// TIMER_FLAG_NO_MAPCHANGE kills it.
	g_PendingHintTimer = null;
	if (!g_PendingHintForNextMap) {
		ClearPendingHint();
	}
}

/**
 * Shows the waiting upload hint to a client: the match's starter or, when
 * it is for admins, a record admin.
 */
void Hint_OnClientPostAdminCheck(int client) {
	if (g_PendingHintDemo[0] == '\0' || g_PendingHintForNextMap || IsFakeClient(client)) {
		return;
	}

	char auth[32];
	bool isStarter = g_PendingHintAuth[0] != '\0'
		&& GetClientAuthId(client, AuthId_Steam2, auth, sizeof(auth))
		&& StrEqual(auth, g_PendingHintAuth);
	bool isHintedAdmin = g_PendingHintToAdmins && Messages_IsRecordAdmin(client);
	if (!isStarter && !isHintedAdmin) {
		return;
	}

	PrintUploadHint(client, g_PendingHintDemo);
	delete g_PendingHintTimer;
	ClearPendingHint();
}

public Action Timer_PendingHintToAdmins(Handle timer) {
	g_PendingHintTimer = null;
	if (PrintUploadHintToAdmins(g_PendingHintDemo)) {
		ClearPendingHint();
		return Plugin_Stop;
	}
	// Nobody to tell yet: the first admin joining on this map gets it.
	g_PendingHintToAdmins = true;
	return Plugin_Stop;
}

static void ClearPendingHint() {
	g_PendingHintDemo[0] = '\0';
	g_PendingHintAuth[0] = '\0';
	g_PendingHintForNextMap = false;
	g_PendingHintToAdmins = false;
}
