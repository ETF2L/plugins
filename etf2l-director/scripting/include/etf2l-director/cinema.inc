/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The director's cut on both sides at once: what SourceTV's spectators get
 * and what its demo keeps. A shot goes out live as SourceTV Manager's forced
 * shot and into the demo as the same hltv_chase or hltv_fixed event; an
 * entity's pose goes into the frame SourceTV still holds through
 * sm-stv-cameras's stvcameras and into the demo through tf2-demo-add-data's
 * demoadddata. Both extensions are optional: each side is used only while its
 * natives are there, and every call returns the CinemaSide flags of the sides
 * that took it, so a half failure stays visible.
 *
 * Callers give server ticks. The demo's ticks were recorded tv_delay before
 * the director decides, so demoadddata puts its part in with a rewrite of the
 * demo after its stop; the demo tick is the server tick plus the recording's
 * offset. A game client that plays the demo with spec_autodirector 1 follows
 * the cut.
 *
 * The shot on air when the recording starts, and every later one that frames
 * a tick before it, is held back; the last of them is still on air at the
 * recording's first tick and goes in at demo tick 0.
 */

#if defined _etf2l_director_cinema_included
#endinput
#endif
#define _etf2l_director_cinema_included

#include <sourcetvmanager>
#include <tf2director>

#undef REQUIRE_EXTENSIONS
#include <demo-add-data>
#include <stvcameras>
#define REQUIRE_EXTENSIONS

/** The sides of the cut a call reached, as flags. */
enum CinemaSide {
	Cinema_None = 0,
	Cinema_Live = 1, /* SourceTV's spectators */
	Cinema_Demo = 2, /* the demo being recorded */
}

// demoadddata saw the running recording start and takes its events.
static bool s_IsRecording = false;
// The demo tick minus the server tick, constant over a recording.
static int s_DemoTickOffset = 0;
// The last shot before the recording's start, for demo tick 0.
static Broadcast s_Opening[MAX_SHOT_BROADCASTS];
static int s_OpeningCount = 0;
// A refused event is told once per recording.
static bool s_ReportedRefusal = false;

stock bool Cinema_IsRecording() {
	return s_IsRecording;
}

// demoadddata's OnDemoRecordingStarted.
stock void Cinema_OnRecordingStarted() {
	s_IsRecording = GetFeatureStatus(FeatureType_Native, "DemoAddEvent") == FeatureStatus_Available;
	s_DemoTickOffset = SourceTV_GetRecordingTick() - GetGameTickCount();
	s_OpeningCount = 0;
	s_ReportedRefusal = false;
}

// The shot that was on air when the recording started, for demo tick 0
// unless a later shot frames a tick before the start.
stock void Cinema_SetOpening(const Broadcast[] broadcasts, int count) {
	for (int index = 0; index < count; index++) {
		s_Opening[index] = broadcasts[index];
	}
	s_OpeningCount = count;
}

// After the last events of the recording, inside demoadddata's
// OnDemoRecordingStopped.
stock void Cinema_OnRecordingStopped() {
	if (s_OpeningCount > 0) {
		AddBroadcasts(s_Opening, s_OpeningCount, 0);
	}
	s_OpeningCount = 0;
	s_IsRecording = false;
}

// ------------------------------------------------------------------- shots

// Sends the command to the spectators and holds the engine director off for
// holdSeconds, so it never cuts in between two of our shots. Returns false if
// SourceTV Manager refused it, for example because the target entity is gone.
static bool SendBroadcast(const Broadcast broadcast, float holdSeconds) {
	if (broadcast.isFixed) {
		float position[3];
		position = broadcast.position;
		float angles[3];
		angles = broadcast.angles;
		return SourceTV_ForceFixedCameraShot(position, angles, broadcast.target, broadcast.fov, holdSeconds);
	}

	return SourceTV_ForceChaseCameraShot(broadcast.target1, broadcast.target2, broadcast.distance, broadcast.phi,
	                                     broadcast.theta, broadcast.inEye, holdSeconds);
}

/**
 * Puts the broadcasts of a shot decided for the broadcast tick into the demo,
 * at that tick's demo tick. Their live side goes out through
 * Cinema_BroadcastLive once the broadcast reaches the tick.
 */
