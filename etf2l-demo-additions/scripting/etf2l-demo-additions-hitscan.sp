/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * etf2l-demo-additions-hitscan: writes what the server knows about every
 * hitscan shot and every hit into the SourceTV demo being recorded, through
 * the demoadddata extension of tf2-demo-add-data.
 *
 * Table "hitscan/shots", keyed by the shooter's user id: one record per shot
 * the game fires bullets for, with its exact origin and angles, spread seed,
 * the user command it came from, the shooter's latency and lerp. Table
 * "hitscan/hits", keyed by the shooter's user id: one record per trace attack
 * on a player, which the game makes for bullets and melee swings but also for
 * explosions, flames and projectiles; its kind tells which, and the command
 * number ties a bullet's hit to its shot. Shots and hits of bots are left out
 * unless sm_etf2l_demoadd_hitscan_bots is 1. docs/hitscan.md documents the
 * record layouts.
 */

#include <sourcemod>
#include <sdkhooks>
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
	name = "ETF2L Demo Additions Hitscan",
	author = "ETF2L Contributors, davenonymous",
	description = "Writes hitscan shots and their hits into SourceTV demos",
	version = ETF2L_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

/* The temp entity the game sends for every call of its bullet firing code. */
#define FIRE_BULLETS_TEMP_ENTITY "Fire Bullets"

/* A record of "hitscan/shots", little endian: version, flags, weapon id,
 * mode, seed, spread, origin, pitch and yaw, command number, the client's
 * tick count, the server's tick, average and current outgoing latency,
 * lerp. */
#define SHOT_VERSION 1
#define SHOT_FLAG_CRITICAL (1 << 0)

/* A record of "hitscan/hits", little endian: version, kind, victim's user
 * id, hitbox, hit group, damage, damage bits, the shooter's command number. */
#define HIT_VERSION 1

enum HitKind {
	HitKind_Bullet = 0,
	HitKind_Melee,
	HitKind_Sentry,
	HitKind_Explosion,
	HitKind_Flame,
	HitKind_Projectile,
	HitKind_Other,
};

/* TF2's damage bit of melee swings; sdkhooks.inc has its DMG_IGNITE of flames. */
#define DMG_MELEE DMG_BLAST_SURFACE

DemoTable g_Shots;
DemoTable g_Hits;
DemoRecord g_Record;
ConVar g_cvarBots;

/* The user command each player is running, while the game runs it. */
bool g_IsInCommand[MAXPLAYERS + 1];
int g_CommandNumber[MAXPLAYERS + 1];
int g_CommandTick[MAXPLAYERS + 1];

public void OnPluginStart() {
	g_Shots = DemoTable.Declare("hitscan/shots", DEMOADD_MAX_USERS);
	g_Hits = DemoTable.Declare("hitscan/hits", DEMOADD_MAX_USERS);
	g_Record = new DemoRecord();

	g_cvarBots = CreateConVar("sm_etf2l_demoadd_hitscan_bots", "0",
	                          "1 also writes the shots and hits of bots; their command fields are the bot's own and mean nothing.",
	                          _, true, 0.0, true, 1.0);
	AutoExecConfig(true, "etf2l-demo-additions-hitscan");

	AddTempEntHook(FIRE_BULLETS_TEMP_ENTITY, OnBulletsFired);
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client)) {
			OnClientPutInServer(client);
		}
	}
}

public void OnClientPutInServer(int client) {
	g_IsInCommand[client] = false;
	SDKHook(client, SDKHook_TraceAttackPost, OnPlayerHit);
}

public Action OnPlayerRunCmd(int client, int &buttons, int &impulse, float vel[3], float angles[3], int &weapon,
                             int &subtype, int &cmdnum, int &tickcount, int &seed, int mouse[2]) {
	g_IsInCommand[client] = true;
	g_CommandNumber[client] = cmdnum;
	g_CommandTick[client] = tickcount;
	return Plugin_Continue;
}

public void OnPlayerRunCmdPost(int client, int buttons, int impulse, const float vel[3], const float angles[3],
                               int weapon, int subtype, int cmdnum, int tickcount, int seed, const int mouse[2]) {
	g_IsInCommand[client] = false;
}

