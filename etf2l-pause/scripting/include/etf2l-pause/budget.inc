/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What each team may still pause on this map: a number of manual pauses, a
 * number of automatic ones, a number of both together and the seconds all
 * its pauses may last combined, each with its own cvar and without a limit
 * by default. A pause the opponents agreed to costs nothing, and so does
 * the extra pause, which lasts its own length. The budgets follow the teams
 * through a switch of sides (by roster) and start anew with the map or with
 * sm_etf2l_pause_reset or the pause panel's reset, which only the console
 * and referees may use.
 *
 * The budget also keeps the running team pause: the team it belongs to,
 * its kind, how long it may last and the clock its time is charged by. The
 * pause module tells it when a team pause starts and ends and asks it how
 * long the pause may still last. A reset restarts that clock and gives a
 * team pause that runs meanwhile the length a pause of its kind starting
 * then would have. How long the game has been paused, whoever's pause it
 * is, is the pause module's own clock.
 */

#if defined _etf2l_pause_budget_included
#endinput
#endif
#define _etf2l_pause_budget_included

enum PauseKind {
	// Nobody's pause: outside a match, a referee's, the game's pause vote.
	PauseKind_Unbound,
	// A player's pause command, from the team's manual pauses.
	PauseKind_Manual,
	// The plugin's pause for a team that is missing a player.
	PauseKind_Auto,
	// A pause the team had no budget for and its opponents agreed to.
	PauseKind_Agreed,
	// The extra pause the team had no budget for and took once the match
	// ran long enough.
	PauseKind_Extra
};

#define NO_LIMIT -1
#define NO_TIME_LIMIT -1.0
#define RESET_COMMAND "sm_etf2l_pause_reset"

static ConVar s_CvarManualLimit;
static ConVar s_CvarAutoLimit;
static ConVar s_CvarLimit;
static ConVar s_CvarLength;
static ConVar s_CvarLengthTotal;
static int s_ManualPauses[ROSTERS];
static int s_AutoPauses[ROSTERS];
static float s_SecondsPaused[ROSTERS];
// The running team pause: its team (TEAM_NONE without one), its kind, the
// engine time its clock counts from (its start or the last reset) and the
// seconds it may last.
static int s_PausingTeam = TEAM_NONE;
static PauseKind s_PausingKind = PauseKind_Unbound;
static float s_ClockStart;
static float s_PauseLength = NO_TIME_LIMIT;

/**
 * Creates the cvars of the teams' pause budgets.
 */
void Budget_Init() {
	s_CvarManualLimit = CreateConVar("sm_etf2l_pause_manual_limit", "-1",
	                                 "How many times per map the players of a team may pause a match, -1 for no limit",
	                                 _, true, -1.0);
	s_CvarAutoLimit = CreateConVar("sm_etf2l_pause_auto_limit", "-1",
	                               "How many times per map a match is paused automatically for a team, -1 for no limit",
	                               _, true, -1.0);
	s_CvarLimit = CreateConVar("sm_etf2l_pause_limit", "-1",
	                           "How many pauses per map a team has in a match, manual and automatic ones together, "
	                           ... "-1 for no limit",
	                           _, true, -1.0);
	s_CvarLength = CreateConVar("sm_etf2l_pause_length", "0",
	                            "Seconds a single pause of a team may last in a match, 0 for no limit",
	                            _, true, 0.0);
	s_CvarLengthTotal = CreateConVar("sm_etf2l_pause_length_total", "0",
	                                 "Seconds all pauses of a team may last combined per map, 0 for no limit",
	                                 _, true, 0.0);
	RegAdminCmd(RESET_COMMAND, OnResetCommand, ADMFLAG_GENERIC,
	            "Gives both teams all their pauses and pause time back");
}

/**
 * Gives both rosters their full budgets again.
 */
void Budget_Reset() {
	for (int roster = 0; roster < ROSTERS; roster++) {
		s_ManualPauses[roster] = 0;
		s_AutoPauses[roster] = 0;
		s_SecondsPaused[roster] = 0.0;
	}
}

/**
 * Whether the team can start a manual or automatic pause from its budget.
 */
bool Budget_Has(int team, PauseKind kind) {
	return Budget_PausesLeft(team, kind) != 0 && SecondsLeft(team) != 0.0;
}

/**
 * The team's pauses of a kind (manual or automatic) that are left, or
 * NO_LIMIT.
 */
