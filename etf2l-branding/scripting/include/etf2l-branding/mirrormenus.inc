/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The mirror panels, ETF2L panels: the map's symmetry and its override,
 * mirroring every medal at once or one at a time, and the panel of a
 * selected mirror. A mirror follows its original, so it is not edited
 * itself: its panel leads to the original, unlinks it into a medal of its
 * own or deletes it. Adapted from tf2-worldtext's mirror menus.
 */

#if defined _etf2l_branding_mirrormenus_included
#endinput
#endif
#define _etf2l_branding_mirrormenus_included

#include <etf2l-branding/medal>
#include <etf2l-branding/store>
#include <etf2l-branding/symmetry>
#include <etf2l-branding/mirrors>
#include <etf2l-branding/editor>

#define PANEL_SYMMETRY "symmetry"
#define PANEL_MIRROR_ALL "mirrorall"
#define PANEL_MIRROR "mirror"

enum MirrorPlan {
	Plan_Create = 0,
	Plan_HasMirror,    // the medal is a mirror or has one already
	Plan_OnCenterLine, // the mirror would cover the original
	Plan_LikeExists    // a medal of the same look is already there
}

// What mirroring every medal would do.
enum struct MirrorPlanCounts {
	int created;
	int onCenterLine;
	int likeExists;
}

// --------------------------------------------------------------- planning

// Whether the original gets a mirror, which comes back placed in mirror.
// likeId names the medal already at the mirror's place.
static MirrorPlan PlanMirror(const Medal original, const Symmetry symmetry, Medal mirror, int &likeId) {
	if (Medal_IsMirror(original) || Store_MirrorOf(original.id) != NO_MEDAL) {
		return Plan_HasMirror;
	}
	Mirrors_Place(original, symmetry, mirror);
	if (Mirrors_OverlapsOriginal(original, mirror)) {
		return Plan_OnCenterLine;
	}
	for (int index = 0; index < Store_Count(); index++) {
		Medal other;
		Store_GetAt(index, other);
		if (Mirrors_IsLike(mirror, other)) {
			likeId = other.id;
			return Plan_LikeExists;
		}
	}
	return Plan_Create;
}

// The new mirrors for every medal that gets one, with fresh numbers; the
// mirror of a shown medal is shown too.
static void PlanAllMirrors(const Symmetry symmetry, ArrayList additions, MirrorPlanCounts counts) {
	int nextSaved = Store_NewId(false);
	int nextShown = Store_NewId(true);
	for (int index = 0; index < Store_Count(); index++) {
		Medal original;
		Store_GetAt(index, original);
		Medal mirror;
		int likeId;
		switch (PlanMirror(original, symmetry, mirror, likeId)) {
			case Plan_Create: {
				Medal_InitMirror(mirror, original.shown ? nextShown++ : nextSaved++, original.id);
				additions.PushArray(mirror);
				counts.created++;
			}
			case Plan_OnCenterLine: {
				counts.onCenterLine++;
			}
			case Plan_LikeExists: {
				counts.likeExists++;
			}
		}
	}
}

// --------------------------------------------------------------- symmetry

/**
 * The symmetry mirrors are placed with, in the client's language.
 */
void MirrorMenus_DescribeInUse(int client, char[] buffer, int maxlength) {
	Symmetry symmetry;
	if (!Store_GetSymmetry(symmetry)) {
		FormatEx(buffer, maxlength, "%T", "Symmetry in use none", client);
		return;
	}
	Symmetry_Describe(client, symmetry, buffer, maxlength);
}

void MirrorMenus_ShowSymmetry(int client) {
	char detected[SYMMETRY_DESCRIPTION_LENGTH];
	Symmetry_DescribeDetection(client, detected, sizeof(detected));
	char inUse[SYMMETRY_DESCRIPTION_LENGTH];
	MirrorMenus_DescribeInUse(client, inUse, sizeof(inUse));
	SymmetryOverride override;
	Store_GetOverride(override);

	ETF2LPanel panel = new ETF2LPanel(PANEL_SYMMETRY, Panel_OnSymmetry);
	panel.SetTitle("%T", "Symmetry title", client);
	panel.AddText("%T", "Symmetry detected", client, detected);
	panel.AddText("%T", "Symmetry in use", client, inUse);
	panel.AddText(" ");
	Menus_AddItem(panel, "all", false, "%T", "Mirror all", client);
	char type[16];
	if (override.type == Symmetry_None) {
		FormatEx(type, sizeof(type), "%T", "Symmetry auto", client);
	} else {
		Symmetry_TypeName(override.type, type, sizeof(type));
	}
	Menus_AddItem(panel, "type", false, "%T", "Symmetry type", client, type);
	if (override.hasCenter) {
		char x[NUMBER_LENGTH];
		Numbers_Format(override.center[0], x, sizeof(x));
		char y[NUMBER_LENGTH];
		Numbers_Format(override.center[1], y, sizeof(y));
		Menus_AddItem(panel, "center", false, "%T", "Center set", client, x, y);
	} else {
		Menus_AddItem(panel, "center", false, "%T", "Center auto", client);
	}
	panel.OnBack(Panel_OnSymmetryBack);
	Menus_Show(panel, client);
}

