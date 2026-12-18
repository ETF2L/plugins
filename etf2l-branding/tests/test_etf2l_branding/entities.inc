/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the medals' entities: the pose through the table's correction,
 * the model scale, the paint wearable, and when they are spawned again or
 * removed.
 */

public void Test_MedalIsAPropWithoutCollisionOrShadows() {
	AddMedal("etf2l_sixs_placement_2012 --style silver -- 0 0 100 0 0 0 62");
	int prop = RequireMedalProp(1);
	AssertModel(prop, MODEL_2012);
	char value[16];
	KeyValueOf(prop, "solid", value, sizeof(value));
	Assert.StrEqual(value, "0", "solid");
	KeyValueOf(prop, "disableshadows", value, sizeof(value));
	Assert.StrEqual(value, "1", "disableshadows");
	Assert.True(g_Spawned[prop], "spawned");
	Assert.Equal(GetProp(prop, "m_nSkin"), 1, "silver");
}

public void Test_MedalOfOneBoneGetsTheSquareRootOfItsSize() {
	AddMedal("etf2l_sixs_placement_2012 -- 0 0 100 0 0 0 62");
	int prop = RequireMedalProp(1);
	AssertScale(prop, SquareRoot(10.0));
	char value[32];
	KeyValueOf(prop, "modelscale", value, sizeof(value));
	Assert.FloatEqual(StringToFloat(value), SquareRoot(10.0), 0.001, "the modelscale key value");
	// The visual centre is 1.95 model units below the origin, ten times that
	// at ten times the size.
	AssertOrigin(prop, 0.0, 0.0, 119.5);
	AssertAngles(prop, 0.0, 0.0, 0.0);
}

public void Test_MedalStandsUprightAndCentredThroughTheCorrection() {
	AddMedal("etf2l_2014_6v6_1st_place -- 100 200 300 0 90 0 78.6");
	int prop = RequireMedalProp(1);
	AssertModel(prop, MODEL_2014);
	float scale = SquareRoot(10.0);
	AssertScale(prop, scale);
	// The centre (0 0 -2.2) at ten times and the bone offset (0.5 0 0) at the
	// model scale, turned by the yaw of 90 degrees.
	AssertOrigin(prop, 100.0, 200.0 - 0.5 * scale, 322.0);
	AssertAngles(prop, 13.4, 103.1, -1.2);
}

public void Test_MedalOfSeveralBonesIsScaledOnce() {
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 180 0 50");
	int prop = RequireMedalProp(1);
	AssertScale(prop, 5.0);
	AssertAngles(prop, 0.0, -90.0, 0.0);
}

// Checks the specified surrounding bounds of a prop: from its entity
// origin, scaled, and the prescaled ones the game scales again.
static void AssertBounds(int prop, const float mins[3], const float maxs[3]) {
	Assert.Equal(GetProp(prop, "m_nSurroundType"), 3, "USE_SPECIFIED_BOUNDS");
	Assert.True((GetProp(prop, "m_iEFlags") & (1 << 14)) != 0, "the bounds are computed again");
	float actual[3];
	GetPropVector(prop, "m_vecSpecifiedSurroundingMins", actual);
	AssertVector(actual, mins[0], mins[1], mins[2], "mins");
	GetPropVector(prop, "m_vecSpecifiedSurroundingMaxs", actual);
	AssertVector(actual, maxs[0], maxs[1], maxs[2], "maxs");
	float scale = view_as<float>(GetProp(prop, "m_flModelScale"));
	GetPropVector(prop, "m_vecSpecifiedSurroundingMinsPreScaled", actual);
	AssertVector(actual, mins[0] / scale, mins[1] / scale, mins[2] / scale, "prescaled mins");
	GetPropVector(prop, "m_vecSpecifiedSurroundingMaxsPreScaled", actual);
	AssertVector(actual, maxs[0] / scale, maxs[1] / scale, maxs[2] / scale, "prescaled maxs");
}

public void Test_BoundsOfAOneBoneMedalCoverItAroundItsCentre() {
	AddMedal("etf2l_2014_6v6_1st_place -- 100 200 300 0 0 0 78.6");
	int prop = RequireMedalProp(1);
	// A cube of 0.6 times the height around the visual centre, which lies
	// (0 0 -2.2) times ten and (0.5 0 0) times the model scale away.
	float centre[3];
	SubtractVectors({100.0, 200.0, 300.0}, g_TeleportOrigin[prop], centre);
	float half = 0.6 * 78.6;
	float mins[3];
	float maxs[3];
	for (int axis = 0; axis < 3; axis++) {
		mins[axis] = centre[axis] - half;
		maxs[axis] = centre[axis] + half;
	}
	Assert.FloatEqual(centre[2], -22.0, TOLERANCE, "the centre below the entity origin");
	AssertBounds(prop, mins, maxs);
}

public void Test_BoundsOfATurnedMedalTakeItsTurn() {
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 45 0 50");
	// Turned by 45 degrees, the cube reaches out by its half diagonal.
	float side = 30.0 * 2.0 * Cosine(DegToRad(45.0));
	float maxs[3];
	maxs[0] = side;
	maxs[1] = side;
	maxs[2] = 30.0;
	float mins[3];
	mins = maxs;
	NegateVector(mins);
	AssertBounds(RequireMedalProp(1), mins, maxs);
}

