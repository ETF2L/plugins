/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The commands and who may run them.
 */

public void Test_SubcommandOfEtf2lWritesTheReport() {
	Runner.Command("sm_etf2l feedback");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("# etf2l-feedback report");
}

public void Test_NoHashesOptionIsAccepted() {
	Runner.Command("sm_etf2l_feedback --no-hashes");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("# etf2l-feedback report");
}

public void Test_RootAdminGetsThePathOnly() {
	int admin = ConnectAdmin("kaiser", ADMFLAG_ROOT);
	Runner.ClearConsole();
	Runner.ClientCommand(admin, "sm_etf2l_feedback");
	Assert.ClientReceived(admin, RunnerMessage_Console, "Writing the report to addons/sourcemod/logs/etf2l_feedback_");
	Runner.Frames(WRITE_FRAMES);
	Assert.ClientReceived(admin, RunnerMessage_Chat, "Report written to addons/sourcemod/logs/etf2l_feedback_");
	Assert.ConsoleNotContains("# etf2l-feedback report", "the report is not printed for a player");
	char report[REPORT_LENGTH];
	Assert.True(ReadReportFile(report, sizeof(report)), "no report file in logs/");
}

public void Test_AdminWithoutRootIsRefused() {
	int admin = ConnectAdmin("mirai", ADMFLAG_GENERIC | ADMFLAG_CONFIG);
	Runner.ClientCommand(admin, "sm_etf2l_feedback");
	Runner.ClientCommand(admin, "sm_etf2l feedback");
	Runner.Frames(WRITE_FRAMES);
	char report[REPORT_LENGTH];
	Assert.False(ReadReportFile(report, sizeof(report)), "a report was written");
}

public void Test_OneReportAtATime() {
	Runner.Command("sm_etf2l_feedback");
	Runner.Command("sm_etf2l_feedback");
	Assert.ConsoleContains("A report is being written already, try again in a moment.");
	Runner.Frames(WRITE_FRAMES);
	Runner.ClearConsole();
	Runner.Command("sm_etf2l_feedback");
	Assert.ConsoleNotContains("A report is being written already", "the next report may start once one is written");
}
