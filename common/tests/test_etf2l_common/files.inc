/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of directories.inc and tempfiles.inc, in a directory of their own
 * below the game directory.
 */

#define TEST_DIRECTORY "etf2l-common-test"

static void WriteEmptyFile(const char[] path) {
	File file = OpenFile(path, "w");
	delete file;
}

public void Test_CreateMakesEveryParent() {
	Assert.True(Directories_Create(TEST_DIRECTORY ... "/a/b/c", DIRECTORIES_MODE_PRIVATE));
	Assert.True(DirExists(TEST_DIRECTORY ... "/a/b"));
	Assert.True(Directories_Create(TEST_DIRECTORY ... "/a/b/c", DIRECTORIES_MODE_PRIVATE));
}

public void Test_RemoveInDeletesOwnTempFilesOnly() {
	Assert.True(Directories_Create(TEST_DIRECTORY, DIRECTORIES_MODE_SHARED));
	char mark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark("etf2l-test", mark, sizeof(mark));
	char own[PLATFORM_MAX_PATH];
	FormatEx(own, sizeof(own), "%s/map%sdownload", TEST_DIRECTORY, mark);
	char otherServer[PLATFORM_MAX_PATH] = TEST_DIRECTORY ... "/map.etf2l-test-1-download";
	char otherPlugin[PLATFORM_MAX_PATH] = TEST_DIRECTORY ... "/map.etf2l-other-1-download";
	WriteEmptyFile(own);
	WriteEmptyFile(otherServer);
	WriteEmptyFile(otherPlugin);

	TempFiles_RemoveIn(TEST_DIRECTORY, "etf2l-test");
	Assert.False(FileExists(own), "this server's temp file is deleted");
	Assert.True(FileExists(otherServer), "a fresh temp file of another server stays");
	Assert.True(FileExists(otherPlugin), "another plugin's temp file stays");
}
