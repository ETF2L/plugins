/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The store: the branding of the current map, kept in its map file
 * configs/etf2l-branding/<map>.cfg, which is read at map start and on
 * reload. Every change from a menu or a command is written back at once.
 *
 *     "Branding"
 *     {
 *         "symmetry"    { "type" "flip_y" "center" "-1480 0" }
 *         "medals"      { "1" { ... } "2" { "mirror_of" "1" } }
 *     }
 *
 * A section per kind of branding; medals are the only kind so far. A file
 * with an error is reported and leaves the medals as they were, and while
 * it is broken the store refuses changes, so a save can never overwrite the
 * hand edit that broke it. A save also refuses when the file changed since
 * it was read, so it never overwrites a hand edit made meanwhile; the
 * editor reads it then. Modification times only have whole seconds, so the
 * file size is compared as well.
 *
 * Every change passes the same checks as the file's medals do when it is
 * read, so the store never writes a file it would refuse to read. The
 * medals of "medal show" are kept here too, but never written: they stay
 * when the file is read again and go when the map changes; a change that
 * only touches them leaves the file alone. A medal's number is never given
 * again while the map runs, so a number always means the same medal.
 *
 * Mirrors are kept as their original's number. The store places them from
 * their originals and the map's symmetry after every read and change, so
 * the medals it hands out are complete; a mirror stays unplaced while the
 * map has no symmetry.
 */

#if defined _etf2l_branding_store_included
#endinput
#endif
#define _etf2l_branding_store_included

#include <etf2l-common/directories>
#include <etf2l-branding/medal>
#include <etf2l-branding/symmetry>
#include <etf2l-branding/mirrors>
#include <etf2l-branding/geometry>

#define STORE_DIRECTORY "configs/etf2l-branding"
#define STORE_ROOT "Branding"
#define STORE_MEDALS "medals"
#define STORE_ERROR_LENGTH 256
#define FILE_MISSING -1

enum StoreResult {
	Store_Saved = 0,
	Store_FileBroken,  // the file on disk has an error
	Store_FileChanged, // the file changed on disk since it was read
	Store_WriteFailed,
	Store_Invalid // the change fails a check; Store_GetRefusal says which
}

/** Why a change failed its checks. */
enum struct StoreProblem {
	int medalId;
	// Its entity origin would lie outside the map's range.
	bool isOutOfRange;
	char text[STORE_ERROR_LENGTH];
}

static ArrayList s_Medals;
static SymmetryOverride s_Override;
static char s_Path[PLATFORM_MAX_PATH];
static int s_LoadedFileTime = FILE_MISSING;
static int s_LoadedFileSize = FILE_MISSING;
static char s_Error[STORE_ERROR_LENGTH];
static StoreProblem s_Refusal;
// The highest numbers given on this map, saved and shown.
static int s_HighestSaved;
static int s_HighestShown;

void Store_Init() {
	s_Medals = new ArrayList(sizeof(Medal));
}

/**
 * Points the store at the map file of map and reads it; the shown medals
 * of the map before are gone.
 */
bool Store_Open(const char[] map) {
	char directory[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, directory, sizeof(directory), STORE_DIRECTORY);
	if (!Directories_Create(directory, DIRECTORIES_MODE_PRIVATE)) {
		ETF2L_LogError("Cannot create %s, medals cannot be saved", directory);
	}
	BuildPath(Path_SM, s_Path, sizeof(s_Path), STORE_DIRECTORY ... "/%s.cfg", map);
	s_Medals.Clear();
	s_Override.type = Symmetry_None;
	s_Override.hasCenter = false;
	s_Error[0] = '\0';
	s_HighestSaved = 0;
	s_HighestShown = SHOWN_ID_BASE;
	return Store_Reload();
}

void Store_Path(char[] path, int maxlength) {
	strcopy(path, maxlength, s_Path);
}

static bool HasChangedOnDisk() {
	return GetFileTime(s_Path, FileTime_LastChange) != s_LoadedFileTime || FileSize(s_Path) != s_LoadedFileSize;
}

static void RememberFileState() {
	s_LoadedFileTime = GetFileTime(s_Path, FileTime_LastChange);
	s_LoadedFileSize = FileSize(s_Path);
}