int Budget_PausesLeft(int team, PauseKind kind) {
	int roster = RosterOf(team);
	int ofKind = kind == PauseKind_Manual
		? PausesLeftOf(s_CvarManualLimit.IntValue, s_ManualPauses[roster])
		: PausesLeftOf(s_CvarAutoLimit.IntValue, s_AutoPauses[roster]);
	int ofBoth = PausesLeftOf(s_CvarLimit.IntValue, s_ManualPauses[roster] + s_AutoPauses[roster]);
	if (ofKind == NO_LIMIT) {
		return ofBoth;
	}
	if (ofBoth == NO_LIMIT) {
		return ofKind;
	}
	return ofKind < ofBoth ? ofKind : ofBoth;
}

/**
 * The seconds the team's pauses may still last, or NO_TIME_LIMIT.
 */
static float SecondsLeft(int team) {
	float total = s_CvarLengthTotal.FloatValue;
	if (total <= 0.0) {
		return NO_TIME_LIMIT;
	}
	float left = total - s_SecondsPaused[RosterOf(team)];
	return left > 0.0 ? left : 0.0;
}

/**
 * The game got paused for the team with a pause of the kind: its clock
 * starts and its length is fixed.
 */
void Budget_StartTeamPause(int team, PauseKind kind) {
	if (s_PausingTeam != TEAM_NONE) {
		ThrowError("A pause of team %d starts while one of team %d runs", team, s_PausingTeam);
	}
	if (!Game_IsPlayingTeam(team)) {
		ThrowError("Team %d has no pause budget", team);
	}
	s_PausingTeam = team;
	s_PausingKind = kind;
	s_ClockStart = GetEngineTime();
	s_PauseLength = LengthOf(team, kind);
}

/**
 * The game got unpaused: the ended team pause's charge, if one ran, is
 * taken from its team.
 */
void Budget_EndTeamPause() {
	if (s_PausingTeam == TEAM_NONE) {
		return;
	}
	s_SecondsPaused[RosterOf(s_PausingTeam)] += ChargeOf(s_PausingTeam);
	ForgetTeamPause();
}

/**
 * The running pause no longer belongs to anyone: the budgets start anew
 * with the next map.
 */
void Budget_OnMapEnd() {
	ForgetTeamPause();
}

/**
 * The seconds the running team pause may last, or NO_TIME_LIMIT.
 */
float Budget_PauseLength() {
	return s_PauseLength;
}

/**
 * The seconds the running team pause may still last, or NO_TIME_LIMIT.
 */
float Budget_PauseSecondsLeft() {
	if (s_PausingTeam == TEAM_NONE || s_PauseLength == NO_TIME_LIMIT) {
		return NO_TIME_LIMIT;
	}
	float left = s_ClockStart + s_PauseLength - GetEngineTime();
	return left > 0.0 ? left : 0.0;
}

// The seconds a pause of the team that starts now may last, or
// NO_TIME_LIMIT. A pause that costs no time is not held against the team's,
// and the extra pause has its own length.
static float LengthOf(int team, PauseKind kind) {
	if (kind == PauseKind_Extra) {
		return Extra_Length();
	}
	float single = s_CvarLength.FloatValue > 0.0 ? s_CvarLength.FloatValue : NO_TIME_LIMIT;
	if (!IsCharged(kind)) {
		return single;
	}
	float left = SecondsLeft(team);
	if (single == NO_TIME_LIMIT) {
		return left;
	}
	if (left == NO_TIME_LIMIT) {
		return single;
	}
	return single < left ? single : left;
}

/**
 * Takes one manual or automatic pause from the team.
 */
void Budget_SpendPause(int team, PauseKind kind) {
	int roster = RosterOf(team);
	switch (kind) {
		case PauseKind_Manual: {
			s_ManualPauses[roster]++;
		}
		case PauseKind_Auto: {
			s_AutoPauses[roster]++;
		}
		default: {
			ThrowError("A pause of kind %d is not taken from a budget", kind);
		}
	}
}

// Whether a pause of the kind takes time from its team: an agreed pause
// and the extra pause cost the team nothing.
static bool IsCharged(PauseKind kind) {
	return kind == PauseKind_Manual || kind == PauseKind_Auto;
}

// The seconds of the running pause that the team's pause time is charged
// with, 0 when it is not the team's or costs it no time.
static float ChargeOf(int team) {
	if (s_PausingTeam != team || !IsCharged(s_PausingKind)) {
		return 0.0;
	}
	return GetEngineTime() - s_ClockStart;
}

static void ForgetTeamPause() {
	s_PausingTeam = TEAM_NONE;
	s_PausingKind = PauseKind_Unbound;
	s_PauseLength = NO_TIME_LIMIT;
}

static int PausesLeftOf(int limit, int used) {
	if (limit == NO_LIMIT) {
		return NO_LIMIT;
	}
	return used < limit ? limit - used : 0;
}

static int RosterOf(int team) {
	if (!Game_IsPlayingTeam(team)) {
		ThrowError("Team %d has no pause budget", team);
	}
	return Match_RosterOf(team);
}

