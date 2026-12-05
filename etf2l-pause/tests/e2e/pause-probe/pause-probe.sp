/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Test server only: pause_probe prints whether the game is paused, whether it
 * waits for players, and what a
 * pause must not change, for every player in game: the charge of a medic's
 * medigun and a spy's cloak meter. Its lines go to the server console as
 * they are, without the ETF2L prefix, for the end-to-end test to parse.
 */

#include <sourcemod>
#include <sdktools>
#include <tf2>
#include <tf2_stocks>

#pragma semicolon 1
#pragma newdecls required

public Plugin myinfo = {
	name = "Pause Probe",
	author = "ETF2L Contributors, davenonymous",
	description = "Prints ubercharge and cloak meters for the etf2l-pause test server",
	version = "0.1.0",
	url = ""
};

public void OnPluginStart() {
	RegServerCmd("pause_probe", Command_Probe, "Prints every medic's ubercharge and every spy's cloak meter");
}

static Action Command_Probe(int args) {
	// no critic (ProhibitRawOutput) - a line for the end-to-end test, without the ETF2L prefix
	PrintToServer("probe paused=%d tick=%d waiting=%d", IsServerProcessing() ? 0 : 1, GetGameTickCount(),
	              GameRules_GetProp("m_bInWaitingForPlayers"));
	for (int client = 1; client <= MaxClients; client++) {
		if (!IsClientInGame(client) || !IsPlayerAlive(client)) {
			continue;
		}
		TFClassType class = TF2_GetPlayerClass(client);
		if (class == TFClass_Spy) {
			// no critic (ProhibitRawOutput) - a line for the end-to-end test, without the ETF2L prefix
			PrintToServer("probe spy \"%N\" bot=%d cloak=%.2f", client, IsFakeClient(client),
			              GetEntPropFloat(client, Prop_Send, "m_flCloakMeter"));
		}
		if (class == TFClass_Medic) {
			PrintMedic(client);
		}
	}
	return Plugin_Handled;
}

static void PrintMedic(int client) {
	int medigun = GetPlayerWeaponSlot(client, TFWeaponSlot_Secondary);
	if (medigun == -1 || !HasEntProp(medigun, Prop_Send, "m_flChargeLevel")) {
		return;
	}
	// no critic (ProhibitRawOutput) - a line for the end-to-end test, without the ETF2L prefix
	PrintToServer("probe medic \"%N\" bot=%d charge=%.4f", client, IsFakeClient(client),
	              GetEntPropFloat(medigun, Prop_Send, "m_flChargeLevel"));
}
