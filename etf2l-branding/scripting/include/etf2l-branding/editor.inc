/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Editor: what each admin is editing (the selected medal, the step sizes,
 * where the picker is), the changes the menus and commands make, and the
 * marker that shows an admin their selected medal while a branding panel
 * is open: a white cross at its centre, a green line out of its face and a
 * blue one out of its top, seen only by them.
 *
 * Every change is saved and respawns the medal at once. A change the store
 * refuses is told to whoever made it; a file changed by hand meanwhile is
 * read again, so the change can be repeated on top of it.
 */

#if defined _etf2l_branding_editor_included
#endinput
#endif
#define _etf2l_branding_editor_included

#include <sdktools>
#include <etf2l-branding/medal>
#include <etf2l-branding/store>
#include <etf2l-branding/entities>

#define EDITOR_ACCESS "sm_etf2l_branding"
#define EDITOR_FLAGS ADMFLAG_CONFIG
#define MARKER_INTERVAL 0.5
#define MARKER_SPRITE "materials/sprites/laserbeam.vmt"
// The cross's half size: a part of the medal's height, at least this.
#define MARKER_CROSS_MIN 4.0
#define MARKER_CROSS_SHARE 0.1
#define MARKER_ARROW_SHARE 0.6

static const int MOVE_STEPS[] = {1, 4, 16, 64};
static const int ROTATE_STEPS[] = {5, 15, 45, 90};
static const int HEIGHT_STEPS[] = {1, 5, 10, 25};

static int s_Selected[MAXPLAYERS + 1];
static int s_MoveStep[MAXPLAYERS + 1];
static int s_RotateStep[MAXPLAYERS + 1];
static int s_HeightStep[MAXPLAYERS + 1];
static int s_BeamSprite;

void Editor_OnMapStart() {
	s_BeamSprite = PrecacheModel(MARKER_SPRITE);
}

void Editor_ResetClient(int client) {
	s_Selected[client] = NO_MEDAL;
	s_MoveStep[client] = 2;
	s_RotateStep[client] = 1;
	s_HeightStep[client] = 2;
}

bool Editor_MayEdit(int client) {
	return CheckCommandAccess(client, EDITOR_ACCESS, EDITOR_FLAGS);
}

/**
 * The client's selected medal.
 *
 * @return           False when nothing is selected or the medal is gone,
 *                   deleted by another admin or by a reload.
 */
bool Editor_GetSelected(int client, Medal medal) {
	return s_Selected[client] != NO_MEDAL && Store_Find(s_Selected[client], medal);
}

void Editor_Select(int client, int id) {
	s_Selected[client] = id;
	Visibility_Update(client);
}

/**
 * Whether the client is editing: a branding panel is open. An editing admin
 * always sees the medals; the selection stays when the panels close, but
 * does not count.
 */
bool Editor_IsEditing(int client) {
	return ETF2L_IsPanelOpen(client);
}

int Editor_MoveStep(int client) {
	return MOVE_STEPS[s_MoveStep[client]];
}

int Editor_RotateStep(int client) {
	return ROTATE_STEPS[s_RotateStep[client]];
}

int Editor_HeightStep(int client) {
	return HEIGHT_STEPS[s_HeightStep[client]];
}

void Editor_CycleMoveStep(int client) {
	s_MoveStep[client] = (s_MoveStep[client] + 1) % sizeof(MOVE_STEPS);
}

void Editor_CycleRotateStep(int client) {
	s_RotateStep[client] = (s_RotateStep[client] + 1) % sizeof(ROTATE_STEPS);
}

void Editor_CycleHeightStep(int client) {
	s_HeightStep[client] = (s_HeightStep[client] + 1) % sizeof(HEIGHT_STEPS);
}

// ---------------------------------------------------------------- changes

/**
 * Saves a new or changed medal and respawns it and its mirror.
 *
 * @return           False when the store refused; the asker has been told.
 */
bool Editor_Apply(ETF2LAsker asker, const Medal medal) {
	Medal existing;
	bool exists = Store_Find(medal.id, existing);
	StoreResult result = Store_Put(medal);
	if (result != Store_Saved) {
		TellRefusal(asker, result, medal.shown ? (exists ? Wording_Changed : Wording_Shown) : Wording_Saved);
		return false;
	}
	Entities_RespawnWithMirror(medal.id);
	return true;
}

/**
 * Saves several new or changed medals at once and respawns every medal.
 */
