/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The inputs' tables: "inputs/inputs" with the players' user commands,
 * "inputs/timing" with the ticks in which a player's commands were unusual,
 * and "inputs/commands" with the listed console commands they sent.
 */

#if defined _etf2l_demo_additions_inputs_inputs_included
#endinput
#endif
#define _etf2l_demo_additions_inputs_inputs_included

#include <sdktools>
#include <demo-add-data>
#include <demo-add-stocks>
#include <etf2l-common/math>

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

static DemoTable s_Inputs;
static DemoTable s_Commands;
static DemoTable s_Timing;
static DemoRecord s_Record;
static ArrayList s_ListedCommands;

/* What each player's last input record said; a player has one once the
 * table took it. */
static bool s_HasInput[MAXPLAYERS + 1];
static int s_InputButtons[MAXPLAYERS + 1];
static int s_InputImpulse[MAXPLAYERS + 1];
static int s_InputWeapon[MAXPLAYERS + 1];
static float s_InputMove[MAXPLAYERS + 1][3];

/* What the running tick has seen of each player's user commands. A player is
 * watched from their first command on. */
static bool s_IsWatched[MAXPLAYERS + 1];
static int s_CommandsThisTick[MAXPLAYERS + 1];
static int s_SkippedThisTick[MAXPLAYERS + 1];
static int s_TimingFlagsThisTick[MAXPLAYERS + 1];
static int s_LastCommandNumber[MAXPLAYERS + 1];
/* The game tick the bookkeeping was last closed in: the engine calls
 * OnGameFrame more than once per tick while the game is paused. */
static int s_LastClosedTick = -1;
/* Set when a recording started: the tick it started in is not complete. */
static bool s_TimingStartsNextTick;

/**
 * Declares the tables, loads the list of recorded console commands and
 * listens to every command.
 */
void Inputs_Init() {
	s_Inputs = DemoTable.Declare("inputs/inputs", DEMOADD_MAX_USERS, true);
	s_Commands = DemoTable.Declare("inputs/commands", DEMOADD_MAX_USERS);
	s_Timing = DemoTable.Declare("inputs/timing", DEMOADD_MAX_USERS);
	s_Record = new DemoRecord();
	s_ListedCommands = new ArrayList(ByteCountToCells(COMMAND_NAME_LENGTH));
	Inputs_LoadCommandList();
	AddCommandListener(OnClientSentCommand);
}

/**
 * Reads the list of recorded console commands again.
 */
void Inputs_LoadCommandList() {
	DemoAdd_LoadNameList(COMMAND_LIST_FILE, s_ListedCommands, MAX_LISTED_COMMANDS, true);
}

/**
 * A player who leaves is removed from the inputs' state with an empty record.
 */
void Inputs_OnClientDisconnect(int client) {
	if (s_HasInput[client]) {
		s_Record.Reset();
		s_Inputs.WriteForClient(client, s_Record);
	}
	Inputs_ForgetClient(client);
}

/**
 * Forgets what the plugin knows of the slot's player.
 */
void Inputs_ForgetClient(int client) {
	s_HasInput[client] = false;
	s_IsWatched[client] = false;
	s_CommandsThisTick[client] = 0;
	s_SkippedThisTick[client] = 0;
	s_TimingFlagsThisTick[client] = 0;
}

/**
 * A recording started: its first tick is not complete, and the commands' table gets its version.
 */
void Inputs_OnRecordingStarted() {
	s_TimingStartsNextTick = true;
	DemoAdd_WriteVersion(s_Commands, COMMANDS_VERSION);
}

/**
 * Closes the tick before, which is complete before the tick's user commands
 * run: writes the timing records of the unusual ones.
 */
void Inputs_CloseTick() {
	int tick = GetGameTickCount();
	if (tick == s_LastClosedTick) {
		return;
	}
	s_LastClosedTick = tick;
	bool tickBeforeIsComplete = !s_TimingStartsNextTick;
	s_TimingStartsNextTick = false;
	bool isTimingInDemo = s_Timing.InDemo;

	for (int client = 1; client <= MaxClients; client++) {
		if (!s_IsWatched[client]) {
			continue;
		}
		bool isUnusual =
			s_CommandsThisTick[client] != 1 || s_SkippedThisTick[client] > 0 || s_TimingFlagsThisTick[client] != 0;
		if (isUnusual && tickBeforeIsComplete && isTimingInDemo && IsClientInGame(client)) {
			WriteTiming(client);
		}
		s_CommandsThisTick[client] = 0;
		s_SkippedThisTick[client] = 0;
		s_TimingFlagsThisTick[client] = 0;
	}
}

