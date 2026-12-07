/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What the ETF2L plugin configures of the messages, logs and panels of the
 * include, which every ETF2L plugin compiles in, besides the prefix
 * (branding.inc): the colors of the roles (configs/etf2l/colors.cfg, read at every map
 * start, which SourceMod also calls for a plugin loaded during a map; the
 * built-in colors until then), the log level (sm_etf2l_log_level) and the texts of the panels'
 * navigation keys, all read by the include through natives while this
 * plugin runs.
 */

#if defined _etf2l_style_included
#endinput
#endif
#define _etf2l_style_included

#define STYLE_COLORS_PATH "configs/etf2l/colors.cfg"

static ConVar s_CvarLogLevel;
// The colors of the roles by name, the built-in ones replaced by
// colors.cfg.
static StringMap s_RoleColors;

/**
 * Creates sm_etf2l_log_level and sets the built-in role colors.
 */
void Style_Init() {
	s_CvarLogLevel = CreateConVar("sm_etf2l_log_level", "info",
	                              "Lowest level of ETF2L log lines: debug, info, warning or error");
	s_CvarLogLevel.AddChangeHook(OnLogLevelChanged);
	s_RoleColors = new StringMap();
	SetBuiltInColors();
}

/**
 * Creates the natives of the role colors, the log level and the panel
 * labels.
 */
void Style_CreateNatives() {
	CreateNative("ETF2L_LookupRoleColor", Native_LookupRoleColor);
	CreateNative("ETF2L_GetLogLevel", Native_GetLogLevel);
	CreateNative("ETF2L_GetPanelLabel", Native_GetPanelLabel);
}

/**
 * Reads the colors again: the built-in ones, replaced by those colors.cfg
 * gives. A role the file does not know or a color that is no "RRGGBB" is
 * logged and left at its built-in color.
 */
void Style_LoadColors() {
	SetBuiltInColors();

	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), STYLE_COLORS_PATH);
	if (!FileExists(path)) {
		return;
	}
	KeyValues file = new KeyValues("Colors");
	if (!file.ImportFromFile(path)) {
		ETF2L_LogError("%s is no KeyValues file; the built-in colors hold", STYLE_COLORS_PATH);
		delete file;
		return;
	}
	if (file.GotoFirstSubKey(false)) {
		do {
			Style_ReadColor(file);
		} while (file.GotoNextKey(false));
	}
	delete file;
}

static void SetBuiltInColors() {
	s_RoleColors.Clear();
	for (int i = 0; i < ETF2L_GetRoleCount(); i++) {
		char role[ETF2L_ROLE_LENGTH];
		ETF2L_GetRoleAt(i, role, sizeof(role));
		char color[ETF2L_COLOR_LENGTH];
		ETF2L_GetDefaultRoleColor(role, color, sizeof(color));
		s_RoleColors.SetString(role, color);
	}
}

static void Style_ReadColor(KeyValues file) {
	char role[ETF2L_ROLE_LENGTH];
	file.GetSectionName(role, sizeof(role));
	char color[16];
	file.GetString(NULL_STRING, color, sizeof(color));
	// The file's text is logged as it is, not as codes.
	char shownRole[ETF2L_ROLE_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(role, shownRole, sizeof(shownRole));
	char builtIn[ETF2L_COLOR_LENGTH];
	if (!ETF2L_GetDefaultRoleColor(role, builtIn, sizeof(builtIn))) {
		ETF2L_LogError("%s: there is no role \"%s\"", STYLE_COLORS_PATH, shownRole);
		return;
	}
	int digits = color[0] == '#' ? 1 : 0;
	char hex[16];
	strcopy(hex, sizeof(hex), color[digits]);
	if (!ETF2L_IsHexColor(hex)) {
		char shownColor[sizeof(color) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(color, shownColor, sizeof(shownColor));
		ETF2L_LogError("%s: the color \"%s\" of \"%s\" is no RRGGBB", STYLE_COLORS_PATH, shownColor, shownRole);
		return;
	}
	s_RoleColors.SetString(role, hex);
}

static void OnLogLevelChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	ETF2LLogLevel level;
	if (!ETF2L_ParseLogLevel(newValue, level)) {
		char shownValue[64];
		ETF2L_Escape(newValue, shownValue, sizeof(shownValue));
		ETF2L_LogError("sm_etf2l_log_level \"%s\" is no level (debug, info, warning, error); info holds", shownValue);
	}
}

static any Native_LookupRoleColor(Handle plugin, int numParams) {
	char role[ETF2L_ROLE_LENGTH];
	GetNativeString(1, role, sizeof(role));
	char color[ETF2L_COLOR_LENGTH];
	if (!s_RoleColors.GetString(role, color, sizeof(color))) {
		return false;
	}
	SetNativeString(2, color, GetNativeCell(3));
	return true;
}

static any Native_GetLogLevel(Handle plugin, int numParams) {
	char name[16];
	s_CvarLogLevel.GetString(name, sizeof(name));
	ETF2LLogLevel level = ETF2LLog_Info;
	ETF2L_ParseLogLevel(name, level);
	return level;
}

static any Native_GetPanelLabel(Handle plugin, int numParams) {
	int client = GetNativeCell(1);
	if (client < 0 || client > MaxClients) {
		return ThrowNativeError(SP_ERROR_INDEX, "Invalid client index %d", client);
	}
	if (client != 0 && !IsClientConnected(client)) {
		return ThrowNativeError(SP_ERROR_NOT_FOUND, "Client %d is not connected", client);
	}
	int label = GetNativeCell(2);
	static char phrases[][] = {"Panel back", "Panel exit", "Panel previous", "Panel next"};
	if (label < 0 || label >= sizeof(phrases)) {
		return ThrowNativeError(SP_ERROR_PARAM, "Invalid panel label %d", label);
	}
	char text[64];
	FormatEx(text, sizeof(text), "%T", phrases[label], client);
	SetNativeString(3, text, GetNativeCell(4));
	return 0;
}
