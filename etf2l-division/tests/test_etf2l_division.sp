/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-division plugin with the real etf2l,
 * etf2l-api and etf2l-team plugins; the ETF2L API is answered by smrunner's
 * SteamWorks stand-in from the mapping file tests/fixtures/steamworks.json,
 * and by the routes of the tests that make it fail, slow or busy.
 *
 * The players: kaiser (registered, a 6v6 fun team before its 6v6 team
 * Lumber Yard, a Highlander team that never played), hostile (made up,
 * "%" in every text ETF2L gives), mirai (registered with a title, a 1v1
 * team of cups only), ghost (an answer without a player id) and everyone
 * else (unregistered, the API's 404). POST /players answers with every
 * registered player; etf2l-api keeps those that were asked for.
 *
 * etf2l-team runs without a home team unless a test is named "HomeTeam":
 * team 4242 is a 6v6 team, 4343 a Highlander team, and the variant
 * two-vs-two makes 4242 a 2v2 team. The variant season-named-cup gives
 * hostile's 2v2 team a newest cup with a season in its name, and the
 * variant codes puts codes and emotes into hostile's texts. Stored
 * answers are aged by a hook of GetTime that moves the plugins' clock a
 * number of days ahead. The MOTD window has no engine in smrunner: a mock
 * of ShowVGUIPanel records it. Nor has it SourceTV: its bot is a bot that
 * a mock of IsClientSourceTV answers true for, and as smrunner keeps no
 * messages for bots, a hook of StartMessage counts its chat lines.
 * Each test's configs are written in OnTestBoot, chosen by its name.
 *
 * This file sets the tests up and holds their shared helpers; the tests
 * themselves, one file per topic, are in test_etf2l_division/.
 */

#include <sourcemod>
#include <SteamWorks>
#include <smrunner>
#include <smrunner-steamworks>

#pragma semicolon 1
#pragma newdecls required

#define API_URL "http://etf2l.test"
#define KAISER_ID "76561197960265741"
#define HOSTILE_ID "76561197961265729"
#define MIRAI_ID "76561197960265742"
#define GHOST_ID "76561197960265800"
#define STRANGER_ID "76561197961265730"
#define WATCHER_ID "76561197961265731"
#define PLAYER_URL API_URL ... "/player/"
#define PLAYERS_URL API_URL ... "/players"
#define KAISER_URL PLAYER_URL ... KAISER_ID
#define KAISER_FIXTURE "fixtures/player/" ... KAISER_ID ... ".json"
#define PREFIX "[ETF2L|Division] "
#define KAISER_LINE "kaiser (kaiser), Lumber Yard, Season 53 Open [T4]"
#define KAISER_HIGHLANDER_LINE "kaiser (kaiser), Tea Time Highlander (and Friends), inactive"
#define HOSTILE_LINE "hostile (100%s %d), Quiet %s Thunder %d, Season 24 Prem %i [T0]"
#define HOSTILE_HIGHLANDER_LINE "hostile (100%s %d), WHEREISTHECART, Season 9 Mid [T2]"
#define MIRAI_LINE "mirai (Mirai), Quiet Thunder, Season 24 Premiership [T0]"
#define STRANGER_LINE "stranger, unregistered"
// A name with codes and emotes, which every message shows as text.
#define CODES_NAME "{admin}x:smile:"
#define PROFILE_URL_OF_KAISER "https://etf2l.org/forum/user/999002/"
#define DISABLED "ETF2L division lookups are disabled."
#define SECONDS_PER_DAY 86400
// Frames enough for every answer to arrive.
#define ANSWER_FRAMES 30
#define OUTPUT_LENGTH 4096

int g_ClockDaysAhead;
char g_MotdTitle[64];
char g_MotdType[8];
char g_MotdUrl[256];
int g_MotdCount;
int g_SourceTV;
int g_SourceTVChatCount;

// The stand-ins for SourceTV, and the configs of etf2l-api, etf2l-team
// and etf2l-division, written before they load: the fake API, the home team
// and the settings the test asks for by its name. Tests without a division setting get no division config,
// so the plugin writes its own.
public void OnTestBoot(const char[] test) {
	Runner.MockNative("IsClientSourceTV", Mock_IsClientSourceTV);
	Runner.HookNative("StartMessage", Pre_StartMessage);
	WriteConfig("cfg/sourcemod/etf2l-api.cfg", "sm_etf2l_api_url \"" ... API_URL ... "\"\n");

	if (StrContains(test, "HighlanderHomeTeam") != -1) {
		WriteConfig("cfg/sourcemod/etf2l-team.cfg", "sm_etf2l_team_id 4343\n");
	} else if (StrContains(test, "HomeTeam") != -1) {
		WriteConfig("cfg/sourcemod/etf2l-team.cfg", "sm_etf2l_team_id 4242\n");
	} else {
		WriteConfig("cfg/sourcemod/etf2l-team.cfg", "sm_etf2l_team_id \"\"\n");
	}
	if (StrContains(test, "TwoVsTwoHomeTeam") != -1) {
		RunnerHttp.RouteFile(k_EHTTPMethodGET, API_URL ... "/team/4242", "fixtures/variants/two-vs-two.json");
	}

	static const char settings[][][] = {
		{"Test_DisabledPluginAsksForNobody", "sm_etf2l_division_enable 0\n"},
		{"Test_DisabledDivAnswersThatLookupsAreDisabled", "sm_etf2l_division_enable 0\n"},
		{"Test_DisabledDivdetailAnswersThatLookupsAreDisabled", "sm_etf2l_division_enable 0\n"},
		{"Test_EnablingAtRuntimeLooksUpPresentPlayersWithoutAnnouncing", "sm_etf2l_division_enable 0\n"},
		{"Test_AnnounceOffAnnouncesNobody", "sm_etf2l_division_announce 0\n"},
		{"Test_AnnounceOffStillShowsDiv", "sm_etf2l_division_announce 0\n"},
		{"Test_AdminsOnlyAnnouncementReachesAdmins", "sm_etf2l_division_announce_adminsonly 1\n"},
		{"Test_AdminsOnlyAnnouncementSkipsOtherPlayers", "sm_etf2l_division_announce_adminsonly 1\n"},
		{"Test_TeamTypeHighlanderShowsHighlanderTeams", "sm_etf2l_division_teamtype \"Highlander\"\n"},
		{"Test_TeamTypeIsReadInAnyCase", "sm_etf2l_division_teamtype \"hIGHLANDER\"\n"},
		{"Test_UnknownTeamTypeInTheConfigIsLoggedOnce", "sm_etf2l_division_teamtype \"9v9\"\n"},
		{"Test_UnknownTeamTypeShowsNoTeam", "sm_etf2l_division_teamtype \"9v9\"\n"},
		{"Test_PlayerWithoutTeamOfTheTypeHasNoTeam", "sm_etf2l_division_teamtype \"2v2\"\n"},
		{"Test_TeamWithoutSeasonIsInactive", "sm_etf2l_division_teamtype \"1v1\"\n"},
		{"Test_SeasonsOnlyOffShowsNewestCupWithoutDivision",
		 "sm_etf2l_division_teamtype \"1v1\"\nsm_etf2l_division_seasonsonly 0\n"},
		{"Test_SeasonsOnlyChangesAtRuntimeWithoutAskingAgain", "sm_etf2l_division_teamtype \"1v1\"\n"},
		{"Test_CupNamedAfterASeasonKeepsItsName",
		 "sm_etf2l_division_teamtype \"2v2\"\nsm_etf2l_division_seasonsonly 0\n"},
		{"Test_SixesHomeTeamWinsOverTheCvar", "sm_etf2l_division_teamtype \"Highlander\"\n"},
		{"Test_TwoVsTwoHomeTeamLeavesTheCvar", "sm_etf2l_division_teamtype \"Highlander\"\n"},
		{"Test_WithoutEtf2lTeamTheCvarDecidesOverTheHomeTeam", "sm_etf2l_division_teamtype \"Highlander\"\n"},
		{"Test_LongerMaxAgeKeepsUsingStoredAnswer", "sm_etf2l_division_maxage 31\n"},
	};
	for (int i = 0; i < sizeof(settings); i++) {
		if (StrEqual(test, settings[i][0])) {
			WriteConfig("cfg/sourcemod/etf2l-division.cfg", settings[i][1]);
		}
	}
}

void WriteConfig(const char[] path, const char[] content) {
	CreateDirectory("cfg/sourcemod", 0o755);
	File file = OpenFile(path, "w");
	file.WriteString(content, false);
	delete file;
}

// ------------------------------------------------------------ helpers

// Connects a player and lets their lookup settle.
int ConnectPlayer(const char[] name, const char[] steamId) {
	int client = Runner.ConnectClient(name, steamId);
	Runner.Frames(ANSWER_FRAMES);
	return client;
}

// How many messages of a kind the client received that contain text, as
// sent, colors included.
int CountReceived(int client, RunnerMessage kind, const char[] text) {
	int count = 0;
	char message[512];
	for (int i = 0;; i++) {
		RunnerMessage received = Runner.GetClientMessage(client, i, message, sizeof(message));
		if (received == RunnerMessage_Any) {
			return count;
		}
		if ((kind == RunnerMessage_Any || received == kind) && StrContains(message, text) != -1) {
			count++;
		}
	}
}

// How often text is in the server console.
int CountInConsole(const char[] text) {
	char console[OUTPUT_LENGTH * 4];
	Runner.GetConsole(console, sizeof(console));
	int count = 0;
	for (int at = StrContains(console, text); at != -1; count++) {
		int after = at + strlen(text);
		int next = StrContains(console[after], text);
		at = next == -1 ? -1 : after + next;
	}
	return count;
}

// Moves the plugins' clock ahead, so stored answers look older.
void AgeStoredAnswers(int days) {
	g_ClockDaysAhead = days;
	Runner.HookNative("GetTime", INVALID_FUNCTION, Post_GetTime);
}

public void Post_GetTime(RunnerCall call) {
	call.Result = call.Result + g_ClockDaysAhead * SECONDS_PER_DAY;
}

// Records the MOTD window instead of showing it.
void RecordMotd() {
	Runner.MockNative("ShowVGUIPanel", Mock_ShowVGUIPanel);
}

public any Mock_ShowVGUIPanel(RunnerCall call) {
	char name[16];
	call.GetArgString(2, name, sizeof(name));
	if (!StrEqual(name, "info")) {
		return 0;
	}
	KeyValues kv = view_as<KeyValues>(call.Arg(3));
	kv.GetString("title", g_MotdTitle, sizeof(g_MotdTitle));
	kv.GetString("type", g_MotdType, sizeof(g_MotdType));
	kv.GetString("msg", g_MotdUrl, sizeof(g_MotdUrl));
	g_MotdCount++;
	return 0;
}

// Connects the SourceTV bot: the bot IsClientSourceTV answers true for.
void ConnectSourceTV() {
	g_SourceTV = Runner.ConnectBot("SourceTV");
}

public any Mock_IsClientSourceTV(RunnerCall call) {
	return g_SourceTV != 0 && call.Arg(1) == g_SourceTV;
}

// smrunner keeps no messages for bots, so the chat lines sent to SourceTV
// are counted as they start.
public void Pre_StartMessage(RunnerCall call) {
	char name[16];
	call.GetArgString(1, name, sizeof(name));
	int clients[1];
	call.GetArgArray(2, clients, sizeof(clients));
	if (g_SourceTV != 0 && StrEqual(name, "SayText2") && call.Arg(3) == 1 && clients[0] == g_SourceTV) {
		g_SourceTVChatCount++;
	}
}

// A player without a Steam ID, as on a LAN server.
public any Mock_GetClientAuthId(RunnerCall call) {
	return false;
}

void FailEveryRequest() {
	RunnerHttp.RouteFailure(k_EHTTPMethodGET, API_URL ... "/*", RunnerHttpFailure_Io);
	RunnerHttp.RouteFailure(k_EHTTPMethodPOST, API_URL ... "/*", RunnerHttpFailure_Io);
}

void ServerOutput(char[] output, int maxlength, const char[] command) {
	Runner.CommandOutput(output, maxlength, "%s", command);
}

// Unloads a plugin, which SourceMod does on the next frame.
void UnloadPlugin(const char[] name) {
	Runner.Command("sm plugins unload %s", name);
	Runner.Frames(1);
}

// Runs a command in the server console and checks its output.
void AssertDivOutput(const char[] command, const char[] expected) {
	char output[OUTPUT_LENGTH];
	ServerOutput(output, sizeof(output), command);
	Assert.StrContains(output, expected, "the output of %s", command);
}

#include "test_etf2l_division/announcement.inc"
#include "test_etf2l_division/stored-answers.inc"
#include "test_etf2l_division/div.inc"
#include "test_etf2l_division/divdetail.inc"
#include "test_etf2l_division/subcommands.inc"
#include "test_etf2l_division/team-type.inc"
#include "test_etf2l_division/late-loads.inc"
#include "test_etf2l_division/cvars.inc"
