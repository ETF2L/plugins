/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The catalog: every tournament medal an admin can place, and the paint
 * cans with their names, read once at plugin start from the medal table
 * (medaltable.inc) and TF2's item list (itemlist.inc), which add to it
 * through the Catalog_Add functions. Looks, styles, categories and paints
 * are kept in lists; an index stays valid until the plugin is reloaded. The
 * picker asks for leagues, competitions, picker entries (a look's styles of
 * one group) and the styles of an entry; a look is listed under each of
 * its categories. A paint's name is the table's in the client's language.
 */

#if defined _etf2l_branding_catalog_included
#endinput
#endif
#define _etf2l_branding_catalog_included

#include <etf2l-branding/numbers>

// The table's longest values with room to spare: look keys reach 41 bytes
// (the medal table script refuses more than 63), style keys and groups 34,
// labels and leagues 60 (the format's limit), entries 59,
// awarded texts 60, competitions 46 and paint names 64 (in Russian).
#define LOOK_KEY_LENGTH 64
#define STYLE_KEY_LENGTH 64
#define LEAGUE_LENGTH 64
#define COMPETITION_LENGTH 64
#define STYLE_LABEL_LENGTH 64
#define GROUP_LENGTH 64
#define ENTRY_LENGTH 96
#define AWARDED_LENGTH 128
#define PAINT_NAME_LENGTH 128
// Room for a league and a competition joined, the key of a category.
#define CATEGORY_KEY_LENGTH (LEAGUE_LENGTH + COMPETITION_LENGTH)

// The competition of looks newer than the table; menus show it as "Other".
#define COMPETITION_OTHER ""

#define TEAM_NONE 0
#define TEAM_RED 2
#define TEAM_BLU 3

/** One model set: how to spawn it upright and centred. */
enum struct Look {
	char key[LOOK_KEY_LENGTH];
	char model[PLATFORM_MAX_PATH];
	bool isNewer; /**< from the item list, newer than the table: no correction, under "Other" */
	int bones;
	float height;        /**< of the upright medal, in model units */
	float rotation[3];   /**< entity angles that stand it upright, facing +x */
	float center[3];     /**< its visual centre from the entity origin, scaled with the visible size */
	float boneOffset[3]; /**< scaled with the model scale only */
	float depth;         /**< from the visual centre to its back face */
	bool paintable;
}

/** A skin of a look, in a group: the styles of one group are one picker entry. */
enum struct Style {
	int look;
	char key[STYLE_KEY_LENGTH];
	int skin;
	char label[STYLE_LABEL_LENGTH];
	char group[GROUP_LENGTH];
	char entry[ENTRY_LENGTH];
	int team; /**< TEAM_NONE, TEAM_RED or TEAM_BLU */
	char awarded[AWARDED_LENGTH];
}

/** A paint can of the item list. */
enum struct Paint {
	int item;
	char name[PAINT_NAME_LENGTH];
	int color;     /**< 0xRRGGBB, RED's for a team paint */
	int teamColor; /**< BLU's 0xRRGGBB, -1 for a plain paint */
}

/** A league and competition a look is listed under in the picker. */
enum struct Category {
	int look;
	char league[LEAGUE_LENGTH];
	char competition[COMPETITION_LENGTH]; /**< COMPETITION_OTHER for a look newer than the table */
}

static ArrayList s_Looks;
static ArrayList s_Categories;
static ArrayList s_Styles;
static ArrayList s_Paints;
// The indices: a look's index by its key, each look's style indices in the
// table's order (an ArrayList per look), and the looks of each category
// in the order they were added, by "<league>\n<competition>".
static StringMap s_LookByKey;
static ArrayList s_LookStyles;
static StringMap s_CategoryLooks;
// The paint cans' names of the medal table, by "<item>:<language code>".
static StringMap s_PaintNames;

/**
 * Creates the empty lists; the readers fill them.
 */
