/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The hitscan tables: "hitscan/shots" with every shot the game fires in a
 * player's user command, and "hitscan/hits" with every hit of a player,
 * keyed by the shooter's user id.
 */

#if defined _etf2l_demo_additions_hitscan_hitscan_included
#endinput
#endif
#define _etf2l_demo_additions_hitscan_hitscan_included

#include <sdkhooks>
#include <sdktools>
#include <demo-add-data>
#include <demo-add-stocks>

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

static DemoTable s_Shots;
static DemoTable s_Hits;
static DemoRecord s_Record;

/* The user command each player is running, while the game runs it. */
static bool s_IsInCommand[MAXPLAYERS + 1];
static int s_CommandNumber[MAXPLAYERS + 1];
static int s_CommandTick[MAXPLAYERS + 1];

/**
 * Declares the tables, hooks the bullets' temp entity and watches the
 * players already in game.
 */
void Hitscan_Init() {
	s_Shots = DemoTable.Declare("hitscan/shots", DEMOADD_MAX_USERS);
	s_Hits = DemoTable.Declare("hitscan/hits", DEMOADD_MAX_USERS);
	s_Record = new DemoRecord();
	AddTempEntHook(FIRE_BULLETS_TEMP_ENTITY, OnBulletsFired);
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client)) {
			Hitscan_OnClientPutInServer(client);
		}
	}
}

/**
 * Watches the hits of a player who entered the game.
 */
void Hitscan_OnClientPutInServer(int client) {
	s_IsInCommand[client] = false;
	SDKHook(client, SDKHook_TraceAttackPost, OnPlayerHit);
}

/**
 * The game starts running a user command of the player.
 */
void Hitscan_OnCommandStart(int client, int cmdnum, int tickcount) {
	s_IsInCommand[client] = true;
	s_CommandNumber[client] = cmdnum;
	s_CommandTick[client] = tickcount;
}

/**
 * The game finished running the player's user command.
 */
void Hitscan_OnCommandEnd(int client) {
	s_IsInCommand[client] = false;
}

// A shooter of whom records are written: a player in the game, a bot only on request.
static bool IsRecordedShooter(int client) {
	if (client < 1 || client > MaxClients || !IsClientInGame(client)) {
		return false;
	}
	return !IsFakeClient(client) || g_CvarBots.BoolValue;
}

// The game sends the temp entity from the shooter's user command; one sent
// elsewhere, such as by a plugin, is no shot.
static Action OnBulletsFired(const char[] name, const int[] players, int numClients, float delay) {
	/* The temp entity holds the shooter's entity index less one. */
	int shooter = TE_ReadNum("m_iPlayer") + 1;
	if (!s_Shots.InDemo || !IsRecordedShooter(shooter) || !s_IsInCommand[shooter]) {
		return Plugin_Continue;
	}

	float origin[3];
	TE_ReadVector("m_vecOrigin", origin);

	s_Record.Reset();
	s_Record.PutU8(SHOT_VERSION);
	s_Record.PutU8(TE_ReadNum("m_bCritical") != 0 ? SHOT_FLAG_CRITICAL : 0);
	s_Record.PutU16(TE_ReadNum("m_iWeaponID"));
	s_Record.PutU8(TE_ReadNum("m_iMode"));
	s_Record.PutU32(TE_ReadNum("m_iSeed"));
	s_Record.PutF32(TE_ReadFloat("m_flSpread"));
	for (int axis = 0; axis < 3; axis++) {
		s_Record.PutF32(origin[axis]);
	}
	s_Record.PutF32(TE_ReadFloat("m_vecAngles[0]"));
	s_Record.PutF32(TE_ReadFloat("m_vecAngles[1]"));
	s_Record.PutU32(s_CommandNumber[shooter]);
	s_Record.PutU32(s_CommandTick[shooter]);
	s_Record.PutU32(GetGameTickCount());
	bool isBot = IsFakeClient(shooter);
	s_Record.PutF32(isBot ? 0.0 : GetClientAvgLatency(shooter, NetFlow_Outgoing));
	s_Record.PutF32(isBot ? 0.0 : GetClientLatency(shooter, NetFlow_Outgoing));
	s_Record.PutF32(GetEntPropFloat(shooter, Prop_Data, "m_fLerpTime"));
	s_Shots.WriteForClient(shooter, s_Record);
	return Plugin_Continue;
}

static void OnPlayerHit(int victim, int attacker, int inflictor, float damage, int damagetype, int ammotype, int hitbox,
                        int hitgroup) {
	if (!s_Hits.InDemo || !IsRecordedShooter(attacker)) {
		return;
	}

	s_Record.Reset();
	s_Record.PutU8(HIT_VERSION);
	s_Record.PutU8(view_as<int>(KindOfHit(attacker, inflictor, damagetype)));
	s_Record.PutU32(GetClientUserId(victim));
	s_Record.PutU8(hitbox);
	s_Record.PutU8(hitgroup);
	s_Record.PutF32(damage);
	s_Record.PutU32(damagetype);
	s_Record.PutU32(s_IsInCommand[attacker] ? s_CommandNumber[attacker] : 0);
	s_Hits.WriteForClient(attacker, s_Record);
}

// What hit: a sentry gun or a projectile is the inflictor, explosions and
// flames have their damage bits, bullets and melee swings come from the
// attacker's own user command. A syringe or nail names the weapon as its
// inflictor but hits when it touches, outside any command.
static HitKind KindOfHit(int attacker, int inflictor, int damagetype) {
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
	if (StrContains(inflictorClass, "tf_projectile_") == 0 || !s_IsInCommand[attacker]) {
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
