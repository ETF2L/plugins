/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Map cameras: the info_observer_point entities mappers place around control
 * points, read once per map with the control point each one belongs to and
 * given to the tf2director extension, which chooses between them.
 */

#if defined _etf2l_director_cameras_included
#endinput
#endif
#define _etf2l_director_cameras_included

#include <sdktools>
#include <tf2director>

/**
 * Reads every enabled observer point on the current map into the director,
 * which gives a field of view of 0 or less the default. Returns the count.
 */
int Cameras_Load() {
	int count = 0;
	int entity = -1;
	while ((entity = FindEntityByClassname(entity, "info_observer_point")) != -1) {
		if (GetEntProp(entity, Prop_Data, "m_bDisabled") != 0) {
			continue;
		}

		MapCamera camera;
		ReadCamera(entity, camera);
		TF2Director_AddCamera(camera);
		count++;
	}

	return count;
}

static void ReadCamera(int entity, MapCamera camera) {
	camera.entity = entity;
	GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", camera.origin);
	GetEntPropVector(entity, Prop_Data, "m_angAbsRotation", camera.angles);
	camera.fov = GetEntPropFloat(entity, Prop_Data, "m_flFOV");
	camera.welcome = GetEntProp(entity, Prop_Data, "m_bDefaultWelcome") != 0;

	char associatedName[64];
	GetEntPropString(entity, Prop_Data, "m_iszAssociateTeamEntityName", associatedName, sizeof(associatedName));
	camera.point = FindControlPointByName(associatedName);
}

// Resolves a team_control_point targetname to its point index, NO_POINT if unknown.
static int FindControlPointByName(const char[] targetName) {
	if (targetName[0] == '\0') {
		return NO_POINT;
	}

	int entity = -1;
	while ((entity = FindEntityByClassname(entity, "team_control_point")) != -1) {
		char name[64];
		GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));

		if (StrEqual(name, targetName)) {
			return GetEntProp(entity, Prop_Data, "m_iPointIndex");
		}
	}

	return NO_POINT;
}
