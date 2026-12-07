/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * etf2l-demo-additions-networking: writes the network values of the players
 * into the SourceTV demo being recorded, through the demoadddata extension of
 * tf2-demo-add-data.
 *
 * Table "networking/samples": one sample per recorded player, keyed by user
 * id, every sm_etf2l_demoadd_networking_interval seconds and when a recording
 * starts. Players connected through Steam Datagram Relay are sampled as long
 * as sm_etf2l_demoadd_networking_include_sdr is 1, the default.
 * docs/networking.md documents the record layout; include/
 * etf2l-demo-additions-networking/samples.inc writes the samples.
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
	name = "ETF2L Demo Additions Networking",
	author = "ETF2L Contributors, davenonymous",
	description = "Writes the players' network values into SourceTV demos",
	version = ETF2L_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

ConVar g_CvarIncludeSdr;
ConVar g_CvarInterval;

#include <etf2l-demo-additions-networking/samples>

public void OnPluginStart() {
	Samples_Init();

	g_CvarIncludeSdr = CreateConVar("sm_etf2l_demoadd_networking_include_sdr", "1",
	                                "1 also writes the network values of players connected through Steam Datagram Relay, not only of those connected directly.",
	                                _, true, 0.0, true, 1.0);
	g_CvarInterval = CreateConVar("sm_etf2l_demoadd_networking_interval", "1.0",
	                              "Seconds between two samples of a player's network values.", _, true, 0.1, true,
	                              60.0);
	g_CvarInterval.AddChangeHook(OnIntervalChanged);
	AutoExecConfig(true, "etf2l-demo-additions-networking");
}

// A changed interval counts from now, not from the sample scheduled before.
static void OnIntervalChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	Samples_ScheduleNext();
}

// A demo starts with a sample of everyone; the next one follows an interval later.
public void OnDemoRecordingStarted() {
	Samples_WriteAll();
	Samples_ScheduleNext();
}

public void OnGameFrame() {
	if (!Samples_IsDue()) {
		return;
	}
	Samples_ScheduleNext();
	Samples_WriteAll();
}
