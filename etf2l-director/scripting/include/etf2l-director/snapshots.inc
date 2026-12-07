/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Player snapshots: where everyone is and how they are doing, read from the
 * game every half second and stamped with the server tick. The tf2director
 * extension keeps them, one list per client, and writes them into the
 * timeline log while one is open.
 */

#if defined _etf2l_director_snapshots_included
#endinput
#endif
#define _etf2l_director_snapshots_included

#include <sdktools>
#include <tf2>
#include <tf2_stocks>
#include <tf2director>

/**
 * Samples every player in the game into the director. Returns how many were
 * sampled.
 */
int Snapshots_Take(int tick) {
	int count = 0;

	for (int client = 1; client <= MaxClients; client++) {
		if (!IsClientInGame(client) || IsClientSourceTV(client) || IsClientReplay(client)) {
			continue;
		}

		PlayerSample sample;
		ReadPlayerSample(client, tick, sample);
		TF2Director_AddSample(client, sample);
		count++;
	}

	return count;
}

static void ReadPlayerSample(int client, int tick, PlayerSample sample) {
	sample.tick = tick;
	GetClientAbsOrigin(client, sample.origin);
	sample.health = GetClientHealth(client);
	sample.team = GetClientTeam(client);
	sample.class = TF2_GetPlayerClass(client);
	sample.alive = IsPlayerAlive(client);
	sample.healers = GetEntProp(client, Prop_Send, "m_nNumHealers");
	sample.uberCharge = ReadUberCharge(client, sample.class);

	float eyeAngles[3];
	GetClientEyeAngles(client, eyeAngles);
	sample.angles[0] = eyeAngles[0];
	sample.angles[1] = eyeAngles[1];
	sample.onGround = (GetEntityFlags(client) & FL_ONGROUND) != 0;
}

static float ReadUberCharge(int client, TFClassType class) {
	if (class != TFClass_Medic) {
		return 0.0;
	}

	int weapon = GetPlayerWeaponSlot(client, TFWeaponSlot_Secondary);
	if (weapon <= 0 || !HasEntProp(weapon, Prop_Send, "m_flChargeLevel")) {
		return 0.0;
	}

	return GetEntPropFloat(weapon, Prop_Send, "m_flChargeLevel");
}
