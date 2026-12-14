/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-sourcetv plugin, with the real etf2l plugin
 * (prefix, subcommand, menu entry), the real getopt and smarchive extensions
 * and smrunner's SteamWorks stand-in as demos.tf (routes of the tests on
 * http://demos.test/upload). smrunner has no game and no SourceTV, so:
 *
 * - This plugin stands in for etf2l-tournament-state: it registers its
 *   library, provides ETF2LTournament.IsInMatch and .GetRoundsPlayed from
 *   globals the tests set, and fires its forwards (ETF2LTournament_OnStart,
 *   _OnReset, _OnEnd and _OnRoundStart) through global forwards of the
 *   same names. Like the real plugin it ends a running match midgame at the
 *   map end, unless the test's name has "WithoutMatchEndAtMapEnd".
 * - The SourceTV bot is a bot named "SourceTV"; IsClientSourceTV is mocked to
 *   answer true for it only. HookEvent is mocked to do nothing; the tests
 *   call the plugin's Event_RoundWin themselves for a round won.
 * - tv_record and tv_stoprecord are server commands of this plugin too,
 *   standing in for the engine: tv_record writes the demo file (the path
 *   with ".dem" added as the engine does), unless a test turns that off.
 * - The cvars smrunner lacks (tv_delaymapchange_protect and the tournament
 *   team names) are created here before the plugin starts.
 * - demoadddata needs the engine: this plugin provides DemoIsRewritePending
 *   for the demo a test names and fires OnDemoRewritten itself.
 * - Tests named "WithoutSmarchive" mock GetFeatureStatus so that the
 *   plugin sees smarchive's natives missing.
 * - This plugin provides SourceTV Manager's SourceTV_GetClientCount and
 *   SourceTV_IsClientConnected with g_SourceTVViewers viewers, one unless a
 *   test changes it. Tests named "WithoutSourceTVManager" mock
 *   GetFeatureStatus so that the plugin sees them missing.
 * - Admins are made in the admin cache by SteamID before they connect, so
 *   that the plugin's admin check at the connect sees them.
 *
 * Every test starts with the plugin's config file written here: match and
 * manual demos named "match-#map" and "manual-#map", an API key and the fake
 * demos.tf. Covered: match recordings at the forwards (game over, midgame
 * end, reset, map change), file names and the record path cvars, uploads
 * with their form, retry and failures, the upload state file, compression
 * and decompression with smarchive (and without it), the rewrite wait,
 * manual and foreign recordings with the upload hint, every command with its
 * access, the menus, the etf2l plugin's subcommand and menu entry, the map
 * change wait with and without SourceTV viewers, the SourceTV slot and the
 * natives; and, called directly, the name, path and format helpers of
 * names.inc and the rewrite waits of rewrites.inc.
 *
 * This file sets the tests up and holds their shared helpers; the tests
 * themselves are in test_etf2l_sourcetv/, one file per topic.
 */

#include <sourcemod>
#include <SteamWorks>
#include <smrunner>
#include <smrunner-steamworks>
#include <smarchive>
#undef REQUIRE_PLUGIN
#include <etf2l-sourcetv>
#define REQUIRE_PLUGIN
#include <etf2l-sourcetv/names>
#include <etf2l-sourcetv/rewrites>
#include <etf2l-common/directories>
#include <etf2l-common/tempfiles>

#pragma semicolon 1
#pragma newdecls required

#define PLUGIN_FILE "etf2l-sourcetv.smx"
#define CONFIG_FILE "cfg/sourcemod/etf2l-sourcetv.cfg"
#define UPLOADS_FILE "addons/sourcemod/data/etf2l-sourcetv-uploads.txt"
#define TEMP_DIRECTORY "addons/sourcemod/data/etf2l-sourcetv-upload"
#define UPLOAD_URL "http://demos.test/upload"
#define DEMO_URL "https://demos.tf/1234567"
#define UPLOAD_ANSWER "STV available at: " ... DEMO_URL ... "\n"
#define MATCH_DEMO "demos/match-cp_badlands.dem"
#define MANUAL_DEMO "demos/manual-cp_badlands.dem"
#define ADMIN_STEAMID "STEAM_0:1:1001"
#define PLAYER_STEAMID "STEAM_0:1:1002"
#define OTHER_MAP "cp_process_f12"
#define THIRD_MAP "koth_product_final"
#define TV_DELAY 10
#define RECORD_CHECK_SECONDS 1.1
// The upload delay (3 seconds) and the frames of the form and the answer.
#define UPLOAD_SECONDS 3.5
// The stop delay after game over (5 seconds) and the upload's.
#define GAME_OVER_UPLOAD_SECONDS 9.0
#define RETRY_SECONDS 30.0
#define MENU_LENGTH 1024
// What the client shows of a radio menu.
#define RADIO_MENU_BYTES 512
#define BODY_LENGTH 4096
// Real seconds a thread of smarchive may take.
#define SMARCHIVE_TIMEOUT 10.0

