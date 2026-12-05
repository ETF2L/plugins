/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Team A and Team B and their colors.
 */

public void Test_TeamsKeepTheirLettersAcrossSwap() {
	StartCountdown();
	StartFirstRound();
	Assert.Equal(ETF2LTournament.GetTeamColor(ETF2LTeam_A), TEAM_RED, "Team A plays RED");
	Assert.Equal(ETF2LTournament.GetTeamOfColor(TEAM_BLUE), ETF2LTeam_B, "BLU is Team B");
	WinRound(TEAM_RED);
	StartNextRound(true);
	Assert.Equal(ETF2LTournament.GetTeamColor(ETF2LTeam_A), TEAM_BLUE, "Team A plays BLU after the swap");
	Assert.Equal(ETF2LTournament.GetTeamOfColor(TEAM_RED), ETF2LTeam_B, "RED is Team B after the swap");
	Runner.Command("mp_tournament_restart");
	Assert.Equal(ETF2LTournament.GetTeamColor(ETF2LTeam_A), 0, "no color without a match");
	Assert.Equal(ETF2LTournament.GetTeamOfColor(TEAM_RED), ETF2LTeam_None, "no team without a match");
}
