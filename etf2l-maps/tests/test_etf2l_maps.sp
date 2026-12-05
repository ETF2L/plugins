/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-maps plugin with the real etf2l, etf2l-api
 * and etf2l-team plugins, SourceMod's basecommands (sm_map) and the getopt,
 * smarchive and SMJansson extensions. The server runs cp_sunshine and has
 * cp_badlands, cp_process_f12 and koth_product_final (test.sh's --map and
 * --maps), none of them as a file of its own.
 *
 * Covered: the groups and their map pools (merged, sorted, invalid names
 * left out and logged, groups without maps hidden), the archive fallback of
 * 6v6 and when it is asked for, the home team's group, the load (waiting
 * players, failures, the pools kept, stored answers), the console listing
 * and the etf2l plugin's subcommand and menu entry, the menu and the map
 * panel as admins and players see them, the map change, the downloads (bz2
 * first, plain .bsp, 8 MB ranges, a server without ranges, the progress
 * panel, cancel and its temp files, the queue, every result, a
 * download/maps/ that turns read-only, forced downloads), the local fast
 * download, the held sm_map and changelevel with their follow-ups, the
 * commands of sm_etf2l_maps, the admin overrides and the cvars. Whether the
 * engine finds and loads a map in download/maps/ is not tested.
 *
 * Fakes:
 *   - The ETF2L API (http://etf2l.test, set in OnTestBoot) is answered by
 *     smrunner's SteamWorks stand-in from tests/fixtures/steamworks.json:
 *     the competitions of fixtures/competition/ (6v6 falls back to its
 *     archived season 52, 9v9 merges the running Highlander competitions,
 *     the made up Ultiduo cup 9001 fills Other modes with two invalid map
 *     names) and etf2l-team's teams 4242 (6v6), 4343 (Highlander) and 4545
 *     (2v2). tests/fixtures/variants/ holds other running lists, which
 *     tests route to in OnTestBoot; 1062 is a made up running 6v6
 *     competition.
 *   - The fast download server (http://fastdl.test/maps) is answered by
 *     routes of the tests with the maps test.sh writes into
 *     fixtures/maps/: small.bsp (4 KB), large.bsp (17 MB), notamap.bsp
 *     and their .bz2; a map without a route gets the stand-in's 404. A
 *     server without range support is a hook that drops the Range header;
 *     Steam's progress of an answer in one piece is a mock, as the stand-in
 *     tells 0% until an answer that is not streamed is complete.
 *   - FindMap is mocked: smrunner's engine finds only maps in maps/ and
 *     those of --map and --maps, a server also those in download/maps/,
 *     which the mock adds; tests also make it answer a fuzzy match or a
 *     workshop map not fetched yet. The engine's changelevel still does not
 *     find downloaded maps, so follow-ups are checked by the changelevel
 *     commands a listener of this plugin sees and by FakeClientCommand's
 *     calls.
 *   - Without smarchive is a hook of GetFeatureStatus that answers its
 *     natives unavailable.
 *   - The end of the download queue is seen by a breakpoint on the
 *     plugin's Downloads_OnIdle.
 *   - The local fast download needs an absolute path: test.sh writes its
 *     root into fixtures/fastdl-root.txt, and each test named "Fastdl"
 *     gets a directory of its own below it.
 *
 * This file sets the tests up and holds their shared helpers; the tests
 * themselves, one file per topic, are in test_etf2l_maps/.
 */

#include <sourcemod>
#include <SteamWorks>
#include <smrunner>
#include <smrunner-steamworks>

#pragma semicolon 1
#pragma newdecls required

#define API_URL "http://etf2l.test"
#define FASTDL_URL "http://fastdl.test/maps"
#define RUNNING_LIST_URL API_URL ... "/competition/list?archived=0&limit=100&page=1"
#define ARCHIVED_LIST_URL API_URL ... "/competition/list?archived=1&limit=100&page=1"
// Frames enough for every answer of a load to arrive.
#define LOAD_FRAMES 60
// Frames a delayed answer of the fast download server takes.
#define SLOW_FRAMES 100
#define CONSOLE_LENGTH 16384

#define CURRENT_MAP "cp_sunshine"
#define AVAILABLE_MAP "cp_process_f12"
#define OTHER_AVAILABLE_MAP "koth_product_final"
#define MISSING_MAP "cp_gullywash_f9"
#define OTHER_MISSING_MAP "cp_metalworks_f7"

// With "cp_" a name of 64 characters, one more than a map name may have.
#define LONG_NAME_TAIL "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
// A download URL of 440 characters, one more than its map URLs leave room
// for.
#define TOO_LONG_DOWNLOAD_URL "http://fastdl.test/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
// With "/" a fast download path of 145 characters, one more than its files'
// file:// paths leave room for.
#define TOO_LONG_FASTDL_TAIL "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"

#define SMALL_MAP_BYTES 4096
#define LARGE_MAP_BYTES 17825792

// Whether the FindMap mock finds maps in download/maps/, as a server does.
bool g_findsDownloads = true;
// Answers of the FindMap mock for single names: FindMapResult by name.
StringMap g_findMapAnswers;
// The changelevel commands given since the last ClearChangelevels.
ArrayList g_changelevels;
// Counts the download queue running empty (Downloads_OnIdle), and the
// count WaitForDownloads saw last.
int g_idleBreakpoint;
int g_idleHitsSeen;
// The local fast download directory of a test named "Fastdl", absolute.
char g_fastdlDir[PLATFORM_MAX_PATH];

public void OnPluginStart() {
	AddCommandListener(Listener_Changelevel, "changelevel");
}

// The configs of etf2l-api, etf2l-team and etf2l-maps by the test's name,
// the variants of the API's answers it needs from the start, the leftovers
// of an earlier run, and the FindMap mock.
public void OnTestBoot(const char[] test) {
	g_findMapAnswers = new StringMap();
	g_changelevels = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	Runner.MockNative("FindMap", Mock_FindMap);
	g_idleBreakpoint = Runner.BreakAtFunction("Downloads_OnIdle", Break_Nothing);

	WriteConfig("cfg/sourcemod/etf2l-api.cfg", "sm_etf2l_api_url \"" ... API_URL ... "\"\n");
	WriteTeamConfig(test);
	WriteMapsConfig(test);
	RouteVariants(test);
	WriteLeftovers(test);
}

void WriteTeamConfig(const char[] test) {
	if (StrContains(test, "SixVsSixHomeTeam") != -1) {
		WriteConfig("cfg/sourcemod/etf2l-team.cfg", "sm_etf2l_team_id 4242\n");
	} else if (StrContains(test, "HighlanderHomeTeam") != -1) {
		WriteConfig("cfg/sourcemod/etf2l-team.cfg", "sm_etf2l_team_id 4343\n");
	} else if (StrContains(test, "OtherHomeTeam") != -1) {
		WriteConfig("cfg/sourcemod/etf2l-team.cfg", "sm_etf2l_team_id 4545\n");
	} else {
		WriteConfig("cfg/sourcemod/etf2l-team.cfg", "sm_etf2l_team_id \"\"\n");
	}
}

void WriteMapsConfig(const char[] test) {
	char config[1024];
	if (StrContains(test, "TrailingSlash") != -1) {
		strcopy(config, sizeof(config), "sm_etf2l_maps_download_url \"" ... FASTDL_URL ... "/\"\n");
	} else if (StrContains(test, "TooLongDownloadUrl") != -1) {
		strcopy(config, sizeof(config), "sm_etf2l_maps_download_url \"" ... TOO_LONG_DOWNLOAD_URL ... "\"\n");
	} else if (StrContains(test, "WithoutADownloadUrl") != -1) {
		strcopy(config, sizeof(config), "sm_etf2l_maps_download_url \"\"\n");
	} else {
		strcopy(config, sizeof(config), "sm_etf2l_maps_download_url \"" ... FASTDL_URL ... "\"\n");
	}
	if (StrContains(test, "DownloadsOff") != -1) {
		StrCat(config, sizeof(config), "sm_etf2l_maps_download 0\n");
	}
	if (StrContains(test, "SizeLimit") != -1) {
		StrCat(config, sizeof(config), "sm_etf2l_maps_download_maxsize 16\n");
	}
	if (StrContains(test, "RelativeFastdl") != -1) {
		StrCat(config, sizeof(config), "sm_etf2l_maps_fastdl_path \"fastdl/maps\"\n");
	} else if (StrContains(test, "TooLongFastdl") != -1) {
		StrCat(config, sizeof(config), "sm_etf2l_maps_fastdl_path \"/" ... TOO_LONG_FASTDL_TAIL ... "\"\n");
	} else if (StrContains(test, "Fastdl") != -1) {
		PrepareFastdlDirectory(test, StrContains(test, "MissingFastdl") == -1);
		Format(config, sizeof(config), "%ssm_etf2l_maps_fastdl_path \"%s\"\n", config, g_fastdlDir);
	}
	WriteConfig("cfg/sourcemod/etf2l-maps.cfg", config);
}

// A directory of the test's own below the root test.sh made.
void PrepareFastdlDirectory(const char[] test, bool shouldExist) {
	File file = OpenFile("fixtures/fastdl-root.txt", "r");
	char root[PLATFORM_MAX_PATH];
	file.ReadLine(root, sizeof(root));
	delete file;
	TrimString(root);
	FormatEx(g_fastdlDir, sizeof(g_fastdlDir), "%s/%s", root, test);
	if (shouldExist) {
		char url[PLATFORM_MAX_PATH];
		FastdlUrl("", url, sizeof(url));
		CreateDirectory(url, 0o755);
	}
}

// The file:// path of a file in the test's fast download directory, or of
// the directory itself for an empty name.
void FastdlUrl(const char[] name, char[] url, int maxlength) {
	if (name[0] == '\0') {
		FormatEx(url, maxlength, "file://%s", g_fastdlDir);
	} else {
		FormatEx(url, maxlength, "file://%s/%s", g_fastdlDir, name);
	}
}

bool FastdlFileExists(const char[] name) {
	char url[PLATFORM_MAX_PATH];
	FastdlUrl(name, url, sizeof(url));
	return FileExists(url);
}

int FastdlFileSize(const char[] name) {
	char url[PLATFORM_MAX_PATH];
	FastdlUrl(name, url, sizeof(url));
	return FileSize(url);
}

void WriteFastdlFile(const char[] name, const char[] content) {
	char url[PLATFORM_MAX_PATH];
	FastdlUrl(name, url, sizeof(url));
	WriteTextFile(url, content);
}

void RouteVariants(const char[] test) {
	if (StrContains(test, "RunningSixVsSix") != -1) {
		RunnerHttp.RouteFile(k_EHTTPMethodGET, RUNNING_LIST_URL, "fixtures/variants/list-running-6v6.json");
	} else if (StrContains(test, "CompetitionListedTwice") != -1) {
		RunnerHttp.RouteFile(k_EHTTPMethodGET, RUNNING_LIST_URL, "fixtures/variants/list-running-duplicate.json");
	} else if (StrContains(test, "WithoutOtherModes") != -1) {
		RunnerHttp.RouteFile(k_EHTTPMethodGET, RUNNING_LIST_URL, "fixtures/variants/list-running-no-other.json");
	} else if (StrContains(test, "NoCompetitions") != -1) {
		RunnerHttp.RouteFile(k_EHTTPMethodGET, RUNNING_LIST_URL, "fixtures/variants/list-empty.json");
		RunnerHttp.RouteFile(k_EHTTPMethodGET, ARCHIVED_LIST_URL, "fixtures/variants/list-empty.json");
	} else if (StrContains(test, "DuringTheLoad") != -1) {
		RunnerHttp.RouteFile(k_EHTTPMethodGET, RUNNING_LIST_URL, "fixtures/competition/list-running.json",
		                     k_EHTTPStatusCode200OK, 200);
	} else if (StrContains(test, "FailedLoad") != -1) {
		RunnerHttp.RouteFailure(k_EHTTPMethodGET, API_URL ... "/competition/list*", RunnerHttpFailure_Io);
	}
}

// Temp files an interrupted run left behind, for the tests of their removal.
void WriteLeftovers(const char[] test) {
	if (StrContains(test, "LeftoverDownloadTempFiles") != -1) {
		CreateDirectory("download", 0o755);
		CreateDirectory("download/maps", 0o755);
		WriteTextFile("download/maps/cp_old.bsp.etf2l-maps-27015-3.part", "VBSP");
		WriteTextFile("maps/cp_old.bsp.etf2l-maps-27015-4.chunk", "VBSP");
		WriteTextFile("download/maps/cp_old.bsp.etf2l-maps-27016-3.part", "VBSP");
	}
	if (StrContains(test, "LeftoverFastdlTempFiles") != -1) {
		WriteFastdlFile("cp_old.bsp.bz2.etf2l-maps-27015-3.new", "BZh");
		WriteFastdlFile("cp_old.bsp.bz2.etf2l-maps-27016-3.new", "BZh");
	}
}

void WriteConfig(const char[] path, const char[] content) {
	CreateDirectory("cfg/sourcemod", 0o755);
	WriteTextFile(path, content);
}

void WriteTextFile(const char[] path, const char[] content) {
	File file = OpenFile(path, "wb");
	file.WriteString(content, false);
	delete file;
}

// FindMap as a server answers it: also the maps in download/maps/, and the
// answers a test set for single names.
any Mock_FindMap(RunnerCall call) {
	char map[PLATFORM_MAX_PATH];
	call.GetArgString(1, map, sizeof(map));
	FindMapResult answer;
	if (g_findMapAnswers.GetValue(map, answer)) {
		call.SetArgString(2, map, call.Arg(3));
		return answer;
	}
	FindMapResult result = call.CallOriginal();
	if (result != FindMap_NotFound || !g_findsDownloads) {
		return result;
	}
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "download/maps/%s.bsp", map);
	return FileExists(path) ? FindMap_Found : FindMap_NotFound;
}

Action Listener_Changelevel(int client, const char[] command, int argc) {
	char map[PLATFORM_MAX_PATH];
	GetCmdArg(1, map, sizeof(map));
	g_changelevels.PushString(map);
	return Plugin_Continue;
}

// Without the smarchive extension, as the plugin sees it.
Action Pre_GetFeatureStatusWithoutSmarchive(RunnerCall call) {
	char name[128];
	call.GetArgString(2, name, sizeof(name));
	if (StrContains(name, "Compression.") != 0) {
		return Plugin_Continue;
	}
	call.Result = FeatureStatus_Unavailable;
	return Plugin_Handled;
}

// A download server without range support: the Range header is never sent.
Action Pre_SetHeaderValueWithoutRange(RunnerCall call) {
	char name[32];
	call.GetArgString(2, name, sizeof(name));
	if (!StrEqual(name, "Range", false)) {
		return Plugin_Continue;
	}
	call.Result = true;
	return Plugin_Handled;
}

// Steam's progress of every request, half way. The stand-in tells 0% for an
// answer that is not streamed until it is complete.
any Mock_GetDownloadProgressPctHalfWay(RunnerCall call) {
	call.SetArgRef(2, 50.0);
	return true;
}

Action Pre_Count(RunnerCall call) {
	return Plugin_Continue;
}

void Break_Nothing(Breakpoint frame) {
}

// ----------------------------------------------------------------- helpers

/** Runs frames until the load of the map pools is done. */
void WaitForPools() {
	Runner.Frames(LOAD_FRAMES);
}

int ConnectAdmin(const char[] name = "kaiser") {
	int client = Runner.ConnectClient(name);
	SetUserFlagBits(client, ADMFLAG_CHANGEMAP);
	return client;
}

int ConnectPlayer(const char[] name = "mirai") {
	return Runner.ConnectClient(name);
}

/** Opens the menu and the maps of a group. */
void OpenGroup(int client, const char[] group) {
	Runner.ClientCommand(client, "sm_etf2l_maps");
	Runner.SelectMenuItem(client, group);
}

/** Answers the map from a file of fixtures/maps/, as .bsp or .bsp.bz2. */
void RouteMap(const char[] map, const char[] fixture, bool isBz2 = false, int delayFrames = 0) {
	char url[256];
	MapUrl(map, isBz2, url, sizeof(url));
	char file[PLATFORM_MAX_PATH];
	FormatEx(file, sizeof(file), "fixtures/maps/%s", fixture);
	RunnerHttp.RouteFile(k_EHTTPMethodGET, url, file, k_EHTTPStatusCode200OK, delayFrames);
}

void MapUrl(const char[] map, bool isBz2, char[] url, int maxlength) {
	FormatEx(url, maxlength, "%s/%s.bsp%s", FASTDL_URL, map, isBz2 ? ".bz2" : "");
}

int CountMapRequests(const char[] map, bool isBz2) {
	char url[256];
	MapUrl(map, isBz2, url, sizeof(url));
	return RunnerHttp.CountRequests(url);
}

int IndexOfMapRequest(const char[] map, bool isBz2, int start = 0) {
	char url[256];
	MapUrl(map, isBz2, url, sizeof(url));
	return RunnerHttp.FindRequest(url, k_EHTTPMethodGET, start);
}

int DownloadedSize(const char[] map) {
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "download/maps/%s.bsp", map);
	return FileSize(path);
}