bool Editor_ApplyAll(ETF2LAsker asker, ArrayList medals) {
	StoreResult result = Store_PutAll(medals);
	if (result != Store_Saved) {
		TellRefusal(asker, result, AreAllShown(medals) ? Wording_Shown : Wording_Saved);
		return false;
	}
	Entities_SpawnAll();
	return true;
}

/**
 * Deletes a medal and, for an original, its mirror.
 */
bool Editor_Delete(ETF2LAsker asker, int id) {
	int mirrorId = Store_MirrorOf(id);
	StoreResult result = Store_Remove(id);
	if (result != Store_Saved) {
		TellRefusal(asker, result, Wording_Saved);
		return false;
	}
	Entities_Remove(id);
	if (mirrorId != NO_MEDAL) {
		Entities_Remove(mirrorId);
	}
	int except = ETF2L_GetAskerClient(asker);
	DropSelection(id, except);
	DropSelection(mirrorId, except);
	return true;
}

/**
 * Saves a shown medal, or a shown mirror's original, and its mirror to the
 * map file with new numbers; the client of the asker keeps it selected.
 *
 * @param savedId    Set to the saved medal's number; its mirror's is the
 *                   one after it.
 * @return           False when the store refused; the asker has been told.
 */
bool Editor_SaveShown(ETF2LAsker asker, int id, int &savedId) {
	Medal medal;
	Store_Find(id, medal);
	int originalId = Medal_IsMirror(medal) ? medal.mirrorOf : id;
	int mirrorId = Store_MirrorOf(originalId);
	StoreResult result = Store_SaveShown(id, savedId);
	if (result != Store_Saved) {
		TellRefusal(asker, result, Wording_Saved);
		return false;
	}
	Entities_SpawnAll();
	int client = ETF2L_GetAskerClient(asker);
	if (client != 0) {
		Editor_Select(client, s_Selected[client] == mirrorId ? savedId + 1 : savedId);
	}
	MoveSelection(originalId, savedId);
	MoveSelection(mirrorId, savedId + 1);
	return true;
}

