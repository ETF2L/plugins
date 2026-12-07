/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The home team's results, newest first, and its upcoming fixtures, the
 * soonest first and the ones without a date last, copied out of the match
 * lists the etf2l-api plugin answers with and seen from the home team's
 * side: its opponent and its score first.
 */

#if defined _etf2l_team_matches_included
#endinput
#endif
#define _etf2l_team_matches_included

#include <etf2l-api>
#include <etf2l-team/labels>

#define MATCH_OPPONENT_LENGTH 64
#define MATCH_MAPS_LENGTH 128

enum struct MatchEntry {
	// Unix time, 0 while it is not scheduled.
	int time;
	// Empty while the opponent is not decided.
	char opponent[MATCH_OPPONENT_LENGTH];
	int ownScore;
	int opponentScore;
	char competition[LABEL_LENGTH];
	// The maps, separated by ", ".
	char maps[MATCH_MAPS_LENGTH];
}

static ArrayList s_Results;
static ArrayList s_Fixtures;

/**
 * Creates the lists of results and fixtures.
 */
void Matches_Init() {
	s_Results = new ArrayList(sizeof(MatchEntry));
	s_Fixtures = new ArrayList(sizeof(MatchEntry));
}

/**
 * A null list, for a team ETF2L does not know, empties the results.
 */
void Matches_ReplaceResults(ETF2LMatchList results, int homeTeamId) {
	Fill(s_Results, results, homeTeamId, true);
}

/**
 * A null list empties the fixtures. Matches already played are left out: the
 * team's match list may hold them, whatever the query asked for.
 */
void Matches_ReplaceFixtures(ETF2LMatchList fixtures, int homeTeamId) {
	Fill(s_Fixtures, fixtures, homeTeamId, false);
	s_Fixtures.SortCustom(CompareSchedule);
}

/**
 * Forgets the results and fixtures.
 */
void Matches_Clear() {
	s_Results.Clear();
	s_Fixtures.Clear();
}

/**
 * The number of results.
 */
int Matches_ResultCount() {
	return s_Results.Length;
}

/**
 * The result at the index, in the order ETF2L answered.
 */
void Matches_GetResult(int index, MatchEntry entry) {
	s_Results.GetArray(index, entry);
}

/**
 * The number of fixtures.
 */
int Matches_FixtureCount() {
	return s_Fixtures.Length;
}

/**
 * A fixture, soonest first, those without a date last.
 */
void Matches_GetFixture(int index, MatchEntry entry) {
	s_Fixtures.GetArray(index, entry);
}

static void Fill(ArrayList entries, ETF2LMatchList matches, int homeTeamId, bool keepPlayed) {
	entries.Clear();
	int count = matches == null ? 0 : matches.Length;
	for (int i = 0; i < count; i++) {
		ETF2LMatch match = matches.Get(i);
		if (!keepPlayed && match.Played) {
			continue;
		}
		MatchEntry entry;
		Read(match, homeTeamId, entry);
		entries.PushArray(entry);
	}
}

static void Read(ETF2LMatch match, int homeTeamId, MatchEntry entry) {
	entry.time = match.Time;
	ETF2LTeamInfo team1 = match.Team1;
	bool isHomeFirst = team1 != null && team1.Id == homeTeamId;
	ETF2LTeamInfo opponent = isHomeFirst ? match.Team2 : team1;
	if (opponent != null) {
		opponent.GetName(entry.opponent, sizeof(entry.opponent));
	}
	entry.ownScore = isHomeFirst ? match.Score1 : match.Score2;
	entry.opponentScore = isHomeFirst ? match.Score2 : match.Score1;

	ETF2LCompetition competition = match.Competition;
	char competitionName[ETF2L_NAME_LENGTH];
	competition.GetName(competitionName, sizeof(competitionName));
	char category[ETF2L_NAME_LENGTH];
	competition.GetCategory(category, sizeof(category));
	ETF2LDivision division = match.Division;
	char divisionName[ETF2L_NAME_LENGTH];
	if (division != null) {
		division.GetName(divisionName, sizeof(divisionName));
	}
	Labels_Competition(competitionName, category, divisionName, entry.competition,
	                   sizeof(entry.competition));
	JoinMaps(match, entry.maps, sizeof(entry.maps));
}

static void JoinMaps(ETF2LMatch match, char[] maps, int maxlength) {
	maps[0] = '\0';
	int count = match.MapCount;
	for (int i = 0; i < count; i++) {
		char map[PLATFORM_MAX_PATH];
		match.GetMap(i, map, sizeof(map));
		Format(maps, maxlength, i == 0 ? "%s%s" : "%s, %s", maps, map);
	}
}

// Sooner first, matches without a date last.
static int CompareSchedule(int index1, int index2, Handle array, Handle hndl) {
	ArrayList entries = view_as<ArrayList>(array);
	int time1 = entries.Get(index1, MatchEntry::time);
	int time2 = entries.Get(index2, MatchEntry::time);
	if (time1 == time2) {
		return 0;
	}
	if (time1 == 0 || time2 == 0) {
		return time1 == 0 ? 1 : -1;
	}
	return time1 < time2 ? -1 : 1;
}