/**
 * The error of the file on disk.
 *
 * @return           False when it was read cleanly.
 */
bool Store_GetError(char[] error, int errorLength) {
	strcopy(error, errorLength, s_Error);
	return s_Error[0] != '\0';
}

/**
 * Why the last change was Store_Invalid.
 */
void Store_GetRefusal(StoreProblem problem) {
	problem = s_Refusal;
}

/**
 * Replaces the saved medals with the file's and keeps the shown ones. A
 * missing file means no saved medals. On an error the medals stay as they
 * were and the error is kept and logged.
 */
bool Store_Reload() {
	RememberFileState();
	ArrayList medals = new ArrayList(sizeof(Medal));
	SymmetryOverride override;
	if (s_LoadedFileTime != FILE_MISSING && !ReadMapFile(medals, override, s_Error, sizeof(s_Error))) {
		delete medals;
		ETF2L_LogError("%s: %s", s_Path, s_Error);
		return false;
	}
	for (int index = 0; index < s_Medals.Length; index++) {
		Medal medal;
		s_Medals.GetArray(index, medal);
		if (medal.shown) {
			medals.PushArray(medal);
		}
	}
	delete s_Medals;
	s_Medals = medals;
	s_Override = override;
	s_Error[0] = '\0';
	PlaceMirrors(s_Medals, s_Override);
	RememberHighestNumbers();
	int unplaced = Store_CountUnplaced();
	if (unplaced > 0) {
		ETF2L_LogWarning("%s: %d mirrors are not shown, the map has no symmetry to place them with", s_Path, unplaced);
	}
	return true;
}

static bool ReadMapFile(ArrayList medals, SymmetryOverride override, char[] error, int errorLength) {
	KeyValues kv = new KeyValues(STORE_ROOT);
	bool read = ReadSections(kv, medals, override, error, errorLength);
	delete kv;
	StoreProblem problem;
	if (read && !ValidateMedals(medals, override, problem)) {
		strcopy(error, errorLength, problem.text);
		read = false;
	}
	return read;
}

// Whether the current node of kv is a section, not a plain value.
static bool IsSection(KeyValues kv) {
	return kv.GetDataType(NULL_STRING) == KvData_None;
}

static bool ReadSections(KeyValues kv, ArrayList medals, SymmetryOverride override, char[] error, int errorLength) {
	if (!kv.ImportFromFile(s_Path)) {
		strcopy(error, errorLength, "cannot read the file or it is not valid KeyValues");
		return false;
	}
	char root[32];
	kv.GetSectionName(root, sizeof(root));
	if (!StrEqual(root, STORE_ROOT)) {
		FormatEx(error, errorLength, "the root section must be \"%s\", not \"%s\"", STORE_ROOT, root);
		return false;
	}

	override.type = Symmetry_None;
	override.hasCenter = false;
	if (!kv.GotoFirstSubKey(false)) {
		return true;
	}
	bool seenSymmetry = false;
	bool seenMedals = false;
	bool read = true;
	do {
		char section[32];
		kv.GetSectionName(section, sizeof(section));
		bool isSection = IsSection(kv);
		if (StrEqual(section, SYMMETRY_SECTION) && !seenSymmetry && isSection) {
			seenSymmetry = true;
			read = Symmetry_OverrideFromConfig(kv, override, error, errorLength);
		} else if (StrEqual(section, STORE_MEDALS) && !seenMedals && isSection) {
			seenMedals = true;
			read = ReadMedals(kv, medals, error, errorLength);
		} else {
			FormatEx(error, errorLength,
			         "\"%s\" is unknown, given twice or no section, use the sections %s and %s once each", section,
			         SYMMETRY_SECTION, STORE_MEDALS);
			read = false;
		}
	} while (read && kv.GotoNextKey(false));
	return read;
}

