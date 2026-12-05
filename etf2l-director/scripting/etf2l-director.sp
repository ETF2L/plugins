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
 * This file runs the director's steps and owns its cvars; the modules:
 *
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

#define DIRECTOR_INTERVAL_SECONDS 0.25
#define SNAPSHOT_INTERVAL_SECONDS 0.5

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

#include <etf2l-director/commands>

public void OnPluginStart() {
	CreateConVar("sm_etf2l_director_version", PLUGIN_VERSION, "ETF2L Director version",
	             FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	LoadTranslations("etf2l-director.phrases");
	ETF2L_SetTag("Director");

	CreateConVars();

	Broadcasts_Init();

	Rigs_Init();
	Events_Hook();

	Commands_Init();

	CreateTimer(DIRECTOR_INTERVAL_SECONDS, Timer_Direct, _, TIMER_REPEAT);
	CreateTimer(SNAPSHOT_INTERVAL_SECONDS, Timer_Snapshot, _, TIMER_REPEAT);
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
	ApplySettings();

	Objective_Forget();
	Rigs_ForgetEntities();
	Rigs_Precache();

	int cameraCount = Cameras_Load();
	Objective_SyncPoints();
	ETF2L_LogDebug("The map has %d control points and %d map cameras", TF2Director_ControlPointCount(), cameraCount);
}

public void OnMapEnd() {
	CloseTimelineLog();
}

public void OnPluginEnd() {
	Planned_RestoreSnapshotRate();
	Rigs_RemoveEntities();
}

// The director's cvars, given to the director whenever one changes.
static void CreateConVars() {
	g_CvarEnabled = CreateConVar("sm_etf2l_director_enabled", "1", "Direct SourceTV spectators", _, true, 0.0, true,
	                             1.0);
	g_CvarLeadTime = CreateConVar("sm_etf2l_director_lead_time", "2.0",
	                              "Seconds a shot is cut before the event it frames reaches spectators", _, true, 0.0,
	                              true, 10.0);
	g_CvarMinShot = CreateConVar("sm_etf2l_director_min_shot", "4.0",
	                             "Shortest shot in seconds unless an event forces a cut", _, true, 0.5, true, 30.0);
	g_CvarMaxShot = CreateConVar("sm_etf2l_director_max_shot", "10.0",
	                             "Longest shot in seconds before the director reconsiders", _, true, 1.0, true, 60.0);
	g_CvarHoldMargin = CreateConVar("sm_etf2l_director_hold_margin", "1.0",
	                                "Seconds beyond a shot's end the engine director is held off; " ...
	                                "must exceed the director interval",
	                                _, true, 0.5, true, 5.0);
	g_CvarMapCameras = CreateConVar("sm_etf2l_director_map_cameras", "1",
	                                "Use the map's observer point cameras for fixed shots; " ...
	                                "0 computes every fixed camera",
	                                _, true, 0.0, true, 1.0);
	g_CvarCaptureRadius = CreateConVar("sm_etf2l_director_capture_radius", "700",
	                                   "Units from a control point within which defenders and attackers " ...
	                                   "count for a capture shot",
	                                   _, true, 0.0, true, 10000.0);
	g_CvarCapturePush = CreateConVar("sm_etf2l_director_capture_push", "4",
	                                 "Attackers near the point that make an uncontested capture a forced shot; " ...
	                                 "0 forces every capture",
	                                 _, true, 0.0, true, 12.0);
	g_CvarPlannedRigs = CreateConVar("sm_etf2l_director_planned_rigs", "1",
	                                 "Put rig shots on camera paths planned from the known future " ...
	                                 "(needs stvcameras); 0 keeps the causal rigs",
	                                 _, true, 0.0, true, 1.0);
	g_CvarRigMaxFlight = CreateConVar("sm_etf2l_director_rig_max_flight", "4.0",
	                                  "Seconds a planned camera may fly within its shot before it jumps instead", _,
	                                  true, 0.5,
	                                  true, 30.0);
	g_CvarPreroll = CreateConVar("sm_etf2l_director_preroll", "0.25",
	                             "Seconds the director decides ahead of the broadcast, " ...
	                             "so the planned rigs are in place before a cut",
	                             _, true, 0.1, true, 1.0);
	AutoExecConfig(true, "etf2l-director");
	g_CvarEnabled.AddChangeHook(OnEnabledChanged);
	g_CvarLeadTime.AddChangeHook(OnSettingChanged);
	g_CvarMinShot.AddChangeHook(OnSettingChanged);
	g_CvarMaxShot.AddChangeHook(OnSettingChanged);
	g_CvarMapCameras.AddChangeHook(OnSettingChanged);
	g_CvarCaptureRadius.AddChangeHook(OnSettingChanged);
	g_CvarCapturePush.AddChangeHook(OnSettingChanged);
	g_CvarRigMaxFlight.AddChangeHook(OnSettingChanged);
}

public void OnSettingChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	ApplySettings();
}