bool IsDownloaded(const char[] map) {
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "download/maps/%s.bsp", map);
	return FileExists(path);
}

/** Whether the download queue ran empty since the last WaitForDownloads. */
bool HasGoneIdle() {
	return Runner.BreakpointHits(g_idleBreakpoint) > g_idleHitsSeen;
}

/** Runs frames until the download queue ran empty; decompressions work on threads. */
void WaitForDownloads() {
	Assert.True(Runner.WaitUntil(HasGoneIdle, 20.0), "the downloads ended within 20 seconds");
	g_idleHitsSeen = Runner.BreakpointHits(g_idleBreakpoint);
	Runner.Frames(2);
}

/** How many messages of the client contain the text. */
int CountReceived(int client, const char[] text) {
	int count = 0;
	for (int i = 0; i < Runner.ClientMessageCount(client); i++) {
		char message[1024];
		Runner.GetClientMessage(client, i, message, sizeof(message));
		if (StrContains(message, text) != -1) {
			count++;
		}
	}
	return count;
}

void AssertRange(int index, const char[] expected) {
	char range[64];
	RunnerHttp.GetRequest(index).GetHeader("Range", range, sizeof(range));
	Assert.StrEqual(range, expected, "the range of request %d", index);
}

void ClearChangelevels() {
	g_changelevels.Clear();
}