/**
 * Whether the client may give the teams their pauses back: the console and
 * referees with access to the command. An admin on a team is a player.
 */
bool Budget_MayReset(int client) {
	return Match_IsReferee(client) && CheckCommandAccess(client, RESET_COMMAND, ADMFLAG_GENERIC);
}

/**
 * Gives both teams all their pauses and the extra pause back, for the
 * client (0 for the console), and tells everyone. A running team pause
 * starts anew with the time the reset gave its team.
 */
void Budget_ResetBy(int client) {
	Budget_Reset();
	Extra_Reset();
	if (s_PausingTeam != TEAM_NONE) {
		s_ClockStart = GetEngineTime();
		s_PauseLength = LengthOf(s_PausingTeam, s_PausingKind);
	}
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	ETF2L_PrintToChatAll("{admin}%t", "Budgets reset", name);
}

/**
 * The team's budget in words for the client, without the team: only the
 * limits the cvars set, or what the team paused when nothing is limited.
 * The running pause counts already.
 */
void Budget_Describe(int team, int client, char[] text, int maxlength) {
	int roster = RosterOf(team);
	int pausesTaken = s_ManualPauses[roster] + s_AutoPauses[roster];
	if (!IsLimited()) {
		DescribeTaken(client, pausesTaken, s_SecondsPaused[roster] + ChargeOf(team), text, maxlength);
		return;
	}
	float secondsLeft = SecondsLeftNow(team);
	bool hasPauseLeft = Budget_PausesLeft(team, PauseKind_Manual) != 0 || Budget_PausesLeft(team, PauseKind_Auto) != 0;
	if (!hasPauseLeft || secondsLeft == 0.0) {
		FormatEx(text, maxlength, "%T", "Budget empty", client);
		return;
	}
	char parts[96];
	if (s_CvarManualLimit.IntValue != NO_LIMIT || s_CvarAutoLimit.IntValue != NO_LIMIT) {
		AppendCount(parts, sizeof(parts), client, "Budget manual", Budget_PausesLeft(team, PauseKind_Manual));
		AppendCount(parts, sizeof(parts), client, "Budget auto", Budget_PausesLeft(team, PauseKind_Auto));
	} else {
		AppendCount(parts, sizeof(parts), client, "Budget pauses", Budget_PausesLeft(team, PauseKind_Manual));
	}
	if (secondsLeft != NO_TIME_LIMIT) {
		char clock[16];
		Duration_Format(RoundToCeil(secondsLeft), clock, sizeof(clock));
		AppendPart(parts, sizeof(parts), clock);
	}
	FormatEx(text, maxlength, "%T", "Budget left", client, parts);
}

// SecondsLeft less what the running pause has cost the team so far.
static float SecondsLeftNow(int team) {
	float left = SecondsLeft(team);
	if (left == NO_TIME_LIMIT) {
		return NO_TIME_LIMIT;
	}
	left -= ChargeOf(team);
	return left > 0.0 ? left : 0.0;
}

// Whether any cvar limits the number or the time of a team's pauses.
static bool IsLimited() {
	return s_CvarManualLimit.IntValue != NO_LIMIT
		|| s_CvarAutoLimit.IntValue != NO_LIMIT
		|| s_CvarLimit.IntValue != NO_LIMIT
		|| s_CvarLengthTotal.FloatValue > 0.0;
}

static void DescribeTaken(int client, int pauses, float seconds, char[] text, int maxlength) {
	if (pauses == 0) {
		FormatEx(text, maxlength, "%T", "Budget none yet", client);
		return;
	}
	char clock[16];
	Duration_Format(RoundToFloor(seconds), clock, sizeof(clock));
	FormatEx(text, maxlength, "%T", pauses == 1 ? "Budget taken once" : "Budget taken", client, pauses, clock);
}

// Adds "<count> <kind>" for a limited kind; an unlimited one says nothing.
static void AppendCount(char[] parts, int maxlength, int client, const char[] phrase, int left) {
	if (left == NO_LIMIT) {
		return;
	}
	char part[32];
	FormatEx(part, sizeof(part), "%T", phrase, client, left);
	AppendPart(parts, maxlength, part);
}

static void AppendPart(char[] parts, int maxlength, const char[] part) {
	if (parts[0] != '\0') {
		StrCat(parts, maxlength, ", ");
	}
	StrCat(parts, maxlength, part);
}

static Action OnResetCommand(int client, int args) {
	if (!Budget_MayReset(client)) {
		ETF2L_Reply(client, "{error}%t", "Reset referees only");
		return Plugin_Handled;
	}
	Budget_ResetBy(client);
	return Plugin_Handled;
}
