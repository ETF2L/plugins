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

#define COMMAND_LIST_FILE "configs/etf2l-demo-additions-inputs.txt"
#define MAX_LISTED_COMMANDS 256
#define COMMAND_NAME_LENGTH 64
/* The engine passes a console command line of at most 512 bytes. */
#define ARGUMENTS_LENGTH 512

/* A record of "inputs/inputs", little endian: version, flags, then the
 * fields of a change record, and with INPUT_FLAG_FULL the rest. */
#define INPUT_VERSION 1
#define INPUT_FLAG_FULL (1 << 0)

/* A record of "inputs/timing": version, flags, commands, last command
 * number, skipped command numbers. */
#define TIMING_VERSION 1
#define TIMING_FLAG_NULL_COMMAND     (1 << 0)
#define TIMING_FLAG_REPLAYED_COMMAND (1 << 1)

/* The format of "inputs/commands", under its ".version" key. */
#define COMMANDS_VERSION 1

DemoTable g_Inputs;
DemoTable g_Commands;
DemoTable g_Timing;
DemoRecord g_Record;
ConVar g_cvarAngles;
ArrayList g_ListedCommands;

/* What each player's last input record said; a player has one once the
 * table took it. */
bool g_HasInput[MAXPLAYERS + 1];
int g_InputButtons[MAXPLAYERS + 1];
int g_InputImpulse[MAXPLAYERS + 1];
int g_InputWeapon[MAXPLAYERS + 1];
float g_InputMove[MAXPLAYERS + 1][3];

/* What the running tick has seen of each player's user commands. A player is
 * watched from their first command on. */
bool g_IsWatched[MAXPLAYERS + 1];
int g_CommandsThisTick[MAXPLAYERS + 1];
int g_SkippedThisTick[MAXPLAYERS + 1];
int g_TimingFlagsThisTick[MAXPLAYERS + 1];
int g_LastCommandNumber[MAXPLAYERS + 1];
/* The game tick the bookkeeping was last closed in: the engine calls
 * OnGameFrame more than once per tick while the game is paused. */
int g_LastClosedTick = -1;
/* Set when a recording started: the tick it started in is not complete. */
bool g_TimingStartsNextTick;

public void OnPluginStart() {
	g_Inputs = DemoTable.Declare("inputs/inputs", DEMOADD_MAX_USERS, true);
	g_Commands = DemoTable.Declare("inputs/commands", DEMOADD_MAX_USERS);
	g_Timing = DemoTable.Declare("inputs/timing", DEMOADD_MAX_USERS);
	g_Record = new DemoRecord();

	g_cvarAngles = CreateConVar("sm_etf2l_demoadd_inputs_angles", "0",
	                            "1 writes every user command with its exact view angles, mouse movement, command number and tick count.\n0 writes a user command only when its buttons, weapon switch, impulse or movement changed.",
	                            _, true, 0.0, true, 1.0);
	AutoExecConfig(true, "etf2l-demo-additions-inputs");

	g_ListedCommands = new ArrayList(ByteCountToCells(COMMAND_NAME_LENGTH));
	DemoAdd_LoadNameList(COMMAND_LIST_FILE, g_ListedCommands, MAX_LISTED_COMMANDS, true);
	AddCommandListener(OnClientSentCommand);
}

public void OnMapStart() {
	DemoAdd_LoadNameList(COMMAND_LIST_FILE, g_ListedCommands, MAX_LISTED_COMMANDS, true);
}

public void OnClientConnected(int client) {
	ForgetClient(client);
}

/* A player who leaves is removed from the inputs' state with an empty record. */
public void OnClientDisconnect(int client) {
	if (g_HasInput[client]) {
		g_Record.Reset();
		g_Inputs.WriteForClient(client, g_Record);
	}
	ForgetClient(client);
}

void ForgetClient(int client) {
	g_HasInput[client] = false;
	g_IsWatched[client] = false;
	g_CommandsThisTick[client] = 0;
	g_SkippedThisTick[client] = 0;
	g_TimingFlagsThisTick[client] = 0;
}

public void OnDemoRecordingStarted() {
	g_TimingStartsNextTick = true;
	DemoAdd_WriteVersion(g_Commands, COMMANDS_VERSION);
}

/* Runs before the tick's user commands: the tick before is complete. */
public void OnGameFrame() {
	int tick = GetGameTickCount();
	if (tick == g_LastClosedTick) {
		return;
	}
	g_LastClosedTick = tick;
	bool tickBeforeIsComplete = !g_TimingStartsNextTick;
	g_TimingStartsNextTick = false;
	bool isTimingInDemo = g_Timing.InDemo;

	for (int client = 1; client <= MaxClients; client++) {
		if (!g_IsWatched[client]) {
			continue;
		}
		bool isUnusual =
			g_CommandsThisTick[client] != 1 || g_SkippedThisTick[client] > 0 || g_TimingFlagsThisTick[client] != 0;
		if (isUnusual && tickBeforeIsComplete && isTimingInDemo && IsClientInGame(client)) {
			WriteTiming(client);
		}
		g_CommandsThisTick[client] = 0;
		g_SkippedThisTick[client] = 0;
		g_TimingFlagsThisTick[client] = 0;
	}
}