bool StartsWithBspHeader(const char[] path) {
	File file = OpenFile(path, "rb");
	if (file == null) {
		return false;
	}
	int magic;
	bool isRead = file.ReadInt32(magic);
	delete file;
	return isRead && magic == 0x50534256;
}

// Whether a temp file of a download is left in download/maps/ or maps/.
bool HasDownloadTempFiles() {
	return HasDownloadTempFileIn("download/maps") || HasDownloadTempFileIn("maps");
}

bool HasDownloadTempFileIn(const char[] directory) {
	DirectoryListing listing = OpenDirectory(directory);
	if (listing == null) {
		return false;
	}
	char name[PLATFORM_MAX_PATH];
	FileType type;
	bool isFound = false;
	while (!isFound && listing.GetNext(name, sizeof(name), type)) {
		isFound = StrContains(name, ".etf2l-maps-") != -1;
	}
	delete listing;
	return isFound;
}

// Whether the shared ETF2L log of today has a line containing text.
bool SharedLogContains(const char[] text) {
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "logs/etf2l_%s.log", date);
	File file = OpenFile(path, "r");
	if (file == null) {
		return false;
	}
	char line[1024];
	bool isFound = false;
	while (!isFound && file.ReadLine(line, sizeof(line))) {
		isFound = StrContains(line, text) != -1;
	}
	delete file;
	return isFound;
}

