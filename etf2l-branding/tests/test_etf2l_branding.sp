/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-branding plugin, with the real etf2l plugin
 * for the prefix, the subcommand and the menu, and the real getopt
 * extension. They cover the catalog (the medal table with its categories
 * and paint names, medals of the item list newer than it with their model
 * headers, a broken look and a missing model left out, the paint cans
 * named in the client's language), the map file (read at map start, the
 * defaults, every error, changes written at once, a broken file blocking
 * changes, a hand edit read again before a save), the entities (the
 * table's correction, the model scale of one-bone and other models, the
 * surrounding bounds around the drawn medal, the paint wearable and its
 * team, removed together, round restarts, plugin reloads and unloads, map
 * ends, leftovers of an earlier load), the commands (add, list, remove,
 * reload, getopt's errors, access and its override, the panels without a
 * command, the etf2l plugin's subcommand and menu entry), the panels
 * (kinds, medals, the picker, creating on walls and floors, select at aim,
 * the list, reload, the marker) and the edit panels (move, rotate, height,
 * style, paint, duplicate, delete), and symmetry and mirrors (detection,
 * mirrors following their original, team styles and paint, mirror all, the
 * mirror panel, maps without symmetry, the override), the medals of
 * "medal show" (not saved, listed and numbered apart, kept on reload, gone
 * at the map's end, edited, saved to the file with their mirror), and the
 * checks of every change (the entity origin's range, angles, finite
 * numbers, sections, numbers never given twice, deleted selections, long
 * keys and names).
 *
 * Not tested, as only a real game server shows it: that the game draws the
 * medals upright and centred, the one-bone models' double scaling, the
 * paint through the owner entity, the round restart removing the entities,
 * the game taking the surrounding bounds for players' PVS checks,
 * the item list and models read through the game's file system and VPKs,
 * and the beams on the client's screen; the test server covers them.
 *
 * smrunner has no game and cannot load SDKTools or SDKHooks, so the
 * plugin is compiled with both optional (test.sh), and this plugin
 * provides the natives of both that the plugin calls on a small fake
 * world: entities with their class names, key values, props and
 * SetTransmit hooks, teleports, the players' eyes, the point the crosshair
 * hits and the beams sent. The core's entity natives, HookEvent,
 * Event.GetInt and the SourceTV and Replay checks are mocked; the tests
 * call the plugin's round start and team handlers as the game would fire
 * the events, and a medal's SetTransmit hook as the game asks it. The
 * spawn points of the map's symmetry are added at boot: point symmetric
 * around 0 0, flipped at y = 0 for the tests named "FlipY", none for those
 * named "NoSymmetry".
 *
 * This file sets the tests up; the fake world, the helpers and the tests,
 * one file per topic, are in test_etf2l_branding/.
 */

#include <sourcemod>
#include <smrunner>
#undef REQUIRE_EXTENSIONS
#include <sdktools>
#include <sdkhooks>
#define REQUIRE_EXTENSIONS

#pragma semicolon 1
#pragma newdecls required

#define PLUGIN_FILE "etf2l-branding.smx"
#define PREFIX "[ETF2L|Branding] "
#define MAP_FILE "addons/sourcemod/configs/etf2l-branding/cp_badlands.cfg"
#define MAP_DIRECTORY "addons/sourcemod/configs/etf2l-branding"
#define FIRST_FAKE_ENTITY 100
#define MAX_FAKE_ENTITIES 512
#define REF_FLAG 0x40000000
#define TEAM_RED 2
#define TEAM_BLU 3
#define MENU_LENGTH 1024
#define CONSOLE_LENGTH 8192
#define FILE_LENGTH 4096
#define TOLERANCE 0.01

#define MODEL_2012 "models/player/items/all_class/etf2l_sixs_placement_2012.mdl"
#define MODEL_2014 "models/workshop/player/items/all_class/etf2l_2014_6v6_1st_place/etf2l_2014_6v6_1st_place_scout.mdl"
#define MODEL_HIGHLANDER "models/player/items/all_class/etf2l_highlander_medal.mdl"
#define MODEL_QEL "models/workshop/player/items/all_class/qel_mge_2v2_2027/qel_mge_2v2_2027.mdl"
#define MODEL_NOVA "models/workshop/player/items/all_class/nova_cup_2027/nova_cup_2027_scout.mdl"

#include "test_etf2l_branding/fake-game.inc"
#include "test_etf2l_branding/helpers.inc"

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlength) {
	CreateGameNatives();
	return APLRes_Success;
}

public void OnTestBoot(const char[] test) {
	MockGameNatives();
	if (StrContains(test, "MapStart") != -1 || StrContains(test, "NoSymmetry") != -1) {
		WriteBootMapFile();
	}
	if (StrContains(test, "NoSymmetry") != -1) {
		return;
	}
	if (StrContains(test, "FlipY") != -1) {
		AddSpawnPoint(TEAM_RED, 200.0, 1000.0);
		AddSpawnPoint(TEAM_RED, -100.0, 1000.0);
		AddSpawnPoint(TEAM_RED, 300.0, 1100.0);
		AddSpawnPoint(TEAM_BLU, 200.0, -1000.0);
		AddSpawnPoint(TEAM_BLU, -100.0, -1000.0);
		AddSpawnPoint(TEAM_BLU, 300.0, -1100.0);
	} else {
		AddSpawnPoint(TEAM_RED, 1000.0, 200.0);
		AddSpawnPoint(TEAM_RED, 1000.0, -100.0);
		AddSpawnPoint(TEAM_RED, 1100.0, 50.0);
		AddSpawnPoint(TEAM_BLU, -1000.0, -200.0);
		AddSpawnPoint(TEAM_BLU, -1000.0, 100.0);
		AddSpawnPoint(TEAM_BLU, -1100.0, -50.0);
	}
}

// The map file the tests named "MapStart" find when the map starts.
static void WriteBootMapFile() {
	WriteMapFile("\"Branding\"\n{\n\t\"medals\"\n\t{\n"
	             ... "\t\t\"1\"\n\t\t{\n\t\t\t\"look\"\t\"etf2l_sixs_placement_2012\"\n"
	             ... "\t\t\t\"style\"\t\"gold\"\n\t\t\t\"origin\"\t\"0 0 100\"\n\t\t\t\"height\"\t\"62\"\n\t\t}\n"
	             ... "\t\t\"2\"\n\t\t{\n\t\t\t\"mirror_of\"\t\"1\"\n\t\t}\n"
	             ... "\t}\n}\n");
}

#include "test_etf2l_branding/catalog.inc"
#include "test_etf2l_branding/mapfile.inc"
#include "test_etf2l_branding/entities.inc"
#include "test_etf2l_branding/commands.inc"
#include "test_etf2l_branding/menus.inc"
#include "test_etf2l_branding/editing.inc"
#include "test_etf2l_branding/mirrors.inc"
#include "test_etf2l_branding/shown.inc"
#include "test_etf2l_branding/checks.inc"
#include "test_etf2l_branding/visibility.inc"
