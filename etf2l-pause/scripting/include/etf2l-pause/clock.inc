/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Durations as the players read them: minutes and seconds, "4:05".
 */

#if defined _etf2l_pause_clock_included
#endinput
#endif
#define _etf2l_pause_clock_included

void FormatClock(int seconds, char[] clock, int maxlength) {
	if (seconds < 0) {
		ThrowError("A duration of %d seconds cannot be shown", seconds);
	}
	FormatEx(clock, maxlength, "%d:%02d", seconds / 60, seconds % 60);
}
