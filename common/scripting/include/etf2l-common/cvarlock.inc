/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The cvar lock of the cvars that grant power: the cvars handed to
 * CvarLock_Guard keep the values they had when CvarLock_Engage ran, which a
 * plugin does in its first OnConfigsExecuted. A later change is reverted,
 * logged and reported on the server console; the revert is a change of its
 * own, so the cvar's other change hooks see the locked value last. A plugin
 * reload starts over with whatever the cvars hold then.
 *
 * The plugin loads etf2l-common.phrases for the console's message.
 */

#if defined _etf2l_common_cvarlock_included
#endinput
#endif
#define _etf2l_common_cvarlock_included

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

#define CVARLOCK_VALUE_LENGTH 256
#define CVARLOCK_NAME_LENGTH  64

static ArrayList s_Guarded;
static StringMap s_LockedValues;

/**
 * Guards a cvar: CvarLock_Engage locks it with the others.
 *
 * @error            The lock is engaged already.
 */
stock void CvarLock_Guard(ConVar cvar) {
	if (CvarLock_IsEngaged()) {
		ThrowError("The cvar lock is engaged; guard the cvars before");
	}
	if (s_Guarded == null) {
		s_Guarded = new ArrayList();
	}
	s_Guarded.Push(cvar);
}

/**
 * Whether CvarLock_Engage ran.
 */
stock bool CvarLock_IsEngaged() {
	return s_LockedValues != null;
}

/**
 * Locks every guarded cvar to its value now; again it does nothing.
 */
stock void CvarLock_Engage() {
	if (CvarLock_IsEngaged()) {
		return;
	}
	s_LockedValues = new StringMap();
	if (s_Guarded == null) {
		return;
	}
	for (int i = 0; i < s_Guarded.Length; i++) {
		ConVar cvar = s_Guarded.Get(i);
		char name[CVARLOCK_NAME_LENGTH];
		cvar.GetName(name, sizeof(name));
		char value[CVARLOCK_VALUE_LENGTH];
		cvar.GetString(value, sizeof(value));
		s_LockedValues.SetString(name, value);
		cvar.AddChangeHook(CvarLock_OnChanged);
	}
}

static void CvarLock_OnChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	char name[CVARLOCK_NAME_LENGTH];
	cvar.GetName(name, sizeof(name));
	char locked[CVARLOCK_VALUE_LENGTH];
	s_LockedValues.GetString(name, locked, sizeof(locked));
	if (StrEqual(newValue, locked)) {
		return;
	}

	cvar.SetString(locked);
	char escapedNew[CVARLOCK_VALUE_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(newValue, escapedNew, sizeof(escapedNew));
	char escapedLocked[CVARLOCK_VALUE_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(locked, escapedLocked, sizeof(escapedLocked));
	ETF2L_LogError("Refused to change %s to \"%s\": it is locked to \"%s\" until the plugin is reloaded or the "
	               ... "server restarts", name, escapedNew, escapedLocked);
	ETF2L_PrintToServer("{warning}%t", "ETF2L common: Cvar locked", name, escapedLocked);
}
