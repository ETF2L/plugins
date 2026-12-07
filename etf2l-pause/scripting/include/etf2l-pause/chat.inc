/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Chat while the game is paused. The game allows a player's next message
 * 0.66 seconds of game time after the last one and refills its spam buckets
 * by game time, which stands still, so a player gets one message per pause.
 * A DHooks detour on CBasePlayer::CanPlayerTalk answers with the same
 * interval in real time while paused; the rest of the game's chat stays.
 * SourceMod's antiflood plugin counts in game time too: its sm_flood_time is
 * 0 during a pause and gets its value back afterwards, unless someone set
 * it meanwhile.
 */

#if defined _etf2l_pause_chat_included
#endinput
#endif
#define _etf2l_pause_chat_included

#define CAN_PLAYER_TALK "etf2l-pause::CBasePlayer::CanPlayerTalk"
// The game's own interval between two messages of a player, in seconds.
#define TALK_INTERVAL 0.66
#define FLOOD_TIME_CVAR "sm_flood_time"
#define FLOOD_TIME_OFF 0.0

// Engine time of each player's last message during a pause.
static float s_LastTalk[MAXPLAYERS + 1];
// Whether sm_flood_time is 0 because of a pause, and its value before.
static bool s_FloodTimeHeld;
static float s_FloodTime;

/**
 * Detours CBasePlayer::CanPlayerTalk, which the game answers with false
 * while paused.
 */
void Chat_Init(GameData gamedata) {
	Detours_Require(gamedata, CAN_PLAYER_TALK, OnCanPlayerTalk);
}

/**
 * Clears the players' last talk times and turns antiflood's flood time off
 * for the pause.
 */
void Chat_OnPaused() {
	for (int client = 1; client <= MaxClients; client++) {
		s_LastTalk[client] = 0.0;
	}
	// Looked up at every pause: antiflood may be loaded later than this plugin.
	ConVar floodTime = FindConVar(FLOOD_TIME_CVAR);
	if (floodTime == null || s_FloodTimeHeld) {
		return;
	}
	s_FloodTime = floodTime.FloatValue;
	s_FloodTimeHeld = true;
	floodTime.FloatValue = FLOOD_TIME_OFF;
}

/**
 * Gives antiflood its flood time back.
 */
void Chat_OnUnpaused() {
	if (!s_FloodTimeHeld) {
		return;
	}
	s_FloodTimeHeld = false;
	ConVar floodTime = FindConVar(FLOOD_TIME_CVAR);
	if (floodTime == null || floodTime.FloatValue != FLOOD_TIME_OFF) {
		return;
	}
	floodTime.FloatValue = s_FloodTime;
}

static MRESReturn OnCanPlayerTalk(int client, DHookReturn result) {
	if (!Engine_IsPaused()) {
		return MRES_Ignored;
	}
	float now = GetEngineTime();
	bool mayTalk = now - s_LastTalk[client] >= TALK_INTERVAL;
	if (mayTalk) {
		s_LastTalk[client] = now;
	}
	result.Value = mayTalk;
	return MRES_Supercede;
}