static bool ReadMedals(KeyValues kv, ArrayList medals, char[] error, int errorLength) {
	if (!kv.GotoFirstSubKey(false)) {
		return true;
	}
	bool read = true;
	do {
		if (!IsSection(kv)) {
			char name[32];
			kv.GetSectionName(name, sizeof(name));
			FormatEx(error, errorLength, "%s: \"%s\" is a value, a medal is a section", STORE_MEDALS, name);
			read = false;
			continue;
		}
		Medal medal;
		read = Medal_FromConfig(kv, medal, error, errorLength);
		if (read && medals.FindValue(medal.id, Medal::id) != -1) {
			FormatEx(error, errorLength, "medal %d is given twice", medal.id);
			read = false;
		}
		if (read) {
			medals.PushArray(medal);
		}
	} while (read && kv.GotoNextKey(false));
	kv.GoBack();
	return read;
}

// ---------------------------------------------------------------- checks

// The checks of a file's medals, also run on every change before it is
// kept: the mirrors' structure, then every placed medal's values and its
// entity origin. Places the mirrors of medals on the way.
static bool ValidateMedals(ArrayList medals, const SymmetryOverride override, StoreProblem problem) {
	problem.medalId = NO_MEDAL;
	problem.isOutOfRange = false;
	if (!CheckMirrors(medals, problem.text, sizeof(problem.text))) {
		return false;
	}
	PlaceMirrors(medals, override);
	for (int index = 0; index < medals.Length; index++) {
		Medal medal;
		medals.GetArray(index, medal);
		if (medal.placed && !CheckMedal(medal, problem)) {
			return false;
		}
	}
	return true;
}

static bool CheckMedal(const Medal medal, StoreProblem problem) {
	Style style;
	Catalog_GetStyle(medal.style, style);
	char error[STORE_ERROR_LENGTH];
	bool isValid = true;
	if (style.look != medal.look) {
		strcopy(error, sizeof(error), "its style is no style of its look");
		isValid = false;
	} else if (!Medal_CheckHeight(medal.height, error, sizeof(error))
	           || !Medal_CheckOrigin(medal.origin, error, sizeof(error))
	           || !Medal_CheckAngles(medal.angles, error, sizeof(error))
	           || !Medal_CheckPaint(medal.look, medal.paint, error, sizeof(error))) {
		isValid = false;
	} else if (!Geometry_CheckEntityOrigin(medal, error, sizeof(error))) {
		problem.isOutOfRange = true;
		isValid = false;
	}
	if (isValid) {
		return true;
	}
	problem.medalId = medal.id;
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(medal.id, number, sizeof(number));
	FormatEx(problem.text, sizeof(problem.text), "medal %s: %s", number, error);
	return false;
}

// Every mirror needs an original that is no mirror itself, of the same
// kind (saved or shown), and an original has at most one mirror.
static bool CheckMirrors(ArrayList medals, char[] error, int errorLength) {
	for (int index = 0; index < medals.Length; index++) {
		Medal mirror;
		medals.GetArray(index, mirror);
		if (!Medal_IsMirror(mirror)) {
			continue;
		}
		int originalIndex = medals.FindValue(mirror.mirrorOf, Medal::id);
		if (originalIndex == -1) {
			FormatEx(error, errorLength, "medal %d mirrors medal %d, which does not exist", mirror.id, mirror.mirrorOf);
			return false;
		}
		if (medals.Get(originalIndex, Medal::mirrorOf) != NO_MEDAL) {
			FormatEx(error, errorLength, "medal %d mirrors medal %d, which is a mirror itself", mirror.id,
			         mirror.mirrorOf);
			return false;
		}
		if (view_as<bool>(medals.Get(originalIndex, Medal::shown)) != mirror.shown) {
			FormatEx(error, errorLength, "medal %d and its original %d are not both saved or both shown",
			         mirror.id, mirror.mirrorOf);
			return false;
		}
		int otherMirror = MirrorIdOf(medals, mirror.mirrorOf, mirror.id);
		if (otherMirror != NO_MEDAL) {
			FormatEx(error, errorLength, "medals %d and %d both mirror medal %d", mirror.id, otherMirror,
			         mirror.mirrorOf);
			return false;
		}
	}
	return true;
}

// The number of the mirror of originalId other than exceptId, NO_MEDAL for
// none.
static int MirrorIdOf(ArrayList medals, int originalId, int exceptId) {
	for (int index = 0; index < medals.Length; index++) {
		int id = medals.Get(index, Medal::id);
		if (id != exceptId && medals.Get(index, Medal::mirrorOf) == originalId) {
			return id;
		}
	}
	return NO_MEDAL;
}

