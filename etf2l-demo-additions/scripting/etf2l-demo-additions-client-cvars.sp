/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * etf2l-demo-additions-client-cvars: asks every player's client for the cvars
 * listed in configs/etf2l-demo-additions-client-cvars.txt and writes the
 * answers into the SourceTV demo being recorded, through the demoadddata
 * extension of tf2-demo-add-data.
 *
 * Table "client-cvars/answers", keyed by user id: a record when a cvar's
 * answer differs from the player's last one, and every known answer when a
 * recording starts. A client is asked for all cvars when it joins and for one
 * cvar every sm_etf2l_demoadd_client_cvars_interval seconds after that. A
 * query without an answer is written as "unanswered". docs/client-cvars.md
 * documents the record.
 */

#include <sourcemod>
#include <demo-add-data>
#include <demo-add-stocks>

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif

public Plugin myinfo = {
	name = "ETF2L Demo Additions Client Cvars",
	author = "ETF2L Contributors, davenonymous",
	description = "Writes the players' client cvars into SourceTV demos",
	version = ETF2L_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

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

DemoTable g_Answers;
ConVar g_cvarInterval;
ConVar g_cvarTimeout;

ArrayList g_ListedCvars;

/* Each player's last answer per cvar, as the record's text. */
StringMap g_KnownAnswers[MAXPLAYERS + 1];
/* Which listed cvar a player is asked for next, and when. */
int g_NextCvar[MAXPLAYERS + 1];
float g_NextQueryTime[MAXPLAYERS + 1];
/* When each listed cvar was asked for and is still unanswered; 0.0 when not. */
float g_AskedTime[MAXPLAYERS + 1][MAX_LISTED_CVARS];

public void OnPluginStart() {
	g_Answers = DemoTable.Declare("client-cvars/answers", DEMOADD_MAX_USERS);

	g_cvarInterval = CreateConVar("sm_etf2l_demoadd_client_cvars_interval", "2.0",
	                              "Seconds between two queries of one player; each asks for the next listed cvar.", _,
	                              true, 0.5, true, 600.0);
	g_cvarTimeout = CreateConVar("sm_etf2l_demoadd_client_cvars_timeout", "10.0",
	                             "Seconds after which a query without an answer is written as unanswered.", _, true,
	                             1.0, true, 120.0);
	AutoExecConfig(true, "etf2l-demo-additions-client-cvars");

	g_ListedCvars = new ArrayList(ByteCountToCells(CVAR_NAME_LENGTH));
	DemoAdd_LoadNameList(CVAR_LIST_FILE, g_ListedCvars, MAX_LISTED_CVARS, false);
	CreateTimer(CHECK_SECONDS, Timer_CheckPlayers, _, TIMER_REPEAT);

	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client)) {
			OnClientPutInServer(client);
		}
	}
}

public void OnMapStart() {
	DemoAdd_LoadNameList(CVAR_LIST_FILE, g_ListedCvars, MAX_LISTED_CVARS, false);
}

public void OnClientPutInServer(int client) {
	ForgetClient(client);
	if (IsFakeClient(client)) {
		return;
	}
	g_KnownAnswers[client] = new StringMap();
	for (int cvar = 0; cvar < g_ListedCvars.Length; cvar++) {
		Ask(client, cvar);
	}
	g_NextQueryTime[client] = GetEngineTime() + g_cvarInterval.FloatValue;
}

public void OnClientDisconnect(int client) {
	ForgetClient(client);
}

void ForgetClient(int client) {
	delete g_KnownAnswers[client];
	g_NextCvar[client] = 0;
	for (int cvar = 0; cvar < MAX_LISTED_CVARS; cvar++) {
		g_AskedTime[client][cvar] = 0.0;
	}
}

/* A demo starts with its format version and every answer known so far. */
public void OnDemoRecordingStarted() {
	DemoAdd_WriteVersion(g_Answers, ANSWERS_VERSION);
	for (int client = 1; client <= MaxClients; client++) {
		if (g_KnownAnswers[client] == null || !IsClientInGame(client)) {
			continue;
		}
		StringMapSnapshot names = g_KnownAnswers[client].Snapshot();
		for (int i = 0; i < names.Length; i++) {
			char name[CVAR_NAME_LENGTH];
			names.GetKey(i, name, sizeof(name));
			char answer[ANSWER_LENGTH];
			g_KnownAnswers[client].GetString(name, answer, sizeof(answer));
			WriteAnswer(client, answer);
		}
		delete names;
	}
}

Action Timer_CheckPlayers(Handle timer) {
	float now = GetEngineTime();
	float timeout = g_cvarTimeout.FloatValue;
	for (int client = 1; client <= MaxClients; client++) {
		if (g_KnownAnswers[client] == null || !IsClientInGame(client)) {
			continue;
		}
		for (int cvar = 0; cvar < g_ListedCvars.Length; cvar++) {
			if (g_AskedTime[client][cvar] != 0.0 && now - g_AskedTime[client][cvar] >= timeout) {
				char name[CVAR_NAME_LENGTH];
				g_ListedCvars.GetString(cvar, name, sizeof(name));
				g_AskedTime[client][cvar] = 0.0;
				KeepAnswer(client, name, "unanswered", "");
			}
		}
		if (now >= g_NextQueryTime[client] && g_ListedCvars.Length > 0) {
			g_NextCvar[client] %= g_ListedCvars.Length;
			Ask(client, g_NextCvar[client]++);
			g_NextQueryTime[client] = now + g_cvarInterval.FloatValue;
		}
	}
	return Plugin_Continue;
}

/* Asks the client for a listed cvar, unless an earlier query is still open. */
void Ask(int client, int cvar) {
	if (g_AskedTime[client][cvar] != 0.0) {
		return;
	}
	char name[CVAR_NAME_LENGTH];
	g_ListedCvars.GetString(cvar, name, sizeof(name));
	if (QueryClientConVar(client, name, OnClientAnswered, GetClientUserId(client)) != QUERYCOOKIE_FAILED) {
		g_AskedTime[client][cvar] = GetEngineTime();
	}
}

void OnClientAnswered(QueryCookie cookie, int client, ConVarQueryResult result, const char[] cvarName,
                      const char[] cvarValue, any userId) {
	/* The slot may belong to another player by now. */
	if (g_KnownAnswers[client] == null || !IsClientInGame(client) || GetClientUserId(client) != userId) {
		return;
	}
	int cvar = g_ListedCvars.FindString(cvarName);
	if (cvar != -1) {
		g_AskedTime[client][cvar] = 0.0;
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

/* Remembers the answer and writes it when it differs from the last one. */
void KeepAnswer(int client, const char[] name, const char[] status, const char[] value) {
	char escapedName[CVAR_NAME_LENGTH * 2];
	DemoAdd_Escape(name, escapedName, sizeof(escapedName));
	char escapedValue[CVAR_VALUE_LENGTH * 2];
	DemoAdd_Escape(value, escapedValue, sizeof(escapedValue));
	char answer[ANSWER_LENGTH];
	Format(answer, sizeof(answer), "%s\t%s\t%s", escapedName, status, escapedValue);
	char last[ANSWER_LENGTH];
	if (g_KnownAnswers[client].GetString(name, last, sizeof(last)) && StrEqual(last, answer)) {
		return;
	}
	g_KnownAnswers[client].SetString(name, answer);
	WriteAnswer(client, answer);
}

void WriteAnswer(int client, const char[] answer) {
	if (g_Answers.InDemo) {
		g_Answers.WriteStringForClient(client, answer);
	}
}
