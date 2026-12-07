/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Director: directs SourceTV spectators with heuristics instead of the
 * engine's auto director.
 *
 * The engine broadcasts tv_delay behind the server, so everything that happens
 * is known that long before spectators see it. The director decides shots for
 * the broadcast tick, with the recorded future as lookahead, and sends them
 * through SourceTV Manager's forced shots, which also keep the engine director
 * quiet.
 *
 * The decisions are the tf2director extension's, the director library in
 * C++: the cut policy over the facts, player snapshots, objective samples,
 * map cameras and computed cameras, and the camera rigs' programs, on the
 * engine's traces. This plugin feeds it from the game (events, the players,
 * the objective resource, the map's entities), moves the rigs' entities and
 * broadcasts its shots; a recorded timeline is replayed by the extension
 * through the same policy.
 *
 * The director decides sm_etf2l_director_preroll seconds ahead of the
 * broadcast tick, so the planned rigs' entities are in place before a cut to
 * them reaches spectators. When the recording stops, it decides the shots of
 * its last tv_delay seconds at once, from the whole recorded future, so demo
 * and spectators get the same cut.
 *
 * This file wires the modules to SourceMod's events and owns the cvars;
 * the modules:
 *
 * - settings.inc creates the cvars and gives the director their settings;
 * - director.inc runs the director's steps, the snapshots and the timeline
 *   log of a recording;
 * - events.inc, snapshots.inc, objective.inc and cameras.inc feed the
 *   extension from the game: facts, player and objective samples, the map's
 *   control points and observer points;
 * - rigs.inc spawns and moves the camera rigs' entities;
 * - planned.inc runs the planned rigs and writes their poses;
 * - broadcasts.inc carries a decided shot to the spectators when the
 *   broadcast reaches it and into the demo, the recording's tail included;
 * - cinema.inc sends to SourceTV Manager and stvcameras (live) and
 *   demoadddata (the demo);
 * - commands.inc has the command, its replies and the replay.
 *
 * sm_etf2l_director, read with the getopt extension, tells admins the
 * director's state and lets root admins replay a timeline; when the etf2l
 * plugin of etf2l runs, which this plugin does not need, the same is its
 * subcommand "director". Every cut goes into the ETF2L log at debug level.
 */

#include <sourcemod>
#include <sourcetvmanager>
#include <getopt>
#include <tf2director>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-director/snapshots>
#include <etf2l-director/objective>
#include <etf2l-director/cameras>
#include <etf2l-director/rigs>
#include <etf2l-director/cinema>
#include <etf2l-director/planned>
#include <etf2l-director/broadcasts>
#include <etf2l-director/events>

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

public Plugin myinfo = {
	name = "ETF2L Director",
	author = "ETF2L Contributors, davenonymous",
	description = "Heuristic SourceTV camera director with delay lookahead",
	version = PLUGIN_VERSION,
	url = ""
};

ConVar g_CvarEnabled;
ConVar g_CvarLeadTime;
ConVar g_CvarMinShot;
ConVar g_CvarMaxShot;
ConVar g_CvarHoldMargin;
ConVar g_CvarMapCameras;
ConVar g_CvarCaptureRadius;
ConVar g_CvarCapturePush;
ConVar g_CvarPlannedRigs;
ConVar g_CvarRigMaxFlight;
ConVar g_CvarPreroll;

int g_LastRigTick;
// The broadcast tick the director last decided for, live or in a
// recording's tail.
int g_LastDirectedTick;
// Set while the director decides a recording's tail, whose cuts are not
// logged one by one.
bool g_DecidingTail;
// The demo whose timeline log was opened last, for the error when it closes.
char g_TimelineDemo[PLATFORM_MAX_PATH];

#include <etf2l-director/settings>
#include <etf2l-director/director>
#include <etf2l-director/commands>

public void OnPluginStart() {
	CreateConVar("sm_etf2l_director_version", PLUGIN_VERSION, "ETF2L Director version",
	             FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	LoadTranslations("etf2l-director.phrases");
	ETF2L_SetTag("Director");

	Settings_Init();

	Broadcasts_Init();

	Rigs_Init();
	Events_Hook();

	Commands_Init();

	Director_Init();
}

// A new director for every map, with the map's cameras and control points.
public void OnMapStart() {
	Broadcasts_Reset();
	Planned_OnMapStart();
	g_LastDirectedTick = 0;
	g_LastRigTick = 0;

	char map[64];
	GetCurrentMap(map, sizeof(map));
	TF2Director_Reset(map, GetTickInterval());
	Settings_Apply();

	Objective_Forget();
	Rigs_ForgetEntities();
	Rigs_Precache();

	int cameraCount = Cameras_Load();
	Objective_SyncPoints();
	ETF2L_LogDebug("The map has %d control points and %d map cameras", TF2Director_ControlPointCount(), cameraCount);
}

public void OnMapEnd() {
	Director_CloseTimelineLog();
}

public void OnPluginEnd() {
	Planned_RestoreSnapshotRate();
	Rigs_RemoveEntities();
}

// Rigs move every server tick, so clients see smooth camera paths.
public void OnGameFrame() {
	if (!g_CvarEnabled.BoolValue) {
		return;
	}
	if (SourceTV_IsActive()) {
		Broadcasts_SendDue(SourceTV_GetBroadcastTick());
	}

	int tick = GetGameTickCount();
	float dt = g_LastRigTick == 0 ? GetTickInterval() : float(tick - g_LastRigTick) * GetTickInterval();
	g_LastRigTick = tick;

	Rigs_Step(tick, dt);
}