int g_SourceTV;
bool g_InMatch;
int g_RoundsPlayed;
bool g_CreateDemoFiles = true;
char g_RewritePendingDemo[PLATFORM_MAX_PATH];
char g_LastTvRecord[PLATFORM_MAX_PATH];
// "record <path>" and "stop", in the order the server ran them, "|" after each.
char g_TvCommands[2048];
int g_MapStarts;
bool g_EndMatchAtMapEnd;
char g_WaitPath[PLATFORM_MAX_PATH];
bool g_Compressed;
int g_SourceTVViewers = 1;

GlobalForward g_FwdStart;
GlobalForward g_FwdReset;
GlobalForward g_FwdEnd;
GlobalForward g_FwdRoundStart;
GlobalForward g_FwdRewritten;

// ------------------------------------------------------------- the setup

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	RegPluginLibrary("etf2l-tournament-state");
	CreateNative("ETF2LTournament.IsInMatch", Native_IsInMatch);
	CreateNative("ETF2LTournament.GetRoundsPlayed", Native_GetRoundsPlayed);
	CreateNative("DemoIsRewritePending", Native_DemoIsRewritePending);
	CreateNative("SourceTV_GetClientCount", Native_SourceTV_GetClientCount);
	CreateNative("SourceTV_IsClientConnected", Native_SourceTV_IsClientConnected);
	g_FwdStart = new GlobalForward("ETF2LTournament_OnStart", ET_Ignore);
	g_FwdReset = new GlobalForward("ETF2LTournament_OnReset", ET_Ignore);
	g_FwdEnd = new GlobalForward("ETF2LTournament_OnEnd", ET_Ignore, Param_Cell);
	g_FwdRoundStart = new GlobalForward("ETF2LTournament_OnRoundStart", ET_Ignore, Param_Cell, Param_Cell);
	g_FwdRewritten = new GlobalForward("OnDemoRewritten", ET_Ignore, Param_String, Param_Cell);
	return APLRes_Success;
}

public void OnTestBoot(const char[] test) {
	g_EndMatchAtMapEnd = StrContains(test, "WithoutMatchEndAtMapEnd") == -1;
	Runner.MockNative("HookEvent", Mock_Nothing);
	Runner.MockNative("IsClientSourceTV", Mock_IsClientSourceTV);
	if (StrContains(test, "WithoutSmarchive") != -1) {
		Runner.MockNative("GetFeatureStatus", Mock_GetFeatureStatusWithoutSmarchive);
	}
	if (StrContains(test, "WithoutSourceTVManager") != -1) {
		Runner.MockNative("GetFeatureStatus", Mock_GetFeatureStatusWithoutSourceTVManager);
	}

	CreateConVar("tv_delaymapchange_protect", "1");
	CreateConVar("mp_tournament_redteamname", "RED");
	CreateConVar("mp_tournament_blueteamname", "BLU");
	FindConVar("tv_enable").SetInt(1);
	FindConVar("tv_delay").SetInt(TV_DELAY);

	char config[512] = "sm_etf2l_sourcetv_filename \"match-#map\"\n"
		... "sm_etf2l_sourcetv_manual_filename \"manual-#map\"\n"
		... "sm_etf2l_sourcetv_demostf_apikey \"testkey\"\n"
		... "sm_etf2l_sourcetv_demostf_url \"http://demos.test\"\n"
		... "sm_etf2l_sourcetv_compress 1\n";
	if (StrEqual(test, "Test_InvalidPathFromBeforeTheStartIsRestored")) {
		StrCat(config, sizeof(config), "sm_etf2l_sourcetv_path \"#map/demos\"\n");
	}
	if (StrEqual(test, "Test_UnknownCompressFormatFromBeforeTheStartIsRestored")) {
		StrCat(config, sizeof(config), "sm_etf2l_sourcetv_compress_format \"rar\"\n");
	}
	CreateDirectory("cfg/sourcemod", 0o755);
	WriteTextFile(CONFIG_FILE, config);

	if (StrEqual(test, "Test_TemporaryFilesAreRemovedAtTheStart")) {
		Directories_Create(TEMP_DIRECTORY, DIRECTORIES_MODE_PRIVATE);
		char leftOver[PLATFORM_MAX_PATH];
		TempPath("7.dem", leftOver, sizeof(leftOver));
		WriteTextFile(leftOver, "left over");
	}
}

public void OnPluginStart() {
	RegServerCmd("tv_record", Command_TvRecord);
	RegServerCmd("tv_stoprecord", Command_TvStopRecord);
}

