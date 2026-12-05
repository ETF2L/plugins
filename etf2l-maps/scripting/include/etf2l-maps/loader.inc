/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Builds the map pools from the ETF2L API through the etf2l-api plugin, in
 * three steps, each waiting for the answers of the one before:
 *
 *   1. the running competitions (archived=0), every page;
 *   2. for 6v6 and 9v9 without a running competition, the archived
 *      competitions, newest first: the newest archived season of each group,
 *      with all its competitions (divisions, playoffs, qualifiers), which
 *      end where a competition of an older season of the group comes;
 *   3. every competition found, for its map pool, all at once. Map names
 *      that are no valid map name (MapFiles_IsValidName) are logged and
 *      dropped here, so that every map of a pool is safe in paths and URLs.
 *
 * A competition belongs to a season by its name: the part before the first
 * ":" is the season's name ("6v6 Season 52 (Summer 2026)"), and two season
 * names up to their first " (" are the same season ("Highlander Season 36"
 * for its qualifiers).
 *
 * A load that got every answer stores its pools (Pools_Replace); one that
 * did not leaves the stored ones as they are. Either way it then calls
 * Loader_OnFinished, which the including plugin defines:
 *
 *     void Loader_OnFinished(bool success)
 *
 * One load runs at a time.
 */

#if defined _etf2l_maps_loader_included
#endinput
#endif
#define _etf2l_maps_loader_included

#include <etf2l-api>
#include <etf2l-maps/pools>
#include <etf2l-maps/mapfiles>

// The API sends up to 100 competitions a page.
#define LOADER_PAGE_LIMIT 100
// Archived pages read at most while looking for the newest seasons: a page
// covers several months of competitions.
#define LOADER_MAX_ARCHIVE_PAGES 5

/** A competition whose map pool goes into a group. */
enum struct LoaderCompetition {
	int id;
	MapGroup group;
	bool archived;
	char name[COMPETITION_NAME_LENGTH];
	ArrayList maps; /**< its map pool once its answer arrived, else null */
}

static bool s_isLoading;
static int s_maxAge;
static ArrayList s_competitions;         // LoaderCompetition, in the API's order: newest first
static bool s_isRunning[MapGroup_Count]; // a running competition of the group was found
// The archived season of each group that falls back to it, empty until its
// newest competition is found; complete once an older season's came.
static char s_seasonName[MapGroup_Count][COMPETITION_NAME_LENGTH];
static bool s_isSeasonComplete[MapGroup_Count];
static int s_poolsOutstanding;
static bool s_hasFailed;

/** Whether a load runs. */
stock bool Loader_IsLoading() {
	return s_isLoading;
}

/**
 * Starts a load unless one runs.
 *
 * @param maxAge    Seconds a stored answer of the etf2l-api plugin is used.
 * @return          False when a load already runs.
 */
stock bool Loader_Start(int maxAge) {
	if (s_isLoading) {
		return false;
	}
	s_isLoading = true;
	s_maxAge = maxAge;
	s_competitions = new ArrayList(sizeof(LoaderCompetition));
	for (MapGroup group; group < MapGroup_Count; group++) {
		s_isRunning[group] = false;
		s_seasonName[group][0] = '\0';
		s_isSeasonComplete[group] = false;
	}
	s_poolsOutstanding = 0;
	s_hasFailed = false;

	FetchCompetitionPage(false, 1);
	return true;
}

static void FetchCompetitionPage(bool archived, int page) {
	ETF2LCompetitionQuery query = new ETF2LCompetitionQuery();
	query.Archived = archived;
	query.Limit = LOADER_PAGE_LIMIT;
	query.Page = page;
	ETF2LCompetitionList.Fetch(archived ? OnArchivedPage : OnRunningPage, 0, query, s_maxAge);
}

// ------------------------------------------------------------ 1: running

static void OnRunningPage(ETF2LStatus status, ETF2LCompetitionList list, any data) {
	if (!IsAnswered(status)) {
		Fail("the running competitions", status);
		return;
	}

	for (int i = 0; i < list.Length; i++) {
		ETF2LCompetition competition = list.Get(i);
		if (competition.Archived) {
			continue;
		}
		AddCompetition(competition);
		s_isRunning[GroupOf(competition)] = true;
	}
	if (list.HasNextPage) {
		FetchCompetitionPage(false, list.Page + 1);
		return;
	}

	if (IsArchiveNeeded()) {
		FetchCompetitionPage(true, 1);
		return;
	}
	FetchPools();
}

