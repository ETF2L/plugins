/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The ready-up gate.
 */

public void Test_TeamReadyUpAsksForward() {
	int kaiser = ConnectReadyPlayer(false);
	Runner.ClientCommand(kaiser, "tournament_readystate 1");
	Assert.Equal(g_ReadyUpCount, 1, "asked");
	Assert.Equal(g_LastReadyClient, kaiser, "the player");
	Assert.Equal(g_LastReadyTeam, TEAM_RED, "the player's color");
	Assert.False(g_LastIsPlayerReady, "the team readies up");
	Assert.Equal(g_GameReadyCommands, 1, "the game readies the team");
}

public void Test_BlockedTeamReadyUpNeverReachesGame() {
	int kaiser = ConnectReadyPlayer(false);
	g_BlockReadyUp = true;
	Runner.ClientCommand(kaiser, "tournament_readystate 1");
	Assert.Equal(g_GameReadyCommands, 0, "blocked");
	AssertEtf2lLogContains("Ready-up of RED by kaiser blocked");
}

public void Test_BlockedPlayerReadyUpNeverReachesGame() {
	int kaiser = ConnectReadyPlayer(true);
	g_BlockReadyUp = true;
	Runner.ClientCommand(kaiser, "tournament_player_readystate 1");
	Assert.Equal(g_ReadyUpCount, 1, "asked");
	Assert.True(g_LastIsPlayerReady, "the player readies up");
	Assert.Equal(g_GameReadyCommands, 0, "blocked");
	AssertEtf2lLogContains("Player ready-up of kaiser (RED) blocked");
}

public void Test_BlockedReadyUpLogsTheNameAsWritten() {
	ConnectReadyPlayer(false);
	int faker = Runner.ConnectClient("{admin}x:smile:");
	Runner.SetClientTeam(faker, TEAM_RED);
	g_BlockReadyUp = true;
	Runner.ClientCommand(faker, "tournament_readystate 1");
	AssertEtf2lLogContains("Ready-up of RED by {admin}x:smile: blocked");
}

public void Test_UnreadyingIsNotAsked() {
	int kaiser = ConnectReadyPlayer(false);
	g_BlockReadyUp = true;
	g_TeamReady[TEAM_RED] = true;
	Runner.ClientCommand(kaiser, "tournament_readystate 0");
	Assert.Equal(g_ReadyUpCount, 0, "not asked");
	Assert.Equal(g_GameReadyCommands, 1, "the game unreadies the team");
}

public void Test_ReadyUpTheGameIgnoresIsNotAsked() {
	int kaiser = ConnectReadyPlayer(false);
	Runner.ClientCommand(kaiser, "tournament_player_readystate 1");
	Assert.Equal(g_ReadyUpCount, 0, "not asked for a player ready-up in team ready mode");
	g_TeamReady[TEAM_RED] = true;
	Runner.ClientCommand(kaiser, "tournament_readystate 1");
	Assert.Equal(g_ReadyUpCount, 0, "not asked for a team already ready");
	g_TeamReady[TEAM_RED] = false;
	g_InWaitingForPlayers = false;
	Runner.ClientCommand(kaiser, "tournament_readystate 1");
	Assert.Equal(g_ReadyUpCount, 0, "not asked once the match is underway");
}
