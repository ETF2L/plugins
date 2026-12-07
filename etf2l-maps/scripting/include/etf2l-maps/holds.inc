/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The held sm_map and changelevel: a map command to a map the server does
 * not have is held here, the map downloaded, and the command given again
 * once the download put the map on the server, so that etf2l-sourcetv's
 * map change wait applies to it as to any other. A map the server has
 * passes untouched; etf2l-sourcetv only ever holds back those.
 *
 *   - sm_map is held for whoever may use it and may download (the server
 *     console too), changelevel only from the server console.
 *   - A name that is no valid map name (MapFiles_IsValidName), or that the
 *     two commands find themselves, fuzzy matches included
 *     (MapAvailability.IsFoundByMapCommands), passes untouched.
 *   - A hold belongs to a download job. A command held for a map that is
 *     downloading or queued already joins that job; the newest command
 *     replaces an older one.
 *   - The command is given again only on the map start it was held on, and
 *     sm_map only while who gave it is in game. A command given again is let
 *     through once: a map the server still does not find after its download
 *     (gameinfo.txt not searching download/) would be held and downloaded
 *     again without end.
 *
 * Part of etf2l-maps.sp, included at its end: it calls the download
 * requests' Requests_CanDownload, Requests_Download, Requests_UserIdOf, Requests_TellMap and
 * Requests_TellRequester (requests.inc) and the progress panel's Progress_Watch.
 */

#if defined _etf2l_maps_holds_included
#endinput
#endif
#define _etf2l_maps_holds_included

#include <etf2l-maps/availability>
#include <etf2l-maps/download>

/** The command a hold gives again. */
enum HeldCommand {
	HeldCommand_Changelevel = 0, /**< changelevel, from the server console */
	HeldCommand_SmMap            /**< sm_map, as its giver gave it */
}

/** A command held for a download job. */
enum struct Hold {
	int jobId;
	HeldCommand command;
	int by;        /**< user id of who gave the command, 0 for the server console */
	int mapSerial; /**< the map start the command was given on */
}

static ArrayList s_Holds; // Hold, one per job at most
// Counts map starts; a command is given again only on the one it was held on.
static int s_MapSerial;
// The map whose command is given again now, which the listeners let through
// once.
static char s_LetThroughMap[MAP_NAME_LENGTH];

/** Starts holding sm_map and changelevel. */
void Holds_Init() {
	s_Holds = new ArrayList(sizeof(Hold));
	AddCommandListener(Listener_SmMap, "sm_map");
	AddCommandListener(Listener_Changelevel, "changelevel");
}

/**
 * Counts the map, so that a hold of the last map never lets a command
 * through on this one.
 */
void Holds_OnMapStart() {
	s_MapSerial++;
}

/**
 * Forgets the map let through once.
 */
void Holds_OnMapEnd() {
	s_LetThroughMap[0] = '\0';
}

/**
 * Who holds a command for a download job.
 *
 * @return            The user id, 0 for the server console, -1 for nobody.
 */
int Holds_HolderOf(int jobId) {
	int index = s_Holds.FindValue(jobId, Hold::jobId);
	return index == -1 ? -1 : s_Holds.Get(index, Hold::by);
}

/**
 * Ends the hold of a finished download job: its command is given again when
 * the map is on the server now and the map did not change since.
 */
void Holds_OnDownloadFinished(DownloadJob job, bool isOnServer) {
	int index = s_Holds.FindValue(job.id, Hold::jobId);
	if (index == -1) {
		return;
	}
	Hold hold;
	s_Holds.GetArray(index, hold);
	s_Holds.Erase(index);
	if (!isOnServer || hold.mapSerial != s_MapSerial) {
		return;
	}
	GiveAgain(hold, job.map);
}

/** Drops every hold: the queue ran empty, so no held download finishes any more. */
void Holds_OnIdle() {
	s_Holds.Clear();
}

