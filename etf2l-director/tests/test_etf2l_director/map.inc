/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of loading and of a new map: the hooked events, the gamedata
 * errors, the director's reset, the cvars, the map cameras and the control
 * points.
 */

// ----------------------------------------------------------------- loading

public void Test_VersionCvarExists() {
	Assert.True(FindConVar("sm_etf2l_director_version") != null, "the version cvar");
}

public void Test_EveryDirectorEventIsHooked() {
	char expected[][] = {"player_death", "player_hurt", "player_chargedeployed", "medic_death",
	                     "teamplay_point_startcapture", "teamplay_capture_blocked", "teamplay_point_captured",
	                     "teamplay_round_start", "teamplay_round_active", "teamplay_round_win", "rocket_jump",
	                     "sticky_jump"};
	Assert.Equal(g_HookedEvents.Length, sizeof(expected), "twelve hooks");
	for (int index = 0; index < sizeof(expected); index++) {
		Assert.True(g_HookedEvents.FindString(expected[index]) != -1, "%s is hooked", expected[index]);
	}
}

public void Test_MissingGamedataFunctionsAreLoggedAsErrors() {
	Assert.True(SharedLogContains("[ERROR] [ETF2L|Director] CBaseEntity::SetAbsOrigin not found"),
	            "the missing SetAbsOrigin");
	Assert.True(
		SharedLogContains(
			"[ERROR] [ETF2L|Director] Cannot find etf2l-director::CTFGameRules::RoundCleanupShouldIgnore"),
		"the missing detour");
}

// ------------------------------------------------------------ map, settings

public void Test_MapStartMakesADirectorForTheMap() {
	Assert.Equal(g_ResetCount, 1, "one director");
	Assert.StrEqual(g_ResetMap, "cp_badlands", "for the map");
	Assert.FloatEqual(g_ResetTickInterval, GetTickInterval(), FLOAT_TOLERANCE, "with the tick interval");
}

public void Test_MapChangeMakesANewDirector() {
	Runner.ChangeMap("cp_process_f12");
	Assert.Equal(g_ResetCount, 2, "a second director");
	Assert.StrEqual(g_ResetMap, "cp_process_f12", "for the new map");
}

public void Test_MapEndClosesTheTimelineLog() {
	int closed = g_CloseLogCount;
	Runner.ChangeMap("cp_process_f12");
	Assert.Equal(g_CloseLogCount, closed + 1, "closed at the map's end");
}

public void Test_MapStartGivesTheDirectorTheCvars() {
	Assert.FloatEqual(g_Settings[0], 2.0, FLOAT_TOLERANCE, "lead time");
	Assert.FloatEqual(g_Settings[1], 4.0, FLOAT_TOLERANCE, "shortest shot");
	Assert.FloatEqual(g_Settings[2], 10.0, FLOAT_TOLERANCE, "longest shot");
	Assert.FloatEqual(g_Settings[3], 1.0, FLOAT_TOLERANCE, "map cameras");
	Assert.FloatEqual(g_Settings[4], 700.0, FLOAT_TOLERANCE, "capture radius");
	Assert.FloatEqual(g_Settings[5], 4.0, FLOAT_TOLERANCE, "capture push");
	Assert.FloatEqual(g_Settings[6], 0.0, FLOAT_TOLERANCE, "no planned rigs without stvcameras");
	Assert.FloatEqual(g_Settings[7], 4.0, FLOAT_TOLERANCE, "longest flight");
}

public void Test_ChangedCvarGoesToTheDirector() {
	int count = g_SetSettingsCount;
	Runner.Command("sm_etf2l_director_min_shot 5.5");
	Assert.Equal(g_SetSettingsCount, count + 1, "the settings again");
	Assert.FloatEqual(g_Settings[1], 5.5, FLOAT_TOLERANCE, "the new shortest shot");
}

