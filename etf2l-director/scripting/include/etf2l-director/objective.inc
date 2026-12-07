/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Objective state for control point modes (5CP, KOTH), read from the objective
 * resource entity the game networks to clients. Point indices follow the map's
 * point_index keyvalue, which runs spatially from one team's last point to the
 * other's.
 *
 * Live reads describe the server's now. The director decides at the broadcast
 * tick, so the state is also sampled into the tf2director extension, which
 * looks it up there like player snapshots, and the map's control points are
 * given to it once the objective resource has them.
 */

#if defined _etf2l_director_objective_included
#endinput
#endif
#define _etf2l_director_objective_included

#include <sdktools>
#include <tf2director>
#include <etf2l-common/game>

enum struct ControlPointState {
	float position[3];
	int owner;       // team number, 0 for neutral
	int cappingTeam; // team currently capturing, 0 for none
	int teamInZone;  // team standing in the zone, 0 for none
	bool locked;
}

static int s_ObjectiveResource = INVALID_ENT_REFERENCE;

/**
 * On a new map the old objective resource is gone.
 */
void Objective_Forget() {
	s_ObjectiveResource = INVALID_ENT_REFERENCE;
}

/**
 * The live objective state for tick.
 */
void Objective_Read(int tick, ObjectiveSample sample) {
	sample.tick = tick;
	sample.contestedPoint = Objective_ContestedPoint();
	sample.frontlinePoint = Objective_FrontlinePoint();
	sample.roundActive = Objective_IsRoundActive();

	int count = Objective_PointCount();
	for (int index = 0; index < MAX_CONTROL_POINTS; index++) {
		ControlPointState point;
		bool exists = index < count && Objective_GetPoint(index, point);
		sample.owners[index] = exists ? point.owner : 0;
		sample.cappingTeams[index] = exists ? point.cappingTeam : 0;
	}
}

/**
 * Gives the director the map's control points when the objective resource
 * has another number of them than the director knows: it may set them up
 * only after the map's start.
 */
void Objective_SyncPoints() {
	int count = Objective_PointCount();
	if (count > MAX_CONTROL_POINTS) {
		count = MAX_CONTROL_POINTS;
	}
	if (count == TF2Director_ControlPointCount()) {
		return;
	}

	TF2Director_ClearControlPoints();
	for (int index = 0; index < count; index++) {
		ControlPointState point;
		Objective_GetPoint(index, point);
		TF2Director_AddControlPoint(point.position);
	}
	ETF2L_LogDebug("The objective resource has %d control points", count);
}

/**
 * Number of control points on the map, 0 when the map has none.
 */
int Objective_PointCount() {
	int resource = CachedObjectiveResource();
	if (resource == -1) {
		return 0;
	}

	return GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
}

/**
 * The state of the control point of the index; false for no such point or
 * without the objective resource.
 */
bool Objective_GetPoint(int index, ControlPointState point) {
	int resource = CachedObjectiveResource();
	if (resource == -1 || index < 0 || index >= GetEntProp(resource, Prop_Send, "m_iNumControlPoints")) {
		return false;
	}

	GetEntPropVector(resource, Prop_Send, "m_vCPPositions", point.position, index);
	point.owner = GetEntProp(resource, Prop_Send, "m_iOwner", _, index);
	point.cappingTeam = GetEntProp(resource, Prop_Send, "m_iCappingTeam", _, index);
	point.teamInZone = GetEntProp(resource, Prop_Send, "m_iTeamInZone", _, index);
	point.locked = GetEntProp(resource, Prop_Send, "m_bCPLocked", _, index) != 0;
	return true;
}

/**
 * The point spectators should care about right now: one being captured, else
 * one with a team standing in its zone, else the frontline. NO_POINT without points.
 */
int Objective_ContestedPoint() {
	int count = Objective_PointCount();
	int pointInZone = NO_POINT;

	for (int index = 0; index < count; index++) {
		ControlPointState point;
		Objective_GetPoint(index, point);

		if (point.cappingTeam != 0) {
			return index;
		}

		if (pointInZone == NO_POINT && point.teamInZone != 0 && point.teamInZone != point.owner) {
			pointInZone = index;
		}
	}

	if (pointInZone != NO_POINT) {
		return pointInZone;
	}

	return Objective_FrontlinePoint();
}

/**
 * The unlocked point at the boundary between the two owners, where the next
 * fight will be. On a single point map that is the point itself.
 */
int Objective_FrontlinePoint() {
	int count = Objective_PointCount();
	if (count == 0) {
		return NO_POINT;
	}

	ControlPointState first;
	Objective_GetPoint(0, first);

	for (int index = 1; index < count; index++) {
		ControlPointState point;
		Objective_GetPoint(index, point);

		if (point.owner == first.owner) {
			continue;
		}

		if (!point.locked) {
			return index;
		}

		return index - 1;
	}

	return count - 1;
}

/**
 * Whether a round is running.
 */
bool Objective_IsRoundActive() {
	return GameRules_GetRoundState() == RoundState_RoundRunning;
}

static int CachedObjectiveResource() {
	int resource = EntRefToEntIndex(s_ObjectiveResource);
	if (resource != INVALID_ENT_REFERENCE && IsValidEntity(resource)) {
		return resource;
	}

	resource = Game_FindObjectiveResource();
	if (resource == -1) {
		s_ObjectiveResource = INVALID_ENT_REFERENCE;
		return -1;
	}

	s_ObjectiveResource = EntIndexToEntRef(resource);
	return resource;
}
