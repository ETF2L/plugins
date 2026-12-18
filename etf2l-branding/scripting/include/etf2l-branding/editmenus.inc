/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The edit panels of the selected medal, ETF2L panels: move, rotate,
 * height, style and paint, duplicate at aim, its mirror, and delete with a
 * confirmation. A selected mirror gets the mirror panel instead
 * (mirrormenus.inc). Each panel shows itself again after a change; its 0
 * goes back to the edit panel, the edit panel's to the medals panel.
 */

#if defined _etf2l_branding_editmenus_included
#endinput
#endif
#define _etf2l_branding_editmenus_included

#include <etf2l-branding/catalog>
#include <etf2l-branding/medal>
#include <etf2l-branding/store>
#include <etf2l-branding/geometry>
#include <etf2l-branding/editor>

#define PANEL_EDIT "edit"
#define PANEL_MOVE "move"
#define PANEL_ROTATE "rotate"
#define PANEL_HEIGHT "height"
#define PANEL_STYLE "style"
#define PANEL_PAINT "paint"
#define PANEL_DELETE "delete"

static const int HEIGHT_PRESETS[] = {25, 50, 100, 200};

/**
 * Shows the edit panel of the client's selected medal.
 */
void EditMenus_Show(int client) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	if (Medal_IsMirror(medal)) {
		MirrorMenus_ShowMirror(client, medal);
		return;
	}
	Look look;
	Catalog_GetLook(medal.look, look);
	ArrayList styles = Catalog_ListLookStyles(medal.look);
	bool hasStyles = styles.Length > 1;
	delete styles;

	ETF2LPanel panel = new ETF2LPanel(PANEL_EDIT, Panel_OnEdit);
	AddTitle(panel, client, medal, "Edit title");
	if (medal.shown) {
		Menus_AddItem(panel, "save", false, "%T", "Save to file", client);
	}
	Menus_AddItem(panel, "move", false, "%T", "Move", client);
	Menus_AddItem(panel, "rotate", false, "%T", "Rotate", client);
	Menus_AddItem(panel, "height", false, "%T", "Height", client);
	Menus_AddItem(panel, "style", !hasStyles, "%T", "Style", client);
	Menus_AddItem(panel, "paint", !look.paintable, "%T", "Paint", client);
	Menus_AddItem(panel, "duplicate", false, "%T", "Duplicate at aim", client);
	int mirrorId = Store_MirrorOf(medal.id);
	if (mirrorId == NO_MEDAL) {
		Menus_AddItem(panel, "mirror", false, "%T", "Create mirror", client);
	} else {
		char number[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(mirrorId, number, sizeof(number));
		Menus_AddItem(panel, "mirrored", false, "%T", "Select mirror", client, number);
	}
	Menus_AddItem(panel, "delete", false, "%T", "Delete", client);
	panel.OnBack(Panel_OnEditBack);
	Menus_Show(panel, client);
}

// The title of an edit panel: its heading with the medal's number, what
// the medal is, whether it is not saved, its height and its paint.
static void AddTitle(ETF2LPanel panel, int client, const Medal medal, const char[] heading) {
	char label[MEDAL_LABEL_LENGTH];
	Medal_Label(medal, label, sizeof(label));
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(medal.id, number, sizeof(number));
	panel.SetTitle("%T", heading, client, number);
	panel.AddText("%s", label);
	if (medal.shown) {
		panel.AddText("%T", "Not saved line", client);
	}
	char height[NUMBER_LENGTH];
	Numbers_Format(medal.height, height, sizeof(height));
	char paint[PAINT_NAME_LENGTH];
	PaintName(client, medal.paint, paint, sizeof(paint));
	panel.AddText("%T", "Height and paint", client, height, paint);
	panel.AddText(" ");
}

static void PaintName(int client, int item, char[] name, int maxlength) {
	int index = Catalog_FindPaint(item);
	if (item == NO_PAINT || index == -1) {
		FormatEx(name, maxlength, "%T", "No paint", client);
		return;
	}
	Paint paint;
	Catalog_GetPaint(index, paint);
	Catalog_PaintName(client, paint, name, maxlength);
}

static void Panel_OnEditBack(int client, const char[] panelId) {
	Menus_ShowMedals(client);
}

