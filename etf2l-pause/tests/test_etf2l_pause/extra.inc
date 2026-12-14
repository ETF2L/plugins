/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The extra pause: available after the playtime, only to a team without a
 * pause of its own, gone for both teams once taken, its own length, no
 * charge, and back with a reset and a new map.
 */

// A live match with no manual pause and the extra pause after 10 seconds of
// playtime, for 20 seconds.
static void ExtraPauseMatch() {
	Runner.Command("sm_etf2l_pause_manual_limit 0; sm_etf2l_pause_extra 1; sm_etf2l_pause_extra_after 10; "
	               ... "sm_etf2l_pause_extra_length 20");
	StartMatch();
}

public void Test_ExtraPauseIsOffByDefault() {
	Runner.Command("sm_etf2l_pause_manual_limit 0; sm_etf2l_pause_extra_after 10");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(10.5);
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "no extra pause without sm_etf2l_pause_extra");
	Received(kaiser, "Your team has no pause left on this map.");
	NotReceived(kaiser, "extra");
}

public void Test_ExtraPauseIsNotThereBeforeThePlaytime() {
	ExtraPauseMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(9.0);
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "9 of 10 seconds played");
	Received(kaiser, "Your team has no pause left on this map.");
}

public void Test_ExtraPauseIsTakenAfterThePlaytime() {
	ExtraPauseMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(10.5);
	Received(kaiser, "[ETF2L|Pause] 00:10 played: one extra 00:20 pause is available to either team.");
	PauseBy(kaiser);
	Assert.True(g_Paused, "paused with the extra pause");
	Received(kaiser, "[ETF2L|Pause] kaiser paused the game.");
	Received(kaiser, "[ETF2L|Pause] Red takes the extra pause. It is gone for both teams.");
	Received(kaiser, "This pause ends after 00:20 at the latest.");
	Assert.ClientMenu(kaiser, "Paused for 00:00 - Red, extra");
}

public void Test_ExtraPauseIsAnnouncedOnce() {
	ExtraPauseMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(10.5);
	Received(kaiser, "one extra 00:20 pause is available");
	Runner.ClearClientMessages(kaiser);
	Runner.Seconds(5.0);
	NotReceived(kaiser, "one extra 00:20 pause is available");
}

public void Test_PausedTimeIsNoPlaytime() {
	Runner.Command("sm_etf2l_pause_manual_limit 1; sm_etf2l_pause_extra 1; sm_etf2l_pause_extra_after 10");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(4.0);
	PauseBy(kaiser);
	Runner.Seconds(20.0);
	UnpauseNow();
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "4 seconds played, the pause not counted");
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Extra pause: after 00:10 (00:06 to go)");
}

public void Test_TimeOutsideALiveMatchIsNoPlaytime() {
	ExtraPauseMatch();
	g_AwaitingReady = true;
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(15.0);
	g_AwaitingReady = false;
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "the time before the ready-up is no playtime");
}

public void Test_TeamTakesItsOwnPausesBeforeTheExtraPause() {
	ExtraPauseMatch();
	Runner.Command("sm_etf2l_pause_manual_limit 1");
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(10.5);
	PauseBy(kaiser);
	Received(kaiser, "Red has 0 more pause(s) on this map.");
	Assert.ClientMenu(kaiser, "Paused for 00:00 - Red, manual");
	NotReceived(kaiser, "takes the extra pause");
	UnpauseNow();
	PauseBy(kaiser);
	Assert.True(g_Paused, "the extra pause once the team's own is used");
	Received(kaiser, "Red takes the extra pause. It is gone for both teams.");
}

public void Test_ExtraPauseIsGoneForBothTeams() {
	ExtraPauseMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int mirai = Player("mirai", TEAM_BLU);
	Runner.Seconds(10.5);
	PauseBy(kaiser);
	UnpauseNow();
	Runner.ClientCommand(mirai, "pause");
	Assert.False(g_Paused, "Red took the extra pause");
	Received(mirai, "Your team has no pause left on this map.");
	Runner.ClientCommand(mirai, "sm_pause");
	Assert.ClientMenu(mirai, "Extra pause: used by Red");
}

