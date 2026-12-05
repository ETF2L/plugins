/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * How a map stands on this server: the one place that asks FindMap and the
 * file system, for the menu, the console listing, the map change, the
 * download queue, "sm_etf2l_maps download" and the held sm_map and
 * changelevel. Each of them states its own rule against the same answer:
 *
 *   - IsOnServer: the server has exactly this map, as a file of its own
 *     name or under another name changelevel takes (a workshop map). A map
 *     that only starts with the name (cp_sunshine_event for cp_sunshine) or
 *     a workshop map not yet fetched does not count. The menu, the console
 *     listing, the map change, the download queue and "sm_etf2l_maps
 *     download" ask this.
 *   - IsFoundByMapCommands: sm_map and changelevel find something for the
 *     name, fuzzy matches included, as they take one themselves. The held
 *     commands (holds.inc) ask this, before holding and before giving one
 *     again.
 *   - isReplaceable: the map is a loose file in maps/ or download/maps/,
 *     which a forced download replaces.
 */

#if defined _etf2l_maps_availability_included
#endinput
#endif
#define _etf2l_maps_availability_included

#include <etf2l-maps/mapfiles>

/** How FindMap finds a map on this server. */
enum MapStanding {
	MapStanding_Missing = 0, /**< nothing for the name */
	MapStanding_Inexact,     /**< only a map starting with the name, or a workshop map not yet fetched */
	MapStanding_Available,   /**< exactly this map, not the current one */
	MapStanding_Current      /**< exactly this map, the one the server runs */
}

/** The whole answer to how a map stands on this server (Availability_Find). */
enum struct MapAvailability {
	MapStanding standing;
	/** The name changelevel takes: FindMap's for an exact match, the map itself otherwise. */
	char resolved[PLATFORM_MAX_PATH];
	/** Whether the map is a loose file in maps/ or download/maps/. */
	bool isReplaceable;
	/** With isReplaceable: that file, which a forced download replaces. */
	char replaceablePath[PLATFORM_MAX_PATH];

	/** Whether the server has exactly this map, the current one included. */
	bool IsOnServer() {
		return this.standing == MapStanding_Available || this.standing == MapStanding_Current;
	}

	/** Whether sm_map and changelevel find something for the name, fuzzy matches included. */
	bool IsFoundByMapCommands() {
		return this.standing != MapStanding_Missing;
	}
}

/** Finds how a map stands on this server. */
stock void Availability_Find(const char[] map, MapAvailability availability) {
	availability.standing = FindStanding(map, availability.resolved, sizeof(availability.resolved));
	availability.isReplaceable =
		FindReplaceablePath(map, availability.replaceablePath, sizeof(availability.replaceablePath));
}

/** Whether a map name is the map the server runs. */
stock bool Availability_IsCurrentMap(const char[] map) {
	char current[PLATFORM_MAX_PATH];
	GetCurrentMap(current, sizeof(current));
	return StrEqual(current, map, false);
}

static MapStanding FindStanding(const char[] map, char[] resolved, int maxlength) {
	switch (FindMap(map, resolved, maxlength)) {
		case FindMap_Found, FindMap_NonCanonical: {
			return Availability_IsCurrentMap(resolved) ? MapStanding_Current : MapStanding_Available;
		}
		case FindMap_FuzzyMatch, FindMap_PossiblyAvailable: {
			strcopy(resolved, maxlength, map);
			return MapStanding_Inexact;
		}
	}
	strcopy(resolved, maxlength, map);
	return MapStanding_Missing;
}

// Its loose file in maps/ or download/maps/; false for a workshop map, one
// in a VPK or in custom/, and a missing one.
static bool FindReplaceablePath(const char[] map, char[] path, int maxlength) {
	FormatEx(path, maxlength, "%s/%s.bsp", MAPS_DIR, map);
	if (FileExists(path)) {
		return true;
	}
	FormatEx(path, maxlength, "%s/%s.bsp", DOWNLOADED_MAPS_DIR, map);
	return FileExists(path);
}
