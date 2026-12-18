/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of who is sent the medals, by sm_etf2l_branding_medals_visibility:
 * a RED player, a spectator, SourceTV and Replay at each value, an editing
 * admin, the paint wearable, and changes of the cvar and of teams.
 */

#define TEAM_SPECTATOR 1

// A player of a team, as the game has them.
static int ConnectPlayer(const char[] name, int team) {
	int client = Runner.ConnectClient(name);
	Runner.SetClientTeam(client, team);
	FirePlayerTeam(client);
	return client;
}

// The game's player_team for the client, and the frame after it.
static void FirePlayerTeam(int client) {
	g_EventUserId = GetClientUserId(client);
	Handle plugin = BrandingPlugin();
	Call_StartFunction(plugin, GetFunctionByName(plugin, "Event_PlayerTeam"));
	Call_PushCell(0);
	Call_PushString("player_team");
	Call_PushCell(false);
	Call_Finish();
	Runner.Frames(2);
}

static int ConnectSourceTV() {
	g_SourceTVClient = MaxClients;
	int client = Runner.ConnectBot("SourceTV");
	g_SourceTVClient = client;
	// Asked again now that the mock knows the client.
	Runner.Command("sm plugins reload etf2l-branding");
	Runner.Frames(2);
	return client;
}

public void Test_VisibilityZeroSendsTheMedalsToSourceTVOnly() {
	int tv = ConnectSourceTV();
	int red = ConnectPlayer("red", TEAM_RED);
	int spectator = ConnectPlayer("spec", TEAM_SPECTATOR);
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	int prop = RequireMedalProp(1);
	Assert.True(IsSentTo(prop, tv), "SourceTV");
	Assert.False(IsSentTo(prop, red), "a RED player");
	Assert.False(IsSentTo(prop, spectator), "a spectator");
}

public void Test_VisibilityZeroSendsTheMedalsToReplay() {
	int replay = Runner.ConnectBot("Replay");
	g_ReplayClient = replay;
	Runner.Command("sm plugins reload etf2l-branding");
	Runner.Frames(2);
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	Assert.True(IsSentTo(RequireMedalProp(1), replay), "Replay");
}

public void Test_VisibilityOneAddsSpectatorsAndUnassigned() {
	int tv = ConnectSourceTV();
	// After the reload, which executes the plugin's config again.
	Runner.Command("sm_etf2l_branding_medals_visibility 1");
	int red = ConnectPlayer("red", TEAM_RED);
	int spectator = ConnectPlayer("spec", TEAM_SPECTATOR);
	int unassigned = Runner.ConnectClient("new");
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	int prop = RequireMedalProp(1);
	Assert.True(IsSentTo(prop, tv), "SourceTV");
	Assert.False(IsSentTo(prop, red), "a RED player");
	Assert.True(IsSentTo(prop, spectator), "a spectator");
	Assert.True(IsSentTo(prop, unassigned), "an unassigned player");
}

public void Test_VisibilityTwoSendsTheMedalsToEveryone() {
	int tv = ConnectSourceTV();
	// After the reload, which executes the plugin's config again.
	Runner.Command("sm_etf2l_branding_medals_visibility 2");
	int red = ConnectPlayer("red", TEAM_RED);
	int spectator = ConnectPlayer("spec", TEAM_SPECTATOR);
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	int prop = RequireMedalProp(1);
	Assert.True(IsSentTo(prop, tv), "SourceTV");
	Assert.True(IsSentTo(prop, red), "a RED player");
	Assert.True(IsSentTo(prop, spectator), "a spectator");
}

public void Test_VisibilityCvarChangeAppliesAtOnce() {
	int red = ConnectPlayer("red", TEAM_RED);
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	int prop = RequireMedalProp(1);
	Assert.False(IsSentTo(prop, red), "at 0");
	Runner.Command("sm_etf2l_branding_medals_visibility 2");
	Assert.Equal(RequireMedalProp(1), prop, "no respawn");
	Assert.True(IsSentTo(prop, red), "at 2");
}