static void Panel_OnSymmetryBack(int client, const char[] panelId) {
	Menus_ShowMedals(client);
}

static void Panel_OnSymmetry(int client, const char[] panelId, const char[] itemId) {
	if (StrEqual(itemId, "all")) {
		ShowMirrorAll(client);
		return;
	}
	SymmetryOverride override;
	Store_GetOverride(override);
	if (StrEqual(itemId, "type")) {
		// auto, point, flip_x, flip_y and back to auto
		override.type = view_as<SymmetryType>((view_as<int>(override.type) + 1) % SYMMETRY_TYPE_COUNT);
	} else {
		override.hasCenter = !override.hasCenter;
		float position[3];
		GetClientAbsOrigin(client, position);
		override.center[0] = float(RoundToNearest(position[0]));
		override.center[1] = float(RoundToNearest(position[1]));
	}
	ETF2LAsker asker;
	Menus_AskerOf(client, asker);
	Editor_SetOverride(asker, override);
	MirrorMenus_ShowSymmetry(client);
}

// ------------------------------------------------------------- mirror all

static void ShowMirrorAll(int client) {
	Symmetry symmetry;
	if (!Store_GetSymmetry(symmetry)) {
		ETF2L_PrintToChat(client, "{warning}%t", "No symmetry");
		MirrorMenus_ShowSymmetry(client);
		return;
	}
	ArrayList additions = new ArrayList(sizeof(Medal));
	MirrorPlanCounts counts;
	PlanAllMirrors(symmetry, additions, counts);
	delete additions;

	char description[SYMMETRY_DESCRIPTION_LENGTH];
	Symmetry_Describe(client, symmetry, description, sizeof(description));
	ETF2LPanel panel = new ETF2LPanel(PANEL_MIRROR_ALL, Panel_OnMirrorAll);
	panel.SetTitle("%T", "Mirror all title", client, description);
	panel.AddText("%T", "Mirror all new", client, counts.created);
	panel.AddText("%T", "Mirror all skipped", client, counts.onCenterLine, counts.likeExists);
	panel.AddText(" ");
	Menus_AddItem(panel, "no", false, "%T", "Mirror all no", client);
	Menus_AddItem(panel, "yes", counts.created == 0, "%T", "Mirror all yes", client);
	panel.OnBack(Panel_OnMirrorAllBack);
	Menus_Show(panel, client);
}

static void Panel_OnMirrorAllBack(int client, const char[] panelId) {
	MirrorMenus_ShowSymmetry(client);
}

static void Panel_OnMirrorAll(int client, const char[] panelId, const char[] itemId) {
	if (StrEqual(itemId, "yes")) {
		MirrorAll(client);
	}
	MirrorMenus_ShowSymmetry(client);
}

// Plans again, since the medals may have changed while the panel was open.
static void MirrorAll(int client) {
	Symmetry symmetry;
	if (!Store_GetSymmetry(symmetry)) {
		ETF2L_PrintToChat(client, "{warning}%t", "No symmetry");
		return;
	}
	ArrayList additions = new ArrayList(sizeof(Medal));
	MirrorPlanCounts counts;
	PlanAllMirrors(symmetry, additions, counts);
	ETF2LAsker asker;
	Menus_AskerOf(client, asker);
	if (additions.Length == 0) {
		ETF2L_PrintToChat(client, "%t", "Mirrored none");
	} else if (Editor_ApplyAll(asker, additions)) {
		ETF2L_PrintToChat(client, "%t", "Mirrored all", additions.Length);
	}
	delete additions;
}

