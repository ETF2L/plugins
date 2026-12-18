/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * A placed medal: its look and style from the catalog, where its visual
 * centre is, which way the upright medal faces, its height in game units
 * and its paint; and its section in the map file, where it names its look
 * and style by their keys:
 *
 *     "1"
 *     {
 *         "look"      "etf2l_2014_6v6_1st_place"
 *         "style"     "blu"
 *         "origin"    "120 -340 260"
 *         "angles"    "0 90 0"
 *         "height"    "50"
 *         "paint"     "0"
 *     }
 *
 * Only look and origin are required. A mirror's section holds nothing but
 * "mirror_of", its original's number.
 *
 * A medal of "medal show" is shown but not saved: it never reaches the file
 * and is gone at the map's end. Its number lies above MEDAL_ID_MAX and is
 * written "s1", "s2", ...; a mirror of a shown medal is shown too. Everything read from a file or typed
 * passes through the parsers here before it reaches the store, so a Medal
 * always names a look and style of the catalog and a paint the look takes.
 */

#if defined _etf2l_branding_medal_included
#endinput
#endif
#define _etf2l_branding_medal_included

#include <etf2l-branding/numbers>
#include <etf2l-branding/catalog>

// The number no medal has: nothing selected, or a medal that mirrors none.
#define NO_MEDAL 0
#define MEDAL_ID_MAX 1000000
// Numbers above this are shown medals': s1 is MEDAL_ID_MAX + 1.
#define SHOWN_ID_BASE MEDAL_ID_MAX
#define MEDAL_NUMBER_LENGTH 16
// Angles in a file or a command are within this many degrees either way.
#define MEDAL_ANGLE_LIMIT 360.0
#define MEDAL_HEIGHT_MIN 1.0
#define MEDAL_HEIGHT_MAX 1000.0
#define MEDAL_DEFAULT_HEIGHT 50.0
#define NO_PAINT 0
#define MIRROR_KEY "mirror_of"
// Room for a value read from a file before it is checked.
#define MEDAL_VALUE_LENGTH 256
// Room for what a medal is called in menus and lists.
#define MEDAL_LABEL_LENGTH (ENTRY_LENGTH + STYLE_LABEL_LENGTH + 4)

static const char MEDAL_KEYS[][] = {"look", "style", "origin", "angles", "height", "paint"};

enum struct Medal {
	int id;
	int look;  /**< the catalog's index */
	int style; /**< the catalog's index, a style of the look */
	float origin[3];
	float angles[3];
	float height;
	int paint; /**< a paint can's item number, NO_PAINT for none */
	// A mirror's original; everything above is derived from it. NO_MEDAL for
	// an original.
	int mirrorOf;
	// False for a mirror while the map has no symmetry to place it with.
	bool placed;
	// Shown with medal show, not saved to the file.
	bool shown;
}

/**
 * A new medal of a look in its first style, 50 units tall, unpainted, at
 * the world's origin.
 */
void Medal_Init(Medal medal, int id, int lookIndex) {
	medal.id = id;
	medal.look = lookIndex;
	medal.style = Catalog_FirstStyle(lookIndex);
	medal.origin = NULL_VECTOR;
	medal.angles = NULL_VECTOR;
	medal.height = MEDAL_DEFAULT_HEIGHT;
	medal.paint = NO_PAINT;
	medal.mirrorOf = NO_MEDAL;
	medal.placed = true;
	medal.shown = Medal_IsShownId(id);
}

/**
 * A mirror of the original, placed once the store resolves it.
 */
void Medal_InitMirror(Medal mirror, int id, int originalId) {
	mirror.id = id;
	mirror.look = -1;
	mirror.style = -1;
	mirror.origin = NULL_VECTOR;
	mirror.angles = NULL_VECTOR;
	mirror.height = MEDAL_DEFAULT_HEIGHT;
	mirror.paint = NO_PAINT;
	mirror.mirrorOf = originalId;
	mirror.placed = false;
	mirror.shown = Medal_IsShownId(id);
}

/**
 * Whether a medal number is a shown medal's.
 */
bool Medal_IsShownId(int id) {
	return id > SHOWN_ID_BASE;
}

/**
 * A medal's number as players read and type it: "3", or "s2" for a shown
 * medal.
 */