// Places every mirror from its original, or marks it unplaced when the map
// has no symmetry.
static void PlaceMirrors(ArrayList medals, const SymmetryOverride override) {
	Symmetry symmetry;
	bool hasSymmetry = Symmetry_Resolve(override, symmetry);
	for (int index = 0; index < medals.Length; index++) {
		Medal mirror;
		medals.GetArray(index, mirror);
		if (!Medal_IsMirror(mirror)) {
			continue;
		}
		if (!hasSymmetry) {
			mirror.placed = false;
			medals.SetArray(index, mirror);
			continue;
		}
		Medal original;
		medals.GetArray(medals.FindValue(mirror.mirrorOf, Medal::id), original);
		Mirrors_Place(original, symmetry, mirror);
		medals.SetArray(index, mirror);
	}
}

// ----------------------------------------------------------------- reading

/**
 * The symmetry the store places mirrors with.
 *
 * @return           False when there is none.
 */
bool Store_GetSymmetry(Symmetry symmetry) {
	return Symmetry_Resolve(s_Override, symmetry);
}

void Store_GetOverride(SymmetryOverride override) {
	override = s_Override;
}

/**
 * The number of the medal's mirror, NO_MEDAL when it has none.
 */
int Store_MirrorOf(int originalId) {
	return MirrorIdOf(s_Medals, originalId, NO_MEDAL);
}

int Store_CountUnplaced() {
	int unplaced = 0;
	for (int index = 0; index < s_Medals.Length; index++) {
		if (!s_Medals.Get(index, Medal::placed)) {
			unplaced++;
		}
	}
	return unplaced;
}

/**
 * The number of medals, saved and shown.
 */
int Store_Count() {
	return s_Medals.Length;
}

/**
 * The number of shown medals, which are not saved.
 */
int Store_CountShown() {
	int shown = 0;
	for (int index = 0; index < s_Medals.Length; index++) {
		if (s_Medals.Get(index, Medal::shown)) {
			shown++;
		}
	}
	return shown;
}

void Store_GetAt(int index, Medal medal) {
	s_Medals.GetArray(index, medal);
}

bool Store_Find(int id, Medal medal) {
	int index = s_Medals.FindValue(id, Medal::id);
	if (index == -1) {
		return false;
	}
	s_Medals.GetArray(index, medal);
	return true;
}

/**
 * A number for a new saved or shown medal, never given before on this
 * map. Several new medals take it and the numbers after it.
 */
int Store_NewId(bool shown) {
	return (shown ? s_HighestShown : s_HighestSaved) + 1;
}

static void RememberHighestNumbers() {
	for (int index = 0; index < s_Medals.Length; index++) {
		int id = s_Medals.Get(index, Medal::id);
		if (Medal_IsShownId(id)) {
			s_HighestShown = id > s_HighestShown ? id : s_HighestShown;
		} else {
			s_HighestSaved = id > s_HighestSaved ? id : s_HighestSaved;
		}
	}
}

// ----------------------------------------------------------------- writing

/**
 * Adds the medal or replaces the one with its number, its numbers rounded
 * to the two decimals of the file, then saves. Fails without a change when
 * the result fails the checks of the file's medals, and, unless only shown
 * medals change, while the file on disk is broken, changed since it was
 * read, or cannot be written.
 */
StoreResult Store_Put(const Medal medal) {
	ArrayList changes = new ArrayList(sizeof(Medal));
	changes.PushArray(medal);
	StoreResult result = Store_PutAll(changes);
	delete changes;
	return result;
}

/**
 * Store_Put for several medals, saved at once.
 */
StoreResult Store_PutAll(ArrayList changes) {
	ArrayList medals = s_Medals.Clone();
	bool touchesFile = false;
	for (int change = 0; change < changes.Length; change++) {
		Medal medal;
		changes.GetArray(change, medal);
		Medal_Round(medal);
		touchesFile = touchesFile || !medal.shown;
		int index = medals.FindValue(medal.id, Medal::id);
		if (index == -1) {
			medals.PushArray(medal);
		} else {
			medals.SetArray(index, medal);
		}
	}
	return Commit(medals, s_Override, touchesFile);
}

