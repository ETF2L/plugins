/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The test server's helper for t/e2e.t: it puts an event into every demo
 * SourceTV records, through demoadddata, so that every stopped demo is
 * rewritten, as with stv-director's cut, and the upload and the deletion of a
 * match demo in t/e2e.t go through the wait for the rewrite.
 */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#undef REQUIRE_EXTENSIONS
#include <demo-add-data>
#define REQUIRE_EXTENSIONS

public Plugin myinfo = {
	name = "ETF2L SourceTV tests",
	author = "ETF2L Contributors, davenonymous",
	description = "Puts an event into every demo for the end-to-end test of ETF2L SourceTV",
	version = "2.0.0",
	url = "https://github.com/davenonymous"
};

public void OnDemoRecordingStarted() {
	Event event = CreateEvent("hltv_chase", true);
	event.SetInt("target1", 1);
	event.SetInt("ineye", 1);
	DemoAddEvent(event, 0);
	event.Cancel();
}