// Moves every admin's selection of a shown medal to its saved number, and
// tells those who did not save it.
static void MoveSelection(int shownId, int savedId) {
	if (shownId == NO_MEDAL) {
		return;
	}
	char shown[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(shownId, shown, sizeof(shown));
	char saved[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(savedId, saved, sizeof(saved));
	for (int client = 1; client <= MaxClients; client++) {
		if (s_Selected[client] != shownId) {
			continue;
		}
		Editor_Select(client, savedId);
		if (IsClientInGame(client)) {
			ETF2L_PrintToChat(client, "%t", "Selection saved", shown, saved);
		}
	}
}

static bool AreAllShown(ArrayList medals) {
	for (int index = 0; index < medals.Length; index++) {
		if (!medals.Get(index, Medal::shown)) {
			return false;
		}
	}
	return true;
}

// Drops every other admin's selection of a medal that is gone, and tells
// them.
static void DropSelection(int id, int except) {
	if (id == NO_MEDAL) {
		return;
	}
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(id, number, sizeof(number));
	for (int client = 1; client <= MaxClients; client++) {
		if (client == except || s_Selected[client] != id) {
			continue;
		}
		Editor_Select(client, NO_MEDAL);
		if (IsClientInGame(client)) {
			ETF2L_PrintToChat(client, "{warning}%t", "Selection deleted", number);
		}
	}
}

/**
 * Saves the symmetry override; every mirror moves with it.
 */
bool Editor_SetOverride(ETF2LAsker asker, const SymmetryOverride override) {
	StoreResult result = Store_SetOverride(override);
	if (result != Store_Saved) {
		TellRefusal(asker, result, Wording_Saved);
		return false;
	}
	Entities_SpawnAll();
	return true;
}

// How a refused change is called: a save, a medal that was to be shown, or
// a change of a shown medal.
enum RefusalWording {
	Wording_Saved = 0,
	Wording_Shown,
	Wording_Changed
}

// The phrases of a change that fails its checks, per RefusalWording: its
// entity origin out of range, or another reason.
static const char OUT_OF_RANGE_PHRASES[][] = {"Out of range", "Out of range not shown", "Out of range not changed"};
static const char INVALID_PHRASES[][] = {"Not saved invalid", "Not shown invalid", "Not changed invalid"};

static void TellRefusal(ETF2LAsker asker, StoreResult result, RefusalWording wording) {
	char path[PLATFORM_MAX_PATH];
	Store_Path(path, sizeof(path));
	char escapedPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(path, escapedPath, sizeof(escapedPath));
	switch (result) {
		case Store_FileChanged: {
			if (Editor_Reload()) {
				ETF2L_Answer(asker, "{warning}%t", "Not saved file changed", escapedPath);
			} else {
				TellFileBroken(asker, escapedPath, "Not saved file changed broken");
			}
		}
		case Store_FileBroken: {
			TellFileBroken(asker, escapedPath, "Not saved file broken");
		}
		case Store_WriteFailed: {
			ETF2L_Answer(asker, "{error}%t", "Not saved write failed", escapedPath);
		}
		case Store_Invalid: {
			TellInvalid(asker, wording);
		}
	}
}

static void TellFileBroken(ETF2LAsker asker, const char[] escapedPath, const char[] phrase) {
	char error[STORE_ERROR_LENGTH];
	Store_GetError(error, sizeof(error));
	char escapedError[STORE_ERROR_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(error, escapedError, sizeof(escapedError));
	ETF2L_Answer(asker, "{error}%t", phrase, escapedPath, escapedError);
}

static void TellInvalid(ETF2LAsker asker, RefusalWording wording) {
	StoreProblem problem;
	Store_GetRefusal(problem);
	if (problem.isOutOfRange) {
		char number[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(problem.medalId, number, sizeof(number));
		ETF2L_Answer(asker, "{error}%t", OUT_OF_RANGE_PHRASES[wording], number);
		return;
	}
	char escaped[STORE_ERROR_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(problem.text, escaped, sizeof(escaped));
	ETF2L_Answer(asker, "{error}%t", INVALID_PHRASES[wording], escaped);
}

/**
 * Reads the map file again and respawns the medals when it could be read.
 *
 * @return           False when the file has an error; the medals stay.
 */
bool Editor_Reload() {
	if (!Store_Reload()) {
		return false;
	}
	Entities_SpawnAll();
	return true;
}

/**
 * Reads the map file again and tells the asker how it went.
 */
void Editor_ReloadAndAnswer(ETF2LAsker asker) {
	bool loaded = Editor_Reload();
	char path[PLATFORM_MAX_PATH];
	Store_Path(path, sizeof(path));
	char escapedPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(path, escapedPath, sizeof(escapedPath));
	if (!loaded) {
		char error[STORE_ERROR_LENGTH];
		Store_GetError(error, sizeof(error));
		char escapedError[STORE_ERROR_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(error, escapedError, sizeof(escapedError));
		ETF2L_Answer(asker, "{error}%t", "Reload failed", escapedPath, escapedError);
		return;
	}
	ETF2L_Answer(asker, "%t", "Reloaded", Store_Count() - Store_CountShown(), escapedPath);
	int unplaced = Store_CountUnplaced();
	if (unplaced > 0) {
		ETF2L_Answer(asker, "{warning}%t", "Mirrors not shown", unplaced);
	}
}

// ----------------------------------------------------------------- marker

/**
 * Draws the selected medal's marker for the client while a branding panel
 * is open.
 */
void Editor_DrawMarker(int client) {
	Medal medal;
	if (!ETF2L_IsPanelOpen(client) || !Editor_GetSelected(client, medal) || !medal.placed) {
		return;
	}
	float cross = medal.height * MARKER_CROSS_SHARE;
	cross = cross > MARKER_CROSS_MIN ? cross : MARKER_CROSS_MIN;
	int white[4] = {255, 255, 255, 255};
	for (int axis = 0; axis < 3; axis++) {
		float start[3];
		start = medal.origin;
		float end[3];
		end = medal.origin;
		start[axis] -= cross;
		end[axis] += cross;
		SendBeam(client, start, end, white);
	}
	float front[3], up[3];
	GetAngleVectors(medal.angles, front, NULL_VECTOR, up);
	int green[4] = {64, 255, 64, 255};
	SendArrow(client, medal.origin, front, medal.height * MARKER_ARROW_SHARE, green);
	int blue[4] = {64, 128, 255, 255};
	SendArrow(client, medal.origin, up, medal.height * MARKER_ARROW_SHARE, blue);
}

static void SendArrow(int client, const float origin[3], const float direction[3], float length,
                      const int color[4]) {
	float end[3];
	end = direction;
	ScaleVector(end, length);
	AddVectors(origin, end, end);
	SendBeam(client, origin, end, color);
}

static void SendBeam(int client, const float start[3], const float end[3], const int color[4]) {
	TE_SetupBeamPoints(start, end, s_BeamSprite, 0, 0, 0, MARKER_INTERVAL + 0.1, 0.5, 0.5, 0, 0.0, color, 0);
	TE_SendToClient(client);
}
