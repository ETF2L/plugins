/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The engine's side of a pause, called by symbol: whether the game is
 * paused, pausing and unpausing it without a player or a console command,
 * sending entity snapshots in a frame of a paused game, and the client of
 * one of the engine's CGameClient objects. A function that cannot be found
 * fails the plugin's load. IsPaused is asked from the engine, since the
 * game's globals tell it only inside the game frame; hooks that run many
 * times in a game frame read the answer kept at the frame's start instead,
 * which the plugin's own pausing and unpausing keep current.
 */

#if defined _etf2l_pause_engine_included
#endinput
#endif
#define _etf2l_pause_engine_included

// SetPausedForced takes a duration after which the engine unpauses by
// itself; a negative one pauses until someone unpauses.
#define PAUSE_WITHOUT_END -1.0

static Handle s_IsPaused;
static Handle s_SetPausedForced;
static Handle s_ForceSend;
static Handle s_GetPlayerSlot;
// Whether the game is paused, as of the start of the running game frame.
static bool s_PausedThisFrame;

/**
 * Prepares the calls into the engine; fails the plugin when one cannot be
 * found.
 */
void Engine_Init(GameData gamedata) {
	StartPrepSDKCall(SDKCall_Engine);
	PrepSDKCall_SetFromConf(gamedata, SDKConf_Signature, "CVEngineServer::IsPaused");
	PrepSDKCall_SetReturnInfo(SDKType_Bool, SDKPass_Plain);
	s_IsPaused = RequireCall(EndPrepSDKCall(), "CVEngineServer::IsPaused");

	StartPrepSDKCall(SDKCall_Engine);
	PrepSDKCall_SetFromConf(gamedata, SDKConf_Signature, "CVEngineServer::SetPausedForced");
	PrepSDKCall_AddParameter(SDKType_Bool, SDKPass_Plain);
	PrepSDKCall_AddParameter(SDKType_Float, SDKPass_Plain);
	s_SetPausedForced = RequireCall(EndPrepSDKCall(), "CVEngineServer::SetPausedForced");

	StartPrepSDKCall(SDKCall_Static);
	PrepSDKCall_SetFromConf(gamedata, SDKConf_Signature, "SV_ForceSend");
	s_ForceSend = RequireCall(EndPrepSDKCall(), "SV_ForceSend");

	StartPrepSDKCall(SDKCall_Raw);
	PrepSDKCall_SetFromConf(gamedata, SDKConf_Signature, "CBaseClient::GetPlayerSlot");
	PrepSDKCall_SetReturnInfo(SDKType_PlainOldData, SDKPass_Plain);
	s_GetPlayerSlot = RequireCall(EndPrepSDKCall(), "CBaseClient::GetPlayerSlot");
	s_PausedThisFrame = Engine_IsPaused();
}

/**
 * Called first in every game frame, before the game simulates anything.
 */
void Engine_OnGameFrame() {
	s_PausedThisFrame = Engine_IsPaused();
}

/**
 * Whether the engine is paused.
 */
bool Engine_IsPaused() {
	return SDKCall(s_IsPaused);
}

/**
 * Engine_IsPaused without asking the engine, for the game frame's hooks.
 */
bool Engine_IsPausedThisFrame() {
	return s_PausedThisFrame;
}

/**
 * Pauses or unpauses and tells every client. Pausing a paused game only
 * tells the clients again, which a player who joined during the pause needs.
 */
void Engine_SetPaused(bool paused) {
	SDKCall(s_SetPausedForced, paused, PAUSE_WITHOUT_END);
	s_PausedThisFrame = paused;
}

/**
 * Makes the engine send entity snapshots at the end of this frame although
 * the game is paused.
 */
void Engine_SendSnapshotsThisFrame() {
	SDKCall(s_ForceSend);
}

/**
 * The client index of the engine's CGameClient at the address, as the
 * engine hands it to the detours of its methods.
 */
int Engine_ClientOf(Address gameClient) {
	int slot = SDKCall(s_GetPlayerSlot, gameClient);
	return slot + 1;
}

static Handle RequireCall(Handle call, const char[] name) {
	if (call == null) {
		SetFailState("Cannot find %s in the engine binary (Linux servers only)", name);
	}
	return call;
}
