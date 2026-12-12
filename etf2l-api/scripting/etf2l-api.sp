/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L API: the ETF2L API v2 for other plugins. They ask through the
 * methodmaps of include/etf2l-api.inc, which need neither HTTP nor JSON: this
 * plugin sends the requests over SteamWorks, reads the answers with SMJansson,
 * stores them on disk, waits out the API's rate limit and hands the answers
 * out as objects that live as long as the callback they are given to.
 */

#include <sourcemod>
#include <SteamWorks>
#include <smjansson-ng>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

#include <etf2l-api>
#include <etf2l-api/util>
#include <etf2l-common/cvarlock>
#include <etf2l-api/objects>
#include <etf2l-api/query>
#include <etf2l-api/cache>
#include <etf2l-api/normalize>
#include <etf2l-api/answers>
#include <etf2l-api/api>
#include <etf2l-api/players>

#pragma semicolon 1
#pragma newdecls required

public Plugin myinfo = {
	name = "ETF2L API",
	author = "ETF2L Contributors, davenonymous",
	description = "The ETF2L API for other plugins, with stored answers and one rate limit for all of them",
	version = PLUGIN_VERSION,
	url = ""
};

#define API_URL_DEFAULT "https://api.etf2l.org"

ConVar g_CvarCacheDays;

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int errorLength) {
	Api_CreateNatives();
	Players_CreateNatives();
	Objects_CreateNatives();
	Query_CreateNatives();
	RegPluginLibrary("etf2l-api");
	return APLRes_Success;
}

public void OnPluginStart() {
	CreateConVar("sm_etf2l_api_version", PLUGIN_VERSION, "ETF2L API version",
	             FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	ConVar url = CreateConVar("sm_etf2l_api_url", API_URL_DEFAULT,
	                          "Base URL of the ETF2L API; locked after server start", FCVAR_PROTECTED);
	ConVar timeout = CreateConVar("sm_etf2l_api_timeout", "10", "Seconds to wait for an answer of the ETF2L API", _,
	                              true, 1.0, true, 120.0);
	ConVar maxAge = CreateConVar("sm_etf2l_api_maxage", "3600",
	                             "Seconds a stored answer of the ETF2L API is used instead of asking again, "
	                             ... "for plugins that do not say themselves; 0 always asks",
	                             _, true, 0.0);
	g_CvarCacheDays = CreateConVar("sm_etf2l_api_cache_days", "30",
	                               "Days a stored answer of the ETF2L API is kept without being fetched again; "
	                               ... "0 keeps everything",
	                               _, true, 0.0, true, float(CACHE_MAX_DAYS));
	AutoExecConfig(true, "etf2l-api");
	// The cvar lock's message on the server console.
	LoadTranslations("etf2l-common.phrases");

	CvarLock_Guard(url);
	Objects_Init();
	Query_Init();
	Cache_Init();
	Api_Init(url, timeout, maxAge);
	Players_Init();
}

// A plugin's queries that never went to a request go with it.
public void OnNotifyPluginUnloaded(Handle plugin) {
	Query_DeleteOwnedBy(plugin);
}

// The first run locks the API's URL, which the command line,
// server.cfg and the plugin's own config have all set by then; later runs
// leave the lock as it is. Once per map the stored answers nobody asked for
// in a long time go.
public void OnConfigsExecuted() {
	CvarLock_Engage();
	int days = g_CvarCacheDays.IntValue;
	if (days > 0) {
		Cache_Prune(days);
	}
}
