/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of what the plugin configures: colors.cfg, the log levels, and the
 * phrases in German.
 */
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - tests the message stocks with literal text

// ---------------------------------------------------------------- colors

public void Test_RolesHaveTheirBuiltInColors() {
	Assert.Equal(ETF2L_GetRoleCount(), ROLE_COUNT);
	static const char roles[][][] = {
		{"etf2l", "5B7BB0"}, {"value", "DA790B"}, {"highlight", "99CCFF"}, {"success", "9EC34F"},
		{"warning", "FFB000"}, {"error", "FF4040"}, {"muted", "AAAAAA"}, {"admin", "D4A0FF"},
		{"red", "FF3F3F"}, {"blu", "99CCFF"}, {"spectator", "CCCCCC"},
	};
	for (int i = 0; i < sizeof(roles); i++) {
		char role[ETF2L_ROLE_LENGTH];
		ETF2L_GetRoleAt(i, role, sizeof(role));
		Assert.StrEqual(role, roles[i][0]);
		char color[ETF2L_COLOR_LENGTH];
		Assert.True(ETF2L_GetRoleColor(role, color, sizeof(color)), "the role %s", role);
		Assert.StrEqual(color, roles[i][1], "the color of %s", role);
	}
}

public void Test_UnknownRoleHasNoColor() {
	char color[ETF2L_COLOR_LENGTH];
	Assert.False(ETF2L_LookupRoleColor("nope", color, sizeof(color)));
	Assert.False(ETF2L_GetDefaultRoleColor("nope", color, sizeof(color)));
}

public void Test_ColorsCfgChangesRolesAtTheNextMap() {
	WriteColors("\"Colors\"\n{\n\t\"highlight\"\t\"#123456\"\n\t\"etf2l\"\t\"abcdef\"\n}\n");
	Runner.ChangeMap("cp_process_final");
	char color[ETF2L_COLOR_LENGTH];
	ETF2L_GetRoleColor("highlight", color, sizeof(color));
	Assert.StrEqual(color, "123456", "with #");
	ETF2L_GetRoleColor("etf2l", color, sizeof(color));
	Assert.StrEqual(color, "abcdef", "without #");
	ETF2L_GetRoleColor("value", color, sizeof(color));
	Assert.StrEqual(color, "DA790B", "a role the file leaves out keeps its color");
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2L_PrintToChat(kaiser, "{highlight}hi");
	char chat[256];
	GetLastChat(kaiser, chat, sizeof(chat));
	Assert.StrEqual(chat, "\x01\x07abcdef[ETF2L|Test]\x01 \x07123456hi");
}

public void Test_ColorsCfgIsReadWhenThePluginStarts() {
	char color[ETF2L_COLOR_LENGTH];
	ETF2L_GetRoleColor("success", color, sizeof(color));
	Assert.StrEqual(color, "00FF7F");
}

public void Test_ColorsCfgMistakesAreLoggedAndKeepTheBuiltInColor() {
	WriteColors("\"Colors\"\n{\n\t\"bogus\"\t\"FFFFFF\"\n\t\"value\"\t\"nothex\"\n}\n");
	Runner.ChangeMap("cp_process_final");
	char color[ETF2L_COLOR_LENGTH];
	ETF2L_GetRoleColor("value", color, sizeof(color));
	Assert.StrEqual(color, "DA790B");
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	Assert.StrContains(log, "[etf2l.smx] [ERROR] [ETF2L] configs/etf2l/colors.cfg: there is no role \"bogus\"");
	Assert.StrContains(log, "configs/etf2l/colors.cfg: the color \"nothex\" of \"value\" is no RRGGBB");
}

public void Test_ColorsCfgMistakesAreLoggedAsWritten() {
	WriteColors("\"Colors\"\n{\n\t\":smile:\"\t\"FFFFFF\"\n\t\"value\"\t\"{error}\"\n}\n");
	Runner.ChangeMap("cp_process_final");
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	Assert.StrContains(log, "configs/etf2l/colors.cfg: there is no role \":smile:\"");
	Assert.StrContains(log, "configs/etf2l/colors.cfg: the color \"{error}\" of \"value\" is no RRGGBB");
}

public void Test_ColorsCfgOfAPluginLoadedDuringAMapIsReadOnce() {
	WriteColors("\"Colors\"\n{\n\t\"bogus\"\t\"FFFFFF\"\n\t\"success\"\t\"#00FF7F\"\n}\n");
	UnloadPlugin("etf2l");
	LoadPlugin("etf2l");
	char color[ETF2L_COLOR_LENGTH];
	ETF2L_GetRoleColor("success", color, sizeof(color));
	Assert.StrEqual(color, "00FF7F");
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	int first = StrContains(log, "there is no role \"bogus\"");
	Assert.True(first != -1, "the mistake is logged: %s", log);
	Assert.Equal(StrContains(log[first + 1], "there is no role \"bogus\""), -1, "only once: %s", log);
}

public void Test_RemovedColorsCfgBringsBackTheBuiltInColors() {
	WriteColors("\"Colors\"\n{\n\t\"highlight\"\t\"#123456\"\n}\n");
	Runner.ChangeMap("cp_process_final");
	DeleteFile("addons/sourcemod/configs/etf2l/colors.cfg");
	Runner.ChangeMap("cp_badlands");
	char color[ETF2L_COLOR_LENGTH];
	ETF2L_GetRoleColor("highlight", color, sizeof(color));
	Assert.StrEqual(color, "99CCFF");
}

public void Test_WithoutThePluginRolesHaveTheirBuiltInColors() {
	WriteColors("\"Colors\"\n{\n\t\"highlight\"\t\"#123456\"\n}\n");
	Runner.ChangeMap("cp_process_final");
	UnloadPlugin("etf2l");
	char color[ETF2L_COLOR_LENGTH];
	ETF2L_GetRoleColor("highlight", color, sizeof(color));
	Assert.StrEqual(color, "99CCFF");
	LoadPlugin("etf2l");
}

