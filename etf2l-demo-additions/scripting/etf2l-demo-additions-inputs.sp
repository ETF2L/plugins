/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * etf2l-demo-additions-inputs: writes what the players send into the SourceTV
 * demo being recorded, through the demoadddata extension of
 * tf2-demo-add-data.
 *
 * Table "inputs/inputs", stateful: a player's user command, keyed by user id,
 * whenever it differs from the player's last record (or every command with
 * sm_etf2l_demoadd_inputs_angles 1); the extension starts every demo with
 * each player's last record, and an empty record is a player who left. Table
 * "inputs/commands": the console commands listed in
 * configs/etf2l-demo-additions-inputs.txt, as text. Table "inputs/timing":
 * every tick in which the server ran no user command or more than one for a
 * player, command numbers were skipped, or the server ran a command of its
 * own for the player. docs/inputs.md documents the record layouts.
 */

#include <sourcemod>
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
	name = "ETF2L Demo Additions Inputs",
	author = "ETF2L Contributors, davenonymous",
	description = "Writes the players' user commands and console commands into SourceTV demos",
	version = ETF2L_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

ConVar g_CvarAngles;

#include <etf2l-demo-additions-inputs/inputs>

public void OnPluginStart() {
	g_CvarAngles = CreateConVar("sm_etf2l_demoadd_inputs_angles", "0",
	                            "1 writes every user command with its exact view angles, mouse movement, command number and tick count.\n0 writes a user command only when its buttons, weapon switch, impulse or movement changed.",
	                            _, true, 0.0, true, 1.0);
	AutoExecConfig(true, "etf2l-demo-additions-inputs");
	Inputs_Init();
}

public void OnMapStart() {
	Inputs_LoadCommandList();
}

public void OnClientConnected(int client) {
	Inputs_ForgetClient(client);
}

public void OnClientDisconnect(int client) {
	Inputs_OnClientDisconnect(client);
}

public void OnDemoRecordingStarted() {
	Inputs_OnRecordingStarted();
}

// Runs before the tick's user commands: the tick before is complete.
public void OnGameFrame() {
	Inputs_CloseTick();
}

public void OnPlayerRunCmdPost(int client, int buttons, int impulse, const float vel[3], const float angles[3],
                               int weapon, int subtype, int cmdnum, int tickcount, int seed, const int mouse[2]) {
	Inputs_OnUserCommand(client, buttons, impulse, vel, angles, weapon, cmdnum, tickcount, mouse);
}
