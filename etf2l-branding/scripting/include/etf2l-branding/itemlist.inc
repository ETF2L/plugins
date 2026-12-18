/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * TF2's item list, scripts/items/items_game.txt, read into the catalog
 * once at plugin start: medals the table does not know yet, newer than it,
 * become looks of their league (the first word of the item name) under
 * "Other", one style per skin, without correction; their bone count and
 * height come from the model file's header, read through the game's file
 * system. The paint cans (prefab paint_can) give the paints with their
 * colours.
 */

#if defined _etf2l_branding_itemlist_included
#endinput
#endif
#define _etf2l_branding_itemlist_included

#include <etf2l-common/strings>
#include <etf2l-branding/catalog>

#define ITEM_LIST_FILE "scripts/items/items_game.txt"
// The start of the old medals' names: "TournamentMedal - GWJ Winners".
#define ITEM_LIST_OLD_PREFIX "TournamentMedal"
// The class whose model stands for a per-class look the table does not know.
#define ITEM_LIST_FALLBACK_CLASS "scout"

// The model header: its magic "IDST" and the cells read from its start,
// up to numbones at byte 156; hull_min at byte 104, hull_max at 116.
#define MODEL_MAGIC 0x54534449
#define MODEL_HEADER_CELLS 40
#define MODEL_HULL_MIN_Z_CELL 28
#define MODEL_HULL_MAX_Z_CELL 31
#define MODEL_BONES_CELL 39

/**
 * Reads the item list: medals newer than the table and the paint cans.
 */
void ItemList_Read() {
	int tableLooks = Catalog_LookCount();
	ReadItemList(ITEM_LIST_FILE);
	Catalog_SortPaints();
	ETF2L_LogInfo("Catalog: %d newer looks and %d paints from %s", Catalog_LookCount() - tableLooks,
	              Catalog_PaintCount(), ITEM_LIST_FILE);
}

static void ReadItemList(const char[] path) {
	KeyValues kv = new KeyValues("items_game");
	if (!kv.ImportFromFile(path)) {
		ETF2L_LogError("Catalog: cannot read %s, no newer medals and no paints are offered", path);
		delete kv;
		return;
	}
	if (!kv.JumpToKey("items") || !kv.GotoFirstSubKey()) {
		ETF2L_LogError("Catalog: %s has no items", path);
		delete kv;
		return;
	}
	do {
		char prefab[128];
		kv.GetString("prefab", prefab, sizeof(prefab));
		if (StrContains(prefab, "tournament_medal") != -1) {
			AddItemMedal(kv);
		} else if (StrContains(prefab, "paint_can") != -1) {
			AddPaint(kv);
		}
	} while (kv.GotoNextKey());
	delete kv;
}

// A medal of a look the table does not know becomes a style of a look of
// its own, one per skin, in the league of its name's first word.
static void AddItemMedal(KeyValues kv) {
	char model[PLATFORM_MAX_PATH];
	char key[LOOK_KEY_LENGTH];
	if (!ReadItemModel(kv, model, sizeof(model), key, sizeof(key))) {
		return;
	}
	int lookIndex = Catalog_FindLook(key);
	if (lookIndex != -1 && !Catalog_IsNewerLook(lookIndex)) {
		return;
	}
	char name[ENTRY_LENGTH];
	kv.GetString("name", name, sizeof(name));
	if (lookIndex == -1) {
		lookIndex = AddNewerLook(key, model, name);
	}
	if (lookIndex == -1) {
		return;
	}
	int skin = 0;
	if (kv.JumpToKey("visuals")) {
		skin = kv.GetNum("skin", 0);
		kv.GoBack();
	}
	AddNewerStyle(lookIndex, skin, name);
}

// The model to spawn and the look's key: the file name without folder and
// extension, for a per-class model set also without its class suffix.
static bool ReadItemModel(KeyValues kv, char[] model, int maxlength, char[] key, int keyLength) {
	kv.GetString("model_player", model, maxlength);
	if (model[0] != '\0') {
		LookKeyOf(model, "", key, keyLength);
		return true;
	}
	if (!kv.JumpToKey("model_player_per_class")) {
		return false;
	}
	char basename[PLATFORM_MAX_PATH];
	kv.GetString("basename", basename, sizeof(basename));
	kv.GetString(ITEM_LIST_FALLBACK_CLASS, model, maxlength);
	kv.GoBack();
	if (basename[0] != '\0') {
		strcopy(model, maxlength, basename);
		ReplaceString(model, maxlength, "%s", ITEM_LIST_FALLBACK_CLASS);
		LookKeyOf(basename, "_%s", key, keyLength);
		return true;
	}
	if (model[0] == '\0') {
		return false;
	}
	LookKeyOf(model, "_" ... ITEM_LIST_FALLBACK_CLASS, key, keyLength);
	return true;
}