// A disabled director lets go of SourceTV: the engine director takes over
// once the last hold runs out, and an enabled one starts afresh.
public void OnEnabledChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (convar.BoolValue) {
		return;
	}
	Broadcasts_Reset();
	TF2Director_ForgetCurrentShot();
	Planned_Stop();
	g_LastDirectedTick = 0;
	g_LastRigTick = 0;
}

// The cvars into the live director, with the planned rigs while the live rig
// mode runs them.
void ApplySettings() {
	SetDirectorSettings(Planned_IsOn());
}

// A shortest shot longer than the longest, which the cvars' ranges allow, is
// an error of the extension: it takes the longest shot for both instead.
void SetDirectorSettings(bool plannedRigs) {
	float minShot = g_CvarMinShot.FloatValue;
	float maxShot = g_CvarMaxShot.FloatValue;
	if (minShot > maxShot) {
		ETF2L_LogError("sm_etf2l_director_min_shot %.1f is longer than sm_etf2l_director_max_shot %.1f: "
		               ... "the director takes %.1f for both",
		               minShot, maxShot, maxShot);
		minShot = maxShot;
	}
	TF2Director_SetSettings(g_CvarLeadTime.FloatValue, minShot, maxShot,
	                        g_CvarMapCameras.BoolValue, g_CvarCaptureRadius.FloatValue, g_CvarCapturePush.IntValue,
	                        plannedRigs, g_CvarRigMaxFlight.FloatValue);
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
		CloseTimelineLog();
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
	CloseTimelineLog();
}

// Closes the timeline log; one that was open and is not written whole (a
// full disk) is an error. The extension reports a log that failed until the
// next one opens, so a close without an open log reports nothing.
static void CloseTimelineLog() {
	bool wasOpen = TF2Director_IsLogOpen();
	if (TF2Director_CloseLog() || !wasOpen) {
		return;
	}
	char demo[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(g_TimelineDemo, demo, sizeof(demo));
	ETF2L_LogError("The timeline log of %s was not written whole", demo);
}

// The ticks between two director steps.
int DirectorTicks() {
	return RoundToCeil(DIRECTOR_INTERVAL_SECONDS / GetTickInterval());
}

void DecideTail(int fromTick, int toTick) {
	int stepTicks = DirectorTicks();
	int prerollTicks = PrerollTicks();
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

// The ticks the director decides ahead of the broadcast.
int PrerollTicks() {
	return RoundToCeil(g_CvarPreroll.FloatValue / GetTickInterval());
}

// ----------------------------------------------------------------- snapshots

// The objective and the players into the director, and into the timeline
// log while one is open; what the director no longer looks back on out of it.
public Action Timer_Snapshot(Handle timer) {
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

public Action Timer_Direct(Handle timer) {
	if (!g_CvarEnabled.BoolValue || !SourceTV_IsActive()) {
		return Plugin_Continue;
	}

	int broadcastTick = SourceTV_GetBroadcastTick();
	if (broadcastTick <= 0) {
		return Plugin_Continue;
	}

	if (Planned_UpdateMode(g_CvarPlannedRigs.BoolValue, broadcastTick)) {
		ApplySettings();
		TF2Director_ForgetCurrentShot();
	}

	// Decided ahead by the pre-roll, the director sees that much less of the
	// future.
	int prerollTicks = PrerollTicks();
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
void DirectAt(int decidedTick, int broadcastTick) {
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

bool IsFixedShotOnAir() {
	Shot shot;
	ShotOnAir onAir;
	return TF2Director_GetCurrentShot(shot, onAir) && shot.kind == ShotKind_Fixed;
}

// The cut to the shot on air into the ETF2L log at debug level.
void LogCut() {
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
