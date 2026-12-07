/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * etf2l-demo-additions-hitscan: writes what the server knows about every
 * hitscan shot and every hit into the SourceTV demo being recorded, through
 * the demoadddata extension of tf2-demo-add-data.
 *
 * Table "hitscan/shots", keyed by the shooter's user id: one record per shot
 * the game fires bullets for, with its exact origin and angles, spread seed,
 * the user command it came from, the shooter's latency and lerp. Table
 * "hitscan/hits", keyed by the shooter's user id: one record per trace attack
 * on a player, which the game makes for bullets and melee swings but also for
 * explosions, flames and projectiles; its kind tells which, and the command
 * number ties a bullet's hit to its shot. Shots and hits of bots are left out
 * unless sm_etf2l_demoadd_hitscan_bots is 1. docs/hitscan.md documents the
 * record layouts.
 */

#include <sourcemod>
#include <sdkhooks>
#include <sdktools>
#include <demo-add-data>
#include <demo-add-stocks>

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif

public Plugin myinfo = {
	name = "ETF2L Demo Additions Hitscan",
	author = "ETF2L Contributors, davenonymous",
	description = "Writes hitscan shots and their hits into SourceTV demos",
	version = ETF2L_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

ConVar g_CvarBots;

#include <etf2l-demo-additions-hitscan/hitscan>

public void OnPluginStart() {
	g_CvarBots = CreateConVar("sm_etf2l_demoadd_hitscan_bots", "0",
	                          "1 also writes the shots and hits of bots; their command fields are the bot's own and mean nothing.",
	                          _, true, 0.0, true, 1.0);
	AutoExecConfig(true, "etf2l-demo-additions-hitscan");
	Hitscan_Init();
}

public void OnClientPutInServer(int client) {
	Hitscan_OnClientPutInServer(client);
}

public Action OnPlayerRunCmd(int client, int &buttons, int &impulse, float vel[3], float angles[3], int &weapon,
                             int &subtype, int &cmdnum, int &tickcount, int &seed, int mouse[2]) {
	Hitscan_OnCommandStart(client, cmdnum, tickcount);
	return Plugin_Continue;
}

public void OnPlayerRunCmdPost(int client, int buttons, int impulse, const float vel[3], const float angles[3],
                               int weapon, int subtype, int cmdnum, int tickcount, int seed, const int mouse[2]) {
	Hitscan_OnCommandEnd(client);
}
