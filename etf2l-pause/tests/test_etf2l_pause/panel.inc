/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The pause panel as a client sees it, with its keys.
 */

public void Test_PanelCommandShowsThePanel() {
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Pause\n \n->6. Pause now\n \n->8. [X] Automatic pause if I disconnect\n \n->0. Exit");
	Assert.Equal(Runner.ClientMenuKeys(kaiser), (1 << 5) | (1 << 7) | BIT_ZERO, "keys 6, 8 and 0");
}

public void Test_PanelPausesOnKeySix() {
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_pause");
	Runner.SelectMenu(kaiser, KEY_ACTION);
	Assert.True(g_Paused);
	Assert.ClientMenu(kaiser, "->6. Unpause");
}

public void Test_PanelIgnoresAKeyMeantForWhatItShowedBefore() {
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	Runner.ClientCommand(kaiser, "sm_pause");
	PauseBy(zed);
	char menu[MENU_LENGTH];
	for (int frame = 0; frame < 100 && StrContains(menu, "6. Unpause") == -1; frame++) {
		Runner.Frames(1);
		Runner.GetClientMenu(kaiser, menu, sizeof(menu));
	}
	Assert.True(StrContains(menu, "6. Unpause") != -1, "the redraw shows Unpause:\n%s", menu);
	Runner.SelectMenu(kaiser, KEY_ACTION);
	NotReceived(kaiser, "kaiser is unpausing the game.");
	Runner.Seconds(1.1);
	Runner.SelectMenu(kaiser, KEY_ACTION);
	Received(kaiser, "kaiser is unpausing the game.");
}

public void Test_PanelIsForcedOpenOnAPauseWithoutTheZeroKey() {
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	Runner.Command("pause");
	Assert.ClientMenu(zed, "Paused for 00:00\n \n->6. Unpause\n \n->8. [X] Automatic pause if I disconnect");
	Assert.ClientMenu(kaiser, "Paused for 00:00");
	Assert.Equal(Runner.ClientMenuKeys(zed) & BIT_ZERO, 0, "no 0 key");
}

public void Test_PanelIsNotForcedOnSpectators() {
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.Command("pause");
	Runner.Seconds(1.5);
	Assert.False(HasMenu(tobi));
}

public void Test_PanelIsForcedOnAPlayerJoiningATeamDuringThePause() {
	Runner.Command("pause");
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Seconds(1.1);
	Assert.ClientMenu(kaiser, "Paused for");
}

public void Test_PanelIsRedrawnEverySecond() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(3.5);
	Assert.ClientMenu(kaiser, "Paused for 00:03");
}

public void Test_ForcedPanelClosesWithTheUnpause() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	UnpauseNow();
	Assert.Equal(GetClientMenu(kaiser), MenuSource_None, "SourceMod closed the panel");
	Runner.SelectMenu(kaiser, KEY_ACTION);
	Assert.False(g_Paused, "its key 6 does nothing");
}

public void Test_ForcedPanelLeavesTheScreenSoonAfterTheUnpause() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	UnpauseNow();
	Runner.Seconds(2.5);
	Assert.False(HasMenu(kaiser), "the client hides it when its time runs out");
}

public void Test_ForcedPanelStaysOnTheScreenWhilePaused() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(10.0);
	Assert.ClientMenu(kaiser, "Paused for 00:");
}

public void Test_PanelOpenedByThePlayerStaysAfterTheUnpause() {
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_pause");
	Runner.SelectMenu(kaiser, KEY_ACTION);
	UnpauseNow();
	Assert.ClientMenu(kaiser, "->6. Pause now");
}

// basevotes' vote reaches the players of its start; zed joins after it.
public void Test_PanelWaitsForAVote() {
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.Command("sm_vote \"Next map?\" Yes No");
	Assert.True(IsVoteInProgress(), "the vote runs");
	int zed = Player("zed", TEAM_BLU);
	Runner.Command("pause");
	Runner.Seconds(1.5);
	Assert.False(HasMenu(zed), "not forced during the vote");
	Assert.ClientMenu(kaiser, "Next map?");
	Runner.Seconds(20.0);
	Assert.False(IsVoteInProgress(), "the vote ended");
	Runner.Seconds(1.1);
	Assert.ClientMenu(zed, "Paused for");
	Assert.ClientMenu(kaiser, "Paused for");
}

