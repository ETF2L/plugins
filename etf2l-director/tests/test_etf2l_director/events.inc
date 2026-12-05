/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the game events that become facts, and those that do not.
 */

// ----------------------------------------------------------------- events

public void Test_KillBecomesAFact() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	int mirai = ConnectPlayer("mirai", TEAM_BLUE);
	int tobi = ConnectPlayer("tobi", TEAM_RED);
	SetEventValue("userid", GetClientUserId(mirai));
	SetEventValue("attacker", GetClientUserId(kaiser));
	SetEventValue("assister", GetClientUserId(tobi));
	SetEventValue("customkill", 2);
	CallEventHandler("Event_PlayerDeath", "player_death");

	RecordedFact fact;
	GetLastFact(fact);
	Assert.Equal(fact.tick, GetGameTickCount(), "at the server tick");
	Assert.Equal(fact.kind, FactKind_Kill, "a kill");
	Assert.Equal(fact.actor, kaiser, "by the attacker");
	Assert.Equal(fact.affected, mirai, "of the victim");
	Assert.Equal(fact.amount, tobi, "with the assister");
	Assert.Equal(fact.point, NO_POINT, "at no point");
	Assert.Equal(fact.team, TEAM_RED, "the attacker's team");
	Assert.Equal(fact.detail, 2, "the custom kill");
}

public void Test_SuicideIsNoFact() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	SetEventValue("userid", GetClientUserId(kaiser));
	SetEventValue("attacker", GetClientUserId(kaiser));
	CallEventHandler("Event_PlayerDeath", "player_death");
	Assert.Equal(g_Facts.Length, 0, "no fact");
}

public void Test_FeignedDeathIsNoFact() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	int mirai = ConnectPlayer("mirai", TEAM_BLUE);
	SetEventValue("userid", GetClientUserId(mirai));
	SetEventValue("attacker", GetClientUserId(kaiser));
	SetEventValue("death_flags", DEAD_RINGER_FLAG);
	CallEventHandler("Event_PlayerDeath", "player_death");
	Assert.Equal(g_Facts.Length, 0, "no fact for the dead ringer");
}

public void Test_KillByTheWorldIsNoFact() {
	int mirai = ConnectPlayer("mirai", TEAM_BLUE);
	SetEventValue("userid", GetClientUserId(mirai));
	SetEventValue("attacker", 0);
	CallEventHandler("Event_PlayerDeath", "player_death");
	Assert.Equal(g_Facts.Length, 0, "no fact for a fall");
}

public void Test_DamageBecomesAFact() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	int mirai = ConnectPlayer("mirai", TEAM_BLUE);
	SetEventValue("userid", GetClientUserId(mirai));
	SetEventValue("attacker", GetClientUserId(kaiser));
	SetEventValue("damageamount", 87);
	CallEventHandler("Event_PlayerHurt", "player_hurt");

	RecordedFact fact;
	GetLastFact(fact);
	Assert.Equal(fact.kind, FactKind_Damage, "damage");
	Assert.Equal(fact.actor, kaiser, "by the attacker");
	Assert.Equal(fact.affected, mirai, "to the victim");
	Assert.Equal(fact.amount, 87, "the amount");
	Assert.Equal(fact.team, TEAM_RED, "the attacker's team");
}

public void Test_DamageWithoutAttackerIsNoFact() {
	int mirai = ConnectPlayer("mirai", TEAM_BLUE);
	SetEventValue("userid", GetClientUserId(mirai));
	SetEventValue("attacker", 0);
	SetEventValue("damageamount", 20);
	CallEventHandler("Event_PlayerHurt", "player_hurt");
	Assert.Equal(g_Facts.Length, 0, "no fact for fall damage");
}

public void Test_UberDeployBecomesAFact() {
	int mirai = ConnectPlayer("mirai", TEAM_BLUE);
	int zed = ConnectPlayer("zed", TEAM_BLUE);
	SetEventValue("userid", GetClientUserId(mirai));
	SetEventValue("targetid", GetClientUserId(zed));
	CallEventHandler("Event_ChargeDeployed", "player_chargedeployed");

	RecordedFact fact;
	GetLastFact(fact);
	Assert.Equal(fact.kind, FactKind_UberDeploy, "an uber");
	Assert.Equal(fact.actor, mirai, "by the medic");
	Assert.Equal(fact.affected, zed, "on the patient");
	Assert.Equal(fact.team, TEAM_BLUE, "the medic's team");
}