void Catalog_Init() {
	s_Looks = new ArrayList(sizeof(Look));
	s_Categories = new ArrayList(sizeof(Category));
	s_Styles = new ArrayList(sizeof(Style));
	s_Paints = new ArrayList(sizeof(Paint));
	s_PaintNames = new StringMap();
	s_LookByKey = new StringMap();
	s_LookStyles = new ArrayList();
	s_CategoryLooks = new StringMap();
}

// ----------------------------------------------------------------- adding

/**
 * Adds a look and returns its index.
 */
int Catalog_AddLook(const Look look) {
	int lookIndex = s_Looks.PushArray(look);
	s_LookByKey.SetValue(look.key, lookIndex);
	s_LookStyles.Push(new ArrayList());
	return lookIndex;
}

void Catalog_AddStyle(const Style style) {
	ArrayList styles = s_LookStyles.Get(style.look);
	styles.Push(s_Styles.PushArray(style));
}

void Catalog_AddCategory(const Category category) {
	s_Categories.PushArray(category);
	char key[CATEGORY_KEY_LENGTH];
	CategoryKey(category.league, category.competition, key, sizeof(key));
	ArrayList looks;
	if (!s_CategoryLooks.GetValue(key, looks)) {
		looks = new ArrayList();
		s_CategoryLooks.SetValue(key, looks);
	}
	looks.Push(category.look);
}

static void CategoryKey(const char[] league, const char[] competition, char[] key, int maxlength) {
	FormatEx(key, maxlength, "%s\n%s", league, competition);
}

void Catalog_AddPaint(const Paint paint) {
	s_Paints.PushArray(paint);
}

/**
 * Adds a paint can's name in a language, by its SourceMod language code.
 */
void Catalog_AddPaintName(int item, const char[] language, const char[] name) {
	char key[24];
	FormatEx(key, sizeof(key), "%d:%s", item, language);
	s_PaintNames.SetString(key, name);
}

/**
 * Removes the look added last with its styles and categories, for a look
 * whose reading failed half way.
 */
void Catalog_RemoveLastLook() {
	int lookIndex = s_Looks.Length - 1;
	// Its styles and categories are the last ones added.
	while (s_Styles.Length > 0 && s_Styles.Get(s_Styles.Length - 1, Style::look) == lookIndex) {
		s_Styles.Erase(s_Styles.Length - 1);
	}
	while (s_Categories.Length > 0 && s_Categories.Get(s_Categories.Length - 1, Category::look) == lookIndex) {
		Category category;
		s_Categories.GetArray(s_Categories.Length - 1, category);
		char key[CATEGORY_KEY_LENGTH];
		CategoryKey(category.league, category.competition, key, sizeof(key));
		ArrayList looks;
		s_CategoryLooks.GetValue(key, looks);
		looks.Erase(looks.Length - 1);
		s_Categories.Erase(s_Categories.Length - 1);
	}
	ArrayList styles = s_LookStyles.Get(lookIndex);
	delete styles;
	s_LookStyles.Erase(lookIndex);
	char lookKey[LOOK_KEY_LENGTH];
	s_Looks.GetString(lookIndex, lookKey, sizeof(lookKey), Look::key);
	s_LookByKey.Remove(lookKey);
	s_Looks.Erase(lookIndex);
}

/**
 * Sorts the paints by their item numbers.
 */
void Catalog_SortPaints() {
	s_Paints.SortCustom(CompareByItem);
}

static int CompareByItem(int index1, int index2, Handle array, Handle hndl) {
	ArrayList paints = view_as<ArrayList>(array);
	return paints.Get(index1, Paint::item) - paints.Get(index2, Paint::item);
}

int Catalog_LookCount() {
	return s_Looks.Length;
}

/**
 * Whether the look comes from the item list, newer than the table.
 */
bool Catalog_IsNewerLook(int lookIndex) {
	return s_Looks.Get(lookIndex, Look::isNewer);
}

