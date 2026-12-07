/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The director's steps: the timeline log of a recording and the shots of its
 * tail, the snapshots of the objective and the players, and a step every
 * DIRECTOR_INTERVAL_SECONDS that decides, broadcasts and plans the shot for
 * the broadcast tick plus the pre-roll.
 */

#if defined _etf2l_director_director_included
#endinput
#endif
#define _etf2l_director_director_included

#define DIRECTOR_INTERVAL_SECONDS 0.25
#define SNAPSHOT_INTERVAL_SECONDS 0.5

/**
 * Starts the timers of the director's steps and of the snapshots.
 */
void Director_Init() {
	CreateTimer(DIRECTOR_INTERVAL_SECONDS, Timer_Direct, _, TIMER_REPEAT);
	CreateTimer(SNAPSHOT_INTERVAL_SECONDS, Timer_Snapshot, _, TIMER_REPEAT);
}

// ---------------------------------------------------------------- recording

public void SourceTV_OnStartRecording(int instance, const char[] filename) {
	char map[64];
	GetCurrentMap(map, sizeof(map));

	strcopy(g_TimelineDemo, sizeof(g_TimelineDemo), filename);
	if (!TF2Director_OpenLog(filename, GetGameTickCount(), SourceTV_GetDelay(), GetTickInterval(), map)) {
		char demo[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(filename, demo, sizeof(demo));
		ETF2L_LogError("Cannot open the timeline log of %s", demo);
	}
}

public void SourceTV_OnStopRecording(int instance, const char[] filename, int recordingtick) {
	// With demo events the log stays open for the shots of the recording's
	// tail, decided in OnDemoRecordingStopped.
	if (!Cinema_IsRecording()) {
		Director_CloseTimelineLog();
	}
}

public void OnDemoRecordingStarted() {
	Broadcasts_OnRecordingStarted();
}

// The last tv_delay seconds of the recording reach spectators only after its
// stop: their shots are decided now, from what was recorded, go into the demo
// and are sent live from the queue.
public void OnDemoRecordingStopped() {
	if (!Cinema_IsRecording()) {
		return;
	}

	if (g_CvarEnabled.BoolValue && SourceTV_IsActive() && g_LastDirectedTick > 0) {
		DecideTail(g_LastDirectedTick + DirectorTicks(), GetGameTickCount());
	}
	Broadcasts_OnRecordingStopped();
	Director_CloseTimelineLog();
}

/**
 * Closes the timeline log; one that was open and is not written whole (a
 * full disk) is an error. The extension reports a log that failed until the
 * next one opens, so a close without an open log reports nothing.
 */
void Director_CloseTimelineLog() {
	bool wasOpen = TF2Director_IsLogOpen();
	if (TF2Director_CloseLog() || !wasOpen) {
		return;
	}
	char demo[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(g_TimelineDemo, demo, sizeof(demo));
	ETF2L_LogError("The timeline log of %s was not written whole", demo);
}

// The ticks between two director steps.
static int DirectorTicks() {
	return RoundToCeil(DIRECTOR_INTERVAL_SECONDS / GetTickInterval());
}

static void DecideTail(int fromTick, int toTick) {
	int stepTicks = DirectorTicks();
	int prerollTicks = Director_PrerollTicks();
	g_DecidingTail = true;
	for (int tick = fromTick; tick <= toTick; tick += stepTicks) {
		DirectAt(tick, tick - prerollTicks);
		g_LastDirectedTick = tick;
	}
	g_DecidingTail = false;
	Broadcasts_HoldTail(toTick);
	ETF2L_LogDebug("Decided the recording's last %.1fs: %d broadcasts until broadcast tick %d",
	               float(toTick - fromTick) * GetTickInterval(), Broadcasts_QueuedCount(), toTick);
}

/**
 * The ticks the director decides ahead of the broadcast.
 */
int Director_PrerollTicks() {
	return RoundToCeil(g_CvarPreroll.FloatValue / GetTickInterval());
}

// ----------------------------------------------------------------- snapshots

// The objective and the players into the director, and into the timeline
// log while one is open; what the director no longer looks back on out of it.
static Action Timer_Snapshot(Handle timer) {
	int tick = GetGameTickCount();
	Objective_SyncPoints();

	ObjectiveSample objective;
	Objective_Read(tick, objective);
	TF2Director_AddObjective(objective);

	Snapshots_Take(tick);
	PruneHistory(tick);
	return Plugin_Continue;
}

// The facts and samples are taken also while the director does not direct
// (disabled, or SourceTV not broadcasting), for the timeline log, and are
// pruned behind the broadcast tick then too: the one SourceTV broadcasts, or
// tv_delay behind the server tick while it does not broadcast. Nothing is
// pruned before the broadcast has begun.
static void PruneHistory(int serverTick) {
	int broadcastTick = SourceTV_IsActive() ? SourceTV_GetBroadcastTick()
		: serverTick - RoundToCeil(SourceTV_GetDelay() / GetTickInterval());
	if (broadcastTick > 0) {
		TF2Director_PruneHistory(broadcastTick);
	}
}

// ------------------------------------------------------------------ director

static Action Timer_Direct(Handle timer) {
	if (!g_CvarEnabled.BoolValue || !SourceTV_IsActive()) {
		return Plugin_Continue;
	}

	int broadcastTick = SourceTV_GetBroadcastTick();
	if (broadcastTick <= 0) {
		return Plugin_Continue;
	}

	if (Planned_UpdateMode(g_CvarPlannedRigs.BoolValue, broadcastTick)) {
		Settings_Apply();
		TF2Director_ForgetCurrentShot();
	}

	// Decided ahead by the pre-roll, the director sees that much less of the
	// future.
	int prerollTicks = Director_PrerollTicks();
	float preroll = float(prerollTicks) * GetTickInterval();
	float delay = SourceTV_GetDelay();
	TF2Director_SetBroadcastDelay(delay > preroll ? delay - preroll : 0.0);

	Broadcasts_SendDue(broadcastTick);
	if (Broadcasts_IsTailOnAir()) {
		return Plugin_Continue;
	}

	int decidedTick = broadcastTick + prerollTicks;
	g_LastDirectedTick = decidedTick;
	DirectAt(decidedTick, broadcastTick);
	return Plugin_Continue;
}

// One director step for decidedTick, spectators being at broadcastTick:
// decide, put the shot on air and queue its broadcasts (or forget it when it
// cannot be broadcast), plan the rest of a planned shot and write its poses.
static void DirectAt(int decidedTick, int broadcastTick) {
	Shot shot;
	DirectorDecision decision = TF2Director_Decide(decidedTick, shot);
	if (decision != DirectorDecision_Keep) {
		StartAndBroadcast(shot, decision, decidedTick);
	}
	TF2Director_FinishStep(decidedTick);
	Planned_WritePoses(broadcastTick, decidedTick);
}

static void StartAndBroadcast(const Shot shot, DirectorDecision decision, int decidedTick) {
	bool afterFixedShot = IsFixedShotOnAir();
	TF2Director_StartShot(GetGameTickCount());
	if (!Broadcasts_Schedule(shot, afterFixedShot, decidedTick, shot.duration + g_CvarHoldMargin.FloatValue)) {
		ETF2L_LogWarning("Cannot broadcast the shot on rig %d (%s): the rig has no entities", shot.rig, shot.reason);
		TF2Director_ForgetCurrentShot();
		return;
	}
	if (decision == DirectorDecision_Cut && !g_DecidingTail) {
		LogCut();
	}
}

static bool IsFixedShotOnAir() {
	Shot shot;
	ShotOnAir onAir;
	return TF2Director_GetCurrentShot(shot, onAir) && shot.kind == ShotKind_Fixed;
}

// The cut to the shot on air into the ETF2L log at debug level.
static void LogCut() {
	Shot shot;
	ShotOnAir onAir;
	TF2Director_GetCurrentShot(shot, onAir);

	if (shot.kind == ShotKind_Rig) {
		ETF2L_LogDebug("Cut: rig %d target=%d for %.1fs (%s, score %.0f)", shot.rig, shot.target, shot.duration,
		               shot.reason, onAir.score);
		return;
	}

	if (shot.kind == ShotKind_Fixed) {
		ETF2L_LogDebug("Cut: fixed camera %d at %.0f %.0f %.0f target=%d for %.1fs (%s, score %.0f)", onAir.camera,
		               shot.position[0], shot.position[1], shot.position[2], shot.target, shot.duration, shot.reason,
		               onAir.score);
		return;
	}

	char kind[16];
	ShotKindName(shot.kind, kind, sizeof(kind));
	char target[MAX_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
	TargetName(shot.target, target, MAX_NAME_LENGTH);
	ETF2L_Escape(target, target, sizeof(target));
	ETF2L_LogDebug("Cut: %s on %s for %.1fs (%s, score %.0f)", kind, target, shot.duration, shot.reason,
	               onAir.score);
}

// The name of a shot's target player. The shot frames the broadcast tick,
// tv_delay in the past: the player may have left since, and is then named by
// the client index the shot has (or, should another player have taken the
// index meanwhile, by that player's name).
static void TargetName(int client, char[] name, int length) {
	if (client > 0 && client <= MaxClients && IsClientInGame(client)) {
		GetClientName(client, name, length);
		return;
	}
	FormatEx(name, length, "#%d", client);
}
