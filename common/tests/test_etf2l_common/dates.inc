/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of dates.inc in the server's language, English, on a server in
 * UTC (CI sets TZ).
 */

// Friday, 30 October 2026, 20:30 UTC.
#define TEST_TIME 1793392200

public void Test_DatesInEnglish() {
	char text[64];
	Dates_Day(LANG_SERVER, TEST_TIME, text, sizeof(text));
	Assert.StrEqual(text, "30 Oct");
	Dates_DayAndTime(LANG_SERVER, TEST_TIME, text, sizeof(text));
	Assert.StrEqual(text, "Fri 30 Oct 20:30");
	Dates_Date(LANG_SERVER, TEST_TIME, text, sizeof(text));
	Assert.StrEqual(text, "30 Oct 2026");
	Dates_LongDate(LANG_SERVER, TEST_TIME, text, sizeof(text));
	Assert.StrEqual(text, "30 October 2026");
}

public void Test_AgoInMinutesThenHours() {
	char text[32];
	Dates_Ago(LANG_SERVER, GetTime() - 12 * 60, text, sizeof(text));
	Assert.StrEqual(text, "12 min ago");
	Dates_Ago(LANG_SERVER, GetTime() - 3 * 3600, text, sizeof(text));
	Assert.StrEqual(text, "3 hours ago");
	Dates_Ago(LANG_SERVER, 0, text, sizeof(text));
	Assert.StrEqual(text, "never");
}
