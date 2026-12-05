/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * A second plugin for the sm-runner tests of etf2l-api, which the tests
 * unload to check what etf2l-api does with what it left behind. Its server
 * commands:
 *
 *   etf2l_api_test_query  makes an ETF2LQuery, never uses it and prints its
 *                         handle;
 *   etf2l_api_test_fetch  asks for team 4242 and prints "answered" when the
 *                         callback runs.
 */

#include <sourcemod>
#include <etf2l-api>

#pragma semicolon 1
#pragma newdecls required

public Plugin myinfo = {
	name = "ETF2L API test: other plugin",
	author = "ETF2L Contributors, davenonymous",
	description = "Asks etf2l-api for the tests of etf2l-api and is unloaded by them",
	version = "1.0.0",
	url = ""
};

public void OnPluginStart() {
	RegServerCmd("etf2l_api_test_query", Command_Query, "Makes an ETF2LQuery and prints its handle");
	RegServerCmd("etf2l_api_test_fetch", Command_Fetch, "Asks for team 4242");
}

static Action Command_Query(int args) {
	ETF2LQuery query = new ETF2LQuery();
	query.Limit = 5;
	PrintToServer("%d", query); // no critic (ProhibitRawOutput) - the test reads the bare number
	return Plugin_Handled;
}

static Action Command_Fetch(int args) {
	ETF2LTeam.Fetch(4242, OnTeam);
	return Plugin_Handled;
}

static void OnTeam(ETF2LStatus status, ETF2LTeam team, any data) {
	PrintToServer("answered"); // no critic (ProhibitRawOutput) - the test looks for it in the console
}
