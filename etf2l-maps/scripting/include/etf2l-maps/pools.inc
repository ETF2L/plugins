/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The map pools of the menu: one pool per group of competitions (6v6, 9v9,
 * other modes), each the merged, sorted map list of the competitions it was
 * built from. The pools of the last successful load are stored here: the
 * loader hands them over (Pools_Replace), the menu and the console listing
 * read them (Pools_IsLoaded, Pools_Get). On a server whose home team
 * (etf2l-team, optional) is a 6v6 or Highlander team, only that team's group
 * is shown.
 */

#if defined _etf2l_maps_pools_included
#endinput
#endif
#define _etf2l_maps_pools_included

#undef REQUIRE_PLUGIN
#include <etf2l-team>
#define REQUIRE_PLUGIN

#define MAP_NAME_LENGTH 64
#define COMPETITION_NAME_LENGTH 128

/** The groups competitions are sorted into, by their team type. */
enum MapGroup {
	MapGroup_6v6 = 0, /**< team types starting with "6v6" */
	MapGroup_9v9,     /**< team types starting with "Highlander" */
	MapGroup_Other,   /**< every other team type */
	MapGroup_Count
}

/** The phrase of each group's name. */
static const char s_groupPhrases[MapGroup_Count][] = {"ETF2L maps: Group 6v6", "ETF2L maps: Group 9v9",
                                                      "ETF2L maps: Group other"};

/** The group of a competition's team type as the API names it ("6v6 Fun Team", "Highlander"). */
stock MapGroup Pools_GroupOfTeamType(const char[] teamType) {
	if (StrContains(teamType, "6v6", false) == 0) {
		return MapGroup_6v6;
	}
	if (StrContains(teamType, "Highlander", false) == 0) {
		return MapGroup_9v9;
	}
	return MapGroup_Other;
}

/** Whether a group falls back to the newest archived season when no competition of it runs. */
stock bool Pools_HasArchiveFallback(MapGroup group) {
	return group != MapGroup_Other;
}

/** Writes a group's name in a client's language (LANG_SERVER for the console). */
stock void Pools_FormatGroupName(MapGroup group, int client, char[] buffer, int maxlength) {
	FormatEx(buffer, maxlength, "%T", s_groupPhrases[group], client);
}

/**
 * The maps of one group: the merged pools of its competitions, each map once
 * and sorted by name, with the names of the competitions they came from.
 */
enum struct MapPool {
	ArrayList maps;         /**< map names, sorted, each once */
	ArrayList competitions; /**< names of the competitions, in the order they were added */
	bool fromArchive;       /**< built from an archived season because no competition of the group runs */
	/** With fromArchive: the season's name, such as "6v6 Season 52 (Summer 2026)". */
	char season[COMPETITION_NAME_LENGTH];

	void Init() {
		this.maps = new ArrayList(ByteCountToCells(MAP_NAME_LENGTH));
		this.competitions = new ArrayList(ByteCountToCells(COMPETITION_NAME_LENGTH));
		this.fromArchive = false;
		this.season[0] = '\0';
	}

	void Dispose() {
		delete this.maps;
		delete this.competitions;
	}

	/** Adds a competition's name and those of its maps the pool does not have yet. */
	void AddCompetition(const char[] name, ArrayList maps) {
		this.competitions.PushString(name);
		for (int i = 0; i < maps.Length; i++) {
			char map[MAP_NAME_LENGTH];
			maps.GetString(i, map, sizeof(map));
			if (this.maps.FindString(map) == -1) {
				this.maps.PushString(map);
			}
		}
	}

	/** Sorts the maps by name; call once all competitions are added. */
	void Finish() {
		this.maps.SortCustom(Pools_CompareMapNames);
	}
}

static int Pools_CompareMapNames(int index1, int index2, Handle array, Handle hndl) {
	ArrayList maps = view_as<ArrayList>(array);
	char map1[MAP_NAME_LENGTH];
	maps.GetString(index1, map1, sizeof(map1));
	char map2[MAP_NAME_LENGTH];
	maps.GetString(index2, map2, sizeof(map2));
	return strcmp(map1, map2, false);
}

// The pools of the last successful load, read only once stored.
static MapPool s_pools[MapGroup_Count];
static bool s_isLoaded;

/** Whether a load succeeded: the pools are there. */
stock bool Pools_IsLoaded() {
	return s_isLoaded;
}

/**
 * A group's pool as the last successful load built it. Its lists stay the
 * store's: read them, never change or delete them, and do not keep them past
 * the next load.
 *
 * @error             No load succeeded yet.
 */
stock void Pools_Get(MapGroup group, MapPool pool) {
	if (!s_isLoaded) {
		ThrowError("The map pools are not loaded yet");
	}
	pool = s_pools[group];
}

/** Stores the pools of a load, MapGroup_Count of them, deleting the ones before. */
stock void Pools_Replace(const MapPool[] pools) {
	for (MapGroup group; group < MapGroup_Count; group++) {
		if (s_isLoaded) {
			s_pools[group].Dispose();
		}
		s_pools[group] = pools[group];
	}
	s_isLoaded = true;
}

/**
 * The group of the home team's type, the only one shown when it is known:
 * false unless etf2l-team runs and its team is a 6v6 or a Highlander team.
 */
stock bool Pools_FindHomeTeamGroup(MapGroup &group) {
	if (GetFeatureStatus(FeatureType_Native, "ETF2LHomeTeam.GetType") != FeatureStatus_Available) {
		return false;
	}
	switch (ETF2LHomeTeam.GetType()) {
		case ETF2LTeamType_6v6: {
			group = MapGroup_6v6;
			return true;
		}
		case ETF2LTeamType_Highlander: {
			group = MapGroup_9v9;
			return true;
		}
	}
	return false;
}