// ----------------------------------------------------------- 2: archived

static void OnArchivedPage(ETF2LStatus status, ETF2LCompetitionList list, any data) {
	if (!IsAnswered(status)) {
		Fail("the archived competitions", status);
		return;
	}

	for (int i = 0; i < list.Length; i++) {
		TakeArchivedSeasonCompetition(list.Get(i));
	}
	if (IsArchiveNeeded() && list.HasNextPage && list.Page < LOADER_MAX_ARCHIVE_PAGES) {
		FetchCompetitionPage(true, list.Page + 1);
		return;
	}

	LogMissingArchivedSeasons();
	FetchPools();
}

/** Whether a group falls back to the archive and its archived season may have more competitions. */
static bool IsSeasonWanted(MapGroup group) {
	return Pools_HasArchiveFallback(group) && !s_isRunning[group] && !s_isSeasonComplete[group];
}

static bool IsArchiveNeeded() {
	for (MapGroup group; group < MapGroup_Count; group++) {
		if (IsSeasonWanted(group)) {
			return true;
		}
	}
	return false;
}

// Adds an archived season competition of a group that falls back to the
// archive when it is of the group's newest archived season; one of an older
// season completes the group's season.
static void TakeArchivedSeasonCompetition(ETF2LCompetition competition) {
	if (!competition.Archived || !competition.IsSeason) {
		return;
	}
	MapGroup group = GroupOf(competition);
	if (!IsSeasonWanted(group)) {
		return;
	}
	char name[COMPETITION_NAME_LENGTH];
	competition.GetName(name, sizeof(name));
	char season[COMPETITION_NAME_LENGTH];
	SeasonNameOf(name, season, sizeof(season));
	if (s_seasonName[group][0] == '\0') {
		strcopy(s_seasonName[group], sizeof(s_seasonName[]), season);
	} else if (!IsSameSeason(s_seasonName[group], season)) {
		s_isSeasonComplete[group] = true;
		return;
	}
	AddCompetition(competition);
}

// "6v6 Season 52 (Summer 2026): Fresh 3rd Place" -> "6v6 Season 52 (Summer 2026)".
static void SeasonNameOf(const char[] competition, char[] season, int maxlength) {
	strcopy(season, maxlength, competition);
	int colon = FindCharInString(season, ':');
	if (colon != -1) {
		season[colon] = '\0';
	}
	TrimString(season);
}

// "6v6 Season 52 (Summer 2026)" and "6v6 Season 52" are the same season.
static bool IsSameSeason(const char[] season1, const char[] season2) {
	char key1[COMPETITION_NAME_LENGTH];
	SeasonKeyOf(season1, key1, sizeof(key1));
	char key2[COMPETITION_NAME_LENGTH];
	SeasonKeyOf(season2, key2, sizeof(key2));
	return StrEqual(key1, key2, false);
}

static void SeasonKeyOf(const char[] season, char[] key, int maxlength) {
	strcopy(key, maxlength, season);
	int parenthesis = StrContains(key, " (");
	if (parenthesis != -1) {
		key[parenthesis] = '\0';
	}
}

static void LogMissingArchivedSeasons() {
	for (MapGroup group; group < MapGroup_Count; group++) {
		if (!Pools_HasArchiveFallback(group) || s_isRunning[group] || s_seasonName[group][0] != '\0') {
			continue;
		}
		char name[32];
		Pools_FormatGroupName(group, LANG_SERVER, name, sizeof(name));
		ETF2L_LogWarning("No running competition and no archived season in the newest %d pages for %s; it has no maps",
		                 LOADER_MAX_ARCHIVE_PAGES, name);
	}
}

// --------------------------------------------------------------- 3: pools

static void FetchPools() {
	s_poolsOutstanding = s_competitions.Length;
	if (s_poolsOutstanding == 0) {
		Finish();
		return;
	}
	LoaderCompetition competition;
	for (int i = 0; i < s_competitions.Length; i++) {
		s_competitions.GetArray(i, competition);
		ETF2LCompetition.Fetch(competition.id, OnPoolAnswered, 0, s_maxAge);
	}
}