public void OnMapStart() {
	g_MapStarts++;
	g_SourceTV = 0;
}

public void OnMapEnd() {
	if (g_InMatch && g_EndMatchAtMapEnd) {
		FireMatchEnd(true);
	}
}

static any Mock_Nothing(RunnerCall call) {
	return 0;
}

static any Mock_IsClientSourceTV(RunnerCall call) {
	return g_SourceTV != 0 && call.Arg(1) == g_SourceTV;
}

static any Mock_GetFeatureStatusWithoutSmarchive(RunnerCall call) {
	char name[64];
	call.GetArgString(2, name, sizeof(name));
	if (StrContains(name, "Compression.") == 0) {
		return FeatureStatus_Unavailable;
	}
	return call.CallOriginal();
}

static any Mock_GetFeatureStatusWithoutSourceTVManager(RunnerCall call) {
	char name[64];
	call.GetArgString(2, name, sizeof(name));
	if (StrContains(name, "SourceTV_") == 0) {
		return FeatureStatus_Unavailable;
	}
	return call.CallOriginal();
}

// Slots for two spectators, the first g_SourceTVViewers of them connected.
static any Native_SourceTV_GetClientCount(Handle plugin, int numParams) {
	return 2;
}

static any Native_SourceTV_IsClientConnected(Handle plugin, int numParams) {
	return GetNativeCell(1) <= g_SourceTVViewers;
}

static any Native_IsInMatch(Handle plugin, int numParams) {
	return g_InMatch;
}

static any Native_GetRoundsPlayed(Handle plugin, int numParams) {
	return g_RoundsPlayed;
}

static any Native_DemoIsRewritePending(Handle plugin, int numParams) {
	char demo[PLATFORM_MAX_PATH];
	GetNativeString(1, demo, sizeof(demo));
	return g_RewritePendingDemo[0] != '\0' && StrEqual(demo, g_RewritePendingDemo);
}

// The engine's tv_record: writes the demo, with .dem added to a name
// without an extension.
static Action Command_TvRecord(int args) {
	char demo[PLATFORM_MAX_PATH];
	GetCmdArg(1, demo, sizeof(demo));
	if (FindCharInString(demo, '.', true) <= FindCharInString(demo, '/', true)) {
		StrCat(demo, sizeof(demo), ".dem");
	}
	strcopy(g_LastTvRecord, sizeof(g_LastTvRecord), demo);
	Format(g_TvCommands, sizeof(g_TvCommands), "%srecord %s|", g_TvCommands, demo);
	if (g_CreateDemoFiles) {
		WriteDemo(demo);
	}
	return Plugin_Continue;
}

static Action Command_TvStopRecord(int args) {
	StrCat(g_TvCommands, sizeof(g_TvCommands), "stop|");
	return Plugin_Continue;
}

// ----------------------------------------------------------------- helpers

void WriteTextFile(const char[] path, const char[] content) {
	File file = OpenFile(path, "w");
	file.WriteString(content, false);
	delete file;
}

void ReadTextFile(const char[] path, char[] content, int maxlength) {
	content[0] = '\0';
	File file = OpenFile(path, "r");
	if (file == null) {
		return;
	}
	file.ReadString(content, maxlength);
	delete file;
}

// A file of the plugin's temp directory, with this server's temp mark.
void TempPath(const char[] name, char[] path, int maxlength) {
	char mark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark("etf2l-sourcetv", mark, sizeof(mark));
	FormatEx(path, maxlength, "%s/%s%s", TEMP_DIRECTORY, mark, name);
}

// A demo file whose content names it.
void WriteDemo(const char[] path) {
	char directory[PLATFORM_MAX_PATH];
	strcopy(directory, sizeof(directory), path);
	int slash = FindCharInString(directory, '/', true);
	if (slash > 0) {
		directory[slash] = '\0';
		Directories_Create(directory, DIRECTORIES_MODE_PRIVATE);
	}
	char content[PLATFORM_MAX_PATH + 16];
	FormatEx(content, sizeof(content), "HL2DEMO of %s", path);
	WriteTextFile(path, content);
}

Handle Plugin() {
	return FindPluginByFile(PLUGIN_FILE);
}

void ConnectSourceTV() {
	g_SourceTV = Runner.ConnectBot("SourceTV");
}

// An admin with the changemap flag by SteamID, known to the admin cache
// before the client's admin check.
int ConnectAdmin(const char[] name = "admin", const char[] steamId = ADMIN_STEAMID) {
	if (FindAdminByIdentity(AUTHMETHOD_STEAM, steamId) == INVALID_ADMIN_ID) {
		AdminId id = CreateAdmin(name);
		id.BindIdentity(AUTHMETHOD_STEAM, steamId);
		id.SetFlag(Admin_Changemap, true);
	}
	return Runner.ConnectClient(name, steamId);
}

