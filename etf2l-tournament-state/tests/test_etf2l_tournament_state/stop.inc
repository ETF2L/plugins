/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Stopping a match: a reset, a midgame end, a team unreadying, the teams
 * emptying out, mp_tournament 0 and the map change.
 */

public void Test_TournamentRestartResetsYoungMatch() {
	AdoptCountdown();
	Runner.Command("mp_tournament_restart");
	Assert.Equal(g_ResetCount, 1, "reset");
	Assert.Equal(g_EndCount, 0, "not ended");
	Assert.False(ETF2LTournament.IsInMatch(), "no match after the reset");
	AssertEtf2lLogContains("Match reset 0 seconds after its start");
}

public void Test_TournamentRestartEndsOldMatchMidgame() {
	AdoptRound(100.0);
	Runner.Command("mp_tournament_restart");
	Assert.Equal(g_ResetCount, 0, "not reset");
	Assert.Equal(g_EndCount, 1, "ended");
	Assert.True(g_LastEndedMidgame, "midgame");
	Assert.True(g_InMatchDuringEnd, "the forward sees the match running");
	Assert.False(ETF2LTournament.IsInMatch(), "no match after the end");
	Assert.Equal(ETF2LTournament.GetRoundsPlayed(), 2, "the rounds stay readable");
	AssertEtf2lLogContains("Match ended midgame after 100 seconds and 2 rounds");
}

public void Test_TournamentOffStopsMatch() {
	AdoptRound(100.0);
	Runner.Command("mp_tournament 0");
	Assert.Equal(g_EndCount, 1, "ended");
	Assert.False(ETF2LTournament.IsInMatch(), "no match");
}

public void Test_MapChangeEndsMatch() {
	AdoptRound(100.0);
	Runner.ChangeMap("cp_badlands");
	Assert.Equal(g_EndCount, 1, "ended");
	Assert.True(g_LastEndedMidgame, "midgame");
	Assert.Equal(ETF2LTournament.GetRoundsPlayed(), 0, "a new map forgets the rounds");
}

public void Test_TeamUnreadyingStopsMatch() {
	StartCountdown();
	g_EventFields.SetValue("readystate", 0);
	FireGameEvent("tournament_stateupdate");
	Assert.Equal(g_ResetCount, 1, "reset");
	Assert.False(ETF2LTournament.IsInMatch(), "no match");
}

public void Test_ReadyingAndRenamingKeepMatch() {
	StartCountdown();
	g_EventFields.SetValue("readystate", 1);
	FireGameEvent("tournament_stateupdate");
	g_EventFields.SetValue("namechange", true);
	FireGameEvent("tournament_stateupdate");
	Assert.True(ETF2LTournament.IsInMatch(), "still in the match");
	Assert.Equal(g_ResetCount, 0, "not reset");
}

public void Test_EmptiedTeamsRestartTournament() {
	StartCountdown();
	StartFirstRound();
	FireGameEvent("player_team");
	Assert.True(ETF2LTournament.IsInMatch(), "the player is still on the team during the event");
	Runner.Frames(2);
	Assert.Equal(g_ResetCount, 1, "the tournament restart resets the match");
	AssertEtf2lLogContains("The teams emptied during the match: restarting the tournament");
}
