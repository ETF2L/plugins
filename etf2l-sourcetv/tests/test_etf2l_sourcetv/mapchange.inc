/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the map change wait, with and without SourceTV viewers, and of the
 * SourceTV slot.
 */

// -------------------------------------------------------- map change wait

public void Test_ChangelevelDuringAMatchWaitsForTvDelay() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Assert.ClientReceived(player, RunnerMessage_Chat,
	                      "Changing map to " ... OTHER_MAP ... " in 10 seconds, waiting for SourceTV");
	Runner.Seconds(9.5);
	AssertMap("cp_badlands", "held back");
	Runner.Seconds(1.0);
	AssertMap(OTHER_MAP, "changed once SourceTV caught up");
}

public void Test_HeldMapChangeShowsTheMapAsWritten() {
	WriteTextFile("maps/{admin}x:smile:.bsp", "VBSP");
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	Runner.Command("changelevel \"{admin}x:smile:\"");
	Assert.ClientReceived(player, RunnerMessage_Chat, "Changing map to {admin}x:smile: in 10 seconds");
}

public void Test_ChangelevelWithoutAMatchIsNotHeld() {
	ConnectSourceTV();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Frames(1);
	AssertMap(OTHER_MAP, "changed at once");
}

public void Test_ChangelevelAfterTheMatchWaitsTheRestOfTheDelay() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	FireMatchEnd(true);
	Runner.Seconds(5.0);
	Runner.Command("changelevel " ... OTHER_MAP);
	Assert.ClientReceived(player, RunnerMessage_Chat, "Changing map to " ... OTHER_MAP ... " in 7 seconds");
}

public void Test_ChangelevelLongAfterTheMatchIsNotHeld() {
	ConnectSourceTV();
	StartMatchRecording();
	FireMatchEnd(true);
	Runner.Seconds(12.5);
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Frames(1);
	AssertMap(OTHER_MAP, "SourceTV caught up already");
}

public void Test_ChangelevelWithoutSourceTVIsNotHeld() {
	g_InMatch = true;
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Frames(1);
	AssertMap(OTHER_MAP, "nothing to wait for");
}

public void Test_ChangelevelIsNotHeldWithWaitMapChangeOff() {
	ConnectSourceTV();
	SetCvar("sm_etf2l_sourcetv_wait_mapchange", "0");
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Frames(1);
	AssertMap(OTHER_MAP, "not held back");
}

public void Test_ChangelevelWithoutSourceTVViewersIsNotHeld() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	g_SourceTVViewers = 0;
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Assert.ClientReceived(player, RunnerMessage_Chat,
	                      "Nobody is watching SourceTV, changing map to " ... OTHER_MAP ... " now");
	Runner.Frames(1);
	AssertMap(OTHER_MAP, "nobody to wait for");
}

public void Test_WaitEndsWhenTheLastSourceTVViewerLeaves() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Seconds(2.5);
	AssertMap("cp_badlands", "held back while someone watches");
	g_SourceTVViewers = 0;
	Runner.Seconds(1.0);
	Assert.ClientReceived(player, RunnerMessage_Chat,
	                      "The last SourceTV viewer left, changing map to " ... OTHER_MAP ... " now");
	Runner.Frames(1);
	AssertMap(OTHER_MAP, "changed once the last viewer left");
}

public void Test_ChangelevelWithoutSourceTVViewersIsHeldWithCountViewersOff() {
	ConnectSourceTV();
	SetCvar("sm_etf2l_sourcetv_count_viewers", "0");
	g_SourceTVViewers = 0;
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Seconds(2.5);
	AssertMap("cp_badlands", "held back without counting viewers");
}

public void Test_ChangelevelIsHeldWithoutSourceTVManager() {
	ConnectSourceTV();
	g_SourceTVViewers = 0;
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Seconds(2.5);
	AssertMap("cp_badlands", "viewers unknown without SourceTV Manager");
}

public void Test_SecondChangelevelReplacesTheTarget() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Seconds(3.1);
	Runner.Command("changelevel " ... THIRD_MAP);
	Assert.ClientReceived(player, RunnerMessage_Chat, "Changing map to " ... THIRD_MAP ... " instead, in 7 seconds");
	Runner.Seconds(7.5);
	AssertMap(THIRD_MAP, "the second target");
}