public void Test_PanelWaitsForAnotherMenu() {
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.Command("pause");
	Runner.Seconds(1.5);
	Assert.ClientMenu(kaiser, "ETF2L\n");
	Runner.SelectMenu(kaiser, KEY_ZERO);
	Runner.Seconds(1.1);
	Assert.ClientMenu(kaiser, "Paused for");
}

public void Test_PanelIsForcedOnlyOncePerPause() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenu(kaiser, KEY_ZERO);
	Runner.Seconds(1.5);
	Assert.False(HasMenu(kaiser), "the player had it in this pause");
}

public void Test_PanelShowsTheCountdown() {
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.ClientCommand(kaiser, "unpause");
	Runner.Seconds(1.5);
	Assert.ClientMenu(kaiser, "Unpausing in 4...");
	Runner.SelectMenu(kaiser, KEY_ACTION);
	Received(kaiser, "kaiser cancelled the unpause.");
	Assert.ClientMenu(kaiser, "->6. Unpause");
}

public void Test_PanelCancelIsGreyedWhenTheTimeIsUp() {
	Runner.Command("sm_etf2l_pause_length 6");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(1.6);
	Assert.ClientMenu(kaiser, "\n6. Cancel unpause\n");
	Assert.Equal(Runner.ClientMenuKeys(kaiser) & BIT_ACTION, 0, "key 6 does nothing");
}

public void Test_PanelShowsTheMatchPause() {
	Runner.Command("sm_etf2l_pause_length 60");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	PauseBy(kaiser);
	Assert.ClientMenu(kaiser, "Paused for 00:00 - Red, manual\n \nRed: paused once (00:00)\nBlue: no pause yet\n \n"
	                  ... "Time left: 01:00\n");
}

public void Test_PanelShowsWhatTheTeamsPaused() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Runner.Seconds(10.5);
	UnpauseNow();
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Red: paused once (00:10)\nBlue: no pause yet");
}

public void Test_PanelShowsTheBudgetsLeft() {
	Runner.Command("sm_etf2l_pause_manual_limit 2; sm_etf2l_pause_length_total 300");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	PauseBy(kaiser);
	Assert.ClientMenu(kaiser, "Red: 1 manual, 05:00 left\nBlue: 2 manual, 05:00 left");
}

public void Test_PanelShowsPausesOfBothKinds() {
	Runner.Command("sm_etf2l_pause_limit 2");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Red: 2 pause(s) left");
}

public void Test_PanelShowsAnEmptyBudgetAndGreysThePause() {
	Runner.Command("sm_etf2l_pause_manual_limit 0; sm_etf2l_pause_auto_limit 0");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "Red: no pause left");
	Assert.ClientMenu(kaiser, "\n6. No pause left\n");
	Assert.Equal(Runner.ClientMenuKeys(kaiser) & BIT_ACTION, 0, "key 6 does nothing");
}

