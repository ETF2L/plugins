/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What the report holds, from the server console.
 */

public void Test_ReportHasEverySection() {
	Runner.Command("sm_etf2l_feedback");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("# etf2l-feedback report");
	Assert.ConsoleContains("## Versions and platform");
	Assert.ConsoleContains("## Game version");
	Assert.ConsoleContains("## Plugins");
	Assert.ConsoleContains("## Plugins that failed to load");
	Assert.ConsoleContains("## Extensions");
	Assert.ConsoleContains("## sm exts list");
	Assert.ConsoleContains("## ETF2L cvars");
	Assert.ConsoleContains("## ETF2L state");
	Assert.ConsoleContains("## Last 50 lines of addons/sourcemod/logs/etf2l_");
	Assert.ConsoleContains("## Last 50 lines of addons/sourcemod/logs/errors_");
	Assert.ConsoleContains("```text");
}

public void Test_ReportGoesToAFileToo() {
	Runner.Command("sm_etf2l_feedback");
	Assert.ConsoleContains("Writing the report to addons/sourcemod/logs/etf2l_feedback_", "the answer comes at once");
	Assert.ConsoleNotContains("# etf2l-feedback report", "the report comes after the command");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("Report written to addons/sourcemod/logs/etf2l_feedback_");
	char report[REPORT_LENGTH];
	Assert.True(ReadReportFile(report, sizeof(report)), "no report file in logs/");
	Assert.StrContains(report, "# etf2l-feedback report");
	Assert.StrContains(report, "## ETF2L state");
}

public void Test_VersionsAndPlatform() {
	Runner.Command("sm_etf2l_feedback");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("SourceMod:      1.12");
	Assert.ConsoleContains("Map:            ");
	Assert.ConsoleContains("Platform:       ");
	Assert.ConsoleNotContains("Platform:       unknown", "the gamedata tells the platform");
}

public void Test_LoadedPluginsAreListedWithoutHashes() {
	Runner.Command("sm_etf2l_feedback");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("etf2l-feedback.smx [running] \"ETF2L Feedback\"");
	Assert.ConsoleContains("etf2l.smx [running]");
	Assert.ConsoleContains(", sha256 -", "without smcrypto no file has a SHA-256");
}

public void Test_ProtectedAndSecretCvarsAreMasked() {
	Runner.Command("sm_etf2l_feedback");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("sm_etf2l_test_secret \"<set>\"");
	Assert.ConsoleContains("sm_etf2l_test_empty \"<empty>\"");
	Assert.ConsoleContains("sm_etf2l_sourcetv_demostf_apikey \"<set>\"");
	Assert.ConsoleNotContains("hunter2");
	Assert.ConsoleNotContains("a1b2c3");
}

public void Test_PlainCvarsShowTheirValue() {
	Runner.Command("sm_etf2l_feedback");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("sm_etf2l_test_plain \"cp_sunshine\"");
	Assert.ConsoleContains("sm_etf2l_log_level \"");
}

public void Test_StateOfTheOtherPlugins() {
	Runner.Command("sm_etf2l_feedback");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("etf2l:                  running");
	Assert.ConsoleContains("etf2l-tournament-state: not loaded");
	Assert.ConsoleContains("etf2l-api:              not loaded");
}

public void Test_LogTailHasTheLastFiftyLines() {
	AppendToSharedLog(60);
	Runner.Command("sm_etf2l_feedback");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("test entry 060");
	Assert.ConsoleContains("test entry 011");
	Assert.ConsoleNotContains("test entry 010");
}

public void Test_MissingLogIsNamed() {
	Runner.Command("sm_etf2l_feedback");
	Runner.Frames(WRITE_FRAMES);
	Assert.ConsoleContains("(no file addons/sourcemod/logs/errors_");
}

public void Test_ConsoleOutputOfCommandsIsCaptured() {
	Runner.Command("sm_etf2l_feedback");
	Runner.Frames(WRITE_FRAMES);
	char report[REPORT_LENGTH];
	Assert.True(ReadReportFile(report, sizeof(report)), "no report file in logs/");
	Assert.StrContains(report, "## sm exts list\n\n```text\n[SM] Displaying");
	Assert.StrContains(report, "Getopt (1.0.0)");
}
