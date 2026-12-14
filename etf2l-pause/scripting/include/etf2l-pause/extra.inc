/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The extra pause (sm_etf2l_pause_extra): once a match has been played for
 * sm_etf2l_pause_extra_after seconds on a map, one more pause is there for
 * the first team that pauses without a pause of its own left, manually or
 * automatically. It lasts sm_etf2l_pause_extra_length seconds, costs the
 * team nothing, and once taken it is gone for both teams. Chat says once
 * when it becomes available.
 *
 * Playtime is the game time the match was live and not paused, timed by
 * stretches of play from their start rather than added up frame by frame,
 * whose rounding would drift. It counts whether the rule is on or not, and
 * starts at 0 with each map and with a reset, which also gives the extra
 * pause back.
 */

#if defined _etf2l_pause_extra_included
#endinput
#endif
#define _etf2l_pause_extra_included

#define NO_ROSTER -1
#define NOT_PLAYING -1.0

static ConVar s_CvarEnabled;
static ConVar s_CvarAfter;
static ConVar s_CvarLength;
// The playtime of the stretches of play that ended on this map.
static float s_PlaytimeBefore;
// The game time the running stretch of play began at, NOT_PLAYING between
// stretches.
static float s_PlayingSince = NOT_PLAYING;
// The roster that took the extra pause, NO_ROSTER while nobody has.
static int s_TakenBy = NO_ROSTER;
// Whether chat was told that the extra pause is available.
static bool s_Announced;

/**
 * Creates the cvars of the extra pause.
 */
void Extra_Init() {
	s_CvarEnabled = CreateConVar("sm_etf2l_pause_extra", "0",
	                             "Whether one extra pause is there for the first team without a pause left, "
	                             ... "once a match has been played long enough on a map",
	                             _, true, 0.0, true, 1.0);
	s_CvarAfter = CreateConVar("sm_etf2l_pause_extra_after", "2700",
	                           "Seconds a match must have been played on a map, pauses not counted, "
	                           ... "before the extra pause is available",
	                           _, true, 1.0);
	s_CvarLength = CreateConVar("sm_etf2l_pause_extra_length", "300", "Seconds the extra pause may last",
	                            _, true, 1.0);
}

/**
 * A new map: no playtime yet, and the extra pause is nobody's.
 */
void Extra_OnMapStart() {
	s_PlayingSince = NOT_PLAYING;
	Extra_Reset();
}

/**
 * Gives the extra pause back and starts the playtime anew.
 */
void Extra_Reset() {
	s_PlaytimeBefore = 0.0;
	if (s_PlayingSince != NOT_PLAYING) {
		s_PlayingSince = GetGameTime();
	}
	s_TakenBy = NO_ROSTER;
	s_Announced = false;
}

/**
 * Starts or ends a stretch of play as the match goes live or stops, gets
 * paused or unpaused, and tells chat once when the extra pause becomes
 * available.
 */
void Extra_OnGameFrame() {
	bool isPlaying = Match_IsLive() && !Engine_IsPaused();
	if (isPlaying && s_PlayingSince == NOT_PLAYING) {
		s_PlayingSince = GetGameTime();
	} else if (!isPlaying && s_PlayingSince != NOT_PLAYING) {
		s_PlaytimeBefore += GetGameTime() - s_PlayingSince;
		s_PlayingSince = NOT_PLAYING;
	}
	if (s_Announced || !isPlaying || !Extra_IsAvailable()) {
		return;
	}
	s_Announced = true;
	char played[16];
	Duration_Format(s_CvarAfter.IntValue, played, sizeof(played));
	char length[16];
	Duration_Format(s_CvarLength.IntValue, length, sizeof(length));
	ETF2L_PrintToChatAll("{highlight}%t", "Extra available", played, length);
}

/**
 * Whether the rule is on.
 */
bool Extra_IsEnabled() {
	return s_CvarEnabled.BoolValue;
}

/**
 * Whether a team without a pause left can take the extra pause now.
 */
bool Extra_IsAvailable() {
	return s_CvarEnabled.BoolValue && s_TakenBy == NO_ROSTER && Playtime() >= s_CvarAfter.FloatValue;
}

// The seconds the match has been live and running on this map.
static float Playtime() {
	if (s_PlayingSince == NOT_PLAYING) {
		return s_PlaytimeBefore;
	}
	return s_PlaytimeBefore + GetGameTime() - s_PlayingSince;
}

/**
 * The team takes the extra pause: it is gone for both teams.
 *
 * @error            The extra pause is not available.
 */
void Extra_Take(int team) {
	if (!Extra_IsAvailable()) {
		ThrowError("Team %d takes an extra pause that is not available", team);
	}
	s_TakenBy = Match_RosterOf(team);
}

/**
 * The seconds the extra pause may last.
 */
float Extra_Length() {
	return s_CvarLength.FloatValue;
}

/**
 * The state of the extra pause in words for the client's pause panel: who
 * took it, that it is available, or how much longer the match must run.
 */
void Extra_Describe(int client, char[] text, int maxlength) {
	if (s_TakenBy != NO_ROSTER) {
		char team[TEAM_NAME_LENGTH];
		Match_TeamName(Match_TeamOfRoster(s_TakenBy), team, sizeof(team));
		FormatEx(text, maxlength, "%T", "Panel extra used", client, team);
		return;
	}
	float playtime = Playtime();
	if (playtime >= s_CvarAfter.FloatValue) {
		FormatEx(text, maxlength, "%T", "Panel extra available", client);
		return;
	}
	char after[16];
	Duration_Format(s_CvarAfter.IntValue, after, sizeof(after));
	char toGo[16];
	Duration_Format(RoundToCeil(s_CvarAfter.FloatValue - playtime), toGo, sizeof(toGo));
	FormatEx(text, maxlength, "%T", "Panel extra after", client, after, toGo);
}