public void Test_PanelAsksTheOpponents() {
	Runner.Command("sm_etf2l_pause_manual_limit 0; sm_etf2l_pause_agree 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "->6. Ask Blue for a pause");
	Runner.SelectMenu(kaiser, KEY_ACTION);
	Received(kaiser, "Red has no pause left and asks Blue for one");
	Assert.ClientMenu(kaiser, "Pause Request");
	Assert.ClientMenu(kaiser, "Asked for a pause, waiting for Blue.");
	Assert.Equal(Runner.ClientMenuKeys(kaiser) & BIT_ACTION, 0, "the asking team has no key 6");

	Runner.ClientCommand(zed, "sm_pause");
	Assert.ClientMenu(zed, "Red asks for a pause!\n \nAt least 1 more Blue player(s) need to accept (00:20)");
	Runner.ClientCommand(tobi, "sm_pause");
	Assert.ClientMenu(tobi, "Red asks Blue for a pause.");

	Runner.SelectMenu(zed, KEY_ACTION);
	Received(kaiser, "zed agrees to the pause (1 of 1).");
	Runner.Frames(1);
	Assert.True(g_Paused, "paused by agreement");
}

public void Test_PanelShowsTheWaitBeforeTheNextAsk() {
	Runner.Command("sm_etf2l_pause_manual_limit 0; sm_etf2l_pause_agree 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	Runner.ClientCommand(kaiser, "pause");
	Runner.Seconds(20.5);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "\n6. Ask Blue again in 00:40\n");
}

public void Test_PanelHasNoActionForSpectatorsInAMatch() {
	StartMatch();
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.ClientCommand(tobi, "sm_pause");
	MenuLacks(tobi, "6.");
}

public void Test_PanelHasNoActionWithPausableZero() {
	Runner.Command("sv_pausable 0");
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_pause");
	MenuLacks(kaiser, "6.");
}

public void Test_PanelHasNoOptOutWithoutTheAutomaticPause() {
	Runner.Command("sm_etf2l_pause_auto 0");
	int kaiser = Player("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_pause");
	MenuLacks(kaiser, "Automatic pause if I disconnect");
}

public void Test_PanelCountsTheReadyPlayers() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Player("oldgreg", TEAM_RED);
	Player("zed", TEAM_BLU);
	Player("mirai", TEAM_BLU);
	PauseBy(kaiser);
	Assert.ClientMenu(kaiser, "Ready: 0 Red, 0 Blue (0 of 4)");
	Assert.ClientMenu(kaiser, "->6. [ ] Ready to continue");
	Runner.SelectMenu(kaiser, KEY_ACTION);
	Assert.ClientMenu(kaiser, "Waiting for: oldgreg, zed, mirai");
	Assert.ClientMenu(kaiser, "->6. [X] Ready to continue");
}

public void Test_PanelTakesTheReadyBack() {
	ReadyVoteMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	PauseBy(kaiser);
	Runner.SelectMenu(kaiser, KEY_ACTION);
	Runner.SelectMenu(kaiser, KEY_ACTION);
	Received(kaiser, "kaiser is no longer ready (0 of 2).");
	Assert.ClientMenu(kaiser, "->6. [ ] Ready to continue");
}

public void Test_PanelResetNeedsTwoPresses() {
	Runner.Command("sm_etf2l_pause_manual_limit 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int referee = Admin("referee", TEAM_SPECTATOR);
	Runner.ClientCommand(referee, "sm_pause");
	Assert.ClientMenu(referee, "->7. Reset budgets");
	Runner.SelectMenu(referee, KEY_RESET);
	Assert.ClientMenu(referee, "->7. Really reset? (7 again)");
	NotReceived(kaiser, "gave both teams all their pauses back.");
	Runner.SelectMenu(referee, KEY_RESET);
	Received(kaiser, "referee gave both teams all their pauses back.");
}

public void Test_PanelResetDisarmsAfterFiveSeconds() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int referee = Admin("referee", TEAM_SPECTATOR);
	Runner.ClientCommand(referee, "sm_pause");
	Runner.SelectMenu(referee, KEY_RESET);
	Runner.Seconds(6.1);
	Assert.ClientMenu(referee, "->7. Reset budgets");
	Runner.SelectMenu(referee, KEY_RESET);
	NotReceived(kaiser, "gave both teams all their pauses back.");
}

public void Test_PanelResetOnlyForRefereesInAMatch() {
	int referee = Admin("referee", TEAM_SPECTATOR);
	Runner.ClientCommand(referee, "sm_pause");
	MenuLacks(referee, "Reset budgets");
	StartMatch();
	int zed = Admin("zed", TEAM_RED);
	Runner.ClientCommand(zed, "sm_pause");
	MenuLacks(zed, "Reset budgets");
}

public void Test_PanelIsForPlayersInTheGameOnly() {
	char output[256];
	Runner.CommandOutput(output, sizeof(output), "sm_pause");
	Assert.StrContains(output, "The pause panel is shown to players in the game only.");
}
