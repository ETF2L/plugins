/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Entities: one prop_dynamic_override per placed medal, without collision
 * or shadows, sent to whom visibility.inc lets through. A change respawns
 * the medal's entities, so they always match the store.
 *
 * A painted medal gets a hidden tf_wearable of the paint can's item number
 * as its owner entity: TF2's item tint material proxy takes the paint of
 * the drawn entity's owner when that is an econ entity
 * (econ_wearable.cpp:460). Its team is the style's, so a team paint shows
 * RED's or BLU's half. It is created, moved and removed with its medal.
 *
 * Every entity is named "etf2l_branding_...", so the plugin also finds and
 * removes those an earlier load of it left behind.
 */

#if defined _etf2l_branding_entities_included
#endinput
#endif
#define _etf2l_branding_entities_included

#include <sdktools>
#include <etf2l-branding/catalog>
#include <etf2l-branding/medal>
#include <etf2l-branding/geometry>
#include <etf2l-branding/store>

#define ENTITY_NAME_PREFIX "etf2l_branding_"
#define MEDAL_CLASSNAME "prop_dynamic_override"
// The class name the game gives a prop_dynamic_override once it exists.
#define SPAWNED_MEDAL_CLASSNAME "prop_dynamic"
#define PAINT_CLASSNAME "tf_wearable"
#define ENTITY_NAME_LENGTH 48
// The collision property's surrounding bounds the game takes from
// m_vecSpecifiedSurroundingMins/Maxs (SurroundingBoundsType_t), and the
// entity flag that has it compute them again (shareddefs.h).
#define USE_SPECIFIED_BOUNDS 3
#define EFL_DIRTY_SURROUNDING_COLLISION_BOUNDS (1 << 14)
// The quality and level a paint can's wearable needs to count as an item.
#define PAINT_QUALITY_UNIQUE 6
#define PAINT_LEVEL 1

/** A medal's entities, as references. */
enum struct SpawnedMedal {
	int id;
	int prop;
	int wearable; /**< INVALID_ENT_REFERENCE when unpainted */
}

static ArrayList s_Spawned;

void Entities_Init() {
	s_Spawned = new ArrayList(sizeof(SpawnedMedal));
}

/**
 * Removes every medal entity and spawns the store's medals again.
 */
void Entities_SpawnAll() {
	Entities_RemoveAll();
	for (int index = 0; index < Store_Count(); index++) {
		Medal medal;
		Store_GetAt(index, medal);
		SpawnMedal(medal);
	}
}

/**
 * Removes every medal entity and paint wearable, also those of an earlier
 * load of the plugin.
 */
void Entities_RemoveAll() {
	for (int index = 0; index < s_Spawned.Length; index++) {
		SpawnedMedal spawned;
		s_Spawned.GetArray(index, spawned);
		RemoveSpawned(spawned);
	}
	s_Spawned.Clear();
	RemoveNamed(SPAWNED_MEDAL_CLASSNAME);
	RemoveNamed(PAINT_CLASSNAME);
}

static void RemoveNamed(const char[] classname) {
	int entity = -1;
	while ((entity = FindEntityByClassname(entity, classname)) != -1) {
		char name[ENTITY_NAME_LENGTH];
		GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
		if (StrContains(name, ENTITY_NAME_PREFIX) == 0) {
			RemoveEntity(entity);
		}
	}
}

/**
 * Respawns the medal as the store has it now, and its mirror with it; a
 * medal the store no longer has is removed.
 */
void Entities_RespawnWithMirror(int id) {
	Respawn(id);
	int mirrorId = Store_MirrorOf(id);
	if (mirrorId != NO_MEDAL) {
		Respawn(mirrorId);
	}
}

static void Respawn(int id) {
	Entities_Remove(id);
	Medal medal;
	if (Store_Find(id, medal)) {
		SpawnMedal(medal);
	}
}

/**
 * Removes a medal's entities.
 */
void Entities_Remove(int id) {
	int index = s_Spawned.FindValue(id, SpawnedMedal::id);
	if (index == -1) {
		return;
	}
	SpawnedMedal spawned;
	s_Spawned.GetArray(index, spawned);
	RemoveSpawned(spawned);
	s_Spawned.Erase(index);
}

static void RemoveSpawned(const SpawnedMedal spawned) {
	RemoveReference(spawned.prop);
	RemoveReference(spawned.wearable);
}

static void RemoveReference(int reference) {
	if (reference == INVALID_ENT_REFERENCE) {
		return;
	}
	int entity = EntRefToEntIndex(reference);
	if (entity != INVALID_ENT_REFERENCE) {
		RemoveEntity(entity);
	}
}