static void LookKeyOf(const char[] model, const char[] suffix, char[] key, int keyLength) {
	int slash = FindCharInString(model, '/', true);
	strcopy(key, keyLength, model[slash + 1]);
	int dot = FindCharInString(key, '.', true);
	if (dot != -1) {
		key[dot] = '\0';
	}
	int suffixAt = strlen(key) - strlen(suffix);
	if (suffix[0] != '\0' && suffixAt > 0 && StrEqual(key[suffixAt], suffix, false)) {
		key[suffixAt] = '\0';
	}
	Strings_ToLowerAscii(key);
}

static int AddNewerLook(const char[] key, const char[] model, const char[] name) {
	Look look;
	strcopy(look.key, sizeof(look.key), key);
	strcopy(look.model, sizeof(look.model), model);
	look.isNewer = true;
	if (!ReadModelHeader(model, look.bones, look.height)) {
		ETF2L_LogDebug("Catalog: the model %s of \"%s\" cannot be read, the medal is left out", model, name);
		return -1;
	}
	Category category;
	category.look = Catalog_AddLook(look);
	LeagueOf(name, category.league, sizeof(category.league));
	strcopy(category.competition, sizeof(category.competition), COMPETITION_OTHER);
	Catalog_AddCategory(category);
	return category.look;
}

// The first word of an item's name, after the "TournamentMedal - " of the
// old medals' names, as tools/medal-table.pl takes it.
static void LeagueOf(const char[] name, char[] league, int maxlength) {
	int start = 0;
	if (StrContains(name, ITEM_LIST_OLD_PREFIX) == 0) {
		start = strlen(ITEM_LIST_OLD_PREFIX);
		while (name[start] == ' ' || name[start] == '-') {
			start++;
		}
	}
	BreakString(name[start], league, maxlength);
}

static void AddNewerStyle(int lookIndex, int skin, const char[] name) {
	Style style;
	style.look = lookIndex;
	FormatEx(style.key, sizeof(style.key), "skin%d", skin);
	if (Catalog_FindStyle(lookIndex, style.key) != -1) {
		return;
	}
	style.skin = skin;
	FormatEx(style.label, sizeof(style.label), "Skin %d", skin);
	strcopy(style.group, sizeof(style.group), style.key);
	strcopy(style.entry, sizeof(style.entry), name);
	strcopy(style.awarded, sizeof(style.awarded), name);
	style.team = TEAM_NONE;
	Catalog_AddStyle(style);
}

// The bone count and the height of the model's hull, from its header, read
// through the game's file system, VPKs included.
static bool ReadModelHeader(const char[] model, int &bones, float &height) {
	File file = OpenFile(model, "rb", true);
	if (file == null) {
		return false;
	}
	int cells[MODEL_HEADER_CELLS];
	int read = file.Read(cells, sizeof(cells), 4);
	delete file;
	if (read != MODEL_HEADER_CELLS || cells[0] != MODEL_MAGIC) {
		return false;
	}
	bones = cells[MODEL_BONES_CELL];
	height = view_as<float>(cells[MODEL_HULL_MAX_Z_CELL]) - view_as<float>(cells[MODEL_HULL_MIN_Z_CELL]);
	return bones >= 1 && height > 0.0;
}

static void AddPaint(KeyValues kv) {
	char section[16];
	kv.GetSectionName(section, sizeof(section));
	Paint paint;
	paint.item = StringToInt(section);
	kv.GetString("name", paint.name, sizeof(paint.name));
	if (!kv.JumpToKey("attributes")) {
		return;
	}
	paint.color = ReadAttributeValue(kv, "set item tint RGB");
	paint.teamColor = ReadAttributeValue(kv, "set item tint RGB 2");
	kv.GoBack();
	if (paint.item <= 0 || paint.color < 0) {
		return;
	}
	Catalog_AddPaint(paint);
}

static int ReadAttributeValue(KeyValues kv, const char[] attribute) {
	if (!kv.JumpToKey(attribute)) {
		return -1;
	}
	int value = kv.GetNum("value", -1);
	kv.GoBack();
	return value;
}
