/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the camera rigs' entities and the planned rigs.
 */

// ------------------------------------------------------------------- rigs

public void Test_RigShotWithoutEntitiesIsForgotten() {
	StartSourceTV();
	int forgotten = g_ForgetCount;
	Shot shot;
	MakeRigShot(shot, 7);
	QueueCut(shot);
	Runner.Seconds(0.6);

	Assert.Equal(g_SentShots.Length, 0, "nothing sent");
	Assert.Equal(g_ForgetCount, forgotten + 1, "forgotten");
	Assert.True(
		SharedLogContains(
			"[WARNING] [ETF2L|Director] Cannot broadcast the shot on rig 7 (idle): the rig has no entities"),
		"the warning names the rig");
}

public void Test_RunningRigGetsInvisibleEntities() {
	g_RigPoseRig = RIG_WIDE;
	g_RigOrigin = view_as<float>({0.0, 0.0, 500.0});
	Runner.Frames(2);

	Assert.Equal(g_NextEntity - FIRST_FAKE_ENTITY, 2, "a camera and a look entity");
	Assert.StrEqual(g_ClassName[FIRST_FAKE_ENTITY], "prop_dynamic_override", "a prop");
	Assert.StrEqual(g_Model[FIRST_FAKE_ENTITY], RIG_MODEL, "with the rig model");
	Assert.Equal(GetProp(FIRST_FAKE_ENTITY, "m_nRenderMode"), view_as<int>(RENDER_TRANSCOLOR), "transparent");
}

public void Test_RigEntitiesFollowThePoseBelowTheViewHeight() {
	g_RigPoseRig = RIG_WIDE;
	g_RigOrigin = view_as<float>({0.0, 0.0, 500.0});
	g_RigLook = view_as<float>({50.0, 0.0, 100.0});
	Runner.Frames(2);
	g_RigOrigin = view_as<float>({10.0, 0.0, 500.0});
	Runner.Frames(1);

	Assert.FloatEqual(g_LastTeleport[FIRST_FAKE_ENTITY][0], 10.0, FLOAT_TOLERANCE, "the camera follows");
	Assert.FloatEqual(g_LastTeleport[FIRST_FAKE_ENTITY][2], 500.0 - RIG_VIEW_HEIGHT, FLOAT_TOLERANCE,
	                  "below the view height");
	Assert.FloatEqual(g_LastTeleport[FIRST_FAKE_ENTITY + 1][0], 50.0, FLOAT_TOLERANCE, "the look entity follows");
}

public void Test_RigEntitiesTakeThePlayersClock() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	int mirai = ConnectPlayer("mirai", TEAM_BLUE);
	SetProp(kaiser, "m_flSimulationTime", 10.0);
	SetProp(mirai, "m_flSimulationTime", 12.5);
	g_RigPoseRig = RIG_WIDE;
	Runner.Frames(2);
	Assert.FloatEqual(GetProp(FIRST_FAKE_ENTITY, "m_flSimulationTime"), 12.5, FLOAT_TOLERANCE,
	                  "the wide rig the newest player's");

	g_RigPoseRig = kaiser;
	Runner.Frames(2);
	Assert.FloatEqual(GetProp(FIRST_FAKE_ENTITY + 2, "m_flSimulationTime"), 10.0, FLOAT_TOLERANCE,
	                  "a follow rig its player's");
}

public void Test_RigShotGoesOnTheRigsEntities() {
	g_RigPoseRig = RIG_WIDE;
	g_RigOrigin = view_as<float>({0.0, 0.0, 500.0});
	StartSourceTV();
	Shot shot;
	MakeRigShot(shot, RIG_WIDE);
	QueueCut(shot);
	Runner.Seconds(0.6);

	Assert.Equal(g_LastRigCamera, FIRST_FAKE_ENTITY, "the rig's camera entity");
	Assert.Equal(g_LastRigLook, FIRST_FAKE_ENTITY + 1, "the rig's look entity");
	SentShot sent;
	GetLastSent(sent);
	Assert.Equal(sent.target1, FIRST_FAKE_ENTITY, "the chase follows the camera entity");
	Assert.Equal(sent.target2, FIRST_FAKE_ENTITY + 1, "looking at the look entity");
}

public void Test_FixedShotAfterAFixedShotResetsTheModeOnTheWideRig() {
	ConnectPlayer("kaiser", TEAM_RED);
	g_RigPoseRig = RIG_WIDE;
	StartSourceTV();
	Shot shot;
	float position[3];
	float angles[3];
	MakeFixedShot(shot, position, angles, 90.0, 0);
	QueueCut(shot);
	Runner.Seconds(0.6);
	QueueCut(shot);
	Runner.Seconds(0.6);
	Assert.Equal(g_LastModeResetTarget, FIRST_FAKE_ENTITY, "the wide rig's camera resets the mode");
}