/**
 * Whether the look is listed under the league and competition.
 */
bool Catalog_HasCategory(int lookIndex, const char[] league, const char[] competition) {
	ArrayList looks = CategoryLooks(league, competition);
	return looks != null && looks.FindValue(lookIndex) != -1;
}

// The looks of a category, null for none; the catalog's own list.
static ArrayList CategoryLooks(const char[] league, const char[] competition) {
	char key[CATEGORY_KEY_LENGTH];
	CategoryKey(league, competition, key, sizeof(key));
	ArrayList looks = null;
	s_CategoryLooks.GetValue(key, looks);
	return looks;
}

// --------------------------------------------------------------- lookups

/**
 * The index of the look with the key, -1 when there is none.
 */
int Catalog_FindLook(const char[] key) {
	int lookIndex = -1;
	s_LookByKey.GetValue(key, lookIndex);
	return lookIndex;
}

void Catalog_GetLook(int index, Look look) {
	s_Looks.GetArray(index, look);
}

/**
 * The index of a look's style with the key, -1 when the look has none.
 */
int Catalog_FindStyle(int lookIndex, const char[] key) {
	ArrayList styles = s_LookStyles.Get(lookIndex);
	for (int position = 0; position < styles.Length; position++) {
		int index = styles.Get(position);
		char styleKey[STYLE_KEY_LENGTH];
		s_Styles.GetString(index, styleKey, sizeof(styleKey), Style::key);
		if (StrEqual(styleKey, key)) {
			return index;
		}
	}
	return -1;
}

/**
 * The index of a look's first style, its default; -1 while it has none.
 */
int Catalog_FirstStyle(int lookIndex) {
	ArrayList styles = s_LookStyles.Get(lookIndex);
	return styles.Length > 0 ? styles.Get(0) : -1;
}

void Catalog_GetStyle(int index, Style style) {
	s_Styles.GetArray(index, style);
}

/**
 * The style of the other team in the same group, for a mirror: RED for
 * BLU and BLU for RED; the style itself when it has no team or the group
 * has no counterpart.
 */
int Catalog_CounterpartStyle(int styleIndex) {
	Style style;
	s_Styles.GetArray(styleIndex, style);
	if (style.team == TEAM_NONE) {
		return styleIndex;
	}
	int otherTeam = style.team == TEAM_RED ? TEAM_BLU : TEAM_RED;
	ArrayList styles = s_LookStyles.Get(style.look);
	for (int position = 0; position < styles.Length; position++) {
		int index = styles.Get(position);
		Style other;
		s_Styles.GetArray(index, other);
		if (other.team == otherTeam && StrEqual(other.group, style.group)) {
			return index;
		}
	}
	return styleIndex;
}

/**
 * The styles of a look, in the table's order: a list of style indices to
 * delete.
 */
ArrayList Catalog_ListLookStyles(int lookIndex) {
	ArrayList styles = s_LookStyles.Get(lookIndex);
	return styles.Clone();
}

/**
 * The styles of the picker entry a style belongs to: its look's styles of
 * its group, a list of style indices to delete.
 */
ArrayList Catalog_ListEntryStyles(int styleIndex) {
	Style style;
	s_Styles.GetArray(styleIndex, style);
	ArrayList lookStyles = s_LookStyles.Get(style.look);
	ArrayList styles = new ArrayList();
	for (int position = 0; position < lookStyles.Length; position++) {
		int index = lookStyles.Get(position);
		char group[GROUP_LENGTH];
		s_Styles.GetString(index, group, sizeof(group), Style::group);
		if (StrEqual(group, style.group)) {
			styles.Push(index);
		}
	}
	return styles;
}

// ---------------------------------------------------------------- picker

/**
 * Every league, sorted: a list of strings to delete.
 */