static void OnPoolAnswered(ETF2LStatus status, ETF2LCompetition answer, any data) {
	s_poolsOutstanding--;
	if (!IsAnswered(status)) {
		ETF2L_LogError("No map pool of an ETF2L competition (status %d)", status);
		s_hasFailed = true;
	} else {
		StorePool(answer);
	}
	if (s_poolsOutstanding == 0) {
		Finish();
	}
}

static void StorePool(ETF2LCompetition answer) {
	int index = s_competitions.FindValue(answer.Id, LoaderCompetition::id);
	if (index == -1) {
		ETF2L_LogError("The API answered competition %d, which was not asked for", answer.Id);
		s_hasFailed = true;
		return;
	}

	ArrayList maps = new ArrayList(ByteCountToCells(MAP_NAME_LENGTH));
	for (int i = 0; i < answer.MapCount; i++) {
		// One cell more than a valid name tells a longer one apart.
		char map[MAP_NAME_LENGTH + 1];
		answer.GetMap(i, map, sizeof(map));
		if (!MapFiles_IsValidName(map)) {
			char shownMap[MAP_NAME_LENGTH + 1 + ETF2L_ESCAPE_BYTES];
			ETF2L_Escape(map, shownMap, sizeof(shownMap));
			ETF2L_LogWarning("ETF2L competition %d lists \"%s\", which is no valid map name; it is left out",
			                 answer.Id, shownMap);
			continue;
		}
		maps.PushString(map);
	}
	s_competitions.Set(index, maps, LoaderCompetition::maps);
}

// ------------------------------------------------------------------ finish

static void Finish() {
	bool success = !s_hasFailed;
	if (success) {
		HandOverPools();
	}
	DisposeCompetitions();
	s_isLoading = false;
	Loader_OnFinished(success);
}

// Builds the pools from the competitions and hands them to the store.
static void HandOverPools() {
	MapPool pools[MapGroup_Count];
	for (MapGroup group; group < MapGroup_Count; group++) {
		pools[group].Init();
	}
	LoaderCompetition competition;
	for (int i = 0; i < s_competitions.Length; i++) {
		s_competitions.GetArray(i, competition);
		pools[competition.group].AddCompetition(competition.name, competition.maps);
		if (competition.archived) {
			pools[competition.group].fromArchive = true;
			strcopy(pools[competition.group].season, COMPETITION_NAME_LENGTH, s_seasonName[competition.group]);
		}
	}
	for (MapGroup group; group < MapGroup_Count; group++) {
		pools[group].Finish();
	}
	Pools_Replace(pools);
}

// ----------------------------------------------------------------- helpers

// Adds a competition once: list pages are stored answers of their own ages,
// so a competition that moved between two pages' answers comes twice.
static void AddCompetition(ETF2LCompetition answer) {
	if (s_competitions.FindValue(answer.Id, LoaderCompetition::id) != -1) {
		return;
	}
	LoaderCompetition competition;
	competition.id = answer.Id;
	competition.group = GroupOf(answer);
	competition.archived = answer.Archived;
	answer.GetName(competition.name, sizeof(competition.name));
	competition.maps = null;
	s_competitions.PushArray(competition);
}

static MapGroup GroupOf(ETF2LCompetition competition) {
	char teamType[64];
	competition.GetTeamType(teamType, sizeof(teamType));
	return Pools_GroupOfTeamType(teamType);
}

static bool IsAnswered(ETF2LStatus status) {
	return status == ETF2LStatus_OK || status == ETF2LStatus_Stale;
}

static void Fail(const char[] what, ETF2LStatus status) {
	ETF2L_LogError("The ETF2L API gave no list of %s (status %d)", what, status);
	s_hasFailed = true;
	Finish();
}

static void DisposeCompetitions() {
	if (s_competitions == null) {
		return;
	}
	for (int i = 0; i < s_competitions.Length; i++) {
		ArrayList maps = s_competitions.Get(i, LoaderCompetition::maps);
		delete maps;
	}
	delete s_competitions;
}
