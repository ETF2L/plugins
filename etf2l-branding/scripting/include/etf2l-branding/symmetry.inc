/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Symmetry: how one half of the map maps onto the other, around a center in
 * the horizontal plane. Heights are kept. A map is point symmetric (turned
 * by 180 degrees around the center, koth_bagel) or flipped across a plane
 * through the center that is square to the x or the y axis (koth_product).
 * Copied from tf2-worldtext's symmetry.inc and adapted.
 *
 * The symmetry is detected at every map start from the map's entities: RED's
 * spawn points must land on BLU's and BLU's on RED's, and where several
 * symmetries do, the neutral items (health, ammo, control points) must land
 * on each other. The center lies between the two teams' spawn centroids, and
 * once a symmetry is found, amid the entities it matches with each other. An
 * override from the map file can set the type, the center or both.
 */

#if defined _etf2l_branding_symmetry_included
#endinput
#endif
#define _etf2l_branding_symmetry_included

#include <sdktools>
#include <etf2l-branding/numbers>
#include <etf2l-branding/catalog>
#include <etf2l-branding/medal>

#define SYMMETRY_SECTION "symmetry"
// How near a transformed entity must come to its counterpart to match.
#define MATCH_DISTANCE 32.0
// The share of spawn points a symmetry must match to be a candidate.
#define SPAWN_SHARE_MIN 0.8
// Between several candidates: the share of neutral items the winner matches
// at least, and how far it must be ahead of the next.
#define NEUTRAL_SHARE_MIN 0.3
#define NEUTRAL_SHARE_LEAD 0.2
#define SYMMETRY_DESCRIPTION_LENGTH 128

enum SymmetryType {
	Symmetry_None = 0, // in an override: detected
	Symmetry_Point,
	Symmetry_FlipX,
	Symmetry_FlipY
}

#define SYMMETRY_TYPE_COUNT 4

// The map file spelling of the types; none is never written.
static const char SYMMETRY_TYPE_NAMES[SYMMETRY_TYPE_COUNT][] = {"none", "point", "flip_x", "flip_y"};

static const char NEUTRAL_CLASSNAMES[][] =
	{
		"item_healthkit_small", "item_healthkit_medium", "item_healthkit_full",
		"item_ammopack_small", "item_ammopack_medium", "item_ammopack_full",
		"team_control_point"
	};

enum DetectionOutcome {
	Detection_Found = 0,
	Detection_NoSpawns, // the map lacks RED or BLU spawn points
	Detection_NoMatch,  // no symmetry maps the spawn points onto each other
	Detection_Ambiguous // several do and the neutral items do not decide
}

// A symmetry that can place mirrors.
enum struct Symmetry {
	SymmetryType type; // never Symmetry_None
	float center[2];
}

// The map file's choice; Symmetry_None and no center mean "as detected".
enum struct SymmetryOverride {
	SymmetryType type;
	bool hasCenter;
	float center[2];
}

static DetectionOutcome s_Outcome = Detection_NoSpawns;
static SymmetryType s_DetectedType = Symmetry_None;
static bool s_HasSpawnCenter;
static float s_SpawnCenter[2];

// --------------------------------------------------------------- detection

/**
 * Detects the current map's symmetry. Its map entities must exist.
 */
void Symmetry_DetectMap() {
	ArrayList red = new ArrayList(3);
	ArrayList blu = new ArrayList(3);
	ArrayList neutral = new ArrayList(3);
	CollectSpawns(red, blu);
	for (int index = 0; index < sizeof(NEUTRAL_CLASSNAMES); index++) {
		CollectOrigins(NEUTRAL_CLASSNAMES[index], neutral);
	}

	s_HasSpawnCenter = red.Length > 0 && blu.Length > 0;
	s_DetectedType = Symmetry_None;
	s_Outcome = Detection_NoSpawns;
	if (s_HasSpawnCenter) {
		SpawnCenter(red, blu, s_SpawnCenter);
		s_Outcome = Detect(red, blu, neutral, s_DetectedType);
	}
	if (s_Outcome == Detection_Found) {
		RefineCenter(red, blu, neutral);
	}
	delete red;
	delete blu;
	delete neutral;

	char description[SYMMETRY_DESCRIPTION_LENGTH];
	Symmetry_DescribeDetection(LANG_SERVER, description, sizeof(description));
	ETF2L_LogInfo("Map symmetry: %s", description);
}

