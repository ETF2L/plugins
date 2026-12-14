/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The engine's side of a pause, found by the gamedata: whether the game is
 * paused, pausing and unpausing it without a player or a console command,
 * sending entity snapshots in a frame of a paused game, and the client of
 * one of the engine's CGameClient objects. Snapshots are forced by calling
 * SV_ForceSend on Linux; Windows has no signature for it, so there the
 * plugin sets the flag it sets. Anything that cannot be found fails the
 * plugin's load. IsPaused is asked from the engine, since the
 * game's globals tell it only inside the game frame; hooks that run many
 * times in a game frame read the answer kept at the frame's start instead,
 * which the plugin's own pausing and unpausing keep current.
 */

#if defined _etf2l_pause_engine_included
#endinput
#endif
#define _etf2l_pause_engine_included

#include <etf2l-common/addresses>

// SetPausedForced takes a duration after which the engine unpauses by
// itself; a negative one pauses until someone unpauses.
#define PAUSE_WITHOUT_END -1.0

static Handle s_IsPaused;
static Handle s_SetPausedForced;
// SV_ForceSend on Linux, null on Windows, which sets its flag instead.
static Handle s_ForceSend;
static Address s_ForceSendFlag = Address_Null;
// Where CBaseClient keeps its slot, the client index - 1.
static int s_ClientSlotOffset;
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
	PrepSDKCall_SetFromConf(gamedata, SDKConf_Virtual, "CVEngineServer::SetPausedForced");
	PrepSDKCall_AddParameter(SDKType_Bool, SDKPass_Plain);
	PrepSDKCall_AddParameter(SDKType_Float, SDKPass_Plain);
	s_SetPausedForced = RequireCall(EndPrepSDKCall(), "CVEngineServer::SetPausedForced");

	StartPrepSDKCall(SDKCall_Static);
	PrepSDKCall_SetFromConf(gamedata, SDKConf_Signature, "SV_ForceSend");
	s_ForceSend = EndPrepSDKCall();
	if (s_ForceSend == null) {
		s_ForceSendFlag = Addresses_Get(gamedata, "etf2l-pause::s_bForceSend");
	}
	if (s_ForceSend == null && s_ForceSendFlag == Address_Null) {
		SetFailState("Cannot find SV_ForceSend or the flag it sets in the engine binary");
	}

	s_ClientSlotOffset = gamedata.GetOffset("CBaseClient::m_nClientSlot");
	if (s_ClientSlotOffset == -1) {
		SetFailState("Cannot find CBaseClient::m_nClientSlot in the engine binary");
	}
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
	if (s_ForceSend == null) {
		StoreToAddress(s_ForceSendFlag, true, NumberType_Int8, false);
		return;
	}
	SDKCall(s_ForceSend);
}

/**
 * The client index of the engine's CGameClient at the address, as the
 * engine hands it to the detours of its methods.
 */
int Engine_ClientOf(Address gameClient) {
	int slot = LoadFromAddress(gameClient + view_as<Address>(s_ClientSlotOffset), NumberType_Int32);
	return slot + 1;
}

static Handle RequireCall(Handle call, const char[] name) {
	if (call == null) {
		SetFailState("Cannot find %s in the engine binary", name);
	}
	return call;
}