void WriteTiming(int client) {
	g_Record.Reset();
	g_Record.PutU8(TIMING_VERSION);
	g_Record.PutU8(g_TimingFlagsThisTick[client]);
	g_Record.PutU8(Min(g_CommandsThisTick[client], 255));
	g_Record.PutU32(g_LastCommandNumber[client]);
	g_Record.PutU16(Min(g_SkippedThisTick[client], 65535));
	g_Timing.WriteForClient(client, g_Record);
}

int Min(int a, int b) {
	return a < b ? a : b;
}

public void OnPlayerRunCmdPost(int client, int buttons, int impulse, const float vel[3], const float angles[3],
                               int weapon, int subtype, int cmdnum, int tickcount, int seed, const int mouse[2]) {
	if (IsClientSourceTV(client) || IsClientReplay(client)) {
		return;
	}
	/* The server runs a null command for a client that sent none for a
	 * while, and runs a client's last command again when it has too few. */
	if (cmdnum == 0) {
		if (g_IsWatched[client]) {
			g_TimingFlagsThisTick[client] |= TIMING_FLAG_NULL_COMMAND;
		}
		return;
	}
	if (g_IsWatched[client] && cmdnum <= g_LastCommandNumber[client]) {
		g_TimingFlagsThisTick[client] |= TIMING_FLAG_REPLAYED_COMMAND;
		return;
	}

	if (g_IsWatched[client] && cmdnum > g_LastCommandNumber[client] + 1) {
		g_SkippedThisTick[client] += cmdnum - g_LastCommandNumber[client] - 1;
	}
	g_IsWatched[client] = true;
	g_LastCommandNumber[client] = cmdnum;
	g_CommandsThisTick[client]++;

	bool isFull = g_cvarAngles.BoolValue;
	if (!isFull && !InputDiffers(client, buttons, impulse, weapon, vel)) {
		return;
	}
	g_Record.Reset();
	g_Record.PutU8(INPUT_VERSION);
	g_Record.PutU8(isFull ? INPUT_FLAG_FULL : 0);
	g_Record.PutU32(buttons);
	g_Record.PutU8(impulse);
	g_Record.PutU16(weapon);
	PutVector(vel);
	if (isFull) {
		PutVector(angles);
		g_Record.PutU16(mouse[0]);
		g_Record.PutU16(mouse[1]);
		g_Record.PutU32(cmdnum);
		g_Record.PutU32(tickcount);
	}
	/* The stateful table keeps the record also while nothing is recorded. */
	if (g_Inputs.WriteForClient(client, g_Record) != DemoWrite_NoRoomForKey) {
		RememberInput(client, buttons, impulse, weapon, vel);
	}
}

void PutVector(const float vector[3]) {
	for (int axis = 0; axis < 3; axis++) {
		g_Record.PutF32(vector[axis]);
	}
}

bool InputDiffers(int client, int buttons, int impulse, int weapon, const float vel[3]) {
	if (!g_HasInput[client] || buttons != g_InputButtons[client] || impulse != g_InputImpulse[client]
	    || weapon != g_InputWeapon[client]) {
		return true;
	}
	for (int axis = 0; axis < 3; axis++) {
		if (vel[axis] != g_InputMove[client][axis]) {
			return true;
		}
	}
	return false;
}

void RememberInput(int client, int buttons, int impulse, int weapon, const float vel[3]) {
	g_HasInput[client] = true;
	g_InputButtons[client] = buttons;
	g_InputImpulse[client] = impulse;
	g_InputWeapon[client] = weapon;
	for (int axis = 0; axis < 3; axis++) {
		g_InputMove[client][axis] = vel[axis];
	}
}

/* A listed console command as its name and arguments, two text fields. */
Action OnClientSentCommand(int client, const char[] command, int argc) {
	if (client < 1 || !IsClientInGame(client) || !g_Commands.InDemo) {
		return Plugin_Continue;
	}
	char name[COMMAND_NAME_LENGTH];
	strcopy(name, sizeof(name), command);
	DemoAdd_LowerCase(name);
	if (g_ListedCommands.FindString(name) == -1) {
		return Plugin_Continue;
	}

	char arguments[ARGUMENTS_LENGTH];
	GetCmdArgString(arguments, sizeof(arguments));
	char escapedName[COMMAND_NAME_LENGTH * 2];
	DemoAdd_Escape(name, escapedName, sizeof(escapedName));
	char escapedArguments[ARGUMENTS_LENGTH * 2];
	DemoAdd_Escape(arguments, escapedArguments, sizeof(escapedArguments));
	char text[COMMAND_NAME_LENGTH * 2 + ARGUMENTS_LENGTH * 2 + 1];
	Format(text, sizeof(text), "%s\t%s", escapedName, escapedArguments);
	g_Commands.WriteStringForClient(client, text);
	return Plugin_Continue;
}
