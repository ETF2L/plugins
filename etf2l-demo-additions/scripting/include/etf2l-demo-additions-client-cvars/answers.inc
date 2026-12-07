/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The answers of "client-cvars/answers": every player in game is asked for
 * the listed cvars, one each g_CvarInterval seconds, and an answer that
 * differs from the last one is written with its status; a query without an
 * answer after g_CvarTimeout seconds is written as unanswered.
 */

#if defined _etf2l_demo_additions_client_cvars_answers_included
#endinput
#endif
#define _etf2l_demo_additions_client_cvars_answers_included

#include <demo-add-data>
#include <demo-add-stocks>

#define CVAR_LIST_FILE "configs/etf2l-demo-additions-client-cvars.txt"
#define MAX_LISTED_CVARS 64
#define CVAR_NAME_LENGTH 64
/* The engine answers with a value of at most 255 bytes. */
#define CVAR_VALUE_LENGTH 256
/* A record: the escaped name, status and value, separated by tabs. */
#define ANSWER_LENGTH (CVAR_NAME_LENGTH * 2 + 16 + CVAR_VALUE_LENGTH * 2)

/* The format of "client-cvars/answers", under its ".version" key. */
#define ANSWERS_VERSION 1

/* How often the players are looked at for due queries and missing answers. */
#define CHECK_SECONDS 0.5

static DemoTable s_Answers;

static ArrayList s_ListedCvars;

/* Each player's last answer per cvar, as the record's text. */
static StringMap s_KnownAnswers[MAXPLAYERS + 1];
/* Which listed cvar a player is asked for next, and when. */
static int s_NextCvar[MAXPLAYERS + 1];
static float s_NextQueryTime[MAXPLAYERS + 1];
/* When each listed cvar was asked for and is still unanswered; 0.0 when not. */
static float s_AskedTime[MAXPLAYERS + 1][MAX_LISTED_CVARS];

/**
 * Declares the table, loads the list of the asked cvars, starts the checks
 * and asks the players already in game.
 */
void Answers_Init() {
	s_Answers = DemoTable.Declare("client-cvars/answers", DEMOADD_MAX_USERS);
	s_ListedCvars = new ArrayList(ByteCountToCells(CVAR_NAME_LENGTH));
	Answers_LoadCvarList();
	CreateTimer(CHECK_SECONDS, Timer_CheckPlayers, _, TIMER_REPEAT);
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client)) {
			Answers_OnClientPutInServer(client);
		}
	}
}

/**
 * Reads the list of the asked cvars again.
 */
void Answers_LoadCvarList() {
	DemoAdd_LoadNameList(CVAR_LIST_FILE, s_ListedCvars, MAX_LISTED_CVARS, false);
}

/**
 * Asks a human who entered the game for every listed cvar.
 */
void Answers_OnClientPutInServer(int client) {
	Answers_ForgetClient(client);
	if (IsFakeClient(client)) {
		return;
	}
	s_KnownAnswers[client] = new StringMap();
	for (int cvar = 0; cvar < s_ListedCvars.Length; cvar++) {
		Ask(client, cvar);
	}
	s_NextQueryTime[client] = GetEngineTime() + g_CvarInterval.FloatValue;
}

/**
 * Forgets the answers and queries of the slot's player.
 */
void Answers_ForgetClient(int client) {
	delete s_KnownAnswers[client];
	s_NextCvar[client] = 0;
	for (int cvar = 0; cvar < MAX_LISTED_CVARS; cvar++) {
		s_AskedTime[client][cvar] = 0.0;
	}
}

/**
 * A demo starts with its format version and every answer known so far.
 */
void Answers_OnRecordingStarted() {
	DemoAdd_WriteVersion(s_Answers, ANSWERS_VERSION);
	for (int client = 1; client <= MaxClients; client++) {
		if (s_KnownAnswers[client] == null || !IsClientInGame(client)) {
			continue;
		}
		StringMapSnapshot names = s_KnownAnswers[client].Snapshot();
		for (int i = 0; i < names.Length; i++) {
			char name[CVAR_NAME_LENGTH];
			names.GetKey(i, name, sizeof(name));
			char answer[ANSWER_LENGTH];
			s_KnownAnswers[client].GetString(name, answer, sizeof(answer));
			WriteAnswer(client, answer);
		}
		delete names;
	}
}