static Action Listener_SmMap(int client, const char[] command, int argc) {
	if (argc < 1 || !Requests_CanDownload(client) || !CheckCommandAccess(client, "sm_map", ADMFLAG_CHANGEMAP)) {
		return Plugin_Continue;
	}
	// One cell more than a valid name tells a longer one apart.
	char map[MAP_NAME_LENGTH + 1];
	GetCmdArg(1, map, sizeof(map));
	return HoldForDownload(client, map, HeldCommand_SmMap);
}

static Action Listener_Changelevel(int client, const char[] command, int argc) {
	if (client != 0 || argc < 1 || !Requests_CanDownload(client)) {
		return Plugin_Continue;
	}
	char map[MAP_NAME_LENGTH + 1];
	GetCmdArg(1, map, sizeof(map));
	return HoldForDownload(client, map, HeldCommand_Changelevel);
}

static Action HoldForDownload(int client, const char[] map, HeldCommand command) {
	if (IsLetThrough(map) || !MapFiles_IsValidName(map)) {
		return Plugin_Continue;
	}
	MapAvailability availability;
	Availability_Find(map, availability);
	if (availability.IsFoundByMapCommands()) {
		return Plugin_Continue;
	}

	Requests_TellMap(client, "{warning}", "ETF2L maps: Missing, downloading", map);
	int jobId = Downloads_FindJob(map);
	if (jobId != 0) {
		LogAction(client, -1, "\"%L\" asked for \"%s\" once its running download is done", client, map);
		Requests_TellMap(client, "{success}", "ETF2L maps: Follow-up attached", map);
	} else {
		jobId = Requests_Download(client, map, false);
	}
	if (jobId == 0) {
		return Plugin_Handled;
	}
	SetHold(jobId, command, Requests_UserIdOf(client));
	if (client != 0) {
		Progress_Watch(client, MenuReturn_Nothing);
	}
	return Plugin_Handled;
}

// Whether the map is the one whose command is given again now; lets it
// through only once.
static bool IsLetThrough(const char[] map) {
	if (s_LetThroughMap[0] == '\0' || !StrEqual(map, s_LetThroughMap, false)) {
		return false;
	}
	s_LetThroughMap[0] = '\0';
	return true;
}

// Holds the command for the job, replacing the one it had.
static void SetHold(int jobId, HeldCommand command, int by) {
	Hold hold;
	hold.jobId = jobId;
	hold.command = command;
	hold.by = by;
	hold.mapSerial = s_MapSerial;
	int index = s_Holds.FindValue(jobId, Hold::jobId);
	if (index == -1) {
		s_Holds.PushArray(hold);
		return;
	}
	s_Holds.SetArray(index, hold);
}

static void GiveAgain(Hold hold, const char[] map) {
	MapAvailability availability;
	Availability_Find(map, availability);
	if (!availability.IsFoundByMapCommands()) {
		ETF2L_LogError("%s was downloaded, but the server does not find it (does gameinfo.txt search download/?); "
		               ... "the %s is given once without holding it", map,
		               hold.command == HeldCommand_SmMap ? "sm_map" : "changelevel");
		Requests_TellRequester(hold.by, "{error}", "ETF2L maps: Follow-up not found", map);
	}
	switch (hold.command) {
		case HeldCommand_Changelevel: {
			LetThroughOnce(map);
			ServerCommand("changelevel \"%s\"", map);
		}
		case HeldCommand_SmMap: {
			GiveSmMapAgain(hold.by, map);
		}
	}
}

// sm_map again for who gave it, unless they left.
static void GiveSmMapAgain(int by, const char[] map) {
	if (by == 0) {
		LetThroughOnce(map);
		ServerCommand("sm_map \"%s\"", map);
		return;
	}
	int client = GetClientOfUserId(by);
	if (client == 0 || !IsClientInGame(client)) {
		return;
	}
	// FakeClientCommand runs the command at once, so the mark comes first.
	LetThroughOnce(map);
	FakeClientCommand(client, "sm_map \"%s\"", map);
}

static void LetThroughOnce(const char[] map) {
	strcopy(s_LetThroughMap, sizeof(s_LetThroughMap), map);
}