static void CollectSpawns(ArrayList red, ArrayList blu) {
	int entity = -1;
	while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1) {
		float origin[3];
		GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
		int team = GetEntProp(entity, Prop_Data, "m_iTeamNum");
		if (team == TEAM_RED) {
			red.PushArray(origin);
		} else if (team == TEAM_BLU) {
			blu.PushArray(origin);
		}
	}
}

static void CollectOrigins(const char[] classname, ArrayList origins) {
	int entity = -1;
	while ((entity = FindEntityByClassname(entity, classname)) != -1) {
		float origin[3];
		GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
		origins.PushArray(origin);
	}
}

// Halfway between the two teams' centroids.
static void SpawnCenter(ArrayList red, ArrayList blu, float center[2]) {
	float redCentroid[2];
	Centroid(red, redCentroid);
	float bluCentroid[2];
	Centroid(blu, bluCentroid);
	center[0] = (redCentroid[0] + bluCentroid[0]) / 2.0;
	center[1] = (redCentroid[1] + bluCentroid[1]) / 2.0;
}

static void Centroid(ArrayList origins, float centroid[2]) {
	centroid[0] = 0.0;
	centroid[1] = 0.0;
	for (int index = 0; index < origins.Length; index++) {
		centroid[0] += view_as<float>(origins.Get(index, 0));
		centroid[1] += view_as<float>(origins.Get(index, 1));
	}
	centroid[0] /= float(origins.Length);
	centroid[1] /= float(origins.Length);
}

// A team's spawn grid is often symmetric in itself, so several symmetries can
// match the spawns; then the neutral items decide.
static DetectionOutcome Detect(ArrayList red, ArrayList blu, ArrayList neutral, SymmetryType &found) {
	SymmetryType candidates[SYMMETRY_TYPE_COUNT];
	float neutralShares[SYMMETRY_TYPE_COUNT];
	int candidateCount = 0;
	for (SymmetryType type = Symmetry_Point; type <= Symmetry_FlipY; type++) {
		Symmetry symmetry;
		symmetry.type = type;
		symmetry.center = s_SpawnCenter;
		float spawnShare = float(MatchedCount(symmetry, red, blu) + MatchedCount(symmetry, blu, red))
			/ float(red.Length + blu.Length);
		if (spawnShare < SPAWN_SHARE_MIN) {
			continue;
		}
		candidates[candidateCount] = type;
		neutralShares[candidateCount] = NeutralShare(symmetry, neutral);
		candidateCount++;
	}

	if (candidateCount == 0) {
		return Detection_NoMatch;
	}
	int best = 0;
	for (int index = 1; index < candidateCount; index++) {
		if (neutralShares[index] > neutralShares[best]) {
			best = index;
		}
	}
	for (int index = 0; index < candidateCount; index++) {
		bool isClearlyBehind = neutralShares[best] - neutralShares[index] >= NEUTRAL_SHARE_LEAD;
		if (index != best && !isClearlyBehind) {
			return Detection_Ambiguous;
		}
	}
	if (candidateCount > 1 && neutralShares[best] < NEUTRAL_SHARE_MIN) {
		return Detection_Ambiguous;
	}
	found = candidates[best];
	return Detection_Found;
}

// The centroids are off when one team has more spawn points than the other,
// so the center becomes the median midpoint of the matched pairs instead: a
// point and its counterpart lie the same way around the center, and the
// median ignores the few pairs that are only roughly symmetric.
static void RefineCenter(ArrayList red, ArrayList blu, ArrayList neutral) {
	Symmetry symmetry;
	symmetry.type = s_DetectedType;
	symmetry.center = s_SpawnCenter;
	ArrayList xs = new ArrayList();
	ArrayList ys = new ArrayList();
	AddPairMidpoints(symmetry, red, blu, xs, ys);
	AddPairMidpoints(symmetry, neutral, neutral, xs, ys);
	if (xs.Length > 0) {
		s_SpawnCenter[0] = Median(xs);
		s_SpawnCenter[1] = Median(ys);
	}
	delete xs;
	delete ys;
}