static Action Timer_CheckPlayers(Handle timer) {
	float now = GetEngineTime();
	float timeout = g_CvarTimeout.FloatValue;
	for (int client = 1; client <= MaxClients; client++) {
		if (s_KnownAnswers[client] == null || !IsClientInGame(client)) {
			continue;
		}
		for (int cvar = 0; cvar < s_ListedCvars.Length; cvar++) {
			if (s_AskedTime[client][cvar] != 0.0 && now - s_AskedTime[client][cvar] >= timeout) {
				char name[CVAR_NAME_LENGTH];
				s_ListedCvars.GetString(cvar, name, sizeof(name));
				s_AskedTime[client][cvar] = 0.0;
				KeepAnswer(client, name, "unanswered", "");
			}
		}
		if (now >= s_NextQueryTime[client] && s_ListedCvars.Length > 0) {
			s_NextCvar[client] %= s_ListedCvars.Length;
			Ask(client, s_NextCvar[client]++);
			s_NextQueryTime[client] = now + g_CvarInterval.FloatValue;
		}
	}
	return Plugin_Continue;
}

// Asks the client for a listed cvar, unless an earlier query is still open.
static void Ask(int client, int cvar) {
	if (s_AskedTime[client][cvar] != 0.0) {
		return;
	}
	char name[CVAR_NAME_LENGTH];
	s_ListedCvars.GetString(cvar, name, sizeof(name));
	if (QueryClientConVar(client, name, OnClientAnswered, GetClientUserId(client)) != QUERYCOOKIE_FAILED) {
		s_AskedTime[client][cvar] = GetEngineTime();
	}
}

static void OnClientAnswered(QueryCookie cookie, int client, ConVarQueryResult result, const char[] cvarName,
                             const char[] cvarValue, any userId) {
	/* The slot may belong to another player by now. */
	if (s_KnownAnswers[client] == null || !IsClientInGame(client) || GetClientUserId(client) != userId) {
		return;
	}
	int cvar = s_ListedCvars.FindString(cvarName);
	if (cvar != -1) {
		s_AskedTime[client][cvar] = 0.0;
	}

	switch (result) {
		case ConVarQuery_Okay: {
			KeepAnswer(client, cvarName, "ok", cvarValue);
		}
		case ConVarQuery_NotFound: {
			KeepAnswer(client, cvarName, "notfound", "");
		}
		case ConVarQuery_NotValid: {
			KeepAnswer(client, cvarName, "notvalid", "");
		}
		case ConVarQuery_Protected: {
			KeepAnswer(client, cvarName, "protected", "");
		}
	}
}

// Remembers the answer and writes it when it differs from the last one.
static void KeepAnswer(int client, const char[] name, const char[] status, const char[] value) {
	char escapedName[CVAR_NAME_LENGTH * 2];
	DemoAdd_Escape(name, escapedName, sizeof(escapedName));
	char escapedValue[CVAR_VALUE_LENGTH * 2];
	DemoAdd_Escape(value, escapedValue, sizeof(escapedValue));
	char answer[ANSWER_LENGTH];
	FormatEx(answer, sizeof(answer), "%s\t%s\t%s", escapedName, status, escapedValue);
	char last[ANSWER_LENGTH];
	if (s_KnownAnswers[client].GetString(name, last, sizeof(last)) && StrEqual(last, answer)) {
		return;
	}
	s_KnownAnswers[client].SetString(name, answer);
	WriteAnswer(client, answer);
}

static void WriteAnswer(int client, const char[] answer) {
	if (s_Answers.InDemo) {
		s_Answers.WriteStringForClient(client, answer);
	}
}