public void Test_ShortestShotBeyondTheLongestIsCutToIt() {
	Runner.Command("sm_etf2l_director_min_shot 20");
	int count = g_SetSettingsCount;
	Runner.Command("sm_etf2l_director_max_shot 15");
	Assert.Equal(g_SetSettingsCount, count + 1, "the settings again");
	Assert.FloatEqual(g_Settings[1], 15.0, FLOAT_TOLERANCE, "the shortest shot is the longest");
	Assert.FloatEqual(g_Settings[2], 15.0, FLOAT_TOLERANCE, "the longest shot");
	Assert.True(SharedLogContains("[ERROR] [ETF2L|Director] sm_etf2l_director_min_shot 20.0 is longer than "
	                              ... "sm_etf2l_director_max_shot 15.0"),
	            "the error");
}

public void Test_MapCamerasGoToTheDirector() {
	AddControlPointEntity("cp_mid", 2);
	float origin[3] = {100.0, 200.0, 300.0};
	float angles[3] = {10.0, 90.0, 0.0};
	int entity = AddObserverPoint(origin, angles, 70.0, true, false, "cp_mid");
	Runner.ChangeMap("cp_badlands");

	Assert.Equal(g_Cameras.Length, 1, "one camera");
	MapCamera camera;
	g_Cameras.GetArray(0, camera);
	Assert.Equal(camera.entity, entity, "its entity");
	Assert.FloatEqual(camera.origin[1], 200.0, FLOAT_TOLERANCE, "its origin");
	Assert.FloatEqual(camera.angles[1], 90.0, FLOAT_TOLERANCE, "its angles");
	Assert.FloatEqual(camera.fov, 70.0, FLOAT_TOLERANCE, "its field of view");
	Assert.True(camera.welcome, "the welcome camera");
	Assert.Equal(camera.point, 2, "the control point it names");
}

public void Test_DisabledMapCamerasAreLeftOut() {
	float origin[3];
	float angles[3];
	AddObserverPoint(origin, angles, 90.0, false, true, "");
	AddObserverPoint(origin, angles, 90.0, false, false, "");
	Runner.ChangeMap("cp_badlands");
	Assert.Equal(g_Cameras.Length, 1, "only the enabled camera");
}

public void Test_MapCameraOfAnUnknownPointHasNoPoint() {
	AddControlPointEntity("cp_mid", 2);
	float origin[3];
	float angles[3];
	AddObserverPoint(origin, angles, 90.0, false, false, "cp_last");
	Runner.ChangeMap("cp_badlands");
	MapCamera camera;
	g_Cameras.GetArray(0, camera);
	Assert.Equal(camera.point, NO_POINT, "no point");
}

public void Test_ControlPointsGoToTheDirectorAtMapStart() {
	int owners[3] = {TEAM_RED, 0, TEAM_BLUE};
	AddObjectiveResource(owners, 3);
	Runner.ChangeMap("cp_badlands");
	Assert.Equal(g_ControlPoints.Length, 3, "three points");
	float position[3];
	g_ControlPoints.GetArray(2, position);
	Assert.FloatEqual(position[0], 2000.0, FLOAT_TOLERANCE, "the last point's position");
}

public void Test_ControlPointsGoToTheDirectorWhenTheResourceHasThem() {
	int owners[2] = {TEAM_RED, TEAM_BLUE};
	AddObjectiveResource(owners, 2);
	Assert.Equal(g_ControlPoints.Length, 0, "none before the next sample");
	Runner.Seconds(0.6);
	Assert.Equal(g_ControlPoints.Length, 2, "two points");
}

public void Test_MapStartIsLoggedAtDebugLevel() {
	EnableDebugLog();
	int owners[2] = {TEAM_RED, TEAM_BLUE};
	AddObjectiveResource(owners, 2);
	float origin[3];
	float angles[3];
	AddObserverPoint(origin, angles, 90.0, false, false, "");
	Runner.ChangeMap("cp_badlands");
	Assert.True(SharedLogContains("[DEBUG] [ETF2L|Director] The map has 2 control points and 1 map cameras"),
	            "the map's line");
}
