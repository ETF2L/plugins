/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Durations as every plugin shows them: "mm:ss", and "h:mm:ss" from an
 * hour on.
 */

#if defined _etf2l_common_duration_included
#endinput
#endif
#define _etf2l_common_duration_included

/**
 * Formats seconds as "mm:ss" ("00:42", "12:05"), from an hour on as
 * "h:mm:ss" ("1:02:03").
 *
 * @error            A negative duration.
 */
stock void Duration_Format(int seconds, char[] buffer, int maxlength) {
	if (seconds < 0) {
		ThrowError("A duration of %d seconds cannot be shown", seconds);
	}
	int hours = seconds / 3600;
	int minutes = seconds / 60 % 60;
	if (hours > 0) {
		FormatEx(buffer, maxlength, "%d:%02d:%02d", hours, minutes, seconds % 60);
		return;
	}
	FormatEx(buffer, maxlength, "%02d:%02d", minutes, seconds % 60);
}
