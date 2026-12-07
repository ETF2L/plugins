/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The broadcasts: the way of a decided shot to SourceTV's spectators and its
 * demo.
 *
 * The director decides sm_etf2l_director_preroll seconds ahead of the
 * broadcast tick. A decided shot becomes SourceTV Manager's forced shots (a
 * rig shot on its rig's entities, those of the pair on air for a planned
 * one), which go into the demo at once, at the tick they were decided for,
 * and wait in a queue until the broadcast reaches that tick, when they are
 * sent live (cinema.inc carries both sides).
 *
 * When a recording stops, the director decides the shots of its last
 * tv_delay seconds at once, its tail; their broadcasts wait in the same
 * queue, and the director decides nothing else until the broadcast has passed
 * the tail's end. The shot on air when a recording starts is its opening,
 * which goes into the demo at tick 0.
 */

#if defined _etf2l_director_broadcasts_included
#endinput
#endif
#define _etf2l_director_broadcasts_included

#include <tf2director>
#include <etf2l-director/rigs>
#include <etf2l-director/cinema>
#include <etf2l-director/planned>

enum struct QueuedBroadcast {
	int broadcastTick;
	float holdSeconds;
	Broadcast broadcast;
}

static ArrayList s_Queue = null;
// The broadcast tick the running tail ends at, 0 without one.
static int s_TailEndTick = 0;

/**
 * Creates the queue of the broadcasts.
 */
void Broadcasts_Init() {
	s_Queue = new ArrayList(sizeof(QueuedBroadcast));
}

/**
 * A new map: nothing queued, no tail.
 */
void Broadcasts_Reset() {
	s_Queue.Clear();
	s_TailEndTick = 0;
}

/**
 * Puts the broadcasts of a shot decided for tick into the demo at that tick
 * and queues them until the broadcast reaches it, holding the engine
 * director off for holdSeconds from then on. afterFixedShot tells that a
 * fixed shot is on air, which a following fixed shot must reset first.
 *
 * @return           False if the shot cannot be broadcast: its rig has no
 *                   entities.
 */
bool Broadcasts_Schedule(const Shot shot, bool afterFixedShot, int tick, float holdSeconds) {
	Broadcast broadcasts[MAX_SHOT_BROADCASTS];
	int count = ShotBroadcasts(shot, afterFixedShot, afterFixedShot ? ModeResetTarget() : -1, broadcasts);
	if (count == 0) {
		return false;
	}

	for (int index = 0; index < count; index++) {
		QueuedBroadcast queued;
		queued.broadcastTick = tick;
		queued.holdSeconds = holdSeconds;
		queued.broadcast = broadcasts[index];
		s_Queue.PushArray(queued);
	}
	Cinema_BroadcastToDemo(tick, broadcasts, count);
	return true;
}

/**
 * Sends the queued broadcasts the broadcast has reached, and ends the tail
 * once the broadcast has passed it.
 */
void Broadcasts_SendDue(int broadcastTick) {
	while (s_Queue.Length > 0) {
		QueuedBroadcast queued;
		s_Queue.GetArray(0, queued);
		if (queued.broadcastTick > broadcastTick) {
			break;
		}
		s_Queue.Erase(0);
		if (Cinema_BroadcastLive(queued.broadcast, queued.holdSeconds) == Cinema_None) {
			ETF2L_LogWarning("SourceTV Manager refused a shot for broadcast tick %d", queued.broadcastTick);
		}
	}
	if (broadcastTick > s_TailEndTick) {
		s_TailEndTick = 0;
	}
}

/**
 * demoadddata's OnDemoRecordingStarted: the shot on air is the opening.
 */
void Broadcasts_OnRecordingStarted() {
	Cinema_OnRecordingStarted();
	Shot shot;
	ShotOnAir onAir;
	if (!TF2Director_GetCurrentShot(shot, onAir)) {
		return;
	}

	Broadcast broadcasts[MAX_SHOT_BROADCASTS];
	int count = ShotBroadcasts(shot, false, -1, broadcasts);
	Cinema_SetOpening(broadcasts, count);
}

/**
 * demoadddata's OnDemoRecordingStopped, after the tail was decided: the
 * opening goes in unless a later shot took its place.
 */
void Broadcasts_OnRecordingStopped() {
	Cinema_OnRecordingStopped();
}

/**
 * The recording's tail is queued and runs until the broadcast tick endTick.
 */
void Broadcasts_HoldTail(int endTick) {
	s_TailEndTick = endTick;
}

/**
 * True while a recording's tail is on air, after Broadcasts_SendDue.
 */
bool Broadcasts_IsTailOnAir() {
	return s_TailEndTick > 0;
}

/**
 * The broadcast tick the recording's tail ends at, 0 without one on air.
 */
int Broadcasts_TailEndTick() {
	return s_TailEndTick;
}

/**
 * The number of broadcasts waiting in the queue.
 */
int Broadcasts_QueuedCount() {
	return s_Queue.Length;
}

// The director's commands of the shot, with its rig's entities: those of
// the planned pair on air when the shot is a planned one.
static int ShotBroadcasts(const Shot shot, bool afterFixedShot, int modeResetTarget,
                          Broadcast broadcasts[MAX_SHOT_BROADCASTS]) {
	int rigCamera = -1;
	int rigLook = -1;
	int sceneStartTick;
	if (shot.kind == ShotKind_Rig && !Planned_EntitiesOnAir(rigCamera, rigLook, sceneStartTick)) {
		rigCamera = Rigs_CameraEntity(shot.rig);
		rigLook = Rigs_LookEntity(shot.rig);
	}
	return TF2Director_ShotBroadcasts(shot, afterFixedShot, modeResetTarget, rigCamera, rigLook, broadcasts[0],
	                                  broadcasts[1]);
}

// Any entity a chase shot may target for the fixed shot mode reset: the wide
// rig's camera, else the first player in the game, -1 if there is none.
static int ModeResetTarget() {
	int rigCamera = Rigs_CameraEntity(RIG_WIDE);
	if (rigCamera > 0) {
		return rigCamera;
	}

	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client) && !IsClientSourceTV(client)) {
			return client;
		}
	}

	return -1;
}
