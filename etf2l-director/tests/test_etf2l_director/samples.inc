/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the objective and player samples given to the director.
 */

// --------------------------------------------------------------- samples

public void Test_ObjectiveSamplesGoToTheDirector() {
	int owners[3] = {TEAM_RED, 0, TEAM_BLUE};
	int resource = AddObjectiveResource(owners, 3);
	SetProp(resource, "m_iCappingTeam", TEAM_BLUE, 1);
	Runner.Seconds(0.6);

	Assert.True(g_ObjectiveCount > 0, "sampled");
	Assert.Equal(g_LastObjective.owners[0], TEAM_RED, "point 0's owner");
	Assert.Equal(g_LastObjective.owners[2], TEAM_BLUE, "point 2's owner");
	Assert.Equal(g_LastObjective.cappingTeams[1], TEAM_BLUE, "point 1 being captured");
	Assert.Equal(g_LastObjective.contestedPoint, 1, "the captured point is contested");
	Assert.True(g_LastObjective.roundActive, "the round runs");
}

public void Test_ObjectiveSampleTakesTheRoundState() {
	g_RoundState = 3;
	Runner.Seconds(0.6);
	Assert.False(g_LastObjective.roundActive, "no running round");
}

public void Test_FrontlineIsTheFirstPointOfTheOtherOwner() {
	int owners[5] = {TEAM_RED, TEAM_RED, TEAM_BLUE, TEAM_BLUE, TEAM_BLUE};
	AddObjectiveResource(owners, 5);
	Runner.Seconds(0.6);
	Assert.Equal(g_LastObjective.frontlinePoint, 2, "the frontline");
	Assert.Equal(g_LastObjective.contestedPoint, 2, "nothing captured: the frontline is contested");
}

public void Test_FrontlineStopsBeforeALockedPoint() {
	int owners[3] = {TEAM_RED, TEAM_RED, TEAM_BLUE};
	int resource = AddObjectiveResource(owners, 3);
	SetProp(resource, "m_bCPLocked", 1, 2);
	Runner.Seconds(0.6);
	Assert.Equal(g_LastObjective.frontlinePoint, 1, "the point before the locked one");
}

public void Test_PointWithAnotherTeamInItsZoneIsContested() {
	int owners[3] = {TEAM_RED, TEAM_RED, TEAM_BLUE};
	int resource = AddObjectiveResource(owners, 3);
	SetProp(resource, "m_iTeamInZone", TEAM_BLUE, 0);
	Runner.Seconds(0.6);
	Assert.Equal(g_LastObjective.contestedPoint, 0, "the point with BLU in RED's zone");
}

public void Test_MapWithoutPointsHasNoContestedPoint() {
	Runner.Seconds(0.6);
	Assert.Equal(g_LastObjective.contestedPoint, NO_POINT, "no contested point");
	Assert.Equal(g_LastObjective.frontlinePoint, NO_POINT, "no frontline");
}

public void Test_PlayerSamplesGoToTheDirector() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	Runner.SetClientHealth(kaiser, 150);
	SetProp(kaiser, "m_iClass", CLASS_SOLDIER);
	SetProp(kaiser, "m_nNumHealers", 1);
	SetProp(kaiser, "m_fFlags", FL_ONGROUND);
	float origin[3] = {10.0, 20.0, 30.0};
	SetPropVector(kaiser, "m_vecOrigin", origin);
	float eyeAngles[3] = {15.0, 45.0, 0.0};
	SetPropVector(kaiser, "eye_angles", eyeAngles);
	Runner.Seconds(0.6);

	RecordedSample sample;
	Assert.True(FindLastSample(kaiser, sample), "kaiser sampled");
	Assert.FloatEqual(sample.origin[2], 30.0, FLOAT_TOLERANCE, "the position");
	Assert.Equal(sample.health, 150, "the health");
	Assert.Equal(sample.team, TEAM_RED, "the team");
	Assert.Equal(sample.class, CLASS_SOLDIER, "the class");
	Assert.True(sample.alive, "alive");
	Assert.Equal(sample.healers, 1, "the healers");
	Assert.FloatEqual(sample.angles[0], 15.0, FLOAT_TOLERANCE, "the pitch");
	Assert.FloatEqual(sample.angles[1], 45.0, FLOAT_TOLERANCE, "the yaw");
	Assert.True(sample.onGround, "on the ground");
	Assert.FloatEqual(sample.uberCharge, 0.0, FLOAT_TOLERANCE, "no uber charge for a soldier");
}

public void Test_MedicSampleHasTheUberCharge() {
	int mirai = ConnectPlayer("mirai", TEAM_BLUE);
	SetProp(mirai, "m_iClass", CLASS_MEDIC);
	int medigun = CreateFakeEntity("tf_weapon_medigun");
	SetProp(medigun, "m_flChargeLevel", 0.75);
	g_SecondaryWeapon[mirai] = medigun;
	Runner.Seconds(0.6);

	RecordedSample sample;
	Assert.True(FindLastSample(mirai, sample), "mirai sampled");
	Assert.FloatEqual(sample.uberCharge, 0.75, FLOAT_TOLERANCE, "the medigun's charge");
}