/* A shooter of whom records are written: a player in the game, a bot only on request. */
bool IsRecordedShooter(int client) {
	if (client < 1 || client > MaxClients || !IsClientInGame(client)) {
		return false;
	}
	return !IsFakeClient(client) || g_cvarBots.BoolValue;
}

/* The game sends the temp entity from the shooter's user command; one sent
 * elsewhere, such as by a plugin, is no shot. */
Action OnBulletsFired(const char[] name, const int[] players, int numClients, float delay) {
	/* The temp entity holds the shooter's entity index less one. */
	int shooter = TE_ReadNum("m_iPlayer") + 1;
	if (!g_Shots.InDemo || !IsRecordedShooter(shooter) || !g_IsInCommand[shooter]) {
		return Plugin_Continue;
	}

	float origin[3];
	TE_ReadVector("m_vecOrigin", origin);

	g_Record.Reset();
	g_Record.PutU8(SHOT_VERSION);
	g_Record.PutU8(TE_ReadNum("m_bCritical") != 0 ? SHOT_FLAG_CRITICAL : 0);
	g_Record.PutU16(TE_ReadNum("m_iWeaponID"));
	g_Record.PutU8(TE_ReadNum("m_iMode"));
	g_Record.PutU32(TE_ReadNum("m_iSeed"));
	g_Record.PutF32(TE_ReadFloat("m_flSpread"));
	for (int axis = 0; axis < 3; axis++) {
		g_Record.PutF32(origin[axis]);
	}
	g_Record.PutF32(TE_ReadFloat("m_vecAngles[0]"));
	g_Record.PutF32(TE_ReadFloat("m_vecAngles[1]"));
	g_Record.PutU32(g_CommandNumber[shooter]);
	g_Record.PutU32(g_CommandTick[shooter]);
	g_Record.PutU32(GetGameTickCount());
	bool isBot = IsFakeClient(shooter);
	g_Record.PutF32(isBot ? 0.0 : GetClientAvgLatency(shooter, NetFlow_Outgoing));
	g_Record.PutF32(isBot ? 0.0 : GetClientLatency(shooter, NetFlow_Outgoing));
	g_Record.PutF32(GetEntPropFloat(shooter, Prop_Data, "m_fLerpTime"));
	g_Shots.WriteForClient(shooter, g_Record);
	return Plugin_Continue;
}

void OnPlayerHit(int victim, int attacker, int inflictor, float damage, int damagetype, int ammotype, int hitbox,
                 int hitgroup) {
	if (!g_Hits.InDemo || !IsRecordedShooter(attacker)) {
		return;
	}

	g_Record.Reset();
	g_Record.PutU8(HIT_VERSION);
	g_Record.PutU8(view_as<int>(KindOfHit(attacker, inflictor, damagetype)));
	g_Record.PutU32(GetClientUserId(victim));
	g_Record.PutU8(hitbox);
	g_Record.PutU8(hitgroup);
	g_Record.PutF32(damage);
	g_Record.PutU32(damagetype);
	g_Record.PutU32(g_IsInCommand[attacker] ? g_CommandNumber[attacker] : 0);
	g_Hits.WriteForClient(attacker, g_Record);
}

/* What hit: a sentry gun or a projectile is the inflictor, explosions and
 * flames have their damage bits, bullets and melee swings come from the
 * attacker's own user command. A syringe or nail names the weapon as its
 * inflictor but hits when it touches, outside any command. */
HitKind KindOfHit(int attacker, int inflictor, int damagetype) {
	char inflictorClass[64];
	if (inflictor > MaxClients && IsValidEntity(inflictor)) {
		GetEntityClassname(inflictor, inflictorClass, sizeof(inflictorClass));
	}
	if (StrEqual(inflictorClass, "obj_sentrygun")) {
		return HitKind_Sentry;
	}
	if (damagetype & DMG_BLAST) {
		return HitKind_Explosion;
	}
	if (damagetype & (DMG_BURN | DMG_IGNITE)) {
		return HitKind_Flame;
	}
	if (StrContains(inflictorClass, "tf_projectile_") == 0 || !g_IsInCommand[attacker]) {
		return HitKind_Projectile;
	}
	if (damagetype & (DMG_CLUB | DMG_SLASH | DMG_MELEE)) {
		return HitKind_Melee;
	}
	if (damagetype & (DMG_BULLET | DMG_BUCKSHOT)) {
		return HitKind_Bullet;
	}
	return HitKind_Other;
}
