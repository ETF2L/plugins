/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * A test plugin of t/server-info.t that fails at every start: a plugin that
 * failed while it loaded is not written by etf2l-demo-additions-server-info.
 */

#include <sourcemod>

#pragma semicolon 1
#pragma newdecls required

public Plugin myinfo = {
	name = "ETF2L Demo Additions Fails To Load",
	author = "ETF2L Contributors, davenonymous",
	description = "Fails at every start, for the end-to-end test",
	version = "1.0.0",
	url = "https://github.com/ETF2L/plugins"
};

public void OnPluginStart() {
	SetFailState("fails at every start, for the end-to-end test");
}