ArrayList Catalog_ListLeagues() {
	ArrayList leagues = new ArrayList(ByteCountToCells(LEAGUE_LENGTH));
	for (int index = 0; index < s_Categories.Length; index++) {
		char league[LEAGUE_LENGTH];
		s_Categories.GetString(index, league, sizeof(league), Category::league);
		if (leagues.FindString(league) == -1) {
			leagues.PushString(league);
		}
	}
	leagues.SortCustom(CompareNames);
	return leagues;
}

/**
 * The competitions of a league, sorted, COMPETITION_OTHER last: a list of
 * strings to delete.
 */
ArrayList Catalog_ListCompetitions(const char[] league) {
	ArrayList competitions = new ArrayList(ByteCountToCells(COMPETITION_LENGTH));
	for (int index = 0; index < s_Categories.Length; index++) {
		Category category;
		s_Categories.GetArray(index, category);
		if (StrEqual(category.league, league) && competitions.FindString(category.competition) == -1) {
			competitions.PushString(category.competition);
		}
	}
	competitions.SortCustom(CompareNames);
	return competitions;
}

/**
 * The picker entries of a league's competition, in the table's order: for
 * each look listed there and each of its groups the index of its first
 * style, a list to delete.
 */
ArrayList Catalog_ListEntries(const char[] league, const char[] competition) {
	ArrayList entries = new ArrayList();
	ArrayList looks = CategoryLooks(league, competition);
	if (looks == null) {
		return entries;
	}
	ArrayList sorted = looks.Clone();
	sorted.Sort(Sort_Ascending, Sort_Integer);
	for (int position = 0; position < sorted.Length; position++) {
		AddFirstStylesOfGroups(sorted.Get(position), entries);
	}
	delete sorted;
	return entries;
}

// Adds the first style of each of the look's groups.
static void AddFirstStylesOfGroups(int lookIndex, ArrayList entries) {
	ArrayList styles = s_LookStyles.Get(lookIndex);
	StringMap groups = new StringMap();
	for (int position = 0; position < styles.Length; position++) {
		int index = styles.Get(position);
		char group[GROUP_LENGTH];
		s_Styles.GetString(index, group, sizeof(group), Style::group);
		if (groups.SetValue(group, true, false)) {
			entries.Push(index);
		}
	}
	delete groups;
}

// Alphabetical without case; the empty name, COMPETITION_OTHER, last.
static int CompareNames(int index1, int index2, Handle array, Handle hndl) {
	ArrayList names = view_as<ArrayList>(array);
	char name1[COMPETITION_LENGTH];
	names.GetString(index1, name1, sizeof(name1));
	char name2[COMPETITION_LENGTH];
	names.GetString(index2, name2, sizeof(name2));
	if (name1[0] == '\0' || name2[0] == '\0') {
		return name2[0] == '\0' ? (name1[0] == '\0' ? 0 : -1) : 1;
	}
	return strcmp(name1, name2, false);
}

// ---------------------------------------------------------------- paints

int Catalog_PaintCount() {
	return s_Paints.Length;
}

void Catalog_GetPaint(int index, Paint paint) {
	s_Paints.GetArray(index, paint);
}

/**
 * A paint's name in the client's language (LANG_SERVER's for 0): the medal
 * table's in that language, else its English one, else the item list's.
 */
void Catalog_PaintName(int client, const Paint paint, char[] name, int maxlength) {
	char language[8];
	GetLanguageInfo(client == 0 ? GetServerLanguage() : GetClientLanguage(client), language, sizeof(language));
	char key[24];
	FormatEx(key, sizeof(key), "%d:%s", paint.item, language);
	if (s_PaintNames.GetString(key, name, maxlength)) {
		return;
	}
	FormatEx(key, sizeof(key), "%d:en", paint.item);
	if (s_PaintNames.GetString(key, name, maxlength)) {
		return;
	}
	strcopy(name, maxlength, paint.name);
}

/**
 * The index of the paint can with the item number, -1 when there is none.
 */
int Catalog_FindPaint(int item) {
	return s_Paints.FindValue(item, Paint::item);
}
