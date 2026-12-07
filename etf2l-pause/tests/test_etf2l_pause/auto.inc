/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The automatic pause for a missing player, its cooldown and the opt-out
 * cookie.
 */

public void Test_DisconnectPausesForTheTeam() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Assert.True(g_Paused, "paused at once");
	Received(kaiser, "[ETF2L|Pause] Game paused automatically: Red is missing a player.");
	Assert.ClientMenu(kaiser, "Paused for 00:00 - Red, automatic");
}

public void Test_TeamNameShowsAsWritten() {
	strcopy(g_TeamNames[TEAM_RED], sizeof(g_TeamNames[]), "{admin}x:smile:");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Received(kaiser, "[ETF2L|Pause] Game paused automatically: {admin}x:smile: is missing a player.");
}

public void Test_TimingOutPausesForTheTeam() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	Runner.MockNative("IsClientTimingOut", Mock_IsClientTimingOut);
	g_TimingOut[zed] = true;
	Runner.Seconds(0.6);
	Assert.True(g_Paused, "paused within half a second");
	Received(kaiser, "Game paused automatically: Blue is missing a player.");
}

public void Test_AutoOffPausesNothing() {
	Runner.Command("sm_etf2l_pause_auto 0");
	StartMatch();
	Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Assert.False(g_Paused);
}

public void Test_DisconnectOutsideAMatchPausesNothing() {
	Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Assert.False(g_Paused);
}

public void Test_SpectatorDisconnectPausesNothing() {
	StartMatch();
	int tobi = Player("tobi", TEAM_SPECTATOR);
	Runner.Disconnect(tobi);
	Runner.Frames(1);
	Assert.False(g_Paused);
}

public void Test_BotDisconnectPausesNothing() {
	StartMatch();
	int bot = Runner.ConnectBot("Bot01");
	Runner.SetClientTeam(bot, TEAM_RED);
	Runner.Disconnect(bot);
	Runner.Frames(1);
	Assert.False(g_Paused);
}

public void Test_PausableZeroPausesNothingAutomatically() {
	Runner.Command("sv_pausable 0");
	StartMatch();
	Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Assert.False(g_Paused);
}

public void Test_DisconnectWhilePausedPausesNothingAtTheUnpause() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	PauseBy(kaiser);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	UnpauseNow();
	Runner.Frames(5);
	Assert.False(g_Paused);
	NotReceived(kaiser, "Game paused automatically");
}

public void Test_CooldownAfterAnAutomaticPause() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	int zed = Player("zed", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	UnpauseNow();
	Runner.Seconds(10.0);
	Runner.Disconnect(zed);
	Runner.Frames(1);
	Assert.False(g_Paused, "within the cooldown");
	Received(kaiser, "No automatic pause for Red: cooldown, 00:50 left.");
}

public void Test_CooldownIsAnnouncedOnce() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	int zed = Player("zed", TEAM_RED);
	Runner.MockNative("IsClientTimingOut", Mock_IsClientTimingOut);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	UnpauseNow();
	for (int flap = 0; flap < 3; flap++) {
		g_TimingOut[zed] = true;
		Runner.Seconds(0.6);
		g_TimingOut[zed] = false;
		Runner.Seconds(0.6);
	}
	int announced = 0;
	char message[256];
	for (int index = 0; Runner.GetClientMessage(kaiser, index, message, sizeof(message)) != view_as<RunnerMessage>(-1);
	     index++) {
		if (StrContains(message, "No automatic pause for Red") != -1) {
			announced++;
		}
	}
	Assert.Equal(announced, 1, "the cooldown is told once");
}

public void Test_CooldownEnds() {
	Runner.Command("sm_etf2l_pause_auto_cooldown 5");
	StartMatch();
	Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	int zed = Player("zed", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	UnpauseNow();
	Runner.Seconds(5.5);
	Runner.Disconnect(zed);
	Runner.Frames(1);
	Assert.True(g_Paused, "after the cooldown");
}

public void Test_CooldownIsPerTeam() {
	StartMatch();
	Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	Player("mirai", TEAM_BLU);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	UnpauseNow();
	Runner.Disconnect(zed);
	Runner.Frames(1);
	Assert.True(g_Paused, "Blue has no cooldown");
}

public void Test_ManualPauseStartsNoCooldown() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	PauseBy(kaiser);
	UnpauseNow();
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Assert.True(g_Paused);
}

public void Test_AgreedPauseForAMissingPlayerStartsTheCooldown() {
	Runner.Command("sm_etf2l_pause_auto_limit 0; sm_etf2l_pause_agree 1");
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	int zed = Player("zed", TEAM_RED);
	int mirai = Player("mirai", TEAM_BLU);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Received(kaiser, "Red has no pause left and asks Blue for one");
	Runner.ClientCommand(mirai, "sm_agree");
	Runner.Frames(1);
	Assert.True(g_Paused, "agreed");
	UnpauseNow();
	Runner.Disconnect(zed);
	Runner.Frames(1);
	Received(kaiser, "No automatic pause for Red: cooldown");
}

public void Test_CooldownFollowsTheTeamThroughASwitchOfSides() {
	StartMatch();
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	UnpauseNow();
	g_TeamsSwitched = true;
	Runner.SetClientTeam(kaiser, TEAM_BLU);
	Runner.Disconnect(kaiser);
	Runner.Frames(1);
	Assert.False(g_Paused, "kaiser's team is in its cooldown as Blue");
}

public void Test_OptedOutPlayerPausesNothing() {
	StartMatch();
	Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	OptOutInPanel(oldgreg);
	Runner.Disconnect(oldgreg);
	Runner.Frames(1);
	Assert.False(g_Paused);
}

public void Test_OptOutIsStoredInTheCookie() {
	int kaiser = Player("kaiser", TEAM_RED);
	LoadCookies(kaiser, "");
	OptOutInPanel(kaiser);
	Assert.StrEqual(g_Cookie[kaiser], "1");
	Runner.SelectMenu(kaiser, KEY_OPT_OUT);
	Assert.StrEqual(g_Cookie[kaiser], "0", "ticked again");
}

public void Test_OptOutIsReadFromTheCookie() {
	int kaiser = Player("kaiser", TEAM_RED);
	LoadCookies(kaiser, "1");
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "->8. [ ] Automatic pause if I disconnect");
}

public void Test_ChoiceBeforeTheCookiesWinsOverTheStoredOne() {
	int kaiser = Player("kaiser", TEAM_RED);
	OptOutInPanel(kaiser);
	Assert.Equal(g_CookieSets[kaiser], 0, "nothing stored before the cookies are loaded");
	LoadCookies(kaiser, "0");
	Assert.StrEqual(g_Cookie[kaiser], "1", "stored once they are");
	Runner.SelectMenu(kaiser, KEY_ZERO);
	Runner.ClientCommand(kaiser, "sm_pause");
	Assert.ClientMenu(kaiser, "->8. [ ] Automatic pause if I disconnect");
}
