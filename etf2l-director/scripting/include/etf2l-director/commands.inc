/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm_etf2l_director and the subcommand "director" of sm_etf2l, read with the
 * getopt extension: the same commands under two names. status (also without
 * a command) needs the generic flag or the override sm_etf2l_director_admin,
 * rigdebug and replay the root flag or sm_etf2l_director_root.
 *
 * Part of the main file, which includes it after its cvars: the status shows
 * their values and the pre-roll of director.inc's Director_PrerollTicks.
 */

#if defined _etf2l_director_commands_included
#endinput
#endif
#define _etf2l_director_commands_included

#include <sourcetvmanager>
#include <getopt>
#include <tf2director>
#include <etf2l-director/objective>
#include <etf2l-director/rigs>
#include <etf2l-director/cinema>
#include <etf2l-director/planned>
#include <etf2l-director/broadcasts>

#define COMMAND_NAME "sm_etf2l_director"
#define SUBCOMMAND_NAME "director"
#define COMMAND_DESCRIPTION "The SourceTV director: its state, rig spot checks and timeline replays"
#define ADMIN_OVERRIDE "sm_etf2l_director_admin"
#define ROOT_OVERRIDE "sm_etf2l_director_root"

#define REPLAY_SUFFIX ".replay.jsonl"

static GetoptSpec s_Spec;
static GetoptSpec s_SubSpec;

/**
 * Declares and registers sm_etf2l_director.
 */
