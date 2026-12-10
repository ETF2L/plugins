/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The checklist: sm_etf2l_preflight as text and as a panel, the subcommand
 * and the menu entry of the etf2l plugin.
 */

public void Test_ConsoleGetsTheChecklistOfBothTeams() {
	PrepareServer();
	ConnectRecordingPlayer("kaiser", TEAM_RED);
	int numlocked = ConnectPlayer("numlocked", TEAM_BLU, "0");
	ChooseClass(numlocked);
	char output[OUTPUT_LENGTH];
	Checklist(output, sizeof(output));
	Assert.True(StrContains(output, "[ETF2L|Preflight] Preflight checks for both teams:") != -1, output);
	Assert.True(StrContains(output, "Player demos: ds_enable must be 2 or 3 for numlocked") != -1, output);
	Assert.True(StrContains(output, "\xE2\x9C\x93 ETF2L configs") != -1, output);
}

public void Test_PlayerGetsTheChecklistOfTheirTeam() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int numlocked = ConnectRecordingPlayer("numlocked", TEAM_BLU);
	g_Afk[numlocked] = true;
	Runner.ClientCommand(kaiser, "sm_preflight");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "Preflight checks for RED:");
	Assert.False(Runner.ClientReceived(kaiser, RunnerMessage_Console, "numlocked"), "BLU's players are not RED's");
}

public void Test_PlayerGetsThePanel() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	g_Afk[kaiser] = true;
	Runner.ClientCommand(kaiser, "sm_preflight");
	Assert.ClientMenu(kaiser, "Preflight checks");
	Assert.ClientMenu(kaiser, "Preflight checks for RED:");
	Assert.ClientMenu(kaiser, "->1. Player demos: OK");
	Assert.ClientMenu(kaiser, "->3. AFK players: FAILED");
	Assert.ClientMenu(kaiser, "->7. Refresh");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "AFK players: AFK: kaiser");
}

public void Test_SelectingACheckTellsWhatItFound() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	g_Afk[kaiser] = true;
	Runner.ClientCommand(kaiser, "sm_preflight");
	Runner.SelectMenu(kaiser, KEY_AFK);
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "AFK players: AFK: kaiser");
	Assert.ClientMenu(kaiser, "->3. AFK players: FAILED");
}

public void Test_PlayerCommandRunsTheChecksOnce() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int mike = ConnectRecordingPlayer("mike", TEAM_RED);
	int numlocked = ConnectRecordingPlayer("numlocked", TEAM_BLU);
	ForgetQueries();
	Runner.ClientCommand(kaiser, "sm_preflight");
	AssertQueriedOnce(kaiser);
	AssertQueriedOnce(mike);
	Assert.Equal(g_DsEnableQueries[numlocked], 0, "BLU's players are not RED's");
}

public void Test_SelectingACheckRunsTheChecksOnce() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	int mike = ConnectRecordingPlayer("mike", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_preflight");
	ForgetQueries();
	Runner.SelectMenu(kaiser, KEY_DEMO);
	AssertQueriedOnce(kaiser);
	AssertQueriedOnce(mike);
}

public void Test_RefreshRunsTheChecksAgain() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	g_Afk[kaiser] = true;
	Runner.ClientCommand(kaiser, "sm_preflight");
	g_Afk[kaiser] = false;
	Runner.SelectMenu(kaiser, KEY_REFRESH);
	Assert.ClientMenu(kaiser, "->3. AFK players: OK");
}

public void Test_ClientNotInGameYetGetsNothing() {
	PrepareServer();
	strcopy(g_CommandBeforeInGame, sizeof(g_CommandBeforeInGame), "sm_preflight");
	int kaiser = Runner.ConnectClient("kaiser");
	Assert.Equal(Runner.ClientMessageCount(kaiser), 0, "neither checklist nor panel");
}

public void Test_WarnOnlyModeIsShown() {
	PrepareServer();
	Runner.Command("sm_etf2l_preflight_enforce 0");
	AssertChecklistContains("Failed checks do not block the ready-up (sm_etf2l_preflight_enforce 0).");
}

public void Test_Etf2lSubcommandAndMenuEntry() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	char output[OUTPUT_LENGTH];
	Runner.CommandOutput(output, sizeof(output), "sm_etf2l preflight");
	Assert.True(StrContains(output, "Preflight checks for both teams:") != -1, output);
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "Preflight");
}

static void ForgetQueries() {
	for (int client = 1; client <= MaxClients; client++) {
		g_DsEnableQueries[client] = 0;
	}
}

static void AssertQueriedOnce(int client) {
	Assert.Equal(g_DsEnableQueries[client], 1, "ds_enable of client %d asked %d times", client,
	             g_DsEnableQueries[client]);
}

public void Test_SpectatorGetsTheChecklistOfBothTeams() {
	PrepareServer();
	ConnectRecordingPlayer("kaiser", TEAM_RED);
	int numlocked = ConnectRecordingPlayer("numlocked", TEAM_BLU);
	int mike = ConnectPlayer("mike", TEAM_SPECTATOR);
	g_Afk[numlocked] = true;
	Runner.ClientCommand(mike, "sm_preflight");
	Assert.ClientReceived(mike, RunnerMessage_Console, "Preflight checks for both teams:");
	Assert.ClientReceived(mike, RunnerMessage_Console, "AFK players: AFK: numlocked");
	Assert.ClientMenu(mike, "Preflight checks for both teams:");
}

public void Test_MenuEntryShowsThePanel() {
	PrepareServer();
	int kaiser = ConnectRecordingPlayer("kaiser", TEAM_RED);
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Preflight");
	Assert.ClientMenu(kaiser, "Preflight checks for RED:");
	Assert.ClientMenu(kaiser, "->7. Refresh");
}