// Adds the midpoint of each point in from and the point in to it lands
// nearest, when that is near enough.
static void AddPairMidpoints(const Symmetry symmetry, ArrayList from, ArrayList to, ArrayList xs, ArrayList ys) {
	for (int index = 0; index < from.Length; index++) {
		float origin[3];
		from.GetArray(index, origin);
		float transformed[3];
		Symmetry_TransformPoint(symmetry, origin, transformed);
		float counterpart[3];
		if (!NearestPoint(to, transformed, counterpart)) {
			continue;
		}
		xs.Push((origin[0] + counterpart[0]) / 2.0);
		ys.Push((origin[1] + counterpart[1]) / 2.0);
	}
}

static float Median(ArrayList values) {
	values.Sort(Sort_Ascending, Sort_Float);
	int middle = values.Length / 2;
	if (values.Length % 2 == 1) {
		return values.Get(middle);
	}
	return (view_as<float>(values.Get(middle - 1)) + view_as<float>(values.Get(middle))) / 2.0;
}

static bool NearestPoint(ArrayList points, const float target[3], float nearest[3]) {
	float nearestDistance = MATCH_DISTANCE;
	bool found = false;
	for (int index = 0; index < points.Length; index++) {
		float point[3];
		points.GetArray(index, point);
		float distance = GetVectorDistance(point, target);
		if (distance < nearestDistance) {
			nearestDistance = distance;
			nearest = point;
			found = true;
		}
	}
	return found;
}

static float NeutralShare(const Symmetry symmetry, ArrayList neutral) {
	if (neutral.Length == 0) {
		return 0.0;
	}
	return float(MatchedCount(symmetry, neutral, neutral)) / float(neutral.Length);
}

// How many of the points in from land near a point in to.
static int MatchedCount(const Symmetry symmetry, ArrayList from, ArrayList to) {
	int matched = 0;
	for (int index = 0; index < from.Length; index++) {
		float origin[3];
		from.GetArray(index, origin);
		float transformed[3];
		Symmetry_TransformPoint(symmetry, origin, transformed);
		float counterpart[3];
		if (NearestPoint(to, transformed, counterpart)) {
			matched++;
		}
	}
	return matched;
}

// ----------------------------------------------------------------- results

/**
 * The symmetry mirrors are placed with: the override's type and center
 * where it has them, the detected ones otherwise.
 *
 * @return           False when there is no type or no center.
 */
bool Symmetry_Resolve(const SymmetryOverride override, Symmetry symmetry) {
	symmetry.type = override.type != Symmetry_None ? override.type : s_DetectedType;
	if (override.hasCenter) {
		symmetry.center = override.center;
	} else {
		symmetry.center = s_SpawnCenter;
	}
	return symmetry.type != Symmetry_None && (override.hasCenter || s_HasSpawnCenter);
}

/**
 * What detection found, in a client's language (LANG_SERVER for the log).
 */
void Symmetry_DescribeDetection(int client, char[] buffer, int maxlength) {
	switch (s_Outcome) {
		case Detection_Found: {
			Symmetry symmetry;
			symmetry.type = s_DetectedType;
			symmetry.center = s_SpawnCenter;
			Symmetry_Describe(client, symmetry, buffer, maxlength);
		}
		case Detection_NoSpawns: {
			FormatEx(buffer, maxlength, "%T", "Symmetry no spawns", client);
		}
		case Detection_NoMatch: {
			FormatEx(buffer, maxlength, "%T", "Symmetry no match", client);
		}
		case Detection_Ambiguous: {
			FormatEx(buffer, maxlength, "%T", "Symmetry ambiguous", client);
		}
	}
}

/**
 * A symmetry in a client's language: "point around 0 0", "flip_y at y = 0".
 */
void Symmetry_Describe(int client, const Symmetry symmetry, char[] buffer, int maxlength) {
	char x[NUMBER_LENGTH];
	Numbers_Format(symmetry.center[0], x, sizeof(x));
	char y[NUMBER_LENGTH];
	Numbers_Format(symmetry.center[1], y, sizeof(y));
	switch (symmetry.type) {
		case Symmetry_Point: {
			FormatEx(buffer, maxlength, "%T", "Symmetry point", client, x, y);
		}
		case Symmetry_FlipX: {
			FormatEx(buffer, maxlength, "%T", "Symmetry flip x", client, x);
		}
		case Symmetry_FlipY: {
			FormatEx(buffer, maxlength, "%T", "Symmetry flip y", client, y);
		}
		default: {
			FormatEx(buffer, maxlength, "%T", "Symmetry none", client);
		}
	}
}

void Symmetry_TypeName(SymmetryType type, char[] buffer, int maxlength) {
	strcopy(buffer, maxlength, SYMMETRY_TYPE_NAMES[type]);
}

