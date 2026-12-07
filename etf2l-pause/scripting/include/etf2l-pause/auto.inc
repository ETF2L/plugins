/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The automatic pause (sm_etf2l_pause_auto): a live match is paused for a
 * team at once when one of its players goes missing: disconnects or starts
 * timing out, which the engine tells from the moment it has heard nothing
 * from the client for a few seconds, long before it drops the client.
 */

#if defined _etf2l_pause_auto_included
#endinput
#endif
#define _etf2l_pause_auto_included

// How often the players' connections are looked at, in seconds.
#define AUTO_CHECK_INTERVAL 0.5

#define OPT_OUT_COOKIE "etf2l_pause_opt_out"

static ConVar s_CvarEnabled;
static ConVar s_CvarCooldown;
static Cookie s_OptOutCookie;
// Whether the player's own going missing pauses nothing.
static bool s_OptedOut[MAXPLAYERS + 1];
// Whether the player chose in the panel before the cookies were loaded.
static bool s_ChoseBeforeCookies[MAXPLAYERS + 1];
static float s_NextCheck;
static bool s_TimingOut[MAXPLAYERS + 1];
// Per team: whether one of its players went missing since the last frame.
static bool s_WentMissing[TEAM_SLOTS];
// Per roster: the engine time until which it gets no automatic pause, and
// whether chat was told of that cooldown, which it is once.
static float s_CooldownUntil[ROSTERS];
static bool s_CooldownAnnounced[ROSTERS];

/**
 * Creates the cvars of the automatic pauses and the cookie of the players'
 * opt-out.
 */
void Auto_Init() {
	s_CvarEnabled = CreateConVar("sm_etf2l_pause_auto", "1",
	                             "Whether a match is paused at once for a team whose player disconnected or is timing out",
	                             _, true, 0.0, true, 1.0);
	s_CvarCooldown = CreateConVar("sm_etf2l_pause_auto_cooldown", "60",
	                              "Seconds after the unpause of a team's pause for a missing player "
	                              ... "in which it gets no automatic pause, 0 for none",
	                              _, true, 0.0);
	s_OptOutCookie = new Cookie(OPT_OUT_COOKIE,
	                            "Whether a match is not paused automatically when you disconnect or time out, 1 or 0",
	                            CookieAccess_Private);
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientConnected(client) && AreClientCookiesCached(client)) {
			Auto_OnClientCookiesCached(client);
		}
	}
}

/**
 * Whether a match pauses at once for a team whose player disconnected or
 * is timing out.
 */
bool Auto_IsEnabled() {
	return s_CvarEnabled.BoolValue;
}

/**
 * Whether the client opted out of automatic pauses for their team.
 */
bool Auto_HasOptedOut(int client) {
	return s_OptedOut[client];
}

/**
 * Keeps the player's choice for later connections too, once the cookies
 * are there.
 */
void Auto_SetOptedOut(int client, bool optedOut) {
	s_OptedOut[client] = optedOut;
	if (!HasOwnCookies(client)) {
		s_ChoseBeforeCookies[client] = true;
		return;
	}
	StoreOptOut(client);
}

/**
 * Forgets the opt-out of the slot's previous player.
 */
void Auto_OnClientConnected(int client) {
	s_OptedOut[client] = false;
	s_ChoseBeforeCookies[client] = false;
}

/**
 * A choice made meanwhile wins over the stored one.
 */
void Auto_OnClientCookiesCached(int client) {
	if (!HasOwnCookies(client)) {
		return;
	}
	if (s_ChoseBeforeCookies[client]) {
		s_ChoseBeforeCookies[client] = false;
		StoreOptOut(client);
		return;
	}
	char value[4];
	s_OptOutCookie.Get(client, value, sizeof(value));
	s_OptedOut[client] = StrEqual(value, "1");
}

/**
 * Forgets the teams' missing players and cooldowns of the last map.
 */
void Auto_OnMapStart() {
	s_NextCheck = 0.0;
	for (int team = 0; team < TEAM_SLOTS; team++) {
		s_WentMissing[team] = false;
	}
	for (int roster = 0; roster < ROSTERS; roster++) {
		s_CooldownUntil[roster] = 0.0;
		s_CooldownAnnounced[roster] = false;
	}
	for (int client = 1; client <= MaxClients; client++) {
		s_TimingOut[client] = false;
	}
}

/**
 * The game was unpaused: the end of a team's pause for a missing player
 * starts its cooldown.
 */
void Auto_OnUnpaused(int team, bool forMissingPlayer) {
	if (!forMissingPlayer) {
		return;
	}
	int roster = Match_RosterOf(team);
	s_CooldownUntil[roster] = GetEngineTime() + s_CvarCooldown.FloatValue;
	s_CooldownAnnounced[roster] = false;
}

/**
 * A player left: notes them as missing unless they were already, while
 * timing out.
 */
void Auto_OnClientDisconnect(int client) {
	bool missingAlready = s_TimingOut[client];
	s_TimingOut[client] = false;
	if (!missingAlready) {
		NoteMissing(client);
	}
}

/**
 * Pauses in the frame after a player went missing, outside the engine's
 * disconnect.
 */
void Auto_OnGameFrame() {
	PauseForMissingPlayer(TEAM_RED);
	PauseForMissingPlayer(TEAM_BLU);
	float now = GetEngineTime();
	if (now < s_NextCheck) {
		return;
	}
	s_NextCheck = now + AUTO_CHECK_INTERVAL;
	NoticeTimeouts();
}

// clientprefs keeps cookies by auth id, which all players of a LAN server
// share (STEAM_ID_LAN): only a player with a SteamID has cookies of their own.
static bool HasOwnCookies(int client) {
	return AreClientCookiesCached(client) && GetSteamAccountID(client) != 0;
}

static void StoreOptOut(int client) {
	s_OptOutCookie.Set(client, s_OptedOut[client] ? "1" : "0");
}

static void NoticeTimeouts() {
	for (int client = 1; client <= MaxClients; client++) {
		bool timingOut = Match_IsPlayer(client) && IsClientTimingOut(client);
		if (timingOut && !s_TimingOut[client]) {
			NoteMissing(client);
		}
		s_TimingOut[client] = timingOut;
	}
}

static void NoteMissing(int client) {
	if (!Match_IsPlayer(client) || s_OptedOut[client]) {
		return;
	}
	s_WentMissing[GetClientTeam(client)] = true;
}

static void PauseForMissingPlayer(int team) {
	if (!s_WentMissing[team]) {
		return;
	}
	s_WentMissing[team] = false;
	if (!s_CvarEnabled.BoolValue || !Match_IsLive() || Engine_IsPaused()) {
		return;
	}
	int roster = Match_RosterOf(team);
	float cooldownLeft = s_CooldownUntil[roster] - GetEngineTime();
	if (cooldownLeft > 0.0) {
		// A connection that keeps dropping out would repeat it every check.
		if (!s_CooldownAnnounced[roster]) {
			s_CooldownAnnounced[roster] = true;
			AnnounceCooldown(team, cooldownLeft);
		}
		return;
	}
	Pause_ForTeam(team, PauseKind_Auto, 0);
}

static void AnnounceCooldown(int team, float secondsLeft) {
	char name[ESCAPED_TEAM_NAME_LENGTH];
	Match_GetEscapedTeamName(team, name, sizeof(name));
	char clock[16];
	Duration_Format(RoundToCeil(secondsLeft), clock, sizeof(clock));
	ETF2L_PrintToChatAll("{muted}%t", "Auto cooldown", name, clock);
}
