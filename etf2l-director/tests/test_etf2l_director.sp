/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-director plugin, with the real etf2l plugin
 * for its subcommand, prefix and log level and the real getopt extension.
 *
 * smrunner has no engine, so nothing the plugin requires loads there: the
 * tf2director extension needs the engine's libraries, and SDKTools,
 * SDKHooks, DHooks, TF2 Tools and SourceTV Manager need the game. test.sh
 * compiles the plugin with those extensions optional, and this plugin stands
 * in for all of them:
 *
 * - tf2director: a recording fake of every TF2Director_* native. It keeps
 *   what the plugin gives it (settings, cameras, control points, facts,
 *   samples, the timeline log's arguments, the replay's paths) and answers
 *   with the shot a test queued: one decision, then Keep. Its broadcasts are
 *   made from the shot in a fixed way, so the tests see whether the plugin
 *   carries them to SourceTV Manager and the demo unchanged. The cut policy,
 *   the rig programs, the timeline log's file and the replay itself are the
 *   extension's and are tested in sm-tf2-director.
 * - SourceTV Manager: active or not, a delay, a broadcast tick tv_delay
 *   behind the server tick, the recording, and the forced shots recorded
 *   with the broadcast tick they were sent at.
 * - demoadddata: DemoAddEvent records each event with its demo tick. The
 *   plugin builds the events with CreateEvent, which is mocked together with
 *   Event.SetInt, Event.SetFloat and Event.Cancel.
 * - The game: a small entity world (observer points, control points, the
 *   objective resource, players' props, the rigs' entities) behind mocks of
 *   the entity property natives and the SDKTools natives the plugin calls.
 *   Gamedata signatures cannot be found, so the rigs run without
 *   SetAbsOrigin and without the round restart detour.
 * - Game events: HookEvent is mocked and records the names; the tests call
 *   the plugin's public event handlers with a fake event whose values come
 *   from mocks of Event.GetInt, Event.GetBool and Event.GetString.
 * - The recording forwards (SourceTV Manager's and demoadddata's) are called
 *   on the plugin directly.
 *
 * - stvcameras: StvCameras_SetOrigin counts the poses written, or throws
 *   as a broken stvcameras does; a mock of GetFeatureStatus makes it count
 *   as loaded only for the tests of the planned rigs, so that they spawn
 *   their entities and set tv_snapshotrate, which the test plugin creates.
 *   The fake tf2director puts a planned shot on air when a test asks.
 *
 * Left out: the planned rigs' poses in the demo (demoadddata's), the real
 * tf2director's decisions and files, demoadddata's rewrite of the demo,
 * whether stvcameras really rewrites SourceTV's frames, and the engine's own
 * behavior (entity transmission, SetAbsOrigin, round restarts); the
 * end-to-end test of the test server covers them.
 *
 * This file sets the tests up. The fakes are in test_etf2l_director/fake-*.inc,
 * the shared helpers in its helpers.inc and the tests in its other files, one
 * per topic.
 */

#include <sourcemod>
#include <smrunner>
#undef REQUIRE_EXTENSIONS
#include <sdktools>
#include <sourcetvmanager>
#include <tf2director>
#include <demo-add-data>

#pragma semicolon 1
#pragma newdecls required

#define PLUGIN_FILE "etf2l-director.smx"
#define PREFIX "[ETF2L|Director] "
#define TEAM_RED 2
#define TEAM_BLUE 3
#define CLASS_SOLDIER 3
#define CLASS_MEDIC 5
#define ROUND_STATE_RUNNING 4
#define DEAD_RINGER_FLAG 32
#define PREROLL_TICKS 17 // RoundToCeil(0.25 / 0.015)
#define FAKE_EVENT 0x7E57
#define FIRST_FAKE_ENTITY 100
#define MAX_FAKE_ENTITIES 512
#define REF_FLAG 0x40000000
#define RIG_MODEL "models/items/ammopack_small.mdl"
#define FLOAT_TOLERANCE 0.001

#include "test_etf2l_director/fake-game.inc"
#include "test_etf2l_director/fake-director.inc"
#include "test_etf2l_director/fake-sourcetv.inc"

// =================================================================== setup

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	CreateDirectorNatives();
	CreateSourceTVNatives();
	CreateNative("DemoAddEvent", Native_DemoAddEvent);
	CreateStvCamerasNatives();
	CreateGameNatives();
	return APLRes_Success;
}

public void OnTestBoot(const char[] test) {
	g_Cameras = new ArrayList(sizeof(MapCamera));
	g_ControlPoints = new ArrayList(3);
	g_Facts = new ArrayList(sizeof(RecordedFact));
	g_Samples = new ArrayList(sizeof(RecordedSample));
	g_DecidedTicks = new ArrayList();
	g_SentShots = new ArrayList(sizeof(SentShot));
	g_DemoEvents = new ArrayList(ByteCountToCells(256));
	g_EventValues = new StringMap();
	g_HookedEvents = new ArrayList(ByteCountToCells(64));
	for (int entity = 0; entity < MAX_FAKE_ENTITIES; entity++) {
		g_Props[entity] = new StringMap();
	}
	MockEntityNatives();
	MockEventNatives();
	MockStvCamerasFeature();
}

#include "test_etf2l_director/helpers.inc"
#include "test_etf2l_director/map.inc"
#include "test_etf2l_director/samples.inc"
#include "test_etf2l_director/events.inc"
#include "test_etf2l_director/director.inc"
#include "test_etf2l_director/rigs.inc"
#include "test_etf2l_director/recording.inc"
#include "test_etf2l_director/commands.inc"