// ---------------------------------------------------------------- geometry

/**
 * Where the point lies on the other half of the map.
 */
void Symmetry_TransformPoint(const Symmetry symmetry, const float point[3], float result[3]) {
	float relative[3];
	relative[0] = point[0] - symmetry.center[0];
	relative[1] = point[1] - symmetry.center[1];
	relative[2] = point[2];
	Symmetry_TransformVector(symmetry, relative, result);
	result[0] += symmetry.center[0];
	result[1] += symmetry.center[1];
}

/**
 * Where the direction points on the other half of the map.
 */
void Symmetry_TransformVector(const Symmetry symmetry, const float vector[3], float result[3]) {
	result = vector;
	if (symmetry.type == Symmetry_Point || symmetry.type == Symmetry_FlipX) {
		result[0] = -vector[0];
	}
	if (symmetry.type == Symmetry_Point || symmetry.type == Symmetry_FlipY) {
		result[1] = -vector[1];
	}
}

// ---------------------------------------------------------------- map file

/**
 * Reads the map file's symmetry section, the current section of kv: an
 * optional "type" and an optional "center" "x y".
 */
bool Symmetry_OverrideFromConfig(KeyValues kv, SymmetryOverride override, char[] error, int errorLength) {
	override.type = Symmetry_None;
	override.hasCenter = false;
	if (!kv.GotoFirstSubKey(false)) {
		return true;
	}

	bool seenType = false;
	bool read = true;
	do {
		char key[32];
		kv.GetSectionName(key, sizeof(key));
		char value[MEDAL_VALUE_LENGTH];
		kv.GetString(NULL_STRING, value, sizeof(value));
		if (StrEqual(key, "type") && !seenType) {
			seenType = true;
			read = ParseType(value, override.type, error, errorLength);
		} else if (StrEqual(key, "center") && !override.hasCenter) {
			override.hasCenter = true;
			read = ParseCenter(value, override.center, error, errorLength);
		} else {
			FormatEx(error, errorLength, "%s: key \"%s\" is unknown or given twice, use type and center once each",
			         SYMMETRY_SECTION, key);
			read = false;
		}
	} while (read && kv.GotoNextKey(false));
	kv.GoBack();
	return read;
}

static bool ParseType(const char[] value, SymmetryType &type, char[] error, int errorLength) {
	for (SymmetryType candidate = Symmetry_Point; candidate <= Symmetry_FlipY; candidate++) {
		if (StrEqual(value, SYMMETRY_TYPE_NAMES[candidate])) {
			type = candidate;
			return true;
		}
	}
	FormatEx(error, errorLength, "%s: type \"%s\" is not point, flip_x or flip_y", SYMMETRY_SECTION, value);
	return false;
}

static bool ParseCenter(const char[] value, float center[2], char[] error, int errorLength) {
	float numbers[2];
	bool isCenter = Numbers_Parse(value, numbers, sizeof(numbers)) == 2
		&& FloatAbs(numbers[0]) <= COORD_LIMIT && FloatAbs(numbers[1]) <= COORD_LIMIT;
	if (!isCenter) {
		FormatEx(error, errorLength, "%s: center \"%s\" is not two numbers from -%.0f to %.0f", SYMMETRY_SECTION, value,
		         COORD_LIMIT, COORD_LIMIT);
		return false;
	}
	center[0] = numbers[0];
	center[1] = numbers[1];
	return true;
}

/**
 * Writes the override as kv's symmetry section; an empty override is not
 * written at all.
 */
void Symmetry_OverrideToConfig(KeyValues kv, const SymmetryOverride override) {
	if (override.type == Symmetry_None && !override.hasCenter) {
		return;
	}
	kv.JumpToKey(SYMMETRY_SECTION, true);
	if (override.type != Symmetry_None) {
		kv.SetString("type", SYMMETRY_TYPE_NAMES[override.type]);
	}
	if (override.hasCenter) {
		char x[NUMBER_LENGTH];
		Numbers_Format(override.center[0], x, sizeof(x));
		char y[NUMBER_LENGTH];
		Numbers_Format(override.center[1], y, sizeof(y));
		char value[NUMBER_LENGTH * 2 + 1];
		FormatEx(value, sizeof(value), "%s %s", x, y);
		kv.SetString("center", value);
	}
	kv.GoBack();
}
