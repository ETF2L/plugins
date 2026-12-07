/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Keeps the players as they are while the game is paused. The game still
 * runs user commands with a full tick of frame time then, so everything that
 * grows or drains per command (ubercharge with autoheal, the cloak meter,
 * ...) goes on. They come two ways, and a DHooks detour closes each:
 * - CBasePlayer::ProcessUsercmds: the engine keeps handing every client's
 *   commands to the game, which runs them at once. Skipped while its
 *   "paused" argument is set, so that nothing queues up for the unpause.
 * - CBasePlayer::PhysicsSimulate: the paused game frame simulates every
 *   player, bots included, and re-runs their last command or an empty one.
 *   Skipped while the game is paused, as of the frame's start: it runs for
 *   every player in every frame, too often to ask the engine each time.
 */

#if defined _etf2l_pause_freeze_included
#endinput
#endif
#define _etf2l_pause_freeze_included

#define PROCESS_USERCMDS "etf2l-pause::CBasePlayer::ProcessUsercmds"
#define PHYSICS_SIMULATE "etf2l-pause::CBasePlayer::PhysicsSimulate"
// The position of "paused" among the arguments of ProcessUsercmds.
#define PARAM_PAUSED 5

static ConVar s_CvarFreeze;

/**
 * Creates sm_etf2l_pause_freeze and detours the player's simulation and
 * user commands.
 */
void Freeze_Init(GameData gamedata) {
	s_CvarFreeze = CreateConVar("sm_etf2l_pause_freeze", "1",
	                            "Whether players are frozen while the game is paused: "
	                            ... "1 skips their simulation and user commands, 0 is the game's own behaviour",
	                            _, true, 0.0, true, 1.0);
	Detours_Require(gamedata, PROCESS_USERCMDS, OnProcessUsercmds);
	Detours_Require(gamedata, PHYSICS_SIMULATE, OnPhysicsSimulate);
}

static MRESReturn OnProcessUsercmds(int client, DHookParam params) {
	bool paused = params.Get(PARAM_PAUSED);
	if (!paused || !s_CvarFreeze.BoolValue) {
		return MRES_Ignored;
	}
	return MRES_Supercede;
}

static MRESReturn OnPhysicsSimulate(int client) {
	if (!s_CvarFreeze.BoolValue || !Engine_IsPausedThisFrame()) {
		return MRES_Ignored;
	}
	return MRES_Supercede;
}