static void Panel_OnEdit(int client, const char[] panelId, const char[] itemId) {
	if (StrEqual(itemId, "save")) {
		EditMenus_SaveShown(client);
	} else if (StrEqual(itemId, "move")) {
		ShowMove(client);
	} else if (StrEqual(itemId, "rotate")) {
		ShowRotate(client);
	} else if (StrEqual(itemId, "height")) {
		ShowHeight(client);
	} else if (StrEqual(itemId, "style")) {
		ShowStyle(client);
	} else if (StrEqual(itemId, "paint")) {
		ShowPaint(client);
	} else if (StrEqual(itemId, "duplicate")) {
		DuplicateAtAim(client);
	} else if (StrEqual(itemId, "mirror")) {
		MirrorMenus_CreateMirror(client);
	} else if (StrEqual(itemId, "mirrored")) {
		Medal medal;
		if (Menus_RequireSelected(client, medal)) {
			Editor_Select(client, Store_MirrorOf(medal.id));
			EditMenus_Show(client);
		}
	} else if (StrEqual(itemId, "delete")) {
		EditMenus_ShowDelete(client);
	}
}

/**
 * Saves the client's selected shown medal, or the original of a shown
 * mirror, with its mirror to the map file, and shows the saved one.
 */
void EditMenus_SaveShown(int client) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	if (!medal.shown) {
		EditMenus_Show(client);
		return;
	}
	ETF2LAsker asker;
	Menus_AskerOf(client, asker);
	int savedId;
	if (Editor_SaveShown(asker, medal.id, savedId)) {
		char number[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(Medal_IsMirror(medal) ? medal.mirrorOf : medal.id, number, sizeof(number));
		char saved[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(savedId, saved, sizeof(saved));
		ETF2L_PrintToChat(client, "%t", "Saved to file", number, saved);
	}
	EditMenus_Show(client);
}

// A copy of the selected medal at the aim, of its kind (saved or shown);
// the copy of a mirror is a medal of its own.
static void DuplicateAtAim(int client) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	medal.id = Store_NewId(medal.shown);
	medal.mirrorOf = NO_MEDAL;
	if (!Geometry_PlaceAtAim(client, medal.look, medal.height, medal.origin, medal.angles)) {
		ETF2L_PrintToChat(client, "{warning}%t", "Aim at a surface");
		EditMenus_Show(client);
		return;
	}
	ETF2LAsker asker;
	Menus_AskerOf(client, asker);
	if (Editor_Apply(asker, medal)) {
		Editor_Select(client, medal.id);
		char number[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(medal.id, number, sizeof(number));
		ETF2L_PrintToChat(client, "%t", "Duplicated", number);
	}
	EditMenus_Show(client);
}

// Saves the changed selected medal for the client.
static void Apply(int client, const Medal medal) {
	ETF2LAsker asker;
	Menus_AskerOf(client, asker);
	Editor_Apply(asker, medal);
}

// Back to the edit panel from its subpanels.
static void Panel_OnSubpanelBack(int client, const char[] panelId) {
	EditMenus_Show(client);
}

// ------------------------------------------------------------------ move

static void ShowMove(int client) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	ETF2LPanel panel = new ETF2LPanel(PANEL_MOVE, Panel_OnMove);
	AddTitle(panel, client, medal, "Move title");
	panel.AddText("%T", "Directions follow view", client);
	Menus_AddItem(panel, "aim", false, "%T", "Move to aim", client);
	Menus_AddItem(panel, "forward", false, "%T", "Forward", client);
	Menus_AddItem(panel, "backward", false, "%T", "Backward", client);
	Menus_AddItem(panel, "left", false, "%T", "Left", client);
	Menus_AddItem(panel, "right", false, "%T", "Right", client);
	Menus_AddItem(panel, "up", false, "%T", "Up", client);
	Menus_AddItem(panel, "down", false, "%T", "Down", client);
	Menus_AddItem(panel, "step", false, "%T", "Move step", client, Editor_MoveStep(client));
	panel.OnBack(Panel_OnSubpanelBack);
	Menus_Show(panel, client);
}

static void Panel_OnMove(int client, const char[] panelId, const char[] itemId) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	if (StrEqual(itemId, "step")) {
		Editor_CycleMoveStep(client);
	} else if (StrEqual(itemId, "aim")) {
		MoveToAim(client, medal);
	} else {
		float offset[3];
		Geometry_MoveVector(client, MoveDirectionNamed(itemId), offset);
		ScaleVector(offset, float(Editor_MoveStep(client)));
		AddVectors(medal.origin, offset, medal.origin);
		Apply(client, medal);
	}
	ShowMove(client);
}

// Moves the medal to where a new one would go at the aim.
static void MoveToAim(int client, Medal medal) {
	if (!Geometry_PlaceAtAim(client, medal.look, medal.height, medal.origin, medal.angles)) {
		ETF2L_PrintToChat(client, "{warning}%t", "Aim at a surface");
		return;
	}
	Apply(client, medal);
}