stock CinemaSide Cinema_BroadcastToDemo(int broadcastTick, const Broadcast[] broadcasts, int count) {
	if (!s_IsRecording || count == 0) {
		return Cinema_None;
	}

	int demoTick = broadcastTick + s_DemoTickOffset;
	if (demoTick < 0) {
		Cinema_SetOpening(broadcasts, count);
		return Cinema_Demo;
	}

	if (s_OpeningCount > 0 && demoTick > 0) {
		AddBroadcasts(s_Opening, s_OpeningCount, 0);
	}
	s_OpeningCount = 0;
	return AddBroadcasts(broadcasts, count, demoTick) ? Cinema_Demo : Cinema_None;
}

/** Sends one broadcast to the spectators. */
stock CinemaSide Cinema_BroadcastLive(const Broadcast broadcast, float holdSeconds) {
	return SendBroadcast(broadcast, holdSeconds) ? Cinema_Live : Cinema_None;
}

// True when the demo took every broadcast.
static bool AddBroadcasts(const Broadcast[] broadcasts, int count, int demoTick) {
	bool allAdded = true;
	for (int index = 0; index < count; index++) {
		Event event = CreateBroadcastEvent(broadcasts[index]);
		DemoEventResult result = DemoAddEvent(event, demoTick);
		event.Cancel();
		if (result == DemoEvent_Added) {
			continue;
		}
		allAdded = false;
		if (!s_ReportedRefusal) {
			s_ReportedRefusal = true;
			ETF2L_LogError("demoadddata refused a director event at demo tick %d (result %d), told once per recording",
			               demoTick, result);
		}
	}
	return allAdded;
}

// The event as SourceTV Manager's SourceTV_ForceChaseCameraShot and
// SourceTV_ForceFixedCameraShot fill it; whole numbers are cut toward zero
// as there.
static Event CreateBroadcastEvent(const Broadcast broadcast) {
	if (broadcast.isFixed) {
		Event fixed = CreateEvent("hltv_fixed", true);
		fixed.SetInt("posx", RoundToZero(broadcast.position[0]));
		fixed.SetInt("posy", RoundToZero(broadcast.position[1]));
		fixed.SetInt("posz", RoundToZero(broadcast.position[2]));
		fixed.SetInt("theta", RoundToZero(broadcast.angles[0]));
		fixed.SetInt("phi", RoundToZero(broadcast.angles[1]));
		fixed.SetInt("target", broadcast.target);
		fixed.SetFloat("fov", broadcast.fov);
		return fixed;
	}

	Event chase = CreateEvent("hltv_chase", true);
	chase.SetInt("target1", broadcast.target1);
	chase.SetInt("target2", broadcast.target2);
	chase.SetInt("distance", broadcast.distance);
	chase.SetInt("phi", broadcast.phi);
	chase.SetInt("theta", broadcast.theta);
	chase.SetInt("ineye", broadcast.inEye ? 1 : 0);
	return chase;
}

// ------------------------------------------------------------------- poses

/**
 * Puts the entity at origin at the server tick, keeping its own angles: into
 * the frame SourceTV holds for it, and into the demo at the tick's demo tick.
 * Only the most recent origin of an entity and tick counts on each side.
 *
 * @error            Invalid entity, or SourceTV's frames do not match
 *                   stvcameras's gamedata.
 */
stock CinemaSide Cinema_SetOrigin(int entity, int serverTick, const float origin[3]) {
	CinemaSide sides = Cinema_None;
	if (IsNativeThere("StvCameras_SetOrigin") && StvCameras_SetOrigin(entity, serverTick, origin)) {
		sides |= Cinema_Live;
	}
	if (TakesDemoPoses("DemoSetEntityOrigin") &&
	    DemoSetEntityOrigin(entity, serverTick + s_DemoTickOffset, origin) == DemoPose_Set) {
		sides |= Cinema_Demo;
	}
	return sides;
}

// demoadddata 1.2.0 and later take poses; older ones only events. A native
// counts as there only when the plugin calls it, so each stock asks for its
// own.
static bool TakesDemoPoses(const char[] nativeName) {
	return s_IsRecording && IsNativeThere(nativeName);
}

static bool IsNativeThere(const char[] name) {
	return GetFeatureStatus(FeatureType_Native, name) == FeatureStatus_Available;
}