// ------------------------------------------------------------------ logs

public void Test_LogLinesGoIntoTheSharedLog() {
	LogAtEveryLevel();
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	Assert.StrContains(log, "[test_etf2l.smx] [INFO] " ... PREFIX ... "log info \xE2\x9C\x93\n");
	Assert.StrContains(log, "[test_etf2l.smx] [WARNING] " ... PREFIX ... "log warning\n");
	Assert.StrContains(log, "[test_etf2l.smx] [ERROR] " ... PREFIX ... "log error\n");
	Assert.True(StrContains(log, "log debug") == -1, "below the level info:\n%s", log);
}

public void Test_LogLinesHaveSourceModsFormat() {
	ETF2L_LogInfo("formatted");
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	Assert.True(StrContains(log, "L ") == 0, "starts with L and the time:\n%s", log);
	Assert.True(StrContains(log, " - ") == 12, "MM/DD/YYYY - HH:MM:SS:\n%s", log);
}

public void Test_LogLinesGoIntoSourceModsLog() {
	ETF2L_LogInfo("into sourcemod");
	Assert.ConsoleContains("[INFO] " ... PREFIX ... "into sourcemod");
}

public void Test_LogLevelDebugLogsEverything() {
	Runner.Command("sm_etf2l_log_level debug");
	LogAtEveryLevel();
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	Assert.StrContains(log, "[DEBUG] " ... PREFIX ... "log debug");
}

public void Test_LogLevelErrorLogsOnlyErrors() {
	Runner.Command("sm_etf2l_log_level error");
	LogAtEveryLevel();
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	Assert.StrContains(log, "log error");
	Assert.True(StrContains(log, "log warning") == -1 && StrContains(log, "log info") == -1, "only the error:\n%s",
	            log);
}

public void Test_LogLevelIgnoresCase() {
	Runner.Command("sm_etf2l_log_level WARNING");
	Assert.Equal(ETF2L_GetLogLevel(), ETF2LLog_Warning);
}

public void Test_UnknownLogLevelIsLoggedAndInfoHolds() {
	Runner.Command("sm_etf2l_log_level bogus");
	Assert.Equal(ETF2L_GetLogLevel(), ETF2LLog_Info);
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	Assert.StrContains(log, "sm_etf2l_log_level \"bogus\" is no level (debug, info, warning, error); info holds");
}

public void Test_WithoutThePluginTheLogLevelIsInfo() {
	Runner.Command("sm_etf2l_log_level debug");
	UnloadPlugin("etf2l");
	Assert.Equal(ETF2L_GetCurrentLogLevel(), ETF2LLog_Info);
	LogAtEveryLevel();
	char log[OUTPUT_LENGTH];
	ReadSharedLog(log, sizeof(log));
	Assert.True(StrContains(log, "log debug") == -1, "no debug line:\n%s", log);
	Assert.StrContains(log, "[INFO] [Test] log info", "the prefix is only the tag");
	LoadPlugin("etf2l");
}

public void Test_ParseLogLevel() {
	ETF2LLogLevel level = ETF2LLog_Error;
	Assert.True(ETF2L_ParseLogLevel("Debug", level));
	Assert.Equal(level, ETF2LLog_Debug);
	Assert.False(ETF2L_ParseLogLevel("verbose", level));
	Assert.Equal(level, ETF2LLog_Debug, "left alone");
}

// ---------------------------------------------------------------- German

public void Test_EnglishPanelKeys() {
	SkipIfGerman();
	int kaiser = Runner.ConnectClient("kaiser");
	char text[32];
	ETF2L_GetPanelLabel(kaiser, ETF2LPanelLabel_Back, text, sizeof(text));
	Assert.StrEqual(text, "Back");
	ETF2L_GetPanelLabel(kaiser, ETF2LPanelLabel_Exit, text, sizeof(text));
	Assert.StrEqual(text, "Exit");
}

public void Test_GermanPanelKeysFromTheMenu() {
	SkipUnlessGerman();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientMenu(kaiser, "ETF2L\n");
	Assert.ClientMenu(kaiser, "->0. Schließen");
	Runner.SelectMenuItem(kaiser, "Gamma");
	Assert.ClientMenu(kaiser, "->9. Weiter\n->0. Zurück");
	Runner.SelectMenu(kaiser, 9);
	Assert.ClientMenu(kaiser, "->0. Zurück blättern");
}

public void Test_GermanNoAccess() {
	SkipUnlessGerman();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l secret");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "[ETF2L] Du hast keinen Zugriff auf diesen Unterbefehl.");
}

public void Test_GermanEntryGone() {
	SkipUnlessGerman();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	ETF2L_RemoveMenuEntry("beta");
	Runner.SelectMenuItem(kaiser, "Beta");
	Assert.ClientReceived(kaiser, RunnerMessage_Chat, "[ETF2L] Diesen Menüeintrag gibt es nicht mehr.");
}

public void Test_GermanNoSubcommands() {
	SkipUnlessGerman();
	RemoveEveryEntry();
	RemoveEverySubcommand();
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Assert.ClientReceived(kaiser, RunnerMessage_Console, "[ETF2L] sm_etf2l hat keine Unterbefehle für dich.");
	LoadPlugin(OTHER_PLUGIN);
}

public void Test_GermanWithoutThePluginPanelsAreEnglish() {
	SkipUnlessGerman();
	UnloadPlugin("etf2l");
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Assert.ClientMenu(kaiser, "->9. Next\n->0. Exit");
	LoadPlugin("etf2l");
}