public void Test_MedicDeathWithChargeBecomesAFact() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	int mirai = ConnectPlayer("mirai", TEAM_BLUE);
	SetEventValue("userid", GetClientUserId(mirai));
	SetEventValue("attacker", GetClientUserId(kaiser));
	SetEventValue("charged", true);
	CallEventHandler("Event_MedicDeath", "medic_death");

	RecordedFact fact;
	GetLastFact(fact);
	Assert.Equal(fact.kind, FactKind_MedicDeath, "a medic death");
	Assert.Equal(fact.actor, kaiser, "by the killer");
	Assert.Equal(fact.affected, mirai, "of the medic");
	Assert.Equal(fact.amount, 100, "with full charge");
	Assert.Equal(fact.team, TEAM_BLUE, "the medic's team");
}

public void Test_CaptureStartCountsTheCappers() {
	// One byte per capper, the client indices.
	g_EventValues.SetString("cappers", "\x01\x02\x03");
	SetEventValue("cp", 2);
	SetEventValue("capteam", TEAM_BLUE);
	CallEventHandler("Event_PointStartCapture", "teamplay_point_startcapture");

	RecordedFact fact;
	GetLastFact(fact);
	Assert.Equal(fact.kind, FactKind_CapStart, "a capture start");
	Assert.Equal(fact.amount, 3, "three cappers");
	Assert.Equal(fact.point, 2, "the point");
	Assert.Equal(fact.team, TEAM_BLUE, "the capturing team");
}

public void Test_CaptureBlockBecomesAFact() {
	int kaiser = ConnectPlayer("kaiser", TEAM_RED);
	SetEventValue("blocker", kaiser);
	SetEventValue("cp", 1);
	CallEventHandler("Event_CaptureBlocked", "teamplay_capture_blocked");

	RecordedFact fact;
	GetLastFact(fact);
	Assert.Equal(fact.kind, FactKind_CapBlocked, "a block");
	Assert.Equal(fact.actor, kaiser, "by the blocker");
	Assert.Equal(fact.point, 1, "the point");
	Assert.Equal(fact.team, TEAM_RED, "the blocker's team");
}

public void Test_CaptureBlockWithoutAPlayerIsNoFact() {
	SetEventValue("blocker", 0);
	SetEventValue("cp", 1);
	CallEventHandler("Event_CaptureBlocked", "teamplay_capture_blocked");
	Assert.Equal(g_Facts.Length, 0, "no fact");
}

public void Test_CaptureBecomesAFact() {
	SetEventValue("cp", 3);
	SetEventValue("team", TEAM_RED);
	CallEventHandler("Event_PointCaptured", "teamplay_point_captured");

	RecordedFact fact;
	GetLastFact(fact);
	Assert.Equal(fact.kind, FactKind_Captured, "a capture");
	Assert.Equal(fact.point, 3, "the point");
	Assert.Equal(fact.team, TEAM_RED, "the team");
}

public void Test_RoundChangesBecomeFacts() {
	CallEventHandler("Event_RoundStart", "teamplay_round_start");
	CallEventHandler("Event_RoundActive", "teamplay_round_active");
	SetEventValue("team", TEAM_BLUE);
	CallEventHandler("Event_RoundWin", "teamplay_round_win");

	Assert.Equal(g_Facts.Length, 3, "three facts");
	RecordedFact fact;
	g_Facts.GetArray(0, fact);
	Assert.Equal(fact.kind, FactKind_RoundStart, "the round's start");
	g_Facts.GetArray(1, fact);
	Assert.Equal(fact.kind, FactKind_RoundActive, "the round going live");
	g_Facts.GetArray(2, fact);
	Assert.Equal(fact.kind, FactKind_RoundWin, "the round's win");
	Assert.Equal(fact.team, TEAM_BLUE, "by the winners");
}

public void Test_JumpBecomesAFact() {
	int zed = ConnectPlayer("zed", TEAM_BLUE);
	SetEventValue("userid", GetClientUserId(zed));
	CallEventHandler("Event_Jump", "sticky_jump");

	RecordedFact fact;
	GetLastFact(fact);
	Assert.Equal(fact.kind, FactKind_Jump, "a jump");
	Assert.Equal(fact.actor, zed, "by the jumper");
	Assert.Equal(fact.team, TEAM_BLUE, "the jumper's team");
}
