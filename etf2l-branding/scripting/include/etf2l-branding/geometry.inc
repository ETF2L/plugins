/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Geometry: where a player aims, where a medal goes there, the entity pose
 * a placed medal is spawned with, and the view-relative directions of the
 * move menu.
 *
 * A placed medal is described upright: its origin is its visual centre and
 * its angles turn a medal that faces +x with its top up. The look's
 * correction from the medal table turns the model into that pose (its
 * rotation, applied first in the entity's frame) and moves the entity so
 * that its visual centre lands on the origin. The client draws a model with
 * a single bone at the square of its model scale (c_baseanimating.cpp:1657
 * and :3486 of the 2020 engine sources), so such a model gets the square
 * root of the size wanted. The pose also has the box around the drawn
 * medal the game puts players' PVS checks on.
 */

#if defined _etf2l_branding_geometry_included
#endinput
#endif
#define _etf2l_branding_geometry_included

#include <sdktools>
#include <etf2l-branding/catalog>
#include <etf2l-branding/medal>

// Below this the aimed surface counts as a wall, above as floor or ceiling.
#define WALL_NORMAL_Z 0.7
// Keeps a medal off the surface it is placed on.
#define SURFACE_GAP 1.0
// The widest angle between the crosshair and a medal's centre that selects it.
#define SELECT_MAX_DEGREES 15.0
// How far from the world's centre an entity origin may lie: the engine's
// coordinate range, 16384, less a margin.
#define ENTITY_ORIGIN_LIMIT 16000.0
// Half the side of the cube around a medal's visual centre that its
// surrounding bounds cover, as a share of its height: the table has no
// width, so the cube takes medals up to 1.2 times as wide or thick as tall.
#define BOUNDS_HALF_SHARE 0.6

enum MoveDirection {
	Move_Forward = 0,
	Move_Back,
	Move_Left,
	Move_Right,
	Move_Up,
	Move_Down
}

/** How a placed medal is spawned. */
enum struct EntityPose {
	float origin[3];
	float angles[3];
	float modelScale;
	// The box around the drawn medal, along the world's axes, from the
	// entity origin: what the game puts players' PVS checks on.
	float boundsMins[3];
	float boundsMaxs[3];
}

// ------------------------------------------------------------------- aim

/**
 * The point and surface normal the client's crosshair hits, ignoring
 * players.
 */
bool Geometry_TraceAim(int client, float point[3], float normal[3]) {
	float eye[3];
	GetClientEyePosition(client, eye);
	float angles[3];
	GetClientEyeAngles(client, angles);

	TR_TraceRayFilter(eye, angles, MASK_SOLID, RayType_Infinite, Filter_IgnorePlayers);
	if (!TR_DidHit()) {
		return false;
	}
	TR_GetEndPosition(point);
	TR_GetPlaneNormal(INVALID_HANDLE, normal);
	return true;
}

static bool Filter_IgnorePlayers(int entity, int contentsMask) {
	return entity > MaxClients;
}

/**
 * Where an upright medal of a look and height goes on the aimed surface,
 * facing the client: on a wall flat against it, facing out of it; on a
 * floor standing on it and on a ceiling hanging from it, both turned
 * towards the client.
 *
 * @return           False when the client aims at nothing.
 */
bool Geometry_PlaceAtAim(int client, int lookIndex, float height, float origin[3], float angles[3]) {
	float point[3], normal[3];
	if (!Geometry_TraceAim(client, point, normal)) {
		return false;
	}
	Look look;
	Catalog_GetLook(lookIndex, look);
	angles = NULL_VECTOR;
	origin = point;
	if (FloatAbs(normal[2]) < WALL_NORMAL_Z) {
		angles[1] = Geometry_WrapDegrees(RadToDeg(ArcTangent2(normal[1], normal[0])));
		float gap[3];
		gap = normal;
		ScaleVector(gap, look.depth * height / look.height + SURFACE_GAP);
		AddVectors(origin, gap, origin);
		return true;
	}

	float eye[3];
	GetClientEyePosition(client, eye);
	angles[1] = Geometry_WrapDegrees(RadToDeg(ArcTangent2(eye[1] - point[1], eye[0] - point[0])));
	float side = normal[2] > 0.0 ? 1.0 : -1.0;
	origin[2] += side * (height / 2.0 + SURFACE_GAP);
	return true;
}

// -------------------------------------------------------------- the pose

/**
 * The entity pose of a placed medal: its look's rotation composed with the
 * medal's angles, the entity origin that puts the visual centre on the
 * medal's origin, and the model scale.
 */
void Geometry_EntityPose(const Medal medal, EntityPose pose) {
	Look look;
	Catalog_GetLook(medal.look, look);
	float visible = medal.height / look.height;
	pose.modelScale = look.bones == 1 ? SquareRoot(visible) : visible;

	float offset[3];
	for (int axis = 0; axis < 3; axis++) {
		offset[axis] = look.center[axis] * visible + look.boneOffset[axis] * pose.modelScale;
	}
	float worldOffset[3];
	Geometry_RotateVector(medal.angles, offset, worldOffset);
	SubtractVectors(medal.origin, worldOffset, pose.origin);
	Geometry_ComposeAngles(medal.angles, look.rotation, pose.angles);
	SurroundingBounds(medal, worldOffset, pose.boundsMins, pose.boundsMaxs);
}

// The box along the world's axes around the cube of BOUNDS_HALF_SHARE of
// the medal's height that is centred on its visual centre and turned with
// it, from the entity origin. The model's own hull would not do: a
// one-bone model is drawn at the square of the scale its hull is scaled
// with, and the hull of another may lie far from where it is drawn.
static void SurroundingBounds(const Medal medal, const float centre[3], float mins[3], float maxs[3]) {
	float front[3], right[3], up[3];
	GetAngleVectors(medal.angles, front, right, up);
	float half = medal.height * BOUNDS_HALF_SHARE;
	for (int axis = 0; axis < 3; axis++) {
		float extent = half * (FloatAbs(front[axis]) + FloatAbs(right[axis]) + FloatAbs(up[axis]));
		mins[axis] = centre[axis] - extent;
		maxs[axis] = centre[axis] + extent;
	}
}

/**
 * Checks that the medal's entity origin, which its look's correction may
 * put far from where the medal shows, lies inside the map's coordinate
 * range with a margin; the engine would clamp it otherwise.
 */
bool Geometry_CheckEntityOrigin(const Medal medal, char[] error, int errorLength) {
	EntityPose pose;
	Geometry_EntityPose(medal, pose);
	for (int axis = 0; axis < 3; axis++) {
		if (FloatAbs(pose.origin[axis]) > ENTITY_ORIGIN_LIMIT) {
			FormatEx(error, errorLength,
			         "at this height and place its model's origin would lie at %.0f %.0f %.0f, outside the map's "
			         ... "-%.0f to %.0f range",
			         pose.origin[0], pose.origin[1], pose.origin[2], ENTITY_ORIGIN_LIMIT, ENTITY_ORIGIN_LIMIT);
			return false;
		}
	}
	return true;
}

/**
 * A vector given in the frame of angles (x forward, y left, z up) in world
 * coordinates.
 */
void Geometry_RotateVector(const float angles[3], const float vector[3], float result[3]) {
	float front[3], right[3], up[3];
	GetAngleVectors(angles, front, right, up);
	for (int axis = 0; axis < 3; axis++) {
		result[axis] = front[axis] * vector[0] - right[axis] * vector[1] + up[axis] * vector[2];
	}
}

/**
 * The angles of inner applied first, in the frame that outer turns into
 * the world: an entity at outer whose model is turned by inner.
 */
void Geometry_ComposeAngles(const float outer[3], const float inner[3], float result[3]) {
	float front[3], right[3], up[3];
	GetAngleVectors(inner, front, right, up);
	float left[3];
	left = right;
	NegateVector(left);
	float worldFront[3];
	Geometry_RotateVector(outer, front, worldFront);
	float worldLeft[3];
	Geometry_RotateVector(outer, left, worldLeft);
	float worldUp[3];
	Geometry_RotateVector(outer, up, worldUp);
	Geometry_BasisToAngles(worldFront, worldLeft, worldUp, result);
}

/**
 * Pitch, yaw and roll of an orthonormal basis, as the SDK's MatrixAngles,
 * each from -180 to 180 without -180.
 */
void Geometry_BasisToAngles(const float front[3], const float left[3], const float up[3], float angles[3]) {
	float horizontal = SquareRoot(front[0] * front[0] + front[1] * front[1]);
	angles[0] = RadToDeg(ArcTangent2(-front[2], horizontal));
	if (horizontal > 0.001) {
		angles[1] = RadToDeg(ArcTangent2(front[1], front[0]));
		angles[2] = RadToDeg(ArcTangent2(left[2], up[2]));
	} else {
		angles[1] = RadToDeg(ArcTangent2(-left[0], left[1]));
		angles[2] = 0.0;
	}
	for (int axis = 0; axis < 3; axis++) {
		angles[axis] = Geometry_WrapDegrees(angles[axis]);
	}
}

// ----------------------------------------------------------------- moves

/**
 * A unit vector for direction, taken from the client's view yaw snapped to
 * the nearest map axis, so "left" is always left on the client's screen.
 */
void Geometry_MoveVector(int client, MoveDirection direction, float vector[3]) {
	float angles[3];
	GetClientEyeAngles(client, angles);
	// The quarter turn of the view: 0 along +x, 1 along +y, 2 along -x, 3
	// along -y; exact axes, so that steps add up to whole units.
	int quarter = ((RoundToFloor(angles[1] / 90.0 + 0.5) % 4) + 4) % 4;
	static const float AXES[4][2] = {{1.0, 0.0}, {0.0, 1.0}, {-1.0, 0.0}, {0.0, -1.0}};
	float ahead[3];
	ahead[0] = AXES[quarter][0];
	ahead[1] = AXES[quarter][1];
	float right[3];
	right[0] = ahead[1];
	right[1] = -ahead[0];

	vector = NULL_VECTOR;
	switch (direction) {
		case Move_Forward: {
			vector = ahead;
		}
		case Move_Back: {
			vector = ahead;
			NegateVector(vector);
		}
		case Move_Right: {
			vector = right;
		}
		case Move_Left: {
			vector = right;
			NegateVector(vector);
		}
		case Move_Up: {
			vector[2] = 1.0;
		}
		case Move_Down: {
			vector[2] = -1.0;
		}
	}
}

/**
 * The degrees between the client's crosshair and the point.
 */
float Geometry_DegreesOffAim(int client, const float point[3]) {
	float eye[3];
	GetClientEyePosition(client, eye);
	float angles[3];
	GetClientEyeAngles(client, angles);
	float aim[3];
	GetAngleVectors(angles, aim, NULL_VECTOR, NULL_VECTOR);
	float towardsPoint[3];
	SubtractVectors(point, eye, towardsPoint);
	NormalizeVector(towardsPoint, towardsPoint);
	float cosine = GetVectorDotProduct(aim, towardsPoint);
	if (cosine > 1.0) {
		cosine = 1.0;
	}
	return RadToDeg(ArcCosine(cosine));
}

float Geometry_Distance(int client, const float point[3]) {
	float eye[3];
	GetClientEyePosition(client, eye);
	return GetVectorDistance(eye, point);
}

/**
 * An angle wrapped into -180 to 180 degrees, without -180; 0 for an angle
 * that is not finite.
 */
float Geometry_WrapDegrees(float degrees) {
	if (!Numbers_IsFinite(degrees)) {
		return 0.0;
	}
	// FloatFraction is the part above the floor, from 0 to below 1.
	float wrapped = FloatFraction(degrees / 360.0) * 360.0;
	return wrapped > 180.0 ? wrapped - 360.0 : wrapped;
}