int ConnectPlayer() {
	return Runner.ConnectClient("player", PLAYER_STEAMID);
}

void FireFirstRoundStart() {
	g_InMatch = true;
	Call_StartForward(g_FwdRoundStart);
	Call_PushCell(1);
	Call_PushCell(true);
	Call_Finish();
}

void FireMatchStart() {
	Call_StartForward(g_FwdStart);
	Call_Finish();
}

void FireMatchEnd(bool endedMidgame) {
	g_InMatch = false;
	Call_StartForward(g_FwdEnd);
	Call_PushCell(endedMidgame);
	Call_Finish();
}

void FireMatchReset() {
	g_InMatch = false;
	Call_StartForward(g_FwdReset);
	Call_Finish();
}

void FireRewritten(const char[] demo) {
	Call_StartForward(g_FwdRewritten);
	Call_PushString(demo);
	Call_PushCell(true);
	Call_Finish();
}

// A round won, as the game's teamplay_round_win event would tell it.
void FireRoundWin() {
	Handle plugin = Plugin();
	Call_StartFunction(plugin, GetFunctionByName(plugin, "Event_RoundWin"));
	Call_PushCell(0);
	Call_PushString("teamplay_round_win");
	Call_PushCell(false);
	Call_Finish();
}

// The first round starts and the recording is confirmed.
void StartMatchRecording() {
	FireFirstRoundStart();
	Runner.Seconds(RECORD_CHECK_SECONDS);
}

// A match recording that ends at game over and is uploaded.
void RecordAndUploadMatch() {
	StartMatchRecording();
	FireMatchEnd(false);
	Runner.Seconds(GAME_OVER_UPLOAD_SECONDS);
}

RunnerHttpRoute RouteUploadSuccess() {
	return RunnerHttp.Route(k_EHTTPMethodPOST, UPLOAD_URL, k_EHTTPStatusCode200OK, UPLOAD_ANSWER);
}

ETF2LSourceTVKind RecordingKind(char[] path = "", int maxlength = 0) {
	char buffer[PLATFORM_MAX_PATH];
	float seconds;
	int rounds;
	bool stopping;
	ETF2LSourceTVKind kind = ETF2LSourceTV_GetRecording(buffer, sizeof(buffer), seconds, rounds, stopping);
	if (maxlength > 0) {
		strcopy(path, maxlength, buffer);
	}
	return kind;
}

int UploadRequests() {
	return RunnerHttp.CountRequests(UPLOAD_URL, k_EHTTPMethodPOST);
}

void SetCvar(const char[] name, const char[] value) {
	FindConVar(name).SetString(value);
}

bool WaitPathIsGone() {
	return !FileExists(g_WaitPath);
}

bool WaitPathExists() {
	return FileExists(g_WaitPath);
}

bool NoUploadRuns() {
	return !ETF2LSourceTV_IsUploading();
}

bool Never() {
	return false;
}

// Lets real time pass, so that files written after it are newer.
void LetRealSecondPass() {
	Runner.WaitUntil(Never, 1.1);
}

bool CompressedByTest() {
	return g_Compressed;
}

public void OnTestCompressed(ArchiveError error, ArchiveResult result, any data) {
	Assert.Equal(error, ArchiveError_None, "the test's compression of a demo");
	g_Compressed = true;
}

// The given .dem compressed to <demo>.<suffix> with the options, which are
// deleted, as is the .dem.
void WriteCompressedDemo(const char[] demo, const char[] suffix, CodecOptions options) {
	WriteDemo(demo);
	char compressed[PLATFORM_MAX_PATH];
	FormatEx(compressed, sizeof(compressed), "%s.%s", demo, suffix);
	g_Compressed = false;
	Compression.CompressFile(demo, compressed, options, OnTestCompressed, 0, true, false);
	delete options;
	Assert.True(Runner.WaitUntil(CompressedByTest, SMARCHIVE_TIMEOUT), "the demo is compressed");
	DeleteFile(demo);
}

void GetMap(char[] map, int maxlength) {
	GetCurrentMap(map, maxlength);
}

void AssertMap(const char[] expected, const char[] message) {
	char map[64];
	GetMap(map, sizeof(map));
	Assert.StrEqual(map, expected, message);
}

#include "test_etf2l_sourcetv/match.inc"
#include "test_etf2l_sourcetv/uploads.inc"
#include "test_etf2l_sourcetv/manual.inc"
#include "test_etf2l_sourcetv/demos.inc"
#include "test_etf2l_sourcetv/interfaces.inc"
#include "test_etf2l_sourcetv/mapchange.inc"
#include "test_etf2l_sourcetv/stocks.inc"