static MoveDirection MoveDirectionNamed(const char[] name) {
	static const char names[][] = {"forward", "backward", "left", "right", "up", "down"};
	for (int index = 0; index < sizeof(names); index++) {
		if (StrEqual(name, names[index])) {
			return view_as<MoveDirection>(index);
		}
	}
	ThrowError("Unknown move direction \"%s\"", name);
	return Move_Up;
}

// ---------------------------------------------------------------- rotate

static void ShowRotate(int client) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	ETF2LPanel panel = new ETF2LPanel(PANEL_ROTATE, Panel_OnRotate);
	AddTitle(panel, client, medal, "Rotate title");
	char angles[VECTOR_TEXT_LENGTH];
	Numbers_FormatVector(medal.angles, angles, sizeof(angles));
	panel.AddText("%T", "Angles", client, angles);
	Menus_AddItem(panel, "face", false, "%T", "Face aimed surface", client);
	Menus_AddItem(panel, "yaw+", false, "%T", "Turn left", client);
	Menus_AddItem(panel, "yaw-", false, "%T", "Turn right", client);
	Menus_AddItem(panel, "pitch+", false, "%T", "Pitch forward", client);
	Menus_AddItem(panel, "pitch-", false, "%T", "Pitch back", client);
	Menus_AddItem(panel, "roll+", false, "%T", "Roll right", client);
	Menus_AddItem(panel, "roll-", false, "%T", "Roll left", client);
	Menus_AddItem(panel, "step", false, "%T", "Rotate step", client, Editor_RotateStep(client));
	panel.OnBack(Panel_OnSubpanelBack);
	Menus_Show(panel, client);
}

static void Panel_OnRotate(int client, const char[] panelId, const char[] itemId) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	if (StrEqual(itemId, "step")) {
		Editor_CycleRotateStep(client);
	} else if (StrEqual(itemId, "face")) {
		FaceAimedSurface(client, medal);
	} else {
		int axis = StrContains(itemId, "pitch") == 0 ? 0 : (StrContains(itemId, "yaw") == 0 ? 1 : 2);
		float sign = itemId[strlen(itemId) - 1] == '+' ? 1.0 : -1.0;
		medal.angles[axis] = Geometry_WrapDegrees(medal.angles[axis] + sign * float(Editor_RotateStep(client)));
		Apply(client, medal);
	}
	ShowRotate(client);
}

// Turns the medal as a new one at the aim would be turned, where it is.
static void FaceAimedSurface(int client, Medal medal) {
	float unusedOrigin[3];
	if (!Geometry_PlaceAtAim(client, medal.look, medal.height, unusedOrigin, medal.angles)) {
		ETF2L_PrintToChat(client, "{warning}%t", "Aim at a surface");
		return;
	}
	Apply(client, medal);
}

// ---------------------------------------------------------------- height

static void ShowHeight(int client) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	int step = Editor_HeightStep(client);
	ETF2LPanel panel = new ETF2LPanel(PANEL_HEIGHT, Panel_OnHeight);
	AddTitle(panel, client, medal, "Height title");
	Menus_AddItem(panel, "taller", medal.height + float(step) > MEDAL_HEIGHT_MAX, "%T", "Taller", client, step);
	Menus_AddItem(panel, "shorter", medal.height - float(step) < MEDAL_HEIGHT_MIN, "%T", "Shorter", client, step);
	Menus_AddItem(panel, "step", false, "%T", "Height step", client, step);
	for (int index = 0; index < sizeof(HEIGHT_PRESETS); index++) {
		char id[ITEM_ID_LENGTH];
		IntToString(HEIGHT_PRESETS[index], id, sizeof(id));
		Menus_AddItem(panel, id, false, "%T", "Height preset", client, HEIGHT_PRESETS[index]);
	}
	panel.OnBack(Panel_OnSubpanelBack);
	Menus_Show(panel, client);
}

static void Panel_OnHeight(int client, const char[] panelId, const char[] itemId) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	float step = float(Editor_HeightStep(client));
	if (StrEqual(itemId, "step")) {
		Editor_CycleHeightStep(client);
		ShowHeight(client);
		return;
	}
	if (StrEqual(itemId, "taller")) {
		medal.height += step;
	} else if (StrEqual(itemId, "shorter")) {
		medal.height -= step;
	} else {
		medal.height = float(StringToInt(itemId));
	}
	char error[128];
	if (Medal_CheckHeight(medal.height, error, sizeof(error))) {
		Apply(client, medal);
	}
	ShowHeight(client);
}

// ----------------------------------------------------------------- style