public void Test_VisibilityFollowsATeamChange() {
	Runner.Command("sm_etf2l_branding_medals_visibility 1");
	int player = ConnectPlayer("red", TEAM_RED);
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	int prop = RequireMedalProp(1);
	Assert.False(IsSentTo(prop, player), "on RED");
	Runner.SetClientTeam(player, TEAM_SPECTATOR);
	FirePlayerTeam(player);
	Assert.True(IsSentTo(prop, player), "as a spectator");
}

public void Test_VisibilityAnEditingAdminSeesTheMedals() {
	int admin = ConnectEditor("tobi");
	Runner.SetClientTeam(admin, TEAM_RED);
	FirePlayerTeam(admin);
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	int prop = RequireMedalProp(1);
	Assert.False(IsSentTo(prop, admin), "playing");
	OpenMedals(admin);
	Assert.True(IsSentTo(prop, admin), "with a panel open");
	// Back to the kinds, and Exit.
	Runner.SelectMenu(admin, 10);
	Runner.SelectMenu(admin, 10);
	Assert.False(IsSentTo(prop, admin), "at once with the panels closed");
}

public void Test_VisibilityASelectedMedalAloneDoesNotCount() {
	int admin = ConnectEditor("tobi");
	Runner.SetClientTeam(admin, TEAM_RED);
	FirePlayerTeam(admin);
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	int prop = RequireMedalProp(1);
	OpenEdit(admin, 1);
	Assert.True(IsSentTo(prop, admin), "editing");
	// Back to the medals panel, the kinds, and Exit; medal 1 stays selected.
	Runner.SelectMenu(admin, 10);
	Runner.SelectMenu(admin, 10);
	Runner.SelectMenu(admin, 10);
	Assert.False(IsSentTo(prop, admin), "selected, but with the panels closed");
	Runner.ClientCommand(admin, "sm_etf2l_branding");
	Assert.True(IsSentTo(prop, admin), "with the panels open again");
}

public void Test_VisibilityADeletionClearingASelectionLeavesNoStaleAnswer() {
	int admin = ConnectEditor("tobi");
	Runner.SetClientTeam(admin, TEAM_RED);
	FirePlayerTeam(admin);
	AddMedal("etf2l_highlander_medal -- 0 0 0 0 0 0 50");
	AddMedal("etf2l_highlander_medal -- 0 0 100 0 0 0 50");
	OpenEdit(admin, 1);
	AssertCommandSays("sm_etf2l_branding medal remove 1", "Deleted medal #1.");
	Assert.True(IsSentTo(RequireMedalProp(2), admin), "its panel is still open");
	// Back to the medals panel, the kinds, and Exit.
	Runner.SelectMenu(admin, 10);
	Runner.SelectMenu(admin, 10);
	Runner.SelectMenu(admin, 10);
	Assert.False(IsSentTo(RequireMedalProp(2), admin), "the panels closed");
}

public void Test_VisibilityThePaintFollowsItsMedal() {
	int tv = ConnectSourceTV();
	int red = ConnectPlayer("red", TEAM_RED);
	AddMedal("etf2l_2014_6v6_1st_place --paint 5027 -- 0 0 0 0 0 0 50");
	int paint = FindPaint(1);
	Assert.True(IsSentTo(paint, tv), "SourceTV");
	Assert.False(IsSentTo(paint, red), "a RED player at 0");
	Runner.Command("sm_etf2l_branding_medals_visibility 2");
	Assert.True(IsSentTo(paint, red), "a RED player at 2");
}

public void Test_VisibilityCoversShownMedalsAndRespawnedOnes() {
	int tv = ConnectSourceTV();
	int red = ConnectPlayer("red", TEAM_RED);
	AssertCommandSays("sm_etf2l_branding medal show etf2l_highlander_medal -- 0 0 0 0 0 0 50", "#s1");
	int prop = RequireMedalProp(1000001);
	Assert.True(IsSentTo(prop, tv), "SourceTV, a shown medal");
	Assert.False(IsSentTo(prop, red), "a RED player, a shown medal");
	g_Removed[prop] = true;
	FireRoundStart();
	prop = RequireMedalProp(1000001);
	Assert.True(IsSentTo(prop, tv), "SourceTV after a round restart");
	Assert.False(IsSentTo(prop, red), "a RED player after a round restart");
}