void Medal_FormatNumber(int id, char[] buffer, int maxlength) {
	if (Medal_IsShownId(id)) {
		FormatEx(buffer, maxlength, "s%d", id - SHOWN_ID_BASE);
		return;
	}
	IntToString(id, buffer, maxlength);
}

/**
 * Reads a medal's number as Medal_FormatNumber writes it.
 *
 * @return           False when the text is no medal number.
 */
bool Medal_ParseNumber(const char[] text, int &id) {
	bool isShown = text[0] == 's';
	int digits = isShown ? strlen(text) - 1 : strlen(text);
	int number;
	if (digits < 1 || StringToIntEx(text[isShown ? 1 : 0], number) != digits || number < 1
	    || number > MEDAL_ID_MAX) {
		return false;
	}
	id = isShown ? SHOWN_ID_BASE + number : number;
	return true;
}

/**
 * Rounds the medal's numbers to the two decimals of the map file.
 */
void Medal_Round(Medal medal) {
	for (int axis = 0; axis < 3; axis++) {
		medal.origin[axis] = Numbers_Round(medal.origin[axis]);
		medal.angles[axis] = Numbers_Round(medal.angles[axis]);
	}
	medal.height = Numbers_Round(medal.height);
}

bool Medal_IsMirror(const Medal medal) {
	return medal.mirrorOf != NO_MEDAL;
}

/**
 * What a medal is called: its picker entry, with the style's label when
 * the entry has more than one style: "1st place (2014 design), BLU".
 */
void Medal_Label(const Medal medal, char[] label, int maxlength) {
	if (!medal.placed) {
		label[0] = '\0';
		return;
	}
	Style style;
	Catalog_GetStyle(medal.style, style);
	ArrayList entryStyles = Catalog_ListEntryStyles(medal.style);
	bool hasChoice = entryStyles.Length > 1;
	delete entryStyles;
	if (hasChoice) {
		FormatEx(label, maxlength, "%s, %s", style.entry, style.label);
	} else {
		strcopy(label, maxlength, style.entry);
	}
}

// ----------------------------------------------------------------- values

/**
 * Parses a look key into the catalog's index.
 */
bool Medal_ParseLook(const char[] key, int &lookIndex, char[] error, int errorLength) {
	lookIndex = Catalog_FindLook(key);
	if (lookIndex == -1) {
		FormatEx(error, errorLength, "look \"%s\" is no medal of the table or the item list", key);
		return false;
	}
	return true;
}

/**
 * Parses a style key of a look into the catalog's index; an empty key is
 * the look's first style.
 */
bool Medal_ParseStyle(int lookIndex, const char[] key, int &styleIndex, char[] error, int errorLength) {
	styleIndex = key[0] == '\0' ? Catalog_FirstStyle(lookIndex) : Catalog_FindStyle(lookIndex, key);
	if (styleIndex != -1) {
		return true;
	}
	Look look;
	Catalog_GetLook(lookIndex, look);
	char styles[256];
	JoinStyleKeys(lookIndex, styles, sizeof(styles));
	FormatEx(error, errorLength, "look \"%s\" has no style \"%s\", it has %s", look.key, key, styles);
	return false;
}

static void JoinStyleKeys(int lookIndex, char[] keys, int maxlength) {
	keys[0] = '\0';
	ArrayList styles = Catalog_ListLookStyles(lookIndex);
	for (int index = 0; index < styles.Length; index++) {
		Style style;
		Catalog_GetStyle(styles.Get(index), style);
		Format(keys, maxlength, "%s%s%s", keys, index == 0 ? "" : ", ", style.key);
	}
	delete styles;
}

/**
 * Checks a paint can's item number for a look: NO_PAINT, or a paint can
 * of the item list on a look that takes paint.
 */
bool Medal_CheckPaint(int lookIndex, int paint, char[] error, int errorLength) {
	if (paint == NO_PAINT) {
		return true;
	}
	Look look;
	Catalog_GetLook(lookIndex, look);
	if (!look.paintable) {
		FormatEx(error, errorLength, "look \"%s\" takes no paint", look.key);
		return false;
	}
	if (Catalog_FindPaint(paint) == -1) {
		FormatEx(error, errorLength, "paint %d is no paint can of the item list", paint);
		return false;
	}
	return true;
}

/**
 * Checks a height in game units.
 */
bool Medal_CheckHeight(float height, char[] error, int errorLength) {
	if (height >= MEDAL_HEIGHT_MIN && height <= MEDAL_HEIGHT_MAX) {
		return true;
	}
	FormatEx(error, errorLength, "height %.2f is not from %.0f to %.0f", height, MEDAL_HEIGHT_MIN, MEDAL_HEIGHT_MAX);
	return false;
}