public void Test_PlannedRigsRunWithStvCameras() {
	StartPlannedRigs();
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Camera rigs: planned preroll=");
	Assert.FloatEqual(g_Settings[6], 1.0, FLOAT_TOLERANCE, "the director plans the rigs");
}

public void Test_PlannedRigsSetTheSnapshotRateTo66() {
	ConVar snapshotRate = CreateSnapshotRate(16);
	StartPlannedRigs();
	Assert.Equal(snapshotRate.IntValue, 66, "tv_snapshotrate");
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, "snapshot_rate=66");
}

public void Test_PlannedRigsWithoutFreeEdictsRunWithoutWaitingForARespawn() {
	g_EdictsExhausted = true;
	StartPlannedRigs();
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Camera rigs: planned preroll=");
}

public void Test_CausalRigsGiveTheSnapshotRateBack() {
	ConVar snapshotRate = CreateSnapshotRate(16);
	StartPlannedRigs();
	Runner.Command("sm_etf2l_director_planned_rigs 0");
	Runner.Seconds(0.3);
	Assert.Equal(snapshotRate.IntValue, 16, "tv_snapshotrate");
}

public void Test_PlannedShotPosesGoToStvCameras() {
	StartPlannedRigs();
	g_PlannedShotOnAir = true;
	Runner.Seconds(0.3);

	Assert.True(g_StvCamerasPoseCount > 0, "poses written");
	Assert.Equal(g_StvCamerasLastEntity, FIRST_FAKE_ENTITY + 1, "the first planned rig's pair 0, its look last");
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	char expected[96];
	FormatEx(expected, sizeof(expected), "Planned shot: rig=%d pair=0 since_tick=0 poses_written live=%d demo=0",
	         PLANNED_RIG_FIRST, RoundToCeil(0.75 / GetTickInterval()) + 1);
	Assert.ClientReceived(kaiser, RunnerMessage_Any, expected);
}

public void Test_BrokenStvCamerasLeaveTheCausalRigsForTheMap() {
	StartPlannedRigs();
	g_PlannedShotOnAir = true;
	g_StvCamerasBroken = true;
	Runner.ExpectError("SourceTV's frames do not match the gamedata");
	Runner.Seconds(0.6);

	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Camera rigs: causal (stvcameras failed)");
	Assert.True(SharedLogContains("[ERROR] [ETF2L|Director] stvcameras failed to rewrite SourceTV's frames"),
	            "the error");
}

public void Test_RespawnedRigsRunCausalUntilTheBroadcastPassesTheirSpawn() {
	StartPlannedRigs();
	for (int entity = FIRST_FAKE_ENTITY; entity < g_NextEntity; entity++) {
		g_Removed[entity] = true;
	}
	Runner.Seconds(0.3);
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Camera rigs: causal (rigs respawned)");

	Runner.Seconds(g_SourceTVDelay + 0.5);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Camera rigs: planned");
}

public void Test_UnloadRemovesTheRigEntities() {
	g_RigPoseRig = RIG_WIDE;
	StartPlannedRigs();
	int spawned = g_NextEntity - FIRST_FAKE_ENTITY;
	Assert.Equal(spawned, 2 + PLANNED_RIG_TYPES * PLANNED_RIG_PAIRS * 2, "the wide rig's and the planned rigs'");
	Runner.Command("sm plugins unload %s", PLUGIN_FILE);
	Runner.Frames(1);

	for (int entity = FIRST_FAKE_ENTITY; entity < g_NextEntity; entity++) {
		Assert.True(g_Removed[entity], "entity %d removed", entity);
	}
}

public void Test_DisablingGivesTheSnapshotRateBack() {
	ConVar snapshotRate = CreateSnapshotRate(16);
	StartPlannedRigs();
	Runner.Command("sm_etf2l_director_enabled 0");
	Assert.Equal(snapshotRate.IntValue, 16, "tv_snapshotrate");
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");
	Assert.ClientReceived(kaiser, RunnerMessage_Any, PREFIX ... "Camera rigs: off preroll=");
}

public void Test_StatusListsThePlannedRigEntities() {
	StartPlannedRigs();
	int kaiser = ConnectAdmin("kaiser", ADMFLAG_GENERIC);
	Runner.ClientCommand(kaiser, "sm_etf2l_director status");

	// Spawned in order, a camera and a look entity for each pair of each rig.
	char expected[512] = PREFIX ... "Planned rig entities (camera/look per rig and pair):";
	int entity = FIRST_FAKE_ENTITY;
	for (int rig = PLANNED_RIG_FIRST; rig < PLANNED_RIG_FIRST + PLANNED_RIG_TYPES; rig++) {
		for (int pair = 0; pair < PLANNED_RIG_PAIRS; pair++) {
			Format(expected, sizeof(expected), "%s %d.%d=%d/%d", expected, rig, pair, entity, entity + 1);
			entity += 2;
		}
	}
	Assert.ClientReceived(kaiser, RunnerMessage_Any, expected);
}
