/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The boundary between game events and the director's timeline: each hooked
 * event is parsed into a fact once, here, and goes to the tf2director
 * extension, which keeps it and writes it into the timeline log while one is
 * open. Nothing downstream touches event handles.
 */

#if defined _etf2l_director_events_included
#endinput
#endif
#define _etf2l_director_events_included

#include <sourcemod>
#include <tf2_stocks>
#include <tf2director>

/**
 * Hooks the game's events the director takes facts from.
 */
void Events_Hook() {
	HookEvent("player_death", Event_PlayerDeath);
	HookEvent("player_hurt", Event_PlayerHurt);
	HookEvent("player_chargedeployed", Event_ChargeDeployed);
	HookEvent("medic_death", Event_MedicDeath);
	HookEvent("teamplay_point_startcapture", Event_PointStartCapture);
	HookEvent("teamplay_capture_blocked", Event_CaptureBlocked);
	HookEvent("teamplay_point_captured", Event_PointCaptured);
	HookEvent("teamplay_round_start", Event_RoundStart);
	HookEvent("teamplay_round_active", Event_RoundActive);
	HookEvent("teamplay_round_win", Event_RoundWin);
	HookEvent("rocket_jump", Event_Jump);
	HookEvent("sticky_jump", Event_Jump);
}

static void Record(FactKind kind, int actor, int affected, int amount, int point, int team, int detail = 0) {
	TF2Director_AddFact(GetGameTickCount(), kind, actor, affected, amount, point, team, detail);
}

public void Event_PlayerDeath(Event event, const char[] name, bool dontBroadcast) {
	int victim = GetClientOfUserId(event.GetInt("userid"));
	int attacker = GetClientOfUserId(event.GetInt("attacker"));
	int assister = GetClientOfUserId(event.GetInt("assister"));

	if (victim <= 0 || attacker <= 0 || attacker == victim || (event.GetInt("death_flags") & TF_DEATHFLAG_DEADRINGER)) {
		return;
	}

	Record(FactKind_Kill, attacker, victim, assister, NO_POINT, GetClientTeam(attacker), event.GetInt("customkill"));
}

public void Event_PlayerHurt(Event event, const char[] name, bool dontBroadcast) {
	int victim = GetClientOfUserId(event.GetInt("userid"));
	int attacker = GetClientOfUserId(event.GetInt("attacker"));

	if (victim <= 0 || attacker <= 0 || attacker == victim) {
		return;
	}

	Record(FactKind_Damage, attacker, victim, event.GetInt("damageamount"), NO_POINT, GetClientTeam(attacker));
}

public void Event_ChargeDeployed(Event event, const char[] name, bool dontBroadcast) {
	int medic = GetClientOfUserId(event.GetInt("userid"));
	int patient = GetClientOfUserId(event.GetInt("targetid"));

	if (medic <= 0) {
		return;
	}

	Record(FactKind_UberDeploy, medic, patient, 0, NO_POINT, GetClientTeam(medic));
}

public void Event_MedicDeath(Event event, const char[] name, bool dontBroadcast) {
	int medic = GetClientOfUserId(event.GetInt("userid"));
	int attacker = GetClientOfUserId(event.GetInt("attacker"));

	if (medic <= 0) {
		return;
	}

	int chargePercent = event.GetBool("charged") ? 100 : 0;
	Record(FactKind_MedicDeath, attacker, medic, chargePercent, NO_POINT, GetClientTeam(medic));
}

public void Event_PointStartCapture(Event event, const char[] name, bool dontBroadcast) {
	char cappers[MAXPLAYERS + 1];
	event.GetString("cappers", cappers, sizeof(cappers));

	Record(FactKind_CapStart, 0, 0, strlen(cappers), event.GetInt("cp"), event.GetInt("capteam"));
}

public void Event_CaptureBlocked(Event event, const char[] name, bool dontBroadcast) {
	int blocker = event.GetInt("blocker");
	if (blocker <= 0 || blocker > MaxClients) {
		return;
	}

	Record(FactKind_CapBlocked, blocker, 0, 0, event.GetInt("cp"), GetClientTeam(blocker));
}

public void Event_PointCaptured(Event event, const char[] name, bool dontBroadcast) {
	Record(FactKind_Captured, 0, 0, 0, event.GetInt("cp"), event.GetInt("team"));
}

public void Event_RoundStart(Event event, const char[] name, bool dontBroadcast) {
	Record(FactKind_RoundStart, 0, 0, 0, NO_POINT, 0);
}

public void Event_RoundActive(Event event, const char[] name, bool dontBroadcast) {
	Record(FactKind_RoundActive, 0, 0, 0, NO_POINT, 0);
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast) {
	Record(FactKind_RoundWin, 0, 0, 0, NO_POINT, event.GetInt("team"));
}

public void Event_Jump(Event event, const char[] name, bool dontBroadcast) {
	int jumper = GetClientOfUserId(event.GetInt("userid"));
	if (jumper <= 0) {
		return;
	}

	Record(FactKind_Jump, jumper, 0, 0, NO_POINT, GetClientTeam(jumper));
}