/**
 * Checks angles: from -360 to 360 degrees each.
 */
bool Medal_CheckAngles(const float angles[3], char[] error, int errorLength) {
	for (int axis = 0; axis < 3; axis++) {
		if (!Numbers_IsFinite(angles[axis]) || FloatAbs(angles[axis]) > MEDAL_ANGLE_LIMIT) {
			FormatEx(error, errorLength, "angles %.0f %.0f %.0f are not from -%.0f to %.0f degrees each",
			         angles[0], angles[1], angles[2], MEDAL_ANGLE_LIMIT, MEDAL_ANGLE_LIMIT);
			return false;
		}
	}
	return true;
}

/**
 * Checks an origin: inside the map's coordinate range.
 */
bool Medal_CheckOrigin(const float origin[3], char[] error, int errorLength) {
	if (Numbers_IsInsideWorld(origin)) {
		return true;
	}
	FormatEx(error, errorLength, "origin %.0f %.0f %.0f is outside the map's -%.0f to %.0f range", origin[0],
	         origin[1], origin[2], COORD_LIMIT, COORD_LIMIT);
	return false;
}

// ------------------------------------------------------------- map file

/**
 * Reads the medal in the current section of kv, named by its number.
 * Unknown, repeated and invalid keys fail with the reason.
 */
bool Medal_FromConfig(KeyValues kv, Medal medal, char[] error, int errorLength) {
	char section[32];
	kv.GetSectionName(section, sizeof(section));
	int id;
	if (StringToIntEx(section, id) != strlen(section) || id <= 0 || id > MEDAL_ID_MAX) {
		FormatEx(error, errorLength, "section \"%s\": the name must be a number from 1 to %d", section, MEDAL_ID_MAX);
		return false;
	}

	char reason[192];
	bool read = HasKey(kv, MIRROR_KEY) ? ReadMirrorKey(kv, id, medal, reason, sizeof(reason))
		: ReadKeys(kv, id, medal, reason, sizeof(reason));
	if (!read) {
		FormatEx(error, errorLength, "medal %d: %s", id, reason);
		return false;
	}
	return true;
}

static bool HasKey(KeyValues kv, const char[] key) {
	if (!kv.JumpToKey(key)) {
		return false;
	}
	kv.GoBack();
	return true;
}

// A mirror's section holds its original's number and nothing else.
static bool ReadMirrorKey(KeyValues kv, int id, Medal medal, char[] error, int errorLength) {
	char value[32];
	kv.GetString(MIRROR_KEY, value, sizeof(value));
	int originalId;
	if (StringToIntEx(value, originalId) != strlen(value) || originalId <= 0 || originalId > MEDAL_ID_MAX) {
		FormatEx(error, errorLength, "%s \"%s\" is not a medal number from 1 to %d", MIRROR_KEY, value, MEDAL_ID_MAX);
		return false;
	}
	if (originalId == id) {
		FormatEx(error, errorLength, "%s names the medal itself", MIRROR_KEY);
		return false;
	}
	if (CountKeys(kv) != 1) {
		FormatEx(error, errorLength, "a mirror has no keys besides \"%s\"", MIRROR_KEY);
		return false;
	}
	Medal_InitMirror(medal, id, originalId);
	return true;
}

static int CountKeys(KeyValues kv) {
	if (!kv.GotoFirstSubKey(false)) {
		return 0;
	}
	int count = 0;
	do {
		count++;
	} while (kv.GotoNextKey(false));
	kv.GoBack();
	return count;
}

static bool ReadKeys(KeyValues kv, int id, Medal medal, char[] error, int errorLength) {
	if (!CheckKnownKeys(kv, error, errorLength)) {
		return false;
	}
	char value[MEDAL_VALUE_LENGTH];
	kv.GetString("look", value, sizeof(value));
	if (value[0] == '\0') {
		strcopy(error, errorLength, "\"look\" is missing");
		return false;
	}
	int lookIndex;
	if (!Medal_ParseLook(value, lookIndex, error, errorLength)) {
		return false;
	}
	Medal_Init(medal, id, lookIndex);
	kv.GetString("style", value, sizeof(value));
	if (!Medal_ParseStyle(lookIndex, value, medal.style, error, errorLength)) {
		return false;
	}
	return ReadPlacementKeys(kv, medal, error, errorLength) && ReadLookKeys(kv, medal, error, errorLength);
}