static void ShowStyle(int client) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	ETF2LPanel panel = new ETF2LPanel(PANEL_STYLE, Panel_OnStyle);
	AddTitle(panel, client, medal, "Style title");
	ArrayList styles = Catalog_ListLookStyles(medal.look);
	for (int index = 0; index < styles.Length; index++) {
		int styleIndex = styles.Get(index);
		char id[ITEM_ID_LENGTH];
		IntToString(styleIndex, id, sizeof(id));
		Medal styled;
		styled = medal;
		styled.style = styleIndex;
		char label[MEDAL_LABEL_LENGTH];
		Medal_Label(styled, label, sizeof(label));
		AddChoice(panel, client, id, label, styleIndex == medal.style);
	}
	delete styles;
	panel.OnBack(Panel_OnSubpanelBack);
	Menus_Show(panel, client);
}

// An item of a choice, the current one marked.
static void AddChoice(ETF2LPanel panel, int client, const char[] id, const char[] label, bool isCurrent) {
	if (isCurrent) {
		Menus_AddItem(panel, id, false, "%T", "Current choice", client, label);
		return;
	}
	panel.AddItem(id, label);
}

static void Panel_OnStyle(int client, const char[] panelId, const char[] itemId) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	int styleIndex = StringToInt(itemId);
	Style style;
	Catalog_GetStyle(styleIndex, style);
	if (style.look == medal.look) {
		medal.style = styleIndex;
		Apply(client, medal);
	}
	ShowStyle(client);
}

// ----------------------------------------------------------------- paint

static void ShowPaint(int client) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	ETF2LPanel panel = new ETF2LPanel(PANEL_PAINT, Panel_OnPaint);
	AddTitle(panel, client, medal, "Paint title");
	char none[PANEL_LINE_LENGTH];
	FormatEx(none, sizeof(none), "%T", "No paint", client);
	AddChoice(panel, client, "0", none, medal.paint == NO_PAINT);
	for (int index = 0; index < Catalog_PaintCount(); index++) {
		Paint paint;
		Catalog_GetPaint(index, paint);
		char id[ITEM_ID_LENGTH];
		IntToString(paint.item, id, sizeof(id));
		char name[PAINT_NAME_LENGTH];
		Catalog_PaintName(client, paint, name, sizeof(name));
		AddChoice(panel, client, id, name, paint.item == medal.paint);
	}
	panel.OnBack(Panel_OnSubpanelBack);
	Menus_Show(panel, client);
}

static void Panel_OnPaint(int client, const char[] panelId, const char[] itemId) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	medal.paint = StringToInt(itemId);
	char error[128];
	if (Medal_CheckPaint(medal.look, medal.paint, error, sizeof(error))) {
		Apply(client, medal);
	}
	EditMenus_Show(client);
}

// ---------------------------------------------------------------- delete

/**
 * Asks whether to delete the selected medal; deleting an original deletes
 * its mirror too.
 */
void EditMenus_ShowDelete(int client) {
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	char label[MEDAL_LABEL_LENGTH];
	Medal_Label(medal, label, sizeof(label));
	int mirrorId = Store_MirrorOf(medal.id);
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(medal.id, number, sizeof(number));
	ETF2LPanel panel = new ETF2LPanel(PANEL_DELETE, Panel_OnDelete);
	if (mirrorId == NO_MEDAL) {
		panel.SetTitle("%T", "Delete title", client, number);
	} else {
		char mirrorNumber[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(mirrorId, mirrorNumber, sizeof(mirrorNumber));
		panel.SetTitle("%T", "Delete title with mirror", client, number, mirrorNumber);
	}
	panel.AddText("%s", label);
	panel.AddText("%T", "Cannot be undone", client);
	panel.AddText(" ");
	Menus_AddItem(panel, "no", false, "%T", "Delete no", client);
	Menus_AddItem(panel, "yes", false, "%T", "Delete yes", client);
	panel.OnBack(Panel_OnSubpanelBack);
	Menus_Show(panel, client);
}

static void Panel_OnDelete(int client, const char[] panelId, const char[] itemId) {
	if (!StrEqual(itemId, "yes")) {
		EditMenus_Show(client);
		return;
	}
	Medal medal;
	if (!Menus_RequireSelected(client, medal)) {
		return;
	}
	int mirrorId = Store_MirrorOf(medal.id);
	ETF2LAsker asker;
	Menus_AskerOf(client, asker);
	if (Editor_Delete(asker, medal.id)) {
		Editor_Select(client, NO_MEDAL);
		char number[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(medal.id, number, sizeof(number));
		if (mirrorId == NO_MEDAL) {
			ETF2L_PrintToChat(client, "%t", "Deleted", number);
		} else {
			char mirrorNumber[MEDAL_NUMBER_LENGTH];
			Medal_FormatNumber(mirrorId, mirrorNumber, sizeof(mirrorNumber));
			ETF2L_PrintToChat(client, "%t", "Deleted with mirror", number, mirrorNumber);
		}
	}
	Menus_ShowMedals(client);
}
