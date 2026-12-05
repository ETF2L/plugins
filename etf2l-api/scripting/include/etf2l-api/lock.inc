/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The cvar lock: the cvars handed to Lock_Guard keep the values they had
 * when Lock_Engage ran, which the plugin does in its first
 * OnConfigsExecuted. Any later change is reverted and logged as an error,
 * which the server console shows too. A plugin reload starts over with
 * whatever the cvars hold at that time.
 */

#if defined _etf2l_api_lock_included
#endinput
#endif
#define _etf2l_api_lock_included

#define LOCK_VALUE_LENGTH 256

static ArrayList s_Guarded;
static StringMap s_LockedValues;

stock void Lock_Guard(ConVar cvar) {
	if (s_Guarded == null) {
		s_Guarded = new ArrayList();
	}
	s_Guarded.Push(cvar);
}

static bool Lock_IsEngaged() {
	return s_LockedValues != null;
}

// Locks the guarded cvars at their values; does nothing once they are.
stock void Lock_Engage() {
	if (Lock_IsEngaged()) {
		return;
	}
	s_LockedValues = new StringMap();
	for (int i = 0; i < s_Guarded.Length; i++) {
		ConVar cvar = s_Guarded.Get(i);
		char name[64];
		cvar.GetName(name, sizeof(name));
		char value[LOCK_VALUE_LENGTH];
		cvar.GetString(value, sizeof(value));
		s_LockedValues.SetString(name, value);
		cvar.AddChangeHook(Lock_OnChanged);
	}
}

static void Lock_OnChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	char name[64];
	cvar.GetName(name, sizeof(name));
	char locked[LOCK_VALUE_LENGTH];
	s_LockedValues.GetString(name, locked, sizeof(locked));
	if (StrEqual(newValue, locked)) {
		return;
	}

	cvar.SetString(locked);
	char escapedNew[LOCK_VALUE_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(newValue, escapedNew, sizeof(escapedNew));
	char escapedLocked[LOCK_VALUE_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(locked, escapedLocked, sizeof(escapedLocked));
	ETF2L_LogError("Refused to change %s to \"%s\": it is locked to \"%s\" until the plugin is reloaded or the "
	               ... "server restarts", name, escapedNew, escapedLocked);
}
