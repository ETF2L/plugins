/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Who reads the direct address in !connect, !stv, the summary line of the SDR
 * lines after status and the refusal message of blocked SDR clients. By
 * sm_etf2l_connect_direct_show it is shown always, never, or only on a server
 * launched without -enablefakeip, so the owner of an SDR server can keep its
 * IP to the relay. The server console and admins with access to
 * sm_etf2l_connect_admin read it whatever the cvar says. A server without SDR
 * that never shows it leaves players without a command; the log is told so
 * once per plugin load.
 */

#if defined _etf2l_connect_visibility_included
#endinput
#endif
#define _etf2l_connect_visibility_included

enum DirectShow {
	DirectShow_Never = 0,
	DirectShow_Always,
	DirectShow_WithoutSdr
};

static bool s_WarnedNothingPublic;

/**
 * Watches sm_etf2l_connect_direct_show.
 */
void Visibility_Init() {
	g_CvarDirectShow.AddChangeHook(OnDirectShowChanged);
}

/**
 * Warns once when players get no connect command: no direct address shown on
 * a server without -enablefakeip.
 */
void Visibility_OnConfigsExecuted() {
	WarnIfNothingPublic();
}

static void OnDirectShowChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	WarnIfNothingPublic();
}

static void WarnIfNothingPublic() {
	if (s_WarnedNothingPublic || Address_ServerIsSdr() || GetDirectShow() != DirectShow_Never) {
		return;
	}
	s_WarnedNothingPublic = true;
	ETF2L_LogWarning("sm_etf2l_connect_direct_show is 0 on a server launched without " ... LAUNCH_OPTION
	                 ... ": players get no connect command from !connect and !stv");
}

static DirectShow GetDirectShow() {
	return view_as<DirectShow>(g_CvarDirectShow.IntValue);
}

/**
 * Whether players without access to sm_etf2l_connect_admin read the direct
 * address now.
 */
bool Visibility_IsDirectPublic() {
	switch (GetDirectShow()) {
		case DirectShow_Never: {
			return false;
		}
		case DirectShow_WithoutSdr: {
			return !Address_ServerIsSdr();
		}
	}
	return true;
}

/**
 * Whether sm_etf2l_connect_direct_show is "only without SDR".
 */
bool Visibility_DependsOnSdr() {
	return GetDirectShow() == DirectShow_WithoutSdr;
}

/**
 * Whether the client (0 for the server console) reads the direct address in
 * !connect, !stv, the status summary and the refusal message.
 */
bool Visibility_ShowsDirectTo(int client) {
	return client == 0 || Visibility_IsDirectPublic() ||
		CheckCommandAccess(client, ADMIN_OVERRIDE, ADMFLAG_GENERIC, true);
}