// The origin, which must lie inside the map, and the angles.
static bool ReadPlacementKeys(KeyValues kv, Medal medal, char[] error, int errorLength) {
	char value[MEDAL_VALUE_LENGTH];
	kv.GetString("origin", value, sizeof(value));
	if (value[0] == '\0') {
		strcopy(error, errorLength, "\"origin\" is missing");
		return false;
	}
	if (!Numbers_ParseVector(value, medal.origin)) {
		FormatEx(error, errorLength, "origin \"%s\" is not three numbers", value);
		return false;
	}
	if (!Medal_CheckOrigin(medal.origin, error, errorLength)) {
		return false;
	}
	kv.GetString("angles", value, sizeof(value));
	if (value[0] != '\0' && !Numbers_ParseVector(value, medal.angles)) {
		FormatEx(error, errorLength, "angles \"%s\" is not three numbers", value);
		return false;
	}
	return Medal_CheckAngles(medal.angles, error, errorLength);
}

// The height and the paint.
static bool ReadLookKeys(KeyValues kv, Medal medal, char[] error, int errorLength) {
	char value[MEDAL_VALUE_LENGTH];
	kv.GetString("height", value, sizeof(value));
	if (value[0] != '\0') {
		float numbers[1];
		if (Numbers_Parse(value, numbers, sizeof(numbers)) != 1) {
			FormatEx(error, errorLength, "height \"%s\" is not a number", value);
			return false;
		}
		medal.height = numbers[0];
	}
	if (!Medal_CheckHeight(medal.height, error, errorLength)) {
		return false;
	}
	kv.GetString("paint", value, sizeof(value));
	if (value[0] != '\0' && (StringToIntEx(value, medal.paint) != strlen(value) || medal.paint < 0)) {
		FormatEx(error, errorLength, "paint \"%s\" is not an item number", value);
		return false;
	}
	return Medal_CheckPaint(medal.look, medal.paint, error, errorLength);
}

// Every key must be known and appear once: the KeyValues lookups only see
// the first of two equal keys, so a second one would be ignored silently.
static bool CheckKnownKeys(KeyValues kv, char[] error, int errorLength) {
	if (!kv.GotoFirstSubKey(false)) {
		strcopy(error, errorLength, "has no keys");
		return false;
	}
	bool seen[sizeof(MEDAL_KEYS)];
	bool allKnown = true;
	do {
		char key[64];
		kv.GetSectionName(key, sizeof(key));
		int index = KeyIndex(key);
		if (index == -1) {
			FormatEx(error, errorLength, "unknown key \"%s\"", key);
			allKnown = false;
		} else if (seen[index]) {
			FormatEx(error, errorLength, "key \"%s\" is given twice", key);
			allKnown = false;
		} else {
			seen[index] = true;
		}
	} while (allKnown && kv.GotoNextKey(false));
	kv.GoBack();
	return allKnown;
}

static int KeyIndex(const char[] key) {
	for (int index = 0; index < sizeof(MEDAL_KEYS); index++) {
		if (StrEqual(key, MEDAL_KEYS[index])) {
			return index;
		}
	}
	return -1;
}

/**
 * Writes the medal as a section of kv, named by its number. A mirror is
 * written as its original's number only.
 */
void Medal_ToConfig(KeyValues kv, const Medal medal) {
	char section[16];
	IntToString(medal.id, section, sizeof(section));
	kv.JumpToKey(section, true);
	if (Medal_IsMirror(medal)) {
		kv.SetNum(MIRROR_KEY, medal.mirrorOf);
		kv.GoBack();
		return;
	}

	Look look;
	Catalog_GetLook(medal.look, look);
	kv.SetString("look", look.key);
	Style style;
	Catalog_GetStyle(medal.style, style);
	kv.SetString("style", style.key);
	char value[VECTOR_TEXT_LENGTH];
	Numbers_FormatVector(medal.origin, value, sizeof(value));
	kv.SetString("origin", value);
	Numbers_FormatVector(medal.angles, value, sizeof(value));
	kv.SetString("angles", value);
	Numbers_Format(medal.height, value, sizeof(value));
	kv.SetString("height", value);
	kv.SetNum("paint", medal.paint);
	kv.GoBack();
}
