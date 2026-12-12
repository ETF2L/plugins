/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-api plugin, asked as another plugin asks it:
 * the test plugin calls the Fetch methods of etf2l-api.inc and reads the
 * objects in its callbacks. The plugin is the real one with the real
 * SMJansson extension; the ETF2L API is smrunner's SteamWorks stand-in,
 * answering from the mapping file tests/fixtures/steamworks.json (the API's
 * paths as files below tests/fixtures/, everything else a 404) and from the
 * routes of the tests that make it fail, refuse or answer late. OnTestBoot
 * points sm_etf2l_api_url at http://etf2l.test.
 *
 * Stored answers are written by the tests as the plugin writes them, an
 * envelope with the request, the time it was fetched and the status, in
 * data/etf2l-api/cache/, so their age is set exactly; the plugin's own log
 * lines are read from the shared ETF2L log. Covered: every endpoint and
 * methodmap, several players at once, queries, stored answers (fresh, max
 * age, stale, not found, broken), pruning at map start and at a reload of
 * the plugin, shared requests, pacing by the rate limit headers and the wait
 * after a 429, errors, object lifetime, the cvars and the lock of the API
 * URL. The tests live in test_etf2l_api/ by topic; this file holds the
 * setup, the helpers and the callbacks they share.
 *
 * The fixtures are made up in the shapes the API sends (Eight Bit Heroes,
 * team 4242, with kaiser, mirai, tobi, zed and oldgreg).
 */

#include <sourcemod>
#include <SteamWorks>
#include <smjansson-ng>
#include <smrunner>
#include <smrunner-steamworks>
#include <etf2l-api>
#include <etf2l-common/tempfiles>

#pragma semicolon 1
#pragma newdecls required

#define API_URL "http://etf2l.test"
// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION
#define KAISER "76561197960265729"
#define MIRAI "76561197960265730"
#define TOBI "76561197960265731"
#define ZED "76561197960265732"
#define OLDGREG "76561197960265733"
// Frames enough for an answer: the request starts on the frame after the
// Fetch call and the stand-in answers on the frame after that.
#define ANSWER_FRAMES 3
#define AN_HOUR 3600
#define FIXTURE_LENGTH 16384
#define TEXT_LENGTH 512

int g_Calls;
ETF2LStatus g_Status;
any g_DataSum;
ETF2LObject g_Kept;
char g_Text[TEXT_LENGTH];

// ------------------------------------------------------------------ setup

// etf2l-api's config, written before it loads: the fake API, and what the
// tests named below need from the start.
public void OnTestBoot(const char[] test) {
	char config[512];
	if (StrEqual(test, "Test_TrailingSlashOfTheUrlIsDropped")) {
		strcopy(config, sizeof(config), "sm_etf2l_api_url \"" ... API_URL ... "/\"\n");
	} else {
		strcopy(config, sizeof(config), "sm_etf2l_api_url \"" ... API_URL ... "\"\n");
	}
	if (StrEqual(test, "Test_AnswerTooLateFails")) {
		StrCat(config, sizeof(config), "sm_etf2l_api_timeout 1\n");
	}
	if (StrEqual(test, "Test_ZeroCacheDaysKeepsEveryStoredAnswer")) {
		StrCat(config, sizeof(config), "sm_etf2l_api_cache_days 0\n");
	}
	WriteText("cfg/sourcemod/etf2l-api.cfg", config);

	if (StrContains(test, "CacheDays") != -1 || StrContains(test, "Pruned") != -1) {
		// Two stored answers, one of them not fetched again for a year as
		// GetFileTime tells the plugin.
		StoreAnswer("team/4242", "team/4242.json", 0);
		StoreAnswer("player/5001", "player/5001.json", 0);
		Runner.MockNative("GetFileTime", Mock_GetFileTime);
	}
	if (StrEqual(test, "Test_LeftoverTransferFilesAreDeletedAtStart")) {
		CreateDataDirectory("tmp");
		char leftOver[PLATFORM_MAX_PATH];
		LeftoverTransferFile(leftOver, sizeof(leftOver));
		WriteText(leftOver, "left over");
	}
}

any Mock_GetFileTime(RunnerCall call) {
	char path[PLATFORM_MAX_PATH];
	call.GetArgString(1, path, sizeof(path));
	if (StrContains(path, "team_4242") != -1) {
		return GetTime() - 365 * 86400;
	}
	return call.CallOriginal();
}

void WriteText(const char[] path, const char[] content) {
	CreateDirectory("cfg/sourcemod", 0o755);
	File file = OpenFile(path, "w");
	Assert.True(file != null, "cannot write %s", path);
	file.WriteString(content, false);
	delete file;
}

void CreateDataDirectory(const char[] subdirectory) {
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "data/etf2l-api");
	CreateDirectory(path, 0o755);
	BuildPath(Path_SM, path, sizeof(path), "data/etf2l-api/%s", subdirectory);
	CreateDirectory(path, 0o755);
}

// The file the plugin stores the answer of a request in.
void StoredPath(const char[] request, char[] path, int maxlength) {
	char name[200];
	int length = 0;
	for (int i = 0; request[i] != '\0' && length < sizeof(name) - 1; i++) {
		bool isSafe = (request[i] >= 'a' && request[i] <= 'z') || (request[i] >= 'A' && request[i] <= 'Z') ||
			IsCharNumeric(request[i]) || request[i] == '-' || request[i] == '.' || request[i] == '=';
		name[length++] = isSafe ? request[i] : view_as<char>('_');
	}
	name[length] = '\0';
	BuildPath(Path_SM, path, maxlength, "data/etf2l-api/cache/%s.json", name);
}

