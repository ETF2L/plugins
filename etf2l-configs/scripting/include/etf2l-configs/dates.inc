/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The dates and times of answers, as a language writes them, with the
 * phrases of etf2l-configs.phrases.txt: a day ("30 Oct"), a date with its
 * year ("30 Oct 2026"), a date with the month's name ("30 October 2026")
 * and how long ago something was ("12 min ago").
 */

#if defined _etf2l_configs_dates_included
#endinput
#endif
#define _etf2l_configs_dates_included

#define DATES_MINUTES_UP_TO 120 // told in minutes below it, in hours from it on

/** The parts of a time that the date phrases take. */
enum struct DateParts {
	int day;
	int month;                 /**< 1 to 12 */
	char monthAbbreviation[8]; /**< English, such as "Oct" */
	int year;
}

/** A day, e.g. "30 Oct". */
stock void Dates_Day(int language, int time, char[] buffer, int maxlength) {
	DateParts parts;
	Dates_Split(time, parts);
	FormatEx(buffer, maxlength, "%T", "Day", language, parts.day, parts.monthAbbreviation, parts.month);
}

/** A date with its year, e.g. "30 Oct 2026". */
stock void Dates_Date(int language, int time, char[] buffer, int maxlength) {
	DateParts parts;
	Dates_Split(time, parts);
	FormatEx(buffer, maxlength, "%T", "Date", language, parts.day, parts.monthAbbreviation, parts.month, parts.year);
}

/** A date with the month's name, e.g. "30 October 2026". */
stock void Dates_LongDate(int language, int time, char[] buffer, int maxlength) {
	DateParts parts;
	Dates_Split(time, parts);
	char phrase[16];
	FormatEx(phrase, sizeof(phrase), "Month %d", parts.month);
	char month[32];
	FormatEx(month, sizeof(month), "%T", phrase, language);
	FormatEx(buffer, maxlength, "%T", "Long date", language, parts.day, month, parts.year);
}

/** How long ago a time was, e.g. "12 min ago" or "3 hours ago"; "never" for 0. */
stock void Dates_Ago(int language, int time, char[] buffer, int maxlength) {
	if (time == 0) {
		FormatEx(buffer, maxlength, "%T", "Never", language);
		return;
	}
	int minutes = (GetTime() - time) / 60;
	if (minutes < DATES_MINUTES_UP_TO) {
		FormatEx(buffer, maxlength, "%T", "Minutes ago", language, minutes);
		return;
	}
	FormatEx(buffer, maxlength, "%T", "Hours ago", language, minutes / 60);
}

static void Dates_Split(int time, DateParts parts) {
	char number[8];
	FormatTime(number, sizeof(number), "%d", time);
	parts.day = StringToInt(number);
	FormatTime(number, sizeof(number), "%m", time);
	parts.month = StringToInt(number);
	FormatTime(number, sizeof(number), "%Y", time);
	parts.year = StringToInt(number);
	FormatTime(parts.monthAbbreviation, sizeof(parts.monthAbbreviation), "%b", time);
}
