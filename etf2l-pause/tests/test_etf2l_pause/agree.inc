/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The agreement vote of a team without a pause left.
 */

static void AskForAgreement(int asking) {
	Runner.Command("sm_etf2l_pause_manual_limit 0; sm_etf2l_pause_agree 1");
	StartMatch();
	Runner.ClientCommand(asking, "pause");
}

public void Test_TeamWithoutPausesAsksItsOpponents() {
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	AskForAgreement(kaiser);
	Assert.False(g_Paused, "not paused yet");
	Received(kaiser,
	         "Red has no pause left and asks Blue for one: 1 of their players must say !agree within 20 seconds.");
}

public void Test_AgreementNeedsTheMinimumOfPlayers() {
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	int mirai = Player("mirai", TEAM_BLU);
	Player("tobi", TEAM_BLU);
	Runner.Command("sm_etf2l_pause_agree_min 2");
	AskForAgreement(kaiser);
	Received(kaiser, "2 of their players must say !agree");
	Runner.ClientCommand(zed, "sm_agree");
	Received(kaiser, "zed agrees to the pause (1 of 2).");
	Runner.Frames(1);
	Assert.False(g_Paused, "one is not enough");
	Runner.ClientCommand(mirai, "sm_agree");
	Runner.Frames(1);
	Assert.True(g_Paused, "paused by agreement");
	Received(kaiser, "[ETF2L|Pause] Blue agreed to a pause for Red. Game paused.");
}

public void Test_AgreedPauseCostsNothing() {
	Runner.Command("sm_etf2l_pause_length_total 10");
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	AskForAgreement(kaiser);
	Runner.ClientCommand(zed, "sm_agree");
	Runner.Frames(1);
	Assert.ClientMenu(kaiser, "Paused for 00:00 - agreed for Red");
	NotReceived(kaiser, "at the latest");
	Runner.Seconds(15.0);
	Assert.True(g_Paused, "the team's time does not end it");
}

public void Test_AgreementFailsAfterTwentySeconds() {
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	AskForAgreement(kaiser);
	Runner.Seconds(19.5);
	NotReceived(kaiser, "did not agree");
	Runner.Seconds(1.0);
	Received(kaiser, "Blue did not agree to a pause for Red.");
	Assert.False(g_Paused);
}

public void Test_TeamAsksAgainOnlyAfterAMinute() {
	int kaiser = Player("kaiser", TEAM_RED);
	Player("zed", TEAM_BLU);
	AskForAgreement(kaiser);
	Runner.Seconds(21.0);
	Runner.ClientCommand(kaiser, "pause");
	Received(kaiser, "Your team has no pause left and can ask the other team again in 39 seconds.");
	Runner.Seconds(39.5);
	Runner.ClearClientMessages(kaiser);
	Runner.ClientCommand(kaiser, "pause");
	Received(kaiser, "Red has no pause left and asks Blue for one");
}

public void Test_OnlyOneAgreementVoteRunsAtATime() {
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	AskForAgreement(kaiser);
	Runner.ClientCommand(zed, "pause");
	Received(zed, "A pause is being voted on already.");
}

public void Test_NobodyToAskForAgreement() {
	int kaiser = Player("kaiser", TEAM_RED);
	AskForAgreement(kaiser);
	Received(kaiser, "Your team has no pause left and there is nobody on the other team to ask.");
}

public void Test_AgreeWithoutAVoteSaysSo() {
	int zed = Player("zed", TEAM_BLU);
	Runner.ClientCommand(zed, "sm_agree");
	Assert.ClientReceived(zed, RunnerMessage_Any, "There is no pause for you to agree to.");
}

public void Test_AskingTeamCannotAgree() {
	int kaiser = Player("kaiser", TEAM_RED);
	int oldgreg = Player("oldgreg", TEAM_RED);
	Player("zed", TEAM_BLU);
	AskForAgreement(kaiser);
	Runner.ClientCommand(oldgreg, "sm_agree");
	Assert.ClientReceived(oldgreg, RunnerMessage_Any, "There is no pause for you to agree to.");
	Runner.Frames(1);
	Assert.False(g_Paused);
}

public void Test_AgreementEndsWhenSomeoneElsePauses() {
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	AskForAgreement(kaiser);
	Runner.Command("pause");
	Runner.Frames(1);
	Runner.ClientCommand(zed, "sm_agree");
	Assert.ClientReceived(zed, RunnerMessage_Any, "There is no pause for you to agree to.");
}

public void Test_AgreementEndsWithTheMatch() {
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	AskForAgreement(kaiser);
	g_RoundState = ROUND_GAME_OVER;
	Runner.Frames(1);
	Runner.ClientCommand(zed, "sm_agree");
	Assert.ClientReceived(zed, RunnerMessage_Any, "There is no pause for you to agree to.");
	Assert.False(g_Paused, "no pause after the match");
}

public void Test_AgreementEndsWhenTurnedOff() {
	int kaiser = Player("kaiser", TEAM_RED);
	int zed = Player("zed", TEAM_BLU);
	AskForAgreement(kaiser);
	Runner.Command("sm_etf2l_pause_agree 0");
	Runner.ClientCommand(zed, "sm_agree");
	Assert.ClientReceived(zed, RunnerMessage_Any, "There is no pause for you to agree to.");
	Runner.Seconds(21.0);
	Assert.False(g_Paused, "no pause after the change");
	NotReceived(kaiser, "did not agree");
}
