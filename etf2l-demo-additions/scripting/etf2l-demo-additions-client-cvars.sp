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

ConVar g_CvarInterval;
ConVar g_CvarTimeout;

#include <etf2l-demo-additions-client-cvars/answers>

public void OnPluginStart() {
	g_CvarInterval = CreateConVar("sm_etf2l_demoadd_client_cvars_interval", "2.0",
	                              "Seconds between two queries of one player; each asks for the next listed cvar.", _,
	                              true, 0.5, true, 600.0);
	g_CvarTimeout = CreateConVar("sm_etf2l_demoadd_client_cvars_timeout", "10.0",
	                             "Seconds after which a query without an answer is written as unanswered.", _, true,
	                             1.0, true, 120.0);
	AutoExecConfig(true, "etf2l-demo-additions-client-cvars");
	Answers_Init();
}

public void OnMapStart() {
	Answers_LoadCvarList();
}

public void OnClientPutInServer(int client) {
	Answers_OnClientPutInServer(client);
}

public void OnClientDisconnect(int client) {
	Answers_ForgetClient(client);
}

public void OnDemoRecordingStarted() {
	Answers_OnRecordingStarted();
}