public void Test_PaintedMedalHasAPaintCanAsItsOwner() {
	AddMedal("etf2l_2014_6v6_1st_place --style blu --paint 5046 -- 100 200 300 0 0 0 50");
	int prop = RequireMedalProp(1);
	int paint = FindPaint(1);
	Assert.True(paint != -1, "the paint wearable exists");
	Assert.Equal(GetProp(paint, "m_iItemDefinitionIndex"), 5046, "the paint can");
	Assert.Equal(GetProp(paint, "m_bInitialized"), 1, "initialized");
	Assert.Equal(GetProp(paint, "m_iEntityQuality"), 6, "quality");
	Assert.Equal(GetProp(paint, "m_iEntityLevel"), 1, "level");
	Assert.Equal(GetProp(paint, "m_iTeamNum"), TEAM_BLU, "the style's team");
	Assert.True(g_Spawned[paint], "spawned");
	Assert.Equal(GetProp(prop, "m_hOwnerEntity"), paint, "the medal's owner");
	// At the medal's visual centre, not at the prop's origin.
	AssertVector(g_TeleportOrigin[paint], 100.0, 200.0, 300.0, "the paint at the medal");
}

public void Test_UnpaintedMedalHasNoPaint() {
	AddMedal("etf2l_2014_6v6_1st_place -- 100 200 300 0 0 0 50");
	Assert.Equal(FindPaint(1), -1, "no paint wearable");
	Assert.Equal(CountLive("tf_wearable"), 0, "no wearable at all");
}

public void Test_RemovingAMedalRemovesItsPaint() {
	AddMedal("etf2l_2014_6v6_1st_place --paint 5027 -- 100 200 300 0 0 0 50");
	AssertCommandSays("sm_etf2l_branding medal remove 1", "Deleted medal #1.");
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medal");
	Assert.Equal(CountLive("tf_wearable"), 0, "no paint");
}

public void Test_RoundRestartSpawnsTheMedalsAgain() {
	Assert.True(g_HookedEvents.FindString("teamplay_round_start") != -1, "the round start is hooked");
	AddMedal("etf2l_2014_6v6_1st_place --paint 5027 -- 100 200 300 0 0 0 50");
	int prop = RequireMedalProp(1);
	int paint = FindPaint(1);
	// The game's cleanup removes every entity a plugin made.
	g_Removed[prop] = true;
	g_Removed[paint] = true;
	FireRoundStart();
	Assert.NotEqual(RequireMedalProp(1), prop, "a new medal");
	Assert.True(FindPaint(1) != -1, "a new paint");
	Assert.Equal(CountLive("prop_dynamic"), 1, "one medal");
}

public void Test_PluginReloadSpawnsTheMedalsAgain() {
	AddMedal("etf2l_2014_6v6_1st_place --paint 5027 -- 100 200 300 0 0 0 50");
	int prop = RequireMedalProp(1);
	Runner.Command("sm plugins reload etf2l-branding");
	Runner.Frames(2);
	Assert.True(g_Removed[prop], "the old medal is removed");
	Assert.NotEqual(RequireMedalProp(1), prop, "a new medal");
	Assert.Equal(CountLive("prop_dynamic"), 1, "one medal");
	Assert.Equal(CountLive("tf_wearable"), 1, "one paint");
}

public void Test_PluginUnloadRemovesMedalsAndPaint() {
	AddMedal("etf2l_2014_6v6_1st_place --paint 5027 -- 100 200 300 0 0 0 50");
	Runner.Command("sm plugins unload etf2l-branding");
	Runner.Frames(2);
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medal");
	Assert.Equal(CountLive("tf_wearable"), 0, "no paint");
}

public void Test_MapEndRemovesTheMedalsAndMapStartSpawnsThem() {
	AddMedal("etf2l_2014_6v6_1st_place --paint 5027 -- 100 200 300 0 0 0 50");
	int prop = RequireMedalProp(1);
	Runner.ChangeMap("cp_badlands");
	Assert.True(g_Removed[prop], "the medal of the last map is removed");
	Assert.NotEqual(RequireMedalProp(1), prop, "a new medal");
	DeleteFile(MAP_FILE);
	Runner.ChangeMap("cp_badlands");
	Assert.Equal(CountLive("prop_dynamic"), 0, "no medals on a map without a file");
	Assert.Equal(CountLive("tf_wearable"), 0, "no paint");
}

public void Test_LeftoversOfAnEarlierLoadAreRemoved() {
	int leftover = CreateFakeEntity("prop_dynamic");
	g_KeyValues[leftover].SetString("targetname", "etf2l_branding_medal_9");
	SetPropString(leftover, "m_iName", "etf2l_branding_medal_9");
	int other = CreateFakeEntity("prop_dynamic");
	SetPropString(other, "m_iName", "a_map_prop");
	AssertCommandSays("sm_etf2l_branding reload", "Medals read from");
	Assert.True(g_Removed[leftover], "the leftover is removed");
	Assert.False(g_Removed[other], "the map's own prop stays");
}
