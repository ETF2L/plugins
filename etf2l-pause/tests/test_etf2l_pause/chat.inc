/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The pause chat: the chat rate limit in real time and sm_flood_time.
 */

public void Test_FloodTimeIsZeroDuringAPauseOnly() {
	Runner.Command("sm_flood_time 0.75");
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Assert.FloatEqual(FindConVar("sm_flood_time").FloatValue, 0.0, 0.0001, "0 during the pause");
	UnpauseNow();
	Assert.FloatEqual(FindConVar("sm_flood_time").FloatValue, 0.75, 0.0001, "its value back after it");
}

public void Test_FloodTimeSetDuringAPauseStays() {
	Runner.Command("sm_flood_time 0.75");
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Command("sm_flood_time 2.0");
	UnpauseNow();
	Assert.FloatEqual(FindConVar("sm_flood_time").FloatValue, 2.0, 0.0001, "the admin's value");
}

public void Test_ChatIsTheGamesWhileRunning() {
	int kaiser = Player("kaiser", TEAM_RED);
	Assert.Equal(CanPlayerTalk(kaiser), MRES_Ignored);
}

public void Test_PauseChatAllowsAMessageEveryTwoThirdsOfASecond() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Assert.Equal(CanPlayerTalk(kaiser), MRES_Supercede, "answered by the plugin");
	Assert.True(g_ReturnValue, "the first message");
	CanPlayerTalk(kaiser);
	Assert.False(g_ReturnValue, "not a second one at once");
	Runner.Seconds(0.7);
	CanPlayerTalk(kaiser);
	Assert.True(g_ReturnValue, "the next one 0.66 seconds later");
}

public void Test_PauseChatLimitsEachPlayerOnTheirOwn() {
	int kaiser = Player("kaiser", TEAM_RED);
	int mirai = Player("mirai", TEAM_BLU);
	PauseBy(kaiser);
	CanPlayerTalk(kaiser);
	CanPlayerTalk(mirai);
	Assert.True(g_ReturnValue, "mirai talks after kaiser");
}

public void Test_UnloadDuringAPauseGivesTheFloodTimeBack() {
	Runner.Command("sm_flood_time 0.75");
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Command("sm plugins unload %s", PLUGIN_FILE);
	Runner.Frames(1);
	Assert.FloatEqual(FindConVar("sm_flood_time").FloatValue, 0.75, 0.0001, "its value back");
}
