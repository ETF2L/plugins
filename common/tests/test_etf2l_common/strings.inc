/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of strings.inc.
 */

public void Test_EndsWithComparesCaseAsAsked() {
	Assert.True(Strings_EndsWith("demo.dem", ".dem"));
	Assert.False(Strings_EndsWith("demo.DEM", ".dem"));
	Assert.True(Strings_EndsWith("demo.DEM", ".dem", false));
	Assert.False(Strings_EndsWith("em", ".dem"));
	Assert.True(Strings_EndsWith("anything", ""));
}

public void Test_ToLowerAsciiLeavesUtf8Alone() {
	char text[32] = "AbC \xC3\x84";
	Strings_ToLowerAscii(text);
	Assert.StrEqual(text, "abc \xC3\x84");
}

public void Test_TrimLineBreaksRemovesOnlyTheEnd() {
	char line[32] = "a\r\nb\r\n\n";
	Strings_TrimLineBreaks(line);
	Assert.StrEqual(line, "a\r\nb");
}

public void Test_CutToCharactersKeepsUtf8Whole() {
	char cut[16];
	Strings_CutToCharacters("\xC3\xA4bc", 2, cut, sizeof(cut));
	Assert.StrEqual(cut, "\xC3\xA4b");
	char tight[3];
	Strings_CutToCharacters("a\xC3\xA4", 2, tight, sizeof(tight));
	Assert.StrEqual(tight, "a");
}

public void Test_ShortenInMiddleKeepsTheTail() {
	char shown[12];
	Strings_ShortenInMiddle("abcdefghijklmnop.dem", 4, shown, sizeof(shown));
	Assert.StrEqual(shown, "abcd....dem");
	Strings_ShortenInMiddle("short", 4, shown, sizeof(shown));
	Assert.StrEqual(shown, "short");
}

public void Test_NormalizeDirectoryGivesOneSpelling() {
	char directory[64] = " .\\demos//match/./ ";
	Strings_NormalizeDirectory(directory, sizeof(directory));
	Assert.StrEqual(directory, "demos/match");
	char here[8] = "./";
	Strings_NormalizeDirectory(here, sizeof(here));
	Assert.StrEqual(here, "");
}

public void Test_AppendUrlEncodedKeepsOnlyUnreservedBytes() {
	char url[32] = "id=";
	Assert.True(Strings_AppendUrlEncoded(url, sizeof(url), "a b/\xC3\xA4~"));
	Assert.StrEqual(url, "id=a%20b%2F%C3%A4~");
	char tight[5];
	Assert.False(Strings_AppendUrlEncoded(tight, sizeof(tight), "ab c"), "too small");
	Assert.StrEqual(tight, "ab", "cut before the byte that does not fit");
}
