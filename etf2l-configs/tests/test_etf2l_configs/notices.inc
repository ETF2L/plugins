/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the notices to admins about updates and repairs.
 */

// ---------------------------------------------------------------- notices

public void Test_AdminSeenForTheFirstTimeIsToldNothing() {
	Settle();
	ReleaseUpdate();
	SyncNow();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	Settle();
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "were updated"), "no notice");
}

public void Test_OnlineAdminIsToldTheCommitsOfAnUpdate() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	ReleaseUpdate();
	SyncNow();
	Assert.ClientReceived(admin, RunnerMessage_Chat, PREFIX ... "The ETF2L configs were updated on");
	Assert.ClientReceived(admin, RunnerMessage_Chat, PREFIX ... "30 Oct: fixed issue with bumper cart spells");
	Assert.ClientReceived(admin, RunnerMessage_Chat, PREFIX ... "4 Oct: koth: tournament mode timer");
	Assert.ClientReceived(admin, RunnerMessage_Chat, PREFIX ... "27 Sep: whitelists");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "readme"), "a commit outside configs/ is left out");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "season 54"), "the commit told before is left out");
}

public void Test_UpdateNoticeAndLogShowTheCodesOfACommitAsText() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	AddFileCommit("{red}:star: spells", TIME_OCT_30, "etf2l.cfg", "// etf2l.cfg, version 6\n");
	ReleaseUpdate();
	SyncNow();
	Assert.ClientReceived(admin, RunnerMessage_Chat, ": {red}:star: spells");
	Assert.True(LogHas("change of 2026-10-30: {red}:star: spells"), "logged");
}

public void Test_OfflineAdminIsToldAtTheNextLogin() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	Runner.Disconnect(admin);
	ReleaseUpdate();
	SyncNow();
	admin = Runner.ConnectClient("mirai", ADMIN_STEAM_ID);
	Settle();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "4 Oct: koth: tournament mode timer");
}

public void Test_AdminWhoJoinsBeforeTheRepositoryOpensIsToldOnceItOpens() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	Runner.Disconnect(admin);
	ReleaseUpdate();
	SyncNow();
	g_OpenFails = true;
	Runner.Command("sm plugins reload etf2l-configs");
	Settle();
	admin = Runner.ConnectClient("mirai", ADMIN_STEAM_ID);
	Settle();
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "were updated"), "not told without the repository");
	g_OpenFails = false;
	Runner.Seconds(61.0);
	Settle();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "4 Oct: koth: tournament mode timer");
}

public void Test_AdminIsToldOnlyOnce() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	ReleaseUpdate();
	SyncNow();
	Runner.Disconnect(admin);
	admin = Runner.ConnectClient("mirai", ADMIN_STEAM_ID);
	Settle();
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "were updated"), "not told again");
}

public void Test_PlayersWithoutTheGenericFlagAreNotTold() {
	Settle();
	int player = ConnectAdmin("zed", PLAYER_STEAM_ID, ADMFLAG_CONFIG);
	ReleaseUpdate();
	SyncNow();
	Assert.False(Runner.ClientReceived(player, RunnerMessage_Chat, "were updated"), "no notice");
}

public void Test_NoticeOverrideDecidesWhoIsTold() {
	AddCommandOverride("etf2l_configs_notice", Override_Command, ADMFLAG_CUSTOM1);
	Settle();
	int generic = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	int custom = ConnectAdmin("zed", PLAYER_STEAM_ID, ADMFLAG_CUSTOM1);
	ReleaseUpdate();
	SyncNow();
	Assert.False(Runner.ClientReceived(generic, RunnerMessage_Chat, "were updated"), "the generic flag is not enough");
	Assert.ClientReceived(custom, RunnerMessage_Chat, "were updated");
}

public void Test_LongUpdateListsFiveCommitsInChatAndAllInTheConsole() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	AddFileCommit("6v6 golden cap", TIME_OCT_30 + 3600, "etf2l_6v6.cfg", "// 2\n");
	AddFileCommit("9v9 golden cap", TIME_OCT_30 + 7200, "etf2l_9v9.cfg", "// 2\n");
	AddFileCommit("ultiduo golden cap", TIME_OCT_30 + 10800, "etf2l_ultiduo.cfg", "// 2\n");
	ReleaseUpdate();
	SyncNow();
	Assert.ClientReceived(admin, RunnerMessage_Chat, "30 Oct: ultiduo golden cap");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "4 Oct: koth: tournament mode timer");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "27 Sep: whitelists"), "the sixth not in chat");
	Assert.ClientReceived(admin, RunnerMessage_Chat, "... and 1 more, see your console.");
	Assert.ClientReceived(admin, RunnerMessage_Console, "The ETF2L configs were updated on ");
	Assert.ClientReceived(admin, RunnerMessage_Console, "  27 Sep: whitelists");
}

public void Test_UpdateChangingNoManagedFileIsNotTold() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	Commit first;
	g_Commits.GetArray(0, first);
	StringMap files = first.files.Clone();
	files.SetString("cp_badlands.cfg", "// cp_badlands.cfg, version 6\n");
	AddCommit("badlands", TIME_OCT_30, files, true);
	ReleaseUpdate();
	SyncNow();
	Assert.True(LogHas("ETF2L configs updated from"), "the update is logged");
	Assert.False(Runner.ClientReceived(admin, RunnerMessage_Chat, "were updated"), "nobody is told");
}

public void Test_RepairIsToldToAdmins() {
	Settle();
	int admin = ConnectAdmin("mirai", ADMIN_STEAM_ID, ADMFLAG_GENERIC);
	ChangeDeployed("etf2l_6v6.cfg", "sv_cheats 1\n");
	SyncNow();
	Assert.ClientReceived(admin, RunnerMessage_Chat,
	                      PREFIX ... "ETF2L configs had been changed on the server and were replaced with ETF2L's: "
	                      ... "etf2l_6v6.cfg");
}