static void SpawnMedal(const Medal medal) {
	if (!medal.placed) {
		return;
	}
	Look look;
	Catalog_GetLook(medal.look, look);
	Style style;
	Catalog_GetStyle(medal.style, style);
	EntityPose pose;
	Geometry_EntityPose(medal, pose);

	if (!IsModelPrecached(look.model)) {
		PrecacheModel(look.model);
	}
	int prop = CreateEntityByName(MEDAL_CLASSNAME);
	if (prop == -1) {
		ETF2L_LogError("Cannot create the entity of medal %d (%s)", medal.id, look.key);
		return;
	}
	char name[ENTITY_NAME_LENGTH];
	FormatEx(name, sizeof(name), ENTITY_NAME_PREFIX ... "medal_%d", medal.id);
	DispatchKeyValue(prop, "targetname", name);
	DispatchKeyValue(prop, "model", look.model);
	DispatchKeyValue(prop, "solid", "0");
	DispatchKeyValue(prop, "disableshadows", "1");
	DispatchKeyValueFloat(prop, "modelscale", pose.modelScale);
	DispatchSpawn(prop);
	SetEntProp(prop, Prop_Send, "m_nSkin", style.skin);
	SetEntPropFloat(prop, Prop_Send, "m_flModelScale", pose.modelScale);
	SetSurroundingBounds(prop, pose);
	Visibility_Hook(prop);
	TeleportEntity(prop, pose.origin, pose.angles, NULL_VECTOR);

	SpawnedMedal spawned;
	spawned.id = medal.id;
	spawned.prop = EntIndexToEntRef(prop);
	spawned.wearable = INVALID_ENT_REFERENCE;
	if (medal.paint != NO_PAINT) {
		spawned.wearable = SpawnPaint(medal, style.team, prop);
	}
	s_Spawned.PushArray(spawned);
}

// Gives the prop surrounding bounds that cover the drawn medal, so that the
// game sends it to every player who may see a part of it. The prescaled
// bounds are kept too, as the game scales them again when the model scale
// changes (CCollisionProperty::RefreshScaledCollisionBounds); the flag has
// it compute the bounds from them, the teleport after it the PVS.
static void SetSurroundingBounds(int prop, const EntityPose pose) {
	float minsPreScaled[3];
	minsPreScaled = pose.boundsMins;
	ScaleVector(minsPreScaled, 1.0 / pose.modelScale);
	float maxsPreScaled[3];
	maxsPreScaled = pose.boundsMaxs;
	ScaleVector(maxsPreScaled, 1.0 / pose.modelScale);
	SetEntProp(prop, Prop_Send, "m_nSurroundType", USE_SPECIFIED_BOUNDS);
	SetEntPropVector(prop, Prop_Send, "m_vecSpecifiedSurroundingMinsPreScaled", minsPreScaled);
	SetEntPropVector(prop, Prop_Send, "m_vecSpecifiedSurroundingMaxsPreScaled", maxsPreScaled);
	SetEntPropVector(prop, Prop_Send, "m_vecSpecifiedSurroundingMins", pose.boundsMins);
	SetEntPropVector(prop, Prop_Send, "m_vecSpecifiedSurroundingMaxs", pose.boundsMaxs);
	int flags = GetEntProp(prop, Prop_Data, "m_iEFlags");
	SetEntProp(prop, Prop_Data, "m_iEFlags", flags | EFL_DIRTY_SURROUNDING_COLLISION_BOUNDS);
}

// The paint can's wearable as the prop's owner, at the medal's visual
// centre, where it is seen, so that it is sent wherever the medal is: the
// prop's origin may lie far from it. Its reference, INVALID_ENT_REFERENCE
// when the game cannot create one.
static int SpawnPaint(const Medal medal, int team, int prop) {
	int wearable = CreateEntityByName(PAINT_CLASSNAME);
	if (wearable == -1) {
		ETF2L_LogError("Cannot create the paint of medal %d", medal.id);
		return INVALID_ENT_REFERENCE;
	}
	char name[ENTITY_NAME_LENGTH];
	FormatEx(name, sizeof(name), ENTITY_NAME_PREFIX ... "paint_%d", medal.id);
	DispatchKeyValue(wearable, "targetname", name);
	SetEntProp(wearable, Prop_Send, "m_iItemDefinitionIndex", medal.paint);
	SetEntProp(wearable, Prop_Send, "m_bInitialized", 1);
	SetEntProp(wearable, Prop_Send, "m_iEntityQuality", PAINT_QUALITY_UNIQUE);
	SetEntProp(wearable, Prop_Send, "m_iEntityLevel", PAINT_LEVEL);
	DispatchSpawn(wearable);
	SetEntProp(wearable, Prop_Send, "m_iTeamNum", team);
	TeleportEntity(wearable, medal.origin, NULL_VECTOR, NULL_VECTOR);
	SetEntPropEnt(prop, Prop_Send, "m_hOwnerEntity", wearable);
	Visibility_Hook(wearable);
	return EntIndexToEntRef(wearable);
}