static void WriteTiming(int client) {
	s_Record.Reset();
	s_Record.PutU8(TIMING_VERSION);
	s_Record.PutU8(s_TimingFlagsThisTick[client]);
	s_Record.PutU8(Math_Min(s_CommandsThisTick[client], 255));
	s_Record.PutU32(s_LastCommandNumber[client]);
	s_Record.PutU16(Math_Min(s_SkippedThisTick[client], 65535));
	s_Timing.WriteForClient(client, s_Record);
}

/**
 * A user command the server ran for a player: counted for the timing, and
 * written when it differs from the last one or with every command.
 */
void Inputs_OnUserCommand(int client, int buttons, int impulse, const float vel[3], const float angles[3], int weapon,
                          int cmdnum, int tickcount, const int mouse[2]) {
	if (IsClientSourceTV(client) || IsClientReplay(client)) {
		return;
	}
	/* The server runs a null command for a client that sent none for a
	 * while, and runs a client's last command again when it has too few. */
	if (cmdnum == 0) {
		if (s_IsWatched[client]) {
			s_TimingFlagsThisTick[client] |= TIMING_FLAG_NULL_COMMAND;
		}
		return;
	}
	if (s_IsWatched[client] && cmdnum <= s_LastCommandNumber[client]) {
		s_TimingFlagsThisTick[client] |= TIMING_FLAG_REPLAYED_COMMAND;
		return;
	}

	if (s_IsWatched[client] && cmdnum > s_LastCommandNumber[client] + 1) {
		s_SkippedThisTick[client] += cmdnum - s_LastCommandNumber[client] - 1;
	}
	s_IsWatched[client] = true;
	s_LastCommandNumber[client] = cmdnum;
	s_CommandsThisTick[client]++;

	bool isFull = g_CvarAngles.BoolValue;
	if (!isFull && !InputDiffers(client, buttons, impulse, weapon, vel)) {
		return;
	}
	s_Record.Reset();
	s_Record.PutU8(INPUT_VERSION);
	s_Record.PutU8(isFull ? INPUT_FLAG_FULL : 0);
	s_Record.PutU32(buttons);
	s_Record.PutU8(impulse);
	s_Record.PutU16(weapon);
	PutVector(vel);
	if (isFull) {
		PutVector(angles);
		s_Record.PutU16(mouse[0]);
		s_Record.PutU16(mouse[1]);
		s_Record.PutU32(cmdnum);
		s_Record.PutU32(tickcount);
	}
	/* The stateful table keeps the record also while nothing is recorded. */
	if (s_Inputs.WriteForClient(client, s_Record) != DemoWrite_NoRoomForKey) {
		RememberInput(client, buttons, impulse, weapon, vel);
	}
}

static void PutVector(const float vector[3]) {
	for (int axis = 0; axis < 3; axis++) {
		s_Record.PutF32(vector[axis]);
	}
}

static bool InputDiffers(int client, int buttons, int impulse, int weapon, const float vel[3]) {
	if (!s_HasInput[client] || buttons != s_InputButtons[client] || impulse != s_InputImpulse[client]
	    || weapon != s_InputWeapon[client]) {
		return true;
	}
	for (int axis = 0; axis < 3; axis++) {
		if (vel[axis] != s_InputMove[client][axis]) {
			return true;
		}
	}
	return false;
}

static void RememberInput(int client, int buttons, int impulse, int weapon, const float vel[3]) {
	s_HasInput[client] = true;
	s_InputButtons[client] = buttons;
	s_InputImpulse[client] = impulse;
	s_InputWeapon[client] = weapon;
	for (int axis = 0; axis < 3; axis++) {
		s_InputMove[client][axis] = vel[axis];
	}
}

// A listed console command as its name and arguments, two text fields.
static Action OnClientSentCommand(int client, const char[] command, int argc) {
	if (client < 1 || !IsClientInGame(client) || !s_Commands.InDemo) {
		return Plugin_Continue;
	}
	char name[COMMAND_NAME_LENGTH];
	strcopy(name, sizeof(name), command);
	DemoAdd_LowerCase(name);
	if (s_ListedCommands.FindString(name) == -1) {
		return Plugin_Continue;
	}

	char arguments[ARGUMENTS_LENGTH];
	GetCmdArgString(arguments, sizeof(arguments));
	char escapedName[COMMAND_NAME_LENGTH * 2];
	DemoAdd_Escape(name, escapedName, sizeof(escapedName));
	char escapedArguments[ARGUMENTS_LENGTH * 2];
	DemoAdd_Escape(arguments, escapedArguments, sizeof(escapedArguments));
	char text[COMMAND_NAME_LENGTH * 2 + ARGUMENTS_LENGTH * 2 + 1];
	FormatEx(text, sizeof(text), "%s\t%s", escapedName, escapedArguments);
	s_Commands.WriteStringForClient(client, text);
	return Plugin_Continue;
}
