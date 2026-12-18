/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The medal table, configs/etf2l-branding-medals.cfg, which ships with the
 * plugin (written by tools/medal-table.pl): one look per model set, with
 * every league and competition that awarded it (its categories, the main
 * one first), the correction that stands it upright and centred, and its
 * styles grouped into picker entries; and the paint cans' names in every
 * language of the plugin. Read into the catalog once at plugin start.
 */

#if defined _etf2l_branding_medaltable_included
#endinput
#endif
#define _etf2l_branding_medaltable_included

#include <etf2l-branding/numbers>
#include <etf2l-branding/catalog>

#define MEDAL_TABLE_FILE "configs/etf2l-branding-medals.cfg"
#define MEDAL_TABLE_ROOT "BrandingMedals"
#define MEDAL_TABLE_FORMAT 3

/**
 * Reads the medal table; a broken look is logged and left out.
 */
void MedalTable_Read() {
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), MEDAL_TABLE_FILE);
	ReadTable(path);
	ETF2L_LogInfo("Catalog: %d looks from %s", Catalog_LookCount(), path);
}

static void ReadTable(const char[] path) {
	KeyValues kv = new KeyValues(MEDAL_TABLE_ROOT);
	if (!kv.ImportFromFile(path)) {
		ETF2L_LogError("Catalog: cannot read the medal table %s, only medals of the item list are offered", path);
		delete kv;
		return;
	}
	int format = kv.GetNum("format", 0);
	if (format != MEDAL_TABLE_FORMAT) {
		ETF2L_LogError("Catalog: %s has format %d, this plugin reads format %d", path, format, MEDAL_TABLE_FORMAT);
		delete kv;
		return;
	}
	ReadPaintNames(kv);
	if (!kv.JumpToKey("looks") || !kv.GotoFirstSubKey()) {
		ETF2L_LogError("Catalog: %s has no looks", path);
		delete kv;
		return;
	}
	do {
		char error[256];
		if (!ReadTableLook(kv, error, sizeof(error))) {
			char key[LOOK_KEY_LENGTH];
			kv.GetSectionName(key, sizeof(key));
			ETF2L_LogError("Catalog: %s, look \"%s\" is left out: %s", path, key, error);
		}
	} while (kv.GotoNextKey());
	delete kv;
}

// Reads the "paints" section: per paint can's item number its name per
// language code.
static void ReadPaintNames(KeyValues kv) {
	if (!kv.JumpToKey("paints")) {
		return;
	}
	if (kv.GotoFirstSubKey()) {
		do {
			char section[16];
			kv.GetSectionName(section, sizeof(section));
			ReadPaintLanguages(kv, StringToInt(section));
		} while (kv.GotoNextKey());
		kv.GoBack();
	}
	kv.GoBack();
}

static void ReadPaintLanguages(KeyValues kv, int item) {
	if (!kv.GotoFirstSubKey(false)) {
		return;
	}
	do {
		char language[8];
		kv.GetSectionName(language, sizeof(language));
		char name[PAINT_NAME_LENGTH];
		kv.GetString(NULL_STRING, name, sizeof(name));
		Catalog_AddPaintName(item, language, name);
	} while (kv.GotoNextKey(false));
	kv.GoBack();
}

// Reads the look in kv's current section with its styles; nothing is kept
// when it has an error.
static bool ReadTableLook(KeyValues kv, char[] error, int errorLength) {
	Look look;
	kv.GetSectionName(look.key, sizeof(look.key));
	if (Catalog_FindLook(look.key) != -1) {
		strcopy(error, errorLength, "it is given twice");
		return false;
	}
	kv.GetString("model", look.model, sizeof(look.model));
	look.bones = kv.GetNum("bones", 0);
	look.depth = kv.GetFloat("depth", 0.0);
	look.paintable = kv.GetNum("paintable", 0) == 1;
	if (look.model[0] == '\0' || look.bones < 1) {
		strcopy(error, errorLength, "model or bones is missing");
		return false;
	}
	if (!ReadPositiveFloat(kv, "height", look.height) || !ReadVector(kv, "rotation", look.rotation)
	    || !ReadVector(kv, "center", look.center) || !ReadVector(kv, "bone_offset", look.boneOffset)) {
		strcopy(error, errorLength, "height, rotation, center or bone_offset is not a number");
		return false;
	}
	if (!kv.JumpToKey("styles")) {
		strcopy(error, errorLength, "it has no styles");
		return false;
	}
	if (!kv.GotoFirstSubKey()) {
		kv.GoBack();
		strcopy(error, errorLength, "it has no styles");
		return false;
	}
	int lookIndex = Catalog_AddLook(look);
	bool read = true;
	do {
		read = ReadTableStyle(kv, lookIndex, error, errorLength);
	} while (read && kv.GotoNextKey());
	kv.GoBack();
	kv.GoBack();
	read = read && ReadTableCategories(kv, lookIndex, error, errorLength);
	if (!read) {
		Catalog_RemoveLastLook();
	}
	return read;
}

