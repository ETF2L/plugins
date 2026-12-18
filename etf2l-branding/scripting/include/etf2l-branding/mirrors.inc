/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Mirrors: a mirror is a medal derived from its original through the map's
 * symmetry, on the other half of the map. Copied from tf2-worldtext's
 * mirrors.inc and adapted to medals.
 *
 * A mirror has its original's look, height and paint, and the other team's
 * style where its original has a RED or BLU style whose group has the
 * other; class styles stay. A model cannot be drawn mirrored, so a mirror
 * across a plane is not flipped: it faces where its original's mirror image
 * faces, upright as the original is.
 */

#if defined _etf2l_branding_mirrors_included
#endinput
#endif
#define _etf2l_branding_mirrors_included

#include <etf2l-branding/catalog>
#include <etf2l-branding/medal>
#include <etf2l-branding/symmetry>
#include <etf2l-branding/geometry>

// A mirror this near its original would cover it, as would a medal of the
// same look this near the mirror's place.
#define MIRROR_OVERLAP_DISTANCE 16.0

/**
 * Fills in everything but the mirror's number and original from the
 * original.
 */
void Mirrors_Place(const Medal original, const Symmetry symmetry, Medal mirror) {
	int id = mirror.id;
	mirror = original;
	mirror.id = id;
	mirror.mirrorOf = original.id;
	mirror.placed = true;
	mirror.style = Catalog_CounterpartStyle(original.style);
	Symmetry_TransformPoint(symmetry, original.origin, mirror.origin);

	float front[3], right[3], up[3];
	GetAngleVectors(original.angles, front, right, up);
	float mirroredFront[3];
	Symmetry_TransformVector(symmetry, front, mirroredFront);
	float mirroredUp[3];
	Symmetry_TransformVector(symmetry, up, mirroredUp);
	float left[3];
	GetVectorCrossProduct(mirroredUp, mirroredFront, left);
	Geometry_BasisToAngles(mirroredFront, left, mirroredUp, mirror.angles);
}

/**
 * A medal on the center line, whose mirror would cover it.
 */
bool Mirrors_OverlapsOriginal(const Medal original, const Medal mirror) {
	return GetVectorDistance(original.origin, mirror.origin) < MIRROR_OVERLAP_DISTANCE;
}

/**
 * Another placed medal of the same look where the mirror would go.
 */
bool Mirrors_IsLike(const Medal mirror, const Medal other) {
	return other.placed && other.id != mirror.mirrorOf && other.look == mirror.look
		&& GetVectorDistance(other.origin, mirror.origin) < MIRROR_OVERLAP_DISTANCE;
}
