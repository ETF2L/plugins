/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The teams' budgets: the limits by number and length, the budgets through
 * a switch of sides, a new map and the reset.
 */

public void Test_ManualLimitRefusesTheNextPause() {
	Runner.Command("sm_etf2l_pause_manual_limit 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Received(kaiser, "[ETF2L|Pause] Red has 0 more pause(s) on this map.");
	UnpauseNow();
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "the second pause is refused");
	Received(kaiser, "Your team has no pause left on this map.");
}

public void Test_ManualLimitZeroAllowsNone() {
	Runner.Command("sm_etf2l_pause_manual_limit 0");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused);
	Received(kaiser, "Your team has no pause left on this map.");
}

public void Test_LimitsArePerTeam() {
	Runner.Command("sm_etf2l_pause_manual_limit 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int mirai = Player("mirai", TEAM_BLU);
	PauseBy(kaiser);
	UnpauseNow();
	PauseBy(mirai);
	Assert.True(g_Paused, "Blue still has its pause");
}

public void Test_LimitCountsManualAndAutomaticPauses() {
	Runner.Command("sm_etf2l_pause_limit 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Assert.True(g_Paused, "paused automatically");
	UnpauseNow();
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "the automatic pause took the team's one pause");
	Received(kaiser, "Your team has no pause left on this map.");
}

public void Test_AutoLimitRefusesTheNextAutomaticPause() {
	Runner.Command("sm_etf2l_pause_auto_limit 1; sm_etf2l_pause_auto_cooldown 0");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	int zed = Player("zed", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Received(kaiser, "Red has 0 more automatic pause(s) on this map.");
	UnpauseNow();
	Runner.Disconnect(zed);
	Runner.Frames(1);
	Assert.False(g_Paused, "no automatic pause left");
	PauseBy(kaiser);
	Assert.True(g_Paused, "the manual pauses are separate");
}

public void Test_PauseLengthEndsThePauseWithACountdown() {
	Runner.Command("sm_etf2l_pause_length 10");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Received(kaiser, "This pause ends after 00:10 at the latest.");
	Runner.Seconds(4.5);
	NotReceived(kaiser, "The time of this pause is up.");
	Runner.Seconds(1.0);
	Received(kaiser, "The time of this pause is up.");
	Assert.True(g_Paused, "the countdown runs");
	Runner.Seconds(4.0);
	Assert.True(g_Paused, "until the pause's time");
	Runner.Seconds(1.0);
	Assert.False(g_Paused, "unpaused after 10 seconds");
}

public void Test_CountdownAtTheTimeUpCannotBeCancelled() {
	Runner.Command("sm_etf2l_pause_length 10");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(6.0);
	Runner.ClientCommand(kaiser, "pause");
	Received(kaiser, "The time of this pause is up, the unpause cannot be cancelled.");
	Runner.Seconds(4.5);
	Assert.False(g_Paused, "unpaused anyway");
}

public void Test_CountdownCancelledInThePausesLastSecondsEndsWithItsTime() {
	Runner.Command("sm_etf2l_pause_length 7");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(1.0);
	Runner.ClientCommand(kaiser, "unpause");
	Runner.Seconds(2.0);
	Runner.ClientCommand(kaiser, "pause");
	Received(kaiser, "kaiser cancelled the unpause.");
	Runner.Frames(1);
	Received(kaiser, "The time of this pause is up.");
	Runner.Seconds(3.5);
	Assert.True(g_Paused, "paused until the pause's time");
	Runner.Seconds(1.0);
	Assert.False(g_Paused, "unpaused with the pause's 7 seconds");
}

public void Test_PauseShorterThanTheCountdownEndsWithItsTime() {
	Runner.Command("sm_etf2l_pause_length 3");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Received(kaiser, "The time of this pause is up.");
	Received(kaiser, "Unpausing in 3...");
	Runner.Seconds(2.5);
	Assert.True(g_Paused, "paused for its 3 seconds");
	Runner.Seconds(1.0);
	Assert.False(g_Paused, "unpaused after them");
}

public void Test_TotalLengthUsedUpLeavesNoPause() {
	Runner.Command("sm_etf2l_pause_length_total 10");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Received(kaiser, "This pause ends after 00:10 at the latest.");
	Runner.Seconds(11.0);
	Assert.False(g_Paused, "ended by the team's time");
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "no time left");
	Received(kaiser, "Your team has no pause left on this map.");
}

public void Test_TotalLengthCountsEarlierPauses() {
	Runner.Command("sm_etf2l_pause_length_total 30");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(10.5);
	UnpauseNow();
	Runner.ClearClientMessages(kaiser);
	PauseBy(kaiser);
	Received(kaiser, "This pause ends after 00:19 at the latest.");
}

public void Test_SinglePauseLengthWinsOverMoreTotalTime() {
	Runner.Command("sm_etf2l_pause_length 60; sm_etf2l_pause_length_total 300");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Received(kaiser, "This pause ends after 01:00 at the latest.");
}

public void Test_BudgetsFollowTheTeamsThroughASwitchOfSides() {
	Runner.Command("sm_etf2l_pause_manual_limit 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int mirai = Player("mirai", TEAM_BLU);
	PauseBy(kaiser);
	UnpauseNow();
	g_TeamsSwitched = true;
	Runner.SetClientTeam(kaiser, TEAM_BLU);
	Runner.SetClientTeam(mirai, TEAM_RED);
	Runner.ClientCommand(kaiser, "pause");
	Assert.False(g_Paused, "kaiser's team used its pause as Red");
	Received(kaiser, "Your team has no pause left on this map.");
	PauseBy(mirai);
	Assert.True(g_Paused, "mirai's team still has its pause");
}

public void Test_BudgetsStartAnewOnTheNextMap() {
	Runner.Command("sm_etf2l_pause_manual_limit 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	UnpauseNow();
	Runner.ChangeMap("cp_badlands");
	g_Paused = false;
	kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Assert.True(g_Paused, "a pause again on the new map");
}

public void Test_ConsoleResetGivesThePausesBack() {
	Runner.Command("sm_etf2l_pause_manual_limit 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	UnpauseNow();
	Runner.Command("sm_etf2l_pause_reset");
	Received(kaiser, "[ETF2L|Pause] Console gave both teams all their pauses back.");
	PauseBy(kaiser);
	Assert.True(g_Paused, "a pause again after the reset");
}

public void Test_RefereeResets() {
	Runner.Command("sm_etf2l_pause_manual_limit 0");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int referee = Admin("referee", TEAM_SPECTATOR);
	Runner.ClientCommand(referee, "sm_etf2l_pause_reset");
	Received(kaiser, "referee gave both teams all their pauses back.");
}

public void Test_AdminOnATeamCannotReset() {
	int zed = Admin("zed", TEAM_RED);
	Runner.ClientCommand(zed, "sm_etf2l_pause_reset");
	Assert.ClientReceived(zed, RunnerMessage_Any,
	                      "Only the console and admins on neither team give the teams their pauses back.");
	NotReceived(zed, "gave both teams all their pauses back.");
}

public void Test_ResetRestartsTheRunningPausesClock() {
	Runner.Command("sm_etf2l_pause_length_total 10");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(4.0);
	Runner.Command("sm_etf2l_pause_reset");
	Runner.Seconds(5.0);
	Assert.True(g_Paused, "9 seconds in, 5 since the reset: no time up yet");
	NotReceived(kaiser, "The time of this pause is up.");
}

public void Test_ResetGivesTheRunningPauseTheTeamsTimeBack() {
	Runner.Command("sm_etf2l_pause_length_total 10; sm_etf2l_pause_countdown 0");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(7.0);
	UnpauseNow();
	PauseBy(kaiser);
	Received(kaiser, "This pause ends after 00:02 at the latest.");
	Runner.Command("sm_etf2l_pause_reset");
	Runner.Seconds(4.0);
	Assert.True(g_Paused, "the reset gave the pause all 10 seconds");
	NotReceived(kaiser, "The time of this pause is up.");
}

public void Test_ResetKeepsTheTimeThePauseHasLasted() {
	Runner.Command("sm_etf2l_pause_length_total 60");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(4.0);
	Runner.Command("sm_etf2l_pause_reset");
	Runner.Seconds(1.5);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Paused for 00:05 - Red, manual");
	Assert.ClientMenu(kaiser, "Time left: 00:59");
}

public void Test_RefereeResetKeepsTheTimeOfANonTeamPause() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Command("pause");
	Runner.Seconds(3.0);
	Runner.Command("sm_etf2l_pause_reset");
	Runner.Seconds(1.5);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Paused for 00:04 - referee");
}
