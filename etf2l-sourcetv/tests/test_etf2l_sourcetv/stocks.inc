/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the stocks of names.inc and rewrites.inc, called directly.
 */

// ------------------------------------------------------- team names (names.inc)

static void AssertCleaned(const char[] team, const char[] expected) {
	char cleaned[128];
	strcopy(cleaned, sizeof(cleaned), team);
	CleanTeamName(cleaned, sizeof(cleaned), "red");
	Assert.StrEqual(cleaned, expected, "cleaned \"%s\"", team);
}

public void Test_CleanTeamNameKeepsLettersDigitsAndVisibleUtf8() {
	AssertCleaned("Team_1-a.b", "Team_1-a.b");
	AssertCleaned("\xC3;\x9C;n\xC3;\xAF;code Team!!", "\xC3;\x9C;n\xC3;\xAF;code_Team");
	AssertCleaned("\xE6;\x97;\xA5;\xE6;\x9C;\xAC;", "\xE6;\x97;\xA5;\xE6;\x9C;\xAC;");
	AssertCleaned("a\xF0;\x9F;\x98;\x80;", "a\xF0;\x9F;\x98;\x80;");
}

public void Test_CleanTeamNameTurnsSpacesIntoOneUnderscore() {
	AssertCleaned("a  b\tc", "a_b_c");
	AssertCleaned("a__b", "a_b");
	AssertCleaned("a\xE3;\x80;\x80;b", "a_b");
}

public void Test_CleanTeamNameDropsPunctuationAndInvisibleCharacters() {
	AssertCleaned("team;rm -rf /*\"'`$", "teamrm_-rf");
	AssertCleaned(" \xE2;\x80;\xAE;evil /../ name\xE2;\x80;\x8B; ", "evil_._name");
	AssertCleaned("a\xE2;\x80;\x8B;\xE2;\x80;\x8D;b\xEF;\xBB;\xBF;", "ab");
	AssertCleaned("a\xCC;\x81;\xCC;\x81;b", "ab");
	AssertCleaned("a\xFF;\xC3;b", "ab");
}

public void Test_CleanTeamNameTrimsTheEnds() {
	AssertCleaned("-._name_.-", "name");
}