public void Test_ExtraPauseFollowsTheTeamThroughASwitch() {
	ExtraPauseMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(10.5);
	PauseBy(kaiser);
	UnpauseNow();
	g_TeamsSwitched = true;
	Runner.SetClientTeam(kaiser, TEAM_BLU);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Extra pause: used by Blue");
}

public void Test_AutomaticPauseTakesTheExtraPause() {
	ExtraPauseMatch();
	Runner.Command("sm_etf2l_pause_auto_limit 0");
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	Runner.Seconds(10.5);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Assert.True(g_Paused, "paused automatically with the extra pause");
	Received(kaiser, "[ETF2L|Pause] Game paused automatically: Red is missing a player.");
	Received(kaiser, "[ETF2L|Pause] Red takes the extra pause. It is gone for both teams.");
}

public void Test_ExtraPauseComesBeforeTheAgreementVote() {
	ExtraPauseMatch();
	Runner.Command("sm_etf2l_pause_agree 1");
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	Runner.Seconds(10.5);
	PauseBy(kaiser);
	Assert.True(g_Paused, "paused with the extra pause");
	NotReceived(kaiser, "asks Blue for one");
	UnpauseNow();
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "no extra pause left");
	Received(kaiser, "Red has no pause left and asks Blue for one");
}

public void Test_ExtraPauseHasItsOwnLength() {
	ExtraPauseMatch();
	Runner.Command("sm_etf2l_pause_length 5");
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(10.5);
	PauseBy(kaiser);
	Received(kaiser, "This pause ends after 00:20 at the latest.");
	Runner.Seconds(10.0);
	Assert.True(g_Paused, "longer than sm_etf2l_pause_length");
	Runner.Seconds(10.5);
	Assert.False(g_Paused, "unpaused after its 20 seconds");
}

public void Test_ExtraPauseCostsNoPauseTime() {
	ExtraPauseMatch();
	Runner.Command("sm_etf2l_pause_manual_limit 1; sm_etf2l_pause_length_total 30");
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(10.5);
	PauseBy(kaiser);
	Runner.Seconds(1.0);
	UnpauseNow();
	PauseBy(kaiser);
	Received(kaiser, "Red takes the extra pause.");
	Runner.Seconds(10.0);
	UnpauseNow();
	Runner.Command("sm_etf2l_pause_manual_limit 2");
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Red: 1 manual, 00:29 left");
}

public void Test_ResetGivesTheExtraPauseBackAndRestartsThePlaytime() {
	ExtraPauseMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(10.5);
	PauseBy(kaiser);
	UnpauseNow();
	Runner.Command("sm_etf2l_pause_reset");
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "no playtime since the reset");
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Extra pause: after 00:10 (00:10 to go)");
	Runner.ClearClientMessages(kaiser);
	Runner.Seconds(10.5);
	Received(kaiser, "one extra 00:20 pause is available");
	PauseBy(kaiser);
	Assert.True(g_Paused, "the extra pause again");
}

public void Test_ExtraPauseStartsAnewOnTheNextMap() {
	ExtraPauseMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(10.5);
	PauseBy(kaiser);
	UnpauseNow();
	Runner.ChangeMap("cp_badlands");
	g_Paused = false;
	// The map change runs the config file again: the cvars are set anew.
	ExtraPauseMatch();
	kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "no playtime on the new map yet");
	Runner.Seconds(10.5);
	PauseBy(kaiser);
	Assert.True(g_Paused, "the extra pause on the new map");
}

public void Test_PanelShowsTheExtraPause() {
	ExtraPauseMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Red: 0 manual left\nBlue: 0 manual left\nExtra pause: after 00:10 (00:");
	Assert.ClientMenu(kaiser, "\n6. No pause left\n");
	Runner.Seconds(10.5);
	Assert.ClientMenu(kaiser, "Blue: 0 manual left\nExtra pause: available\n");
	Assert.ClientMenu(kaiser, "->6. Pause now\n");
	Runner.SelectMenu(kaiser, KEY_ACTION);
	Runner.Frames(1);
	Assert.True(g_Paused, "key 6 takes the extra pause");
}

public void Test_PanelHasNoExtraLineWhenTheRuleIsOff() {
	Runner.Command("sm_etf2l_pause_manual_limit 0");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_pause");
	MenuLacks(kaiser, "Extra pause");
}