/** How often part is in text. */
int CountInText(const char[] text, const char[] part) {
	int count = 0;
	int offset = 0;
	int found;
	while ((found = StrContains(text[offset], part)) != -1) {
		count++;
		offset += found + strlen(part);
	}
	return count;
}

/**
 * The lines the console listing of sm_etf2l_maps shows for a group, from
 * its map count to the next group; empty when the group is not listed.
 */
void GetGroupListing(const char[] group, char[] listing, int maxlength) {
	Runner.ClearConsole();
	Runner.Command("sm_etf2l_maps");
	Runner.GetConsole(listing, maxlength);
	char header[64];
	FormatEx(header, sizeof(header), "[ETF2L|Maps] %s, ", group);
	int found = StrContains(listing, header);
	if (found == -1) {
		listing[0] = '\0';
		return;
	}
	int start = found + strlen(header);
	int length = strlen(listing) - start;
	for (int i = 0; i <= length; i++) {
		listing[i] = listing[start + i];
	}
	int end = StrContains(listing, "[ETF2L|Maps] ");
	if (end != -1) {
		listing[end] = '\0';
	}
}

void ForgetStoredAnswers() {
	char directory[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, directory, sizeof(directory), "data/etf2l-api/cache");
	DirectoryListing listing = OpenDirectory(directory);
	if (listing == null) {
		return;
	}
	char name[PLATFORM_MAX_PATH];
	FileType type;
	while (listing.GetNext(name, sizeof(name), type)) {
		if (type != FileType_File) {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		FormatEx(path, sizeof(path), "%s/%s", directory, name);
		DeleteFile(path);
	}
	delete listing;
}

#include "test_etf2l_maps/pools.inc"
#include "test_etf2l_maps/menu.inc"
#include "test_etf2l_maps/downloads.inc"
#include "test_etf2l_maps/results.inc"
#include "test_etf2l_maps/fastdl.inc"
#include "test_etf2l_maps/holds.inc"
#include "test_etf2l_maps/commands.inc"