public void Test_TrimFileNameEndsKeepsALongNameWhole() {
	char name[64] = "_-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa-_";
	TrimFileNameEnds(name);
	Assert.StrEqual(name, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
}

public void Test_CleanTeamNameFallsBackWhenNothingIsLeft() {
	AssertCleaned("", "red");
	AssertCleaned("!!! ...", "red");
	AssertCleaned("\xE3;\x85;\xA4;", "red");
	char blu[16] = "  ";
	CleanTeamName(blu, sizeof(blu), "blu");
	Assert.StrEqual(blu, "blu", "the given fallback");
}

public void Test_CleanTeamNameCutsAt32BytesWithoutSplittingACharacter() {
	AssertCleaned("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
	AssertCleaned("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xC3;\xBC;", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
}

public void Test_DecodeUtf8ReadsOneToFourBytes() {
	int codepoint;
	Assert.Equal(DecodeUtf8("A", 1, 0, codepoint), 1);
	Assert.Equal(codepoint, 'A');
	Assert.Equal(DecodeUtf8("\xC3;\xBC;", 2, 0, codepoint), 2);
	Assert.Equal(codepoint, 0xFC);
	Assert.Equal(DecodeUtf8("\xF0;\x9F;\x98;\x80;", 4, 0, codepoint), 4);
	Assert.Equal(codepoint, 0x1F600);
}

public void Test_DecodeUtf8RefusesMalformedSequences() {
	int codepoint;
	Assert.Equal(DecodeUtf8("\xE2;\x80;", 2, 0, codepoint), 0, "truncated");
	Assert.Equal(DecodeUtf8("\xC3;A", 2, 0, codepoint), 0, "bad continuation");
	Assert.Equal(DecodeUtf8("\xC0;\x80;", 2, 0, codepoint), 0, "overlong lead byte");
}

// ------------------------------------------- demo names and paths (names.inc)

public void Test_LowercaseAsciiLeavesUtf8() {
	char text[64] = "Match-ABC-\xC3;\x9C;";
	LowercaseAscii(text);
	Assert.StrEqual(text, "match-abc-\xC3;\x9C;");
}

public void Test_StrEndsWithIgnoresCase() {
	Assert.True(StrEndsWith("x.DEM", ".dem"));
	Assert.False(StrEndsWith("em", ".dem"), "a shorter text");
}

public void Test_DemoExtensionIsAddedLikeTheEngine() {
	char demo[64] = "foo";
	AddDemoExtensionLikeEngine(demo, sizeof(demo));
	Assert.StrEqual(demo, "foo.dem", "no extension");
	demo = "evil_._name";
	AddDemoExtensionLikeEngine(demo, sizeof(demo));
	Assert.StrEqual(demo, "evil_._name", "a dot counts as extension");
	demo = "dir.x/foo";
	AddDemoExtensionLikeEngine(demo, sizeof(demo));
	Assert.StrEqual(demo, "dir.x/foo.dem", "a dot in the directory does not count");
}

static void AssertNormalizedDemoPath(const char[] path, const char[] expected) {
	char normalized[PLATFORM_MAX_PATH];
	strcopy(normalized, sizeof(normalized), path);
	NormalizeDemoPath(normalized, sizeof(normalized));
	Assert.StrEqual(normalized, expected, "normalized \"%s\"", path);
}

public void Test_DemoPathIsNormalizedLikeTheList() {
	AssertNormalizedDemoPath("demos/x.dem", "demos/x.dem");
	AssertNormalizedDemoPath("./demos/x.dem", "demos/x.dem");
	AssertNormalizedDemoPath("demos//x.dem", "demos/x.dem");
	AssertNormalizedDemoPath("demos\\x.dem", "demos/x.dem");
	AssertNormalizedDemoPath("./x.dem", "x.dem");
	AssertNormalizedDemoPath("x.dem", "x.dem");
	AssertNormalizedDemoPath("//x.dem", "/x.dem");
}

public void Test_FileSizeAndDurationAreFormatted() {
	char text[32];
	FormatFileSize(1572864, text, sizeof(text));
	Assert.StrEqual(text, "1.5 MB");
	FormatFileSize(-1, text, sizeof(text));
	Assert.StrEqual(text, "?", "an unknown size");
	FormatDuration(65, text, sizeof(text));
	Assert.StrEqual(text, "1:05");
	FormatDuration(3725, text, sizeof(text));
	Assert.StrEqual(text, "1:02:05");
}

public void Test_DemoFilesAreDemAndCompressedDemos() {
	Assert.True(IsDemoFileName("a.dem"));
	Assert.True(IsDemoFileName("a.dem.bz2"));
	Assert.True(IsDemoFileName("a.dem.zst"));
	Assert.False(IsDemoFileName("a.txt"));
	Assert.False(IsDemoFileName("a.zst"), ".zst without .dem");
}

public void Test_DemoCodecIsFoundBySuffixAndName() {
	Assert.Equal(CompressedDemoCodec("demos/a.dem.br"), DemoCodec_Brotli);
	Assert.Equal(CompressedDemoCodec("demos/a.dem"), DemoCodec_None);
	Assert.Equal(DemoCodecByName("ZSTD"), DemoCodec_Zstd);
	Assert.Equal(DemoCodecByName("lzma"), DemoCodec_None);
}

public void Test_DemoCodecLevelIsClampedToItsRange() {
	Assert.Equal(ClampDemoCodecLevel(DemoCodec_Bzip2, 0), 1);
	Assert.Equal(ClampDemoCodecLevel(DemoCodec_Brotli, 22), 11);
	Assert.Equal(ClampDemoCodecLevel(DemoCodec_Zstd, 19), 19);
}

public void Test_UncompressedDemoNameDropsTheSuffix() {
	char uncompressed[PLATFORM_MAX_PATH];
	UncompressedDemoName("a.dem.zst", uncompressed, sizeof(uncompressed));
	Assert.StrEqual(uncompressed, "a.dem");
	UncompressedDemoName("a.dem", uncompressed, sizeof(uncompressed));
	Assert.StrEqual(uncompressed, "a.dem", "a .dem stays");
}

public void Test_DemoIsNamedByItsFileNameOrPath() {
	Assert.True(IsDemoNamed("demos/a.dem", "a"));
	Assert.True(IsDemoNamed("demos/a.dem", "A.dem"));
	Assert.True(IsDemoNamed("demos/a.dem", "demos/a.dem"));
	Assert.True(IsDemoNamed("demos/a.dem.bz2", "a.dem.bz2"));
	Assert.False(IsDemoNamed("demos/a.dem", "b"));
}

public void Test_IsNumberTakesOnlyDigits() {
	Assert.True(IsNumber("12"));
	Assert.False(IsNumber("1a"));
	Assert.False(IsNumber(""));
}

public void Test_UploadKeyHasNoSlashes() {
	char key[PLATFORM_MAX_PATH];
	UploadKey("demos/x/a.dem", key, sizeof(key));
	Assert.StrEqual(key, "demos\\x\\a.dem");
}

static void AssertListRoot(const char[] path, const char[] expected) {
	char root[PLATFORM_MAX_PATH];
	ListRootOf(path, root, sizeof(root));
	Assert.StrEqual(root, expected, "list root of \"%s\"", path);
}

public void Test_ListRootIsTheDirectoryBeforeAPlaceholder() {
	AssertListRoot("demos/#Y-#m", "demos");
	AssertListRoot("demos/sub/#map", "demos/sub");
	AssertListRoot("demos/", "demos");
	AssertListRoot("#Y/x", "");
	AssertListRoot("a\\b/", "a/b");
}

public void Test_ListRootOfTheGameDirectoryIsEmpty() {
	AssertListRoot(".", "");
	AssertListRoot("./", "");
	AssertListRoot("./#map", "");
	AssertListRoot(".//demos//x/./", "demos/x");
}

public void Test_RecordPathWithoutAPlaceholderInItsFirstDirectoryHasNoFault() {
	Assert.Equal(RecordPathFaultOf("demos"), RecordPathFault_None);
	Assert.Equal(RecordPathFaultOf(""), RecordPathFault_None, "the game directory");
	Assert.Equal(RecordPathFaultOf("demos/#Y-#m"), RecordPathFault_None);
	Assert.Equal(RecordPathFaultOf("./demos/#map"), RecordPathFault_None);
}

public void Test_RecordPathWithAPlaceholderInItsFirstDirectoryIsAFault() {
	Assert.Equal(RecordPathFaultOf("#map"), RecordPathFault_LeadingPlaceholder);
	Assert.Equal(RecordPathFaultOf("#Y/#m"), RecordPathFault_LeadingPlaceholder);
	Assert.Equal(RecordPathFaultOf("demos-#Y"), RecordPathFault_LeadingPlaceholder);
	Assert.Equal(RecordPathFaultOf("./#map"), RecordPathFault_LeadingPlaceholder);
}

public void Test_RecordPathWithACommandCharacterIsAFault() {
	Assert.Equal(RecordPathFaultOf("demos\"; quit; echo \""), RecordPathFault_CommandCharacter);
	Assert.Equal(RecordPathFaultOf("demos;quit"), RecordPathFault_CommandCharacter);
	Assert.Equal(RecordPathFaultOf("demos\nquit"), RecordPathFault_CommandCharacter);
}

public void Test_FileNameTemplateMustNotLeaveItsDirectoryOrArgument() {
	Assert.True(IsValidFileNameTemplate("match-#Y#m#d-#map"));
	Assert.True(IsValidFileNameTemplate("\xC3;\x9C;-#map"), "UTF-8");
	Assert.False(IsValidFileNameTemplate("a/b"));
	Assert.False(IsValidFileNameTemplate("a\\b"));
	Assert.False(IsValidFileNameTemplate("a\"b"));
	Assert.False(IsValidFileNameTemplate("a\rb"));
}

public void Test_PathForSmarchiveIsRelativeWithPlainParts() {
	Assert.True(IsPathForSmarchive("demos/2026-11/a.dem"));
	Assert.True(IsPathForSmarchive("a.dem"));
	Assert.True(IsPathForSmarchive("demos/.hidden/a.dem"), "a part that only starts with a dot");
}

public void Test_PathForSmarchiveRefusesWhatSmarchiveThrowsOn() {
	Assert.False(IsPathForSmarchive(""), "empty");
	Assert.False(IsPathForSmarchive("/tmp/a.dem"), "absolute");
	Assert.False(IsPathForSmarchive("file://a.dem"), "a URL");
	Assert.False(IsPathForSmarchive("demos/a\\b.dem"), "a backslash");
	Assert.False(IsPathForSmarchive("demos//a.dem"), "an empty part");
	Assert.False(IsPathForSmarchive("demos/"), "a trailing slash");
	Assert.False(IsPathForSmarchive("./a.dem"), "a dot part");
	Assert.False(IsPathForSmarchive("../a.dem"), "a parent part");
	Assert.False(IsPathForSmarchive("a/b/c/d/e/f/g/h/i/j/k/l/m/n/o/p/q/r/s/t/u/v/w/x/y/z/0/1/2/3/4/5/../a.dem"),
	             "a parent part beyond 32 parts");
}

public void Test_FileNameTemplateMustNameAListedDemo() {
	Assert.False(IsValidFileNameTemplate(""), "empty");
	Assert.False(IsValidFileNameTemplate(".hidden-#map"), "a leading dot");
}

public void Test_ShortenInMiddleKeepsTheHeadAndTheTail() {
	char text[16];
	ShortenInMiddle("abcdefghij", 0, text, 8);
	Assert.StrEqual(text, "abcd...", "without a tail");
	ShortenInMiddle("abcdefghij", 3, text, 9);
	Assert.StrEqual(text, "ab...hij");
}

// --------------------------------------------------- rewrite waits (rewrites.inc)

// Callbacks the waits are added with, never called.
static void UploadWhenFinal(const char[] demo, any data) {
	Assert.Fail("the waits of rewrites.inc call nothing");
}

static void DeleteWhenFinal(const char[] demo, any data) {
	Assert.Fail("the waits of rewrites.inc call nothing");
}

public void Test_RewriteWaitsHaveSerialsOfTheirOwn() {
	ArrayList waits = new ArrayList(sizeof(RewriteWait));
	int first = RewriteWaits_Add(waits, "demos/a.dem", UploadWhenFinal, 7);
	int other = RewriteWaits_Add(waits, "demos/b.dem", DeleteWhenFinal, 0);
	int second = RewriteWaits_Add(waits, "demos/a.dem", DeleteWhenFinal, 0);
	delete waits;
	Assert.True(first != other && other != second && first != second);
}

public void Test_RewriteReportTakesTheWaitsOfItsDemoInOrder() {
	ArrayList waits = new ArrayList(sizeof(RewriteWait));
	ArrayList taken = new ArrayList(sizeof(RewriteWait));
	int first = RewriteWaits_Add(waits, "demos/a.dem", UploadWhenFinal, 7);
	RewriteWaits_Add(waits, "demos/b.dem", DeleteWhenFinal, 0);
	RewriteWaits_Add(waits, "demos/a.dem", DeleteWhenFinal, 0);
	int unknown = RewriteWaits_TakeForDemo(waits, "demos/c.dem", taken);
	int count = RewriteWaits_TakeForDemo(waits, "demos/a.dem", taken);
	RewriteWait earlier;
	taken.GetArray(0, earlier);
	RewriteWait later;
	taken.GetArray(1, later);
	int left = waits.Length;
	delete waits;
	delete taken;

	Assert.Equal(unknown, 0, "an unknown demo takes no wait");
	Assert.Equal(count, 2);
	Assert.Equal(earlier.serial, first, "in the order they were added");
	Assert.Equal(earlier.data, 7, "with their data");
	Assert.True(later.callback == DeleteWhenFinal, "and their callback");
	Assert.Equal(left, 1, "the other demo's wait stays");
}

public void Test_RewriteTimeoutTakesOnlyAWaitStillWaiting() {
	ArrayList waits = new ArrayList(sizeof(RewriteWait));
	ArrayList taken = new ArrayList(sizeof(RewriteWait));
	int reported = RewriteWaits_Add(waits, "demos/a.dem", UploadWhenFinal, 7);
	int waiting = RewriteWaits_Add(waits, "demos/b.dem", DeleteWhenFinal, 0);
	RewriteWaits_TakeForDemo(waits, "demos/a.dem", taken);
	RewriteWait wait;
	bool foundReported = RewriteWaits_TakeBySerial(waits, reported, wait);
	bool foundWaiting = RewriteWaits_TakeBySerial(waits, waiting, wait);
	int left = waits.Length;
	int laterReport = RewriteWaits_TakeForDemo(waits, "demos/b.dem", taken);
	delete waits;
	delete taken;

	Assert.False(foundReported, "the timeout of a reported wait finds nothing");
	Assert.True(foundWaiting, "the timeout of a waiting one takes it");
	Assert.StrEqual(wait.demo, "demos/b.dem");
	Assert.Equal(left, 0);
	Assert.Equal(laterReport, 0, "a later report finds nothing");
}
