/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Which cvars hold secrets, whose values a plugin never shows, compares
 * aloud or writes into a report.
 */

#if defined _etf2l_common_secrets_included
#endinput
#endif
#define _etf2l_common_secrets_included

static const char SECRET_WORDS[][] = {
	"password", "passwd", "key", "token", "secret"
};

/**
 * Whether a cvar holds a secret: its name has a secret word in it
 * ("password", "passwd", "key", "token" or "secret", in any case), or the
 * cvar exists and is protected (FCVAR_PROTECTED). A name of a cvar that
 * does not exist, as a config file may set, is judged by its name alone.
 */
stock bool Secrets_IsSecretCvar(const char[] name) {
	for (int i = 0; i < sizeof(SECRET_WORDS); i++) {
		if (StrContains(name, SECRET_WORDS[i], false) != -1) {
			return true;
		}
	}
	ConVar cvar = FindConVar(name);
	return cvar != null && (cvar.Flags & FCVAR_PROTECTED) != 0;
}
