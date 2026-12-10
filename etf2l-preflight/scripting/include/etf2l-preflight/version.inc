/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Plugin versions and the conditions the list of required plugins
 * (plugins.inc) sets on them, such as ">=1.16.0" or "<2.0.0". The
 * operators are >=, >, <=, < and =. Versions are compared by their numbers
 * between dots, up to four ("1.16" is "1.16.0.0"); what follows a number,
 * as in "1.2.3-beta", is not looked at. A version that does not start with
 * a number meets no condition.
 */

#if defined _etf2l_preflight_version_included
#endinput
#endif
#define _etf2l_preflight_version_included

#define VERSION_PARTS          4
#define VERSION_MAX_CONDITIONS 4

enum VersionOperator {
	Version_AtLeast = 0,
	Version_Above,
	Version_AtMost,
	Version_Below,
	Version_Equal
};

/** One condition, such as ">=1.16.0". */
enum struct VersionCondition {
	VersionOperator op;
	int parts[VERSION_PARTS];
}

/** The conditions a version must meet, all of them. */
enum struct VersionConditions {
	VersionCondition list[VERSION_MAX_CONDITIONS];
	int count;
}

/**
 * Reads a condition, such as ">=1.16.0", and adds it to the conditions.
 *
 * @return  False when the text is no condition, or the conditions already
 *          hold VERSION_MAX_CONDITIONS.
 */
bool Version_AddCondition(VersionConditions conditions, const char[] text) {
	if (conditions.count == VERSION_MAX_CONDITIONS) {
		return false;
	}
	if (!ParseCondition(text, conditions.list[conditions.count])) {
		return false;
	}
	conditions.count++;
	return true;
}

/**
 * Whether the version meets every condition; without conditions, every
 * version does.
 */
bool Version_Meets(const char[] version, VersionConditions conditions) {
	if (conditions.count == 0) {
		return true;
	}
	int parts[VERSION_PARTS];
	if (!Parse(version, parts)) {
		return false;
	}
	for (int i = 0; i < conditions.count; i++) {
		int comparison = Compare(parts, conditions.list[i].parts);
		if (!MeetsCondition(comparison, conditions.list[i].op)) {
			return false;
		}
	}
	return true;
}

static bool ParseCondition(const char[] text, VersionCondition condition) {
	int length;
	if (strncmp(text, ">=", 2) == 0) {
		condition.op = Version_AtLeast;
		length = 2;
	} else if (strncmp(text, "<=", 2) == 0) {
		condition.op = Version_AtMost;
		length = 2;
	} else if (text[0] == '>') {
		condition.op = Version_Above;
		length = 1;
	} else if (text[0] == '<') {
		condition.op = Version_Below;
		length = 1;
	} else if (text[0] == '=') {
		condition.op = Version_Equal;
		length = 1;
	} else {
		return false;
	}
	return Parse(text[length], condition.parts);
}

// Reads a version's numbers between dots; false when it does not start
// with a number.
static bool Parse(const char[] version, int parts[VERSION_PARTS]) {
	for (int part = 0; part < VERSION_PARTS; part++) {
		parts[part] = 0;
	}
	int position;
	for (int part = 0; part < VERSION_PARTS; part++) {
		int consumed = StringToIntEx(version[position], parts[part]);
		if (consumed == 0 || parts[part] < 0) {
			parts[part] = 0;
			return part > 0;
		}
		position += consumed;
		if (version[position] != '.') {
			return true;
		}
		position++;
	}
	return true;
}

// Negative when a is the older version, 0 when they are the same.
static int Compare(const int a[VERSION_PARTS], const int b[VERSION_PARTS]) {
	for (int part = 0; part < VERSION_PARTS; part++) {
		if (a[part] != b[part]) {
			return a[part] - b[part];
		}
	}
	return 0;
}

static bool MeetsCondition(int comparison, VersionOperator op) {
	switch (op) {
		case Version_AtLeast: {
			return comparison >= 0;
		}
		case Version_Above: {
			return comparison > 0;
		}
		case Version_AtMost: {
			return comparison <= 0;
		}
		case Version_Below: {
			return comparison < 0;
		}
	}
	return comparison == 0;
}