// Reads the look's categories, the "categories" section of kv's current
// section; at least one, each league and competition once.
static bool ReadTableCategories(KeyValues kv, int lookIndex, char[] error, int errorLength) {
	if (!kv.JumpToKey("categories")) {
		strcopy(error, errorLength, "it has no categories");
		return false;
	}
	if (!kv.GotoFirstSubKey()) {
		kv.GoBack();
		strcopy(error, errorLength, "it has no categories");
		return false;
	}
	bool read = true;
	do {
		Category category;
		category.look = lookIndex;
		kv.GetString("league", category.league, sizeof(category.league));
		kv.GetString("competition", category.competition, sizeof(category.competition));
		if (category.league[0] == '\0' || category.competition[0] == '\0') {
			strcopy(error, errorLength, "a category lacks league or competition");
			read = false;
		} else if (Catalog_HasCategory(lookIndex, category.league, category.competition)) {
			FormatEx(error, errorLength, "category %s %s is given twice", category.league, category.competition);
			read = false;
		} else {
			Catalog_AddCategory(category);
		}
	} while (read && kv.GotoNextKey());
	kv.GoBack();
	kv.GoBack();
	return read;
}

static bool ReadTableStyle(KeyValues kv, int lookIndex, char[] error, int errorLength) {
	Style style;
	style.look = lookIndex;
	kv.GetSectionName(style.key, sizeof(style.key));
	style.skin = kv.GetNum("skin", -1);
	kv.GetString("label", style.label, sizeof(style.label));
	kv.GetString("group", style.group, sizeof(style.group));
	kv.GetString("entry", style.entry, sizeof(style.entry));
	kv.GetString("awarded", style.awarded, sizeof(style.awarded));
	char team[8];
	kv.GetString("team", team, sizeof(team), "none");
	if (!ParseTeam(team, style.team)) {
		FormatEx(error, errorLength, "style \"%s\" has team \"%s\", not red, blu or none", style.key, team);
		return false;
	}
	if (style.skin < 0 || style.label[0] == '\0' || style.group[0] == '\0' || style.entry[0] == '\0') {
		FormatEx(error, errorLength, "style \"%s\" lacks skin, label, group or entry", style.key);
		return false;
	}
	if (Catalog_FindStyle(lookIndex, style.key) != -1) {
		FormatEx(error, errorLength, "style \"%s\" is given twice", style.key);
		return false;
	}
	Catalog_AddStyle(style);
	return true;
}

static bool ParseTeam(const char[] name, int &team) {
	if (StrEqual(name, "red")) {
		team = TEAM_RED;
	} else if (StrEqual(name, "blu")) {
		team = TEAM_BLU;
	} else if (StrEqual(name, "none")) {
		team = TEAM_NONE;
	} else {
		return false;
	}
	return true;
}

static bool ReadPositiveFloat(KeyValues kv, const char[] key, float &value) {
	char text[NUMBER_LENGTH * 2];
	kv.GetString(key, text, sizeof(text));
	float numbers[1];
	if (Numbers_Parse(text, numbers, sizeof(numbers)) != 1 || numbers[0] <= 0.0) {
		return false;
	}
	value = numbers[0];
	return true;
}

static bool ReadVector(KeyValues kv, const char[] key, float vector[3]) {
	char text[VECTOR_TEXT_LENGTH];
	kv.GetString(key, text, sizeof(text));
	return Numbers_ParseVector(text, vector);
}
