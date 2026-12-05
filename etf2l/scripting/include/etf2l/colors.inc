/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The color roles of ETF2L messages: "{role}" in a message is the color of
 * that role. The ETF2L plugin may give the roles other colors from
 * configs/etf2l/colors.cfg; without it, or for a role the file leaves out,
 * these defaults hold. Besides the roles a message knows {default} (the
 * game's chat color), {team} (the team color of the player the message is
 * about) and {#RRGGBB}.
 */

#if defined _etf2l_colors_included
#endinput
#endif
#define _etf2l_colors_included

// "RRGGBB" plus its terminator.
#define ETF2L_COLOR_LENGTH 7
// The longest role name plus its terminator.
#define ETF2L_ROLE_LENGTH 16

static char s_RoleNames[][ETF2L_ROLE_LENGTH] = {
	"etf2l", "value", "highlight", "success", "warning", "error", "muted", "admin", "red", "blu", "spectator"
};

static char s_RoleDefaults[][ETF2L_COLOR_LENGTH] = {
	"5B7BB0", "DA790B", "99CCFF", "9EC34F", "FFB000", "FF4040", "AAAAAA", "D4A0FF", "FF3F3F", "99CCFF", "CCCCCC"
};

/**
 * The built-in color of a role, without the ETF2L plugin's colors.cfg.
 *
 * @param role       The role's name, such as "highlight".
 * @param color      Buffer for the color as "RRGGBB".
 * @param maxlength  Size of the buffer.
 * @return           False when there is no role of that name; the buffer is
 *                   left alone then.
 */
stock bool ETF2L_GetDefaultRoleColor(const char[] role, char[] color, int maxlength) {
	for (int i = 0; i < sizeof(s_RoleNames); i++) {
		if (StrEqual(role, s_RoleNames[i])) {
			strcopy(color, maxlength, s_RoleDefaults[i]);
			return true;
		}
	}
	return false;
}

/**
 * The number of roles, for listing them with ETF2L_GetRoleAt.
 */
stock int ETF2L_GetRoleCount() {
	return sizeof(s_RoleNames);
}

/**
 * The name of the role at an index.
 *
 * @param index      0 to ETF2L_GetRoleCount() - 1.
 * @error            Index out of range.
 */
stock void ETF2L_GetRoleAt(int index, char[] role, int maxlength) {
	if (index < 0 || index >= sizeof(s_RoleNames)) {
		ThrowError("Role index %d is out of range (0 to %d)", index, sizeof(s_RoleNames) - 1);
	}
	strcopy(role, maxlength, s_RoleNames[index]);
}

/**
 * The color of a role as it is now: the ETF2L plugin's while it runs, the
 * built-in one otherwise.
 *
 * @return           False when there is no role of that name.
 */
stock bool ETF2L_GetRoleColor(const char[] role, char[] color, int maxlength) {
	if (ETF2L_IsPluginNativeAvailable("ETF2L_LookupRoleColor")) {
		return ETF2L_LookupRoleColor(role, color, maxlength);
	}
	return ETF2L_GetDefaultRoleColor(role, color, maxlength);
}

/**
 * Whether text is a color as "RRGGBB": six hexadecimal digits.
 */
stock bool ETF2L_IsHexColor(const char[] text) {
	if (strlen(text) != 6) {
		return false;
	}
	for (int i = 0; i < 6; i++) {
		bool isHexDigit = IsCharNumeric(text[i]) || (text[i] >= 'a' && text[i] <= 'f') ||
			(text[i] >= 'A' && text[i] <= 'F');
		if (!isHexDigit) {
			return false;
		}
	}
	return true;
}
