/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The mode of the current map (5cp, koth, stopwatch, ...) and the name of its
 * ETF2L config in a format (6v6, 9v9). The mode is found in three steps:
 * names that the entities cannot tell (ultiduo, bball, tug of war), then the
 * map's entities, then the prefix of the map's name.
 */

#if defined _etf2l_configs_modes_included
#endinput
#endif
#define _etf2l_configs_modes_included

#define MODE_NAME_LENGTH 16
#define TEAM_RED         2
#define TEAM_BLU         3

/** The mode of a map, as ETF2L's configs name it. */
enum MapMode {
	MapMode_Unknown = 0,
	MapMode_5cp,
	MapMode_Koth,
	MapMode_Ctf,
	MapMode_Stopwatch,
	MapMode_Plr,
	MapMode_Tow,
	MapMode_Ultiduo, /**< no format: etf2l_ultiduo */
	MapMode_BBall,   /**< no format: etf2l_bball */
	MapMode_Passtime /**< no format: etf2l_passtime */
};

/** The part of an ETF2L config's name after the format, per MapMode. */
static char s_modeNames[][MODE_NAME_LENGTH] = {
	"", "5cp", "koth", "ctf", "stopwatch", "plr", "tow", "ultiduo", "bball", "passtime"
};

/** Whether a mode's ETF2L config has a format in its name, as etf2l_6v6_5cp has. */
stock bool Modes_HasFormat(MapMode mode) {
	return mode != MapMode_Ultiduo && mode != MapMode_BBall && mode != MapMode_Passtime;
}

/**
 * The name of a mode's ETF2L config, such as "etf2l_6v6_5cp" or
 * "etf2l_ultiduo"; a mode without a format ignores the format.
 *
 * @return          False for MapMode_Unknown.
 */
stock bool Modes_ConfigName(MapMode mode, const char[] format, char[] name, int maxlength) {
	if (mode == MapMode_Unknown) {
		return false;
	}
	if (Modes_HasFormat(mode)) {
		FormatEx(name, maxlength, "etf2l_%s_%s", format, s_modeNames[mode]);
	} else {
		FormatEx(name, maxlength, "etf2l_%s", s_modeNames[mode]);
	}
	return true;
}

/** The mode of the map being played. Needs its entities: call it from OnConfigsExecuted on. */
stock MapMode Modes_Detect() {
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	GetMapDisplayName(map, map, sizeof(map));

	MapMode mode = ModeByName(map);
	if (mode != MapMode_Unknown) {
		return mode;
	}
	mode = ModeByEntities();
	if (mode != MapMode_Unknown) {
		return mode;
	}
	return ModeByPrefix(map);
}

/** The modes whose maps look like koth or ctf maps to the entities. */
static MapMode ModeByName(const char[] map) {
	if (HasPrefix(map, "ultiduo_") || HasPrefix(map, "koth_ultiduo")) {
		return MapMode_Ultiduo;
	}
	if (HasPrefix(map, "bball_") || HasPrefix(map, "ctf_bball") || HasPrefix(map, "ctf_ballin")) {
		return MapMode_BBall;
	}
	if (HasPrefix(map, "tow_")) {
		return MapMode_Tow;
	}
	return MapMode_Unknown;
}

static MapMode ModeByEntities() {
	if (HasEntity("passtime_logic")) {
		return MapMode_Passtime;
	}
	if (HasEntity("tf_logic_koth")) {
		return MapMode_Koth;
	}
	if (HasEntity("item_teamflag")) {
		return MapMode_Ctf;
	}
	if (HasEntity("tf_logic_multiple_escort")) {
		return MapMode_Plr;
	}
	if (HasEntity("team_train_watcher")) {
		return MapMode_Stopwatch;
	}
	return ModeByControlPoints();
}

/** 5cp when both teams own points at the start, stopwatch (attack/defend) when one team owns them. */
static MapMode ModeByControlPoints() {
	bool redOwns = false;
	bool bluOwns = false;
	int entity = -1;
	while ((entity = FindEntityByClassname(entity, "team_control_point")) != -1) {
		int owner = GetEntProp(entity, Prop_Data, "m_iDefaultOwner");
		redOwns = redOwns || owner == TEAM_RED;
		bluOwns = bluOwns || owner == TEAM_BLU;
	}
	if (redOwns && bluOwns) {
		return MapMode_5cp;
	}
	if (redOwns || bluOwns) {
		return MapMode_Stopwatch;
	}
	return MapMode_Unknown;
}

static MapMode ModeByPrefix(const char[] map) {
	if (HasPrefix(map, "cp_")) {
		return MapMode_5cp;
	}
	if (HasPrefix(map, "koth_")) {
		return MapMode_Koth;
	}
	if (HasPrefix(map, "ctf_")) {
		return MapMode_Ctf;
	}
	if (HasPrefix(map, "plr_")) {
		return MapMode_Plr;
	}
	if (HasPrefix(map, "pl_")) {
		return MapMode_Stopwatch;
	}
	return MapMode_Unknown;
}

static bool HasEntity(const char[] classname) {
	return FindEntityByClassname(-1, classname) != -1;
}

static bool HasPrefix(const char[] text, const char[] prefix) {
	return strncmp(text, prefix, strlen(prefix), false) == 0;
}