void Commands_Init() {
	s_Spec = DeclareCommands(new GetoptSpec(COMMAND_NAME));
	s_SubSpec = DeclareCommands(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegConsoleCmd(COMMAND_NAME, Command_Director,
	              "sm_etf2l_director [status|rigdebug <x> <y> <z> <distance>|replay <timeline.jsonl>] " ...
	              "- the SourceTV director");
}

static GetoptSpec DeclareCommands(GetoptSpec spec) {
	spec.Description(COMMAND_DESCRIPTION);
	spec.Command("status").Description(
		"The director's view of SourceTV, the current shot, the control points and the map cameras; the default");

	GetoptLevel rigDebug = spec.Command("rigdebug");
	rigDebug.Description("How many wide rig spots around a point see it (root)");
	rigDebug.Arg("x", "float").Required().Help("The point's x");
	rigDebug.Arg("y", "float").Required().Help("The point's y");
	rigDebug.Arg("z", "float").Required().Help("The point's z");
	rigDebug.Arg("distance", "float").Required().MinFloat(0.0).Help("The rig's distance from the point");
	rigDebug.Example("A point with negative coordinates, after \"--\"", "-- -1200 -340.5 128 400");

	GetoptLevel replay = spec.Command("replay");
	replay.Description(
		"Runs the cut policy over a recorded timeline log on this map; the decisions go to <log>.replay.jsonl (root)");
	replay.Arg("timeline").Required().Help("The timeline log, relative to tf/");
	replay.Example("A recorded match", "demos/match.timeline.jsonl");

	spec.CommandRequired(false);
	spec.Validate();
	return spec;
}

// The etf2l plugin forgets its subcommands when it is reloaded, and this
// plugin runs without it.
public void OnAllPluginsLoaded() {
	if (LibraryExists("etf2l")) {
		ETF2L_RegisterCommand(SUBCOMMAND_NAME, Subcommand_Director, COMMAND_DESCRIPTION, ADMFLAG_GENERIC);
	}
}

public void OnLibraryAdded(const char[] name) {
	if (StrEqual(name, "etf2l")) {
		ETF2L_RegisterCommand(SUBCOMMAND_NAME, Subcommand_Director, COMMAND_DESCRIPTION, ADMFLAG_GENERIC);
	}
}

static Action Command_Director(int client, int args) {
	RunCommand(client, Getopt_ParseCommand(s_Spec, client));
	return Plugin_Handled;
}

static void Subcommand_Director(int client, int args) {
	RunCommand(client, ETF2L_ParseCommand(s_SubSpec, client));
}

// Runs what a parsed command line asks for; null when getopt has answered
// already.
static void RunCommand(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	char command[16];
	opt.GetCommand(command, sizeof(command));
	GetoptResult level = opt.Subcommand;
	delete opt;

	if (command[0] == '\0' || StrEqual(command, "status")) {
		ReplyStatus(client);
	} else if (StrEqual(command, "rigdebug")) {
		ReplyRigDebug(client, level);
	} else if (StrEqual(command, "replay")) {
		ReplayFromCommand(client, level);
	}
	delete level;
}

static bool IsDirectorAdmin(int client) {
	return CheckCommandAccess(client, ADMIN_OVERRIDE, ADMFLAG_GENERIC, true);
}

static bool IsDirectorRoot(int client) {
	return CheckCommandAccess(client, ROOT_OVERRIDE, ADMFLAG_ROOT, true);
}

static void ReplyRigDebug(int client, GetoptResult level) {
	if (!IsDirectorRoot(client)) {
		ETF2L_Reply(client, "{error}%t", "No access root");
		return;
	}
	float look[3];
	look[0] = level.GetFloat("x");
	look[1] = level.GetFloat("y");
	look[2] = level.GetFloat("z");
	int firstClear;
	int clearCount = TF2Director_RigClearChoices(look, level.GetFloat("distance"), firstClear);
	ETF2L_Reply(client, "%t", "Rig spots", clearCount, firstClear, TR_PointOutsideWorld(look));
}

static void ReplayFromCommand(int client, GetoptResult level) {
	if (!IsDirectorRoot(client)) {
		ETF2L_Reply(client, "{error}%t", "No access root");
		return;
	}
	char path[PLATFORM_MAX_PATH];
	level.GetString("timeline", path, sizeof(path));
	ReplayTimeline(client, path);
}

// Replays the timeline log at path through the extension's own director,
// for the client who asked, and writes its decisions to <path>.replay.jsonl.
// It runs at once, so not while SourceTV records.
static void ReplayTimeline(int client, const char[] path) {
	if (SourceTV_IsActive() && SourceTV_IsRecording()) {
		ETF2L_Reply(client, "{error}%t", "Replay while recording");
		return;
	}

	char output[PLATFORM_MAX_PATH];
	FormatEx(output, sizeof(output), "%s%s", path, REPLAY_SUFFIX);
	// The replay's director takes the live director's settings: for it, the
	// planned rigs follow sm_etf2l_director_planned_rigs, not the live rig
	// mode. The replay runs at once, so the live director gets its own back
	// before its next step.
	Settings_SetDirector(g_CvarPlannedRigs.BoolValue);
	DirectorReplay run;
	DirectorReplayResult result = TF2Director_Replay(path, output, GetGameTickCount(), run);
	Settings_Apply();
	// The paths are the admin's argument and the maps come from the log
	// and the server: their codes and emotes stay text.
	char escapedPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(path, escapedPath, sizeof(escapedPath));
	char escapedOutput[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(output, escapedOutput, sizeof(escapedOutput));
	if (result == DirectorReplay_CannotRead) {
		ETF2L_Reply(client, "{error}%t", "Replay cannot read", escapedPath);
		return;
	}
	if (result == DirectorReplay_TooLong) {
		ETF2L_Reply(client, "{error}%t", "Replay too long", escapedPath);
		return;
	}
	if (result == DirectorReplay_CannotWrite) {
		ETF2L_Reply(client, "{error}%t", "Replay cannot write", escapedOutput);
		return;
	}

	char map[64];
	GetCurrentMap(map, sizeof(map));
	if (!StrEqual(run.map, map)) {
		char loggedMap[sizeof(run.map) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(run.map, loggedMap, sizeof(loggedMap));
		char currentMap[sizeof(map) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(map, currentMap, sizeof(currentMap));
		ETF2L_PrintToConsole(client, "{error}%t", "Replay other map", loggedMap, currentMap);
	}
	if (client != 0 && GetCmdReplySource() == SM_REPLY_TO_CHAT) {
		ETF2L_Reply(client, "{muted}%t", "Replay in console");
	}
	ETF2L_PrintToConsole(client, "%t", "Replay finished", run.firstTick, run.lastTick, run.facts, run.samples,
	                     run.objectives, run.cuts, escapedOutput);
}

// ------------------------------------------------------------------- status

static void ReplyStatus(int client) {
	if (!IsDirectorAdmin(client)) {
		ETF2L_Reply(client, "{error}%t", "No access status");
		return;
	}
	if (!SourceTV_IsActive()) {
		ETF2L_Reply(client, "%t", "SourceTV inactive");
		return;
	}

	char demo[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES] = "-";
	if (SourceTV_IsRecording()) {
		SourceTV_GetDemoFileName(demo, PLATFORM_MAX_PATH);
		ETF2L_Escape(demo, demo, sizeof(demo));
	}
	int broadcastTick = SourceTV_GetBroadcastTick();
	ETF2L_Reply(client, "%t", "Status director", g_CvarEnabled.BoolValue, SourceTV_GetDelay(),
	            g_CvarLeadTime.FloatValue, g_CvarMinShot.FloatValue, g_CvarMaxShot.FloatValue, GetGameTickCount(),
	            broadcastTick, demo, TF2Director_IsLogOpen());
	ETF2L_Reply(client, "%t", "Status demo", Cinema_IsRecording(), Broadcasts_QueuedCount(),
	            Broadcasts_TailEndTick());
	ReplyRigs(client);

	ReplyShotOnAir(client);
	ETF2L_Reply(client, "%t", "Status timeline", TF2Director_FactCount(),
	            TF2Director_FirstFactAtOrAfter(broadcastTick), Objective_PointCount(), Objective_ContestedPoint(),
	            Objective_FrontlinePoint(), Objective_IsRoundActive(), TF2Director_CameraCount());

	ObjectiveSample objective;
	if (TF2Director_GetObjectiveAt(broadcastTick, objective)) {
		ETF2L_Reply(client, "%t", "Status objective", objective.tick, objective.contestedPoint,
		            objective.frontlinePoint, objective.roundActive);
	}
	ReplyPoints(client);
	ReplyCameras(client);
}

static void ReplyShotOnAir(int client) {
	Shot shot;
	ShotOnAir onAir;
	if (!TF2Director_GetCurrentShot(shot, onAir)) {
		ETF2L_Reply(client, "%t", "Status no shot");
		return;
	}
	char kind[16];
	ShotKindName(shot.kind, kind, sizeof(kind));
	ETF2L_Reply(client, "%t", "Status shot", kind, shot.target, onAir.camera, shot.reason, onAir.score,
	            onAir.eventTick, onAir.startTick, onAir.endTick);
}

static void ReplyRigs(int client) {
	char mode[32];
	Planned_ModeName(Planned_Mode(), mode, sizeof(mode));
	ConVar snapshotRate = FindConVar("tv_snapshotrate");
	ETF2L_Reply(client, "%t", "Status rigs", mode, float(Director_PrerollTicks()) * GetTickInterval(),
	            g_CvarRigMaxFlight.FloatValue, snapshotRate != null ? snapshotRate.IntValue : 0);

	ReplyPlannedEntities(client);
	int rig;
	int pair;
	int sceneStartTick;
	if (TF2Director_GetPlannedShot(rig, pair, sceneStartTick)) {
		int live;
		int demo;
		Planned_LastPoses(live, demo);
		ETF2L_Reply(client, "%t", "Status planned", rig, pair, sceneStartTick, live, demo);
	}

	float median;
	float p99;
	float max;
	int steps = TF2Director_GetStepTimes(median, p99, max);
	ETF2L_Reply(client, "%t", "Status steps", steps, median, p99, max);
}

// Every planned rig pair's entities as rig.pair=camera/look, when they exist.
static void ReplyPlannedEntities(int client) {
	char list[512];
	for (int rig = PLANNED_RIG_FIRST; rig < PLANNED_RIG_FIRST + PLANNED_RIG_TYPES; rig++) {
		for (int pair = 0; pair < PLANNED_RIG_PAIRS; pair++) {
			int camera;
			int look;
			if (!Rigs_PlannedEntities(rig, pair, camera, look)) {
				continue;
			}
			Format(list, sizeof(list), "%s%s%d.%d=%d/%d", list, list[0] != '\0' ? " " : "", rig, pair, camera, look);
		}
	}
	if (list[0] != '\0') {
		ETF2L_Reply(client, "%t", "Status planned entities", list);
	}
}

static void ReplyPoints(int client) {
	int directorPoints = TF2Director_ControlPointCount();
	for (int index = 0; index < Objective_PointCount(); index++) {
		ControlPointState point;
		Objective_GetPoint(index, point);
		int camera = index < directorPoints ? TF2Director_FindCameraForPoint(index) : NO_CAMERA;
		ETF2L_Reply(client, "%t", "Status point", index, point.position[0], point.position[1], point.position[2],
		            point.owner, point.locked, camera);
	}
}

static void ReplyCameras(int client) {
	for (int index = 0; index < TF2Director_CameraCount(); index++) {
		MapCamera camera;
		TF2Director_GetCamera(index, camera);
		ETF2L_Reply(client, "%t", "Status camera", index, camera.origin[0], camera.origin[1], camera.origin[2],
		            camera.angles[0], camera.angles[1], camera.fov, camera.point, camera.welcome);
	}
}
