/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of math.inc, duration.inc and game.inc's teams.
 */

public void Test_MinMaxAbs() {
	Assert.Equal(Math_Min(3, -2), -2);
	Assert.Equal(Math_Max(3, -2), 3);
	Assert.Equal(Math_Abs(-7), 7);
}

public void Test_DurationHasHoursOnlyFromAnHourOn() {
	char duration[16];
	Duration_Format(42, duration, sizeof(duration));
	Assert.StrEqual(duration, "00:42");
	Duration_Format(725, duration, sizeof(duration));
	Assert.StrEqual(duration, "12:05");
	Duration_Format(3723, duration, sizeof(duration));
	Assert.StrEqual(duration, "1:02:03");
}

public void Test_OpponentOfAPlayingTeam() {
	Assert.Equal(Game_OpponentOf(TEAM_RED), TEAM_BLU);
	Assert.Equal(Game_OpponentOf(TEAM_BLU), TEAM_RED);
	Assert.False(Game_IsPlayingTeam(1));
}