void ReadFixture(const char[] fixture, char[] content, int maxlength) {
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "fixtures/%s", fixture);
	File file = OpenFile(path, "r");
	Assert.True(file != null, "no fixture %s", path);
	int length = file.ReadString(content, maxlength, -1);
	delete file;
	content[length < 0 ? 0 : length] = '\0';
}

void WriteEnvelope(const char[] request, int status, const char[] body, int age) {
	CreateDataDirectory("cache");
	char path[PLATFORM_MAX_PATH];
	StoredPath(request, path, sizeof(path));
	File file = OpenFile(path, "w");
	Assert.True(file != null, "cannot write %s", path);
	file.WriteString("{\"request\": \"", false);
	file.WriteString(request, false);
	file.WriteString("\", \"fetched\": ", false);
	char numbers[64];
	FormatEx(numbers, sizeof(numbers), "%d, \"status\": %d", GetTime() - age, status);
	file.WriteString(numbers, false);
	if (body[0] != '\0') {
		file.WriteString(", \"body\": ", false);
		file.WriteString(body, false);
	}
	file.WriteString("}", false);
	delete file;
}

// Stores the fixture as the answer of the request, fetched age seconds ago.
void StoreAnswer(const char[] request, const char[] fixture, int age) {
	char body[FIXTURE_LENGTH];
	ReadFixture(fixture, body, sizeof(body));
	WriteEnvelope(request, 200, body, age);
}

// Stores that the API knows nothing of the request, age seconds ago.
void StoreNotFound(const char[] request, int age) {
	WriteEnvelope(request, 404, "", age);
}

// The stored envelope of the request, null when there is none.
JsonObject LoadStored(const char[] request) {
	char path[PLATFORM_MAX_PATH];
	StoredPath(request, path, sizeof(path));
	if (!FileExists(path)) {
		return null;
	}
	return JsonObject.FromFile(path);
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
	bool found = false;
	while (!found && file.ReadLine(line, sizeof(line))) {
		found = StrContains(line, text) != -1;
	}
	delete file;
	return found;
}

int CountSharedLogLines(const char[] text) {
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "logs/etf2l_%s.log", date);
	File file = OpenFile(path, "r");
	if (file == null) {
		return 0;
	}
	char line[1024];
	int count = 0;
	while (file.ReadLine(line, sizeof(line))) {
		if (StrContains(line, text) != -1) {
			count++;
		}
	}
	delete file;
	return count;
}

void GetRequestUrl(int index, char[] url, int maxlength) {
	Assert.True(index < RunnerHttp.RequestCount(), "request %d was not sent", index);
	RunnerHttp.GetRequest(index).GetUrl(url, maxlength);
}

void AssertRequestUrl(int index, const char[] expected) {
	char url[TEXT_LENGTH];
	GetRequestUrl(index, url, sizeof(url));
	Assert.StrEqual(url, expected);
}

// Notes a callback's status and data; every callback calls it first.
void Answered(ETF2LStatus status, any data) {
	g_Calls++;
	g_Status = status;
	g_DataSum += data;
}

// Checks a text read into g_Text by a getter: ExpectText(x.GetName(TEXT), "...").
#define TEXT g_Text, sizeof(g_Text)

void ExpectText(bool isFound, const char[] expected) {
	Assert.True(isFound, "no text where \"%s\" was expected", expected);
	Assert.StrEqual(g_Text, expected);
}

void AssertAnsweredOnce(ETF2LStatus status) {
	Assert.Equal(g_Calls, 1, "the callback ran once");
	Assert.Equal(g_Status, status);
}

// ------------------------------------------------------------- callbacks

void OnStatusOnly(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	bool hasObject = team != null;
	Assert.Equal(hasObject, status == ETF2LStatus_OK || status == ETF2LStatus_Stale,
	             "an object comes exactly with OK and Stale");
}

void OnTeamName(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	if (team != null) {
		team.GetName(TEXT);
	}
}

void OnPlayerStatus(ETF2LStatus status, ETF2LPlayer player, any data) {
	Answered(status, data);
	if (player != null) {
		player.GetName(TEXT);
	}
}

void OnMatchListStatus(ETF2LStatus status, ETF2LMatchList matches, any data) {
	Answered(status, data);
}

void OnTransferListStatus(ETF2LStatus status, ETF2LTransferList transfers, any data) {
	Answered(status, data);
}

void OnPlayerListStatus(ETF2LStatus status, ETF2LPlayerList players, any data) {
	Answered(status, data);
	Assert.True(players != null, "a list of several players is never null");
	g_Kept = players;
	FormatEx(g_Text, sizeof(g_Text), "%d", players.Length);
	for (int i = 0; i < players.Length; i++) {
		char name[ETF2L_NAME_LENGTH];
		players.Get(i).GetName(name, sizeof(name));
		FormatEx(TEXT, "%s %s", g_Text, name);
	}
}

// ------------------------------------------------------------------ tests

// A transfer file of this server that an earlier run left behind.
void LeftoverTransferFile(char[] path, int maxlength) {
	char mark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark("etf2l-api", mark, sizeof(mark));
	FormatEx(path, maxlength, "addons/sourcemod/data/etf2l-api/tmp/%s1.body", mark);
}

#include "test_etf2l_api/basics.inc"
#include "test_etf2l_api/teams.inc"
#include "test_etf2l_api/players.inc"
#include "test_etf2l_api/matches.inc"
#include "test_etf2l_api/competitions.inc"
#include "test_etf2l_api/lists.inc"
#include "test_etf2l_api/queries.inc"
#include "test_etf2l_api/stored.inc"
#include "test_etf2l_api/failures.inc"
#include "test_etf2l_api/pacing.inc"
#include "test_etf2l_api/objects.inc"
