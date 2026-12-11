/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The plugins check. The test plugin's own version is 1.16.2; the version
 * of the etf2l plugin depends on how it was built.
 */

public void Test_WithoutAListTheCheckFails() {
	PrepareServer();
	DeleteFile(PLUGIN_LIST);
	AssertChecklistContains("Required plugins: the server has no cfg/etf2l_plugins.txt");
	Assert.False(ReadyUp(ConnectRecordingPlayer("kaiser", TEAM_RED)), "blocked");
}

public void Test_ListedPluginsThatRunPass() {
	PrepareServer();
	WriteTextFile(PLUGIN_LIST, "// plugin   versions\netf2l.smx\n\ntest_etf2l_preflight   >=1.16.0 <2.0.0 // ours\n");
	AssertCheckPasses("Required plugins");
	Assert.True(ReadyUp(ConnectRecordingPlayer("kaiser", TEAM_RED)), "not blocked");
}

public void Test_ListedPluginThatDoesNotRunFails() {
	PrepareServer();
	WriteTextFile(PLUGIN_LIST, "etf2l.smx\ntf2-comp-fixes.smx >=1.16.0\nafk.smx\n");
	AssertChecklistContains("Required plugins: not running: tf2-comp-fixes.smx, afk.smx");
}

public void Test_VersionOutsideTheRangeFails() {
	PrepareServer();
	WriteTextFile(PLUGIN_LIST, "test_etf2l_preflight.smx >=1.16.3\n");
	AssertChecklistContains("Required plugins: wrong version: test_etf2l_preflight.smx 1.16.2 (>=1.16.3)");
}

public void Test_VersionConditionsCompareNumberByNumber() {
	PrepareServer();
	WriteTextFile(PLUGIN_LIST, "test_etf2l_preflight.smx >1.9 <=1.16.2 =1.16.2.0 <1.100\n");
	AssertCheckPasses("Required plugins");
}

// Tested on version.inc itself: CI builds etf2l.smx with a numbered version.
public void Test_VersionThatIsNoNumberFailsACondition() {
	VersionConditions conditions;
	Assert.True(Version_AddCondition(conditions, ">=0.9.0"), "condition read");
	Assert.False(Version_Meets("dev", conditions), "dev meets >=0.9.0");
}

public void Test_LineThatCannotBeReadFails() {
	PrepareServer();
	WriteTextFile(PLUGIN_LIST, "etf2l.smx\netf2l.smx 0.9.0\n");
	AssertChecklistContains("Required plugins: line 2 of cfg/etf2l_plugins.txt cannot be read");
}

public void Test_LongListEndsInHowManyWereLeftOut() {
	PrepareServer();
	char list[1024];
	for (int i = 1; i <= 10; i++) {
		Format(list, sizeof(list), "%setf2l-a-required-plugin-with-a-long-name-%02d.smx\n", list, i);
	}
	WriteTextFile(PLUGIN_LIST, list);
	AssertChecklistContains("Required plugins: not running: etf2l-a-required-plugin-with-a-long-name-01.smx, "
	                        ... "etf2l-a-required-plugin-with-a-long-name-02.smx, "
	                        ... "etf2l-a-required-plugin-with-a-long-name-03.smx (and 7 more)\n");
}

public void Test_LineWithTooManyConditionsCannotBeRead() {
	PrepareServer();
	WriteTextFile(PLUGIN_LIST, "test_etf2l_preflight.smx >1.0 >1.1 >1.2 >1.3 >1.4\n");
	AssertChecklistContains("Required plugins: line 1 of cfg/etf2l_plugins.txt cannot be read");
}

public void Test_LineWithAnOverLongNameCannotBeRead() {
	PrepareServer();
	WriteTextFile(PLUGIN_LIST, "etf2l.smx\na-plugin-whose-file-name-is-longer-than-the-63-bytes-of-a-requirement\n");
	AssertChecklistContains("Required plugins: line 2 of cfg/etf2l_plugins.txt cannot be read");
}

public void Test_OverLongLineCannotBeRead() {
	PrepareServer();
	char content[512];
	FormatEx(content, sizeof(content), "etf2l.smx\netf2l.smx%300s>=0.1\n", "");
	WriteTextFile(PLUGIN_LIST, content);
	AssertChecklistContains("Required plugins: line 2 of cfg/etf2l_plugins.txt cannot be read");
}

public void Test_LineOf255BytesCanBeRead() {
	PrepareServer();
	char line[260];
	ListLineOfLength(255, line, sizeof(line));
	char content[sizeof(line) * 3];
	FormatEx(content, sizeof(content), "%s\n%s\r\n%s", line, line, line);
	WriteTextFile(PLUGIN_LIST, content);
	AssertCheckPasses("Required plugins");
}

public void Test_LineOf256BytesCannotBeRead() {
	PrepareServer();
	char line[260];
	ListLineOfLength(256, line, sizeof(line));
	StrCat(line, sizeof(line), "\r\n");
	WriteTextFile(PLUGIN_LIST, line);
	AssertChecklistContains("Required plugins: line 1 of cfg/etf2l_plugins.txt cannot be read");
}

public void Test_ExtensionIsMatchedCaseSensitively() {
	PrepareServer();
	WriteTextFile(PLUGIN_LIST, "etf2l.SMX\n");
	AssertChecklistContains("Required plugins: not running: etf2l.SMX.smx\n");
}

// A line of the list that the test plugin meets, padded with spaces to
// length bytes, without a line ending.
static void ListLineOfLength(int length, char[] line, int maxlength) {
	strcopy(line, maxlength, "test_etf2l_preflight.smx");
	while (strlen(line) < length - 5) {
		StrCat(line, maxlength, " ");
	}
	StrCat(line, maxlength, ">=1.0");
}