public void Test_LastSecondsCountDownInTheHintBox() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.Seconds(4.5);
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Hint, "Changing map in"), "not before the last five");
	Runner.Seconds(1.0);
	Assert.ClientReceived(player, RunnerMessage_Hint, "Changing map in 5 seconds...");
}

public void Test_MapChangeNowChangesAtOnce() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.ClientCommand(admin, "sm_record mapchange now");
	Runner.Frames(2);
	AssertMap(OTHER_MAP, "changed now");
}

public void Test_MapChangeCancelKeepsTheMap() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.ClientCommand(admin, "sm_record mapchange cancel");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Map change to " ... OTHER_MAP ... " cancelled");
	Runner.Seconds(11.0);
	AssertMap("cp_badlands", "cancelled");
}

public void Test_MapChangeWithoutAWaitSaysSo() {
	int admin = ConnectAdmin();
	Runner.ClientCommand(admin, "sm_record mapchange now");
	Assert.ClientReceived(admin, RunnerMessage_Any, "No map change is waiting for SourceTV");
}

public void Test_MapChangeIsForAdmins() {
	ConnectSourceTV();
	int player = ConnectPlayer();
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.ClientCommand(player, "sm_record mapchange now");
	Runner.Frames(2);
	Assert.ClientReceived(player, RunnerMessage_Any, "You need to be admin to control the map change");
	AssertMap("cp_badlands", "still waiting");
}

public void Test_StatusShowsTheWaitingMapChange() {
	ConnectSourceTV();
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	char output[1024];
	Runner.CommandOutput(output, sizeof(output), "sm_record status");
	Assert.StrContains(output, "Changing map to " ... OTHER_MAP ... " in 10 seconds");
}

public void Test_MenuOffersToEndTheMapChangeWait() {
	ConnectSourceTV();
	int admin = ConnectAdmin();
	StartMatchRecording();
	Runner.Command("changelevel " ... OTHER_MAP);
	Runner.ClientCommand(admin, "sm_record");
	Assert.ClientMenu(admin, "Change the map now");
	Runner.SelectMenuItem(admin, "Cancel the map change");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Map change to " ... OTHER_MAP ... " cancelled");
}

public void Test_DelayMapChangeProtectIsKeptOff() {
	ConVar protect = FindConVar("tv_delaymapchange_protect");
	Assert.False(protect.BoolValue, "turned off at the start");
	protect.SetInt(1);
	Assert.False(protect.BoolValue, "turned off again");
}

// ------------------------------------------------------- the SourceTV slot

public void Test_TvEnableOnAnEmptyServerReloadsTheMap() {
	FindConVar("tv_enable").SetInt(0);
	FindConVar("tv_enable").SetInt(1);
	Assert.Equal(g_MapStarts, 1);
	Runner.Seconds(1.5);
	Assert.Equal(g_MapStarts, 2, "the map is reloaded");
	AssertMap("cp_badlands", "the same map");
}

public void Test_TvEnableWithAPlayerDoesNotReload() {
	ConnectPlayer();
	FindConVar("tv_enable").SetInt(0);
	FindConVar("tv_enable").SetInt(1);
	Runner.Seconds(1.5);
	Assert.Equal(g_MapStarts, 1);
}

public void Test_TvEnableWithTheSourceTVBotDoesNotReload() {
	ConnectSourceTV();
	FindConVar("tv_enable").SetInt(0);
	FindConVar("tv_enable").SetInt(1);
	Runner.Seconds(1.5);
	Assert.Equal(g_MapStarts, 1);
}

public void Test_TvEnableTurnedOffAgainCancelsTheReload() {
	FindConVar("tv_enable").SetInt(0);
	FindConVar("tv_enable").SetInt(1);
	FindConVar("tv_enable").SetInt(0);
	Runner.Seconds(1.5);
	Assert.Equal(g_MapStarts, 1);
}

public void Test_FixSlotOffDoesNotReload() {
	SetCvar("sm_etf2l_sourcetv_fix_slot", "0");
	FindConVar("tv_enable").SetInt(0);
	FindConVar("tv_enable").SetInt(1);
	Runner.Seconds(1.5);
	Assert.Equal(g_MapStarts, 1);
}