// ------------------------------------------------------------ one mirror

/**
 * Gives the selected original a mirror and selects it.
 */
void MirrorMenus_CreateMirror(int client) {
	Medal original;
	if (!Menus_RequireSelected(client, original)) {
		return;
	}
	Symmetry symmetry;
	if (!Store_GetSymmetry(symmetry)) {
		ETF2L_PrintToChat(client, "{warning}%t", "No symmetry");
		EditMenus_Show(client);
		return;
	}
	Medal mirror;
	int likeId;
	switch (PlanMirror(original, symmetry, mirror, likeId)) {
		case Plan_Create: {
			Medal_InitMirror(mirror, Store_NewId(original.shown), original.id);
			ETF2LAsker asker;
			Menus_AskerOf(client, asker);
			if (Editor_Apply(asker, mirror)) {
				Editor_Select(client, mirror.id);
				PrintNumbered(client, "Mirrored", mirror.id);
			}
		}
		case Plan_HasMirror: {
			PrintNumbered(client, "Has mirror", original.id, true);
		}
		case Plan_OnCenterLine: {
			ETF2L_PrintToChat(client, "{warning}%t", "Mirror overlaps");
		}
		case Plan_LikeExists: {
			PrintNumbered(client, "Mirror like exists", likeId, true);
		}
	}
	EditMenus_Show(client);
}

// Prints a phrase that takes a medal's number to the client's chat, as a
// warning when it says why nothing was done.
static void PrintNumbered(int client, const char[] phrase, int id, bool isWarning = false) {
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(id, number, sizeof(number));
	ETF2L_PrintToChat(client, isWarning ? "{warning}%t" : "%t", phrase, number);
}

// ------------------------------------------------------------ mirror panel

/**
 * The panel of a selected mirror.
 */
void MirrorMenus_ShowMirror(int client, const Medal mirror) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_MIRROR, Panel_OnMirror);
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(mirror.id, number, sizeof(number));
	char original[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(mirror.mirrorOf, original, sizeof(original));
	panel.SetTitle("%T", "Mirror title", client, number, original);
	char label[MEDAL_LABEL_LENGTH];
	Medal_Label(mirror, label, sizeof(label));
	if (mirror.placed) {
		panel.AddText("%s", label);
	}
	if (mirror.shown) {
		panel.AddText("%T", "Not saved line", client);
	}
	panel.AddText("%T", mirror.placed ? "Mirror follows" : "Mirror not shown", client);
	panel.AddText(" ");
	Menus_AddItem(panel, "original", false, "%T", "Edit original", client, original);
	Menus_AddItem(panel, "unlink", !mirror.placed, "%T", "Unlink", client);
	Menus_AddItem(panel, "delete", false, "%T", "Delete mirror", client);
	if (mirror.shown) {
		Menus_AddItem(panel, "save", false, "%T", "Save to file", client);
	}
	panel.OnBack(Panel_OnMirrorBack);
	Menus_Show(panel, client);
}

static void Panel_OnMirrorBack(int client, const char[] panelId) {
	Menus_ShowMedals(client);
}

static void Panel_OnMirror(int client, const char[] panelId, const char[] itemId) {
	Medal mirror;
	if (!Menus_RequireSelected(client, mirror)) {
		return;
	}
	if (StrEqual(itemId, "original")) {
		Editor_Select(client, mirror.mirrorOf);
		EditMenus_Show(client);
	} else if (StrEqual(itemId, "unlink")) {
		Unlink(client, mirror);
	} else if (StrEqual(itemId, "delete")) {
		EditMenus_ShowDelete(client);
	} else if (StrEqual(itemId, "save")) {
		EditMenus_SaveShown(client);
	}
}

// The mirror keeps where and how it is shown, as a medal of its own.
static void Unlink(int client, Medal mirror) {
	if (!Medal_IsMirror(mirror) || !mirror.placed) {
		EditMenus_Show(client);
		return;
	}
	int originalId = mirror.mirrorOf;
	mirror.mirrorOf = NO_MEDAL;
	ETF2LAsker asker;
	Menus_AskerOf(client, asker);
	if (Editor_Apply(asker, mirror)) {
		char number[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(mirror.id, number, sizeof(number));
		char original[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(originalId, original, sizeof(original));
		ETF2L_PrintToChat(client, "%t", "Unlinked", number, original);
	}
	EditMenus_Show(client);
}