/**
 * Removes the medal and, for an original, its mirror.
 */
StoreResult Store_Remove(int id) {
	ArrayList medals = s_Medals.Clone();
	bool touchesFile = false;
	for (int index = medals.Length - 1; index >= 0; index--) {
		if (medals.Get(index, Medal::id) == id || medals.Get(index, Medal::mirrorOf) == id) {
			touchesFile = touchesFile || !medals.Get(index, Medal::shown);
			medals.Erase(index);
		}
	}
	return Commit(medals, s_Override, touchesFile);
}

/**
 * Turns a shown medal, or a shown mirror's original, and its mirror into
 * saved ones with new numbers, and saves them.
 *
 * @param id         The shown medal's number.
 * @param savedId    Set to the saved medal's number; the mirror's is the one
 *                   after it.
 */
StoreResult Store_SaveShown(int id, int &savedId) {
	Medal medal;
	if (!Store_Find(id, medal) || !medal.shown) {
		ThrowError("Medal %d is no shown medal", id);
	}
	int originalId = Medal_IsMirror(medal) ? medal.mirrorOf : id;
	savedId = Store_NewId(false);
	ArrayList medals = s_Medals.Clone();
	for (int index = 0; index < medals.Length; index++) {
		Medal other;
		medals.GetArray(index, other);
		if (other.id == originalId) {
			other.id = savedId;
		} else if (other.mirrorOf == originalId) {
			other.id = savedId + 1;
			other.mirrorOf = savedId;
		} else {
			continue;
		}
		other.shown = false;
		medals.SetArray(index, other);
	}
	return Commit(medals, s_Override, true);
}

StoreResult Store_SetOverride(const SymmetryOverride override) {
	return Commit(s_Medals.Clone(), override, true);
}

static StoreResult CheckWritable() {
	if (s_Error[0] != '\0') {
		return Store_FileBroken;
	}
	if (HasChangedOnDisk()) {
		return Store_FileChanged;
	}
	return Store_Saved;
}

// Checks the medals, saves them and the override when the file is touched,
// and makes them the store's on success; takes ownership of medals.
static StoreResult Commit(ArrayList medals, const SymmetryOverride override, bool touchesFile) {
	if (!ValidateMedals(medals, override, s_Refusal)) {
		delete medals;
		return Store_Invalid;
	}
	StoreResult refusal = touchesFile ? CheckWritable() : Store_Saved;
	if (refusal == Store_Saved && touchesFile && !WriteMapFile(medals, override)) {
		refusal = Store_WriteFailed;
	}
	if (refusal != Store_Saved) {
		delete medals;
		return refusal;
	}
	delete s_Medals;
	s_Medals = medals;
	s_Override = override;
	RememberHighestNumbers();
	if (touchesFile) {
		RememberFileState();
	}
	return Store_Saved;
}

// Writes the saved medals next to the file and renames over it, so a
// reader never sees half a file.
static bool WriteMapFile(ArrayList medals, const SymmetryOverride override) {
	medals.SortCustom(CompareById);
	KeyValues kv = new KeyValues(STORE_ROOT);
	Symmetry_OverrideToConfig(kv, override);
	kv.JumpToKey(STORE_MEDALS, true);
	for (int index = 0; index < medals.Length; index++) {
		Medal medal;
		medals.GetArray(index, medal);
		if (!medal.shown) {
			Medal_ToConfig(kv, medal);
		}
	}
	kv.GoBack();

	char temporary[PLATFORM_MAX_PATH];
	FormatEx(temporary, sizeof(temporary), "%s.tmp", s_Path);
	bool written = kv.ExportToFile(temporary) && RenameFile(s_Path, temporary);
	delete kv;
	if (!written) {
		DeleteFile(temporary);
		ETF2L_LogError("Cannot write %s", s_Path);
	}
	return written;
}

static int CompareById(int index1, int index2, Handle array, Handle hndl) {
	ArrayList medals = view_as<ArrayList>(array);
	return medals.Get(index1, Medal::id) - medals.Get(index2, Medal::id);
}
