/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Pausing and unpausing. The plugin takes the commands pause, setpause and
 * unpause from the engine and pauses and unpauses itself: pausing happens at
 * once, unpausing after a countdown in chat that a further pause command
 * cancels. While sv_pausable is 0 the three commands do nothing, as in the
 * engine, whose check the plugin's own pausing goes around. A pause that
 * something else starts or ends (the game's pause vote, a map change) is
 * noticed in the next frame. Every change is passed on to OnGamePaused and
 * OnGameUnpaused of etf2l-pause.sp, which tell the other modules.
 *
 * In a live match a pause belongs to the team it was started for: it is
 * taken from that team's budget, or is the extra pause, or needs the
 * opponents' agreement, and it ends by itself when its time is up. A
 * countdown that starts within the last sm_etf2l_pause_countdown seconds of
 * a pause, for whatever reason, is shortened to end with its time and nobody
 * can cancel it: a pause never runs past its limit.
 * With sm_etf2l_pause_ready the players unpause through a ready vote.
 * Referees pause and unpause as outside a match.
 */

#if defined _etf2l_pause_pause_included
#endinput
#endif
#define _etf2l_pause_pause_included

static ConVar s_CvarPausable;
static ConVar s_CvarCountdownSeconds;
// The timer of the countdown's next step, null without a countdown.
static Handle s_Countdown;
static int s_SecondsLeft;
// The engine time the countdown unpauses at. Each step is timed from it, so
// that the late firing of timers does not add up.
static float s_CountdownEndsAt;
// Whether the countdown ends with the pause's time, which no pause command
// cancels.
static bool s_CountdownForced;
// The pause state the plugin last acted on, to notice changes.
static bool s_WasPaused;
// The engine time the game got paused at, as the plugin noticed it.
static float s_PausedSince;
// The running pause: the team it belongs to (TEAM_NONE for nobody's) and
// its kind. The clock that limits a team pause, and its length, are the
// budget's.
static int s_Team = TEAM_NONE;
static PauseKind s_Kind = PauseKind_Unbound;
// Whether the running pause is for a missing player of its team: an
// automatic pause, or an agreed one the plugin asked for instead.
static bool s_ForMissingPlayer;
// Whether the plugin started the running pause, which then lasts until it
// unpauses. A pause something else started may end by itself.
static bool s_Own;

/**
 * Finds sv_pausable and creates sm_etf2l_pause_countdown.
 */
void Pause_Init() {
	s_CvarPausable = FindConVar("sv_pausable");
	s_CvarCountdownSeconds = CreateConVar("sm_etf2l_pause_countdown", "5",
	                                      "Seconds of the countdown before the game is unpaused, 0 unpauses at once",
	                                      _, true, 0.0);
	AddCommandListener(OnPauseCommand, "pause");
	AddCommandListener(OnSetPauseCommand, "setpause");
	AddCommandListener(OnUnpauseCommand, "unpause");
}

/**
 * Whether the client may pause and unpause: the console, and clients in the
 * game, while sv_pausable allows pausing; in a live match its players and
 * the referees only.
 */
bool Pause_MayUse(int client) {
	if (!s_CvarPausable.BoolValue) {
		return false;
	}
	if (client == 0) {
		return true;
	}
	if (!IsClientInGame(client)) {
		return false;
	}
	return !Match_IsLive() || Match_IsPlayer(client) || Match_IsReferee(client);
}

/**
 * Whether a pause the client starts is the pause of the client's team,
 * bound by the match rules: a player's in a live match.
 */
bool Pause_IsTeamPause(int client) {
	return Match_IsLive() && !Match_IsReferee(client);
}

/**
 * Whether the client's unpause goes through the ready vote: a player's
 * while the vote is required.
 */
bool Pause_IsUnpauseVoted(int client) {
	return Ready_IsRequired() && !Match_IsReferee(client);
}

/**
 * The team the running pause belongs to, TEAM_NONE for nobody's.
 */
int Pause_Team() {
	return s_Team;
}

/**
 * The kind of the running pause.
 */
PauseKind Pause_Kind() {
	return s_Kind;
}

/**
 * Whether the plugin started the running pause, without an end of its own.
 */
bool Pause_IsOwn() {
	return s_Own;
}

/**
 * The seconds the game has been paused, whoever paused it, 0 while it runs.
 */
float Pause_SecondsPaused() {
	return s_WasPaused ? GetEngineTime() - s_PausedSince : 0.0;
}

/**
 * Whether the countdown to unpause runs.
 */
bool Pause_IsCountingDown() {
	return s_Countdown != null;
}

/**
 * Whether the running countdown ends with the pause's time, which no pause
 * command cancels.
 */
bool Pause_IsCountdownForced() {
	return s_Countdown != null && s_CountdownForced;
}

/**
 * The seconds left of the countdown to unpause, 0 without one.
 */
int Pause_CountdownSecondsLeft() {
	return s_Countdown != null ? s_SecondsLeft : 0;
}

/**
 * The pause panel's actions, with the same checks as the pause commands.
 */
void Pause_Start(int client) {
	if (!Pause_MayUseCommands(client) || Engine_IsPaused()) {
		return;
	}
	RequestPause(client);
}

/**
 * The client asks to unpause, where they may use the pause commands.
 */
void Pause_Unpause(int client) {
	if (!Pause_MayUseCommands(client)) {
		return;
	}
	Pause_RequestUnpause(client);
}

/**
 * The client stops the countdown to unpause, where they may use the pause
 * commands.
 */
void Pause_CancelUnpause(int client) {
	if (!Pause_MayUseCommands(client) || s_Countdown == null) {
		return;
	}
	CancelCountdown(client);
}

/**
 * Ends a pause whose time is up, so that the unpause comes with it.
 */
void Pause_OnGameFrame() {
	NoticeChange();
	if (s_Countdown != null || !IsTimeRunningOut()) {
		return;
	}
	ETF2L_PrintToChatAll("{warning}%t", "Time is up");
	StartCountdown();
}

/**
 * Forgets the pause and its countdown at the end of the map.
 */
void Pause_OnMapEnd() {
	// The timer does not outlive the map (TIMER_FLAG_NO_MAPCHANGE), and the
	// pause no longer belongs to anyone: the budgets start anew.
	s_Countdown = null;
	ForgetPause();
}

/**
 * Pauses a live match for a team from its budget; when it has none, with
 * the extra pause while that is available, or else asks its opponents. The
 * client is the player who asked, 0 for the plugin.
 */
void Pause_ForTeam(int team, PauseKind kind, int client) {
	if (!s_CvarPausable.BoolValue || Engine_IsPaused()) {
		return;
	}
	bool forMissingPlayer = kind == PauseKind_Auto;
	if (Budget_Has(team, kind)) {
		Budget_SpendPause(team, kind);
		PauseGame(team, kind, client, forMissingPlayer);
		return;
	}
	if (Extra_IsAvailable()) {
		Extra_Take(team);
		PauseGame(team, PauseKind_Extra, client, forMissingPlayer);
		return;
	}
	Agree_Ask(team, client, forMissingPlayer);
}

/**
 * Pauses for a team whose opponents agreed to it, asked for a missing
 * player of the team or by one of its players.
 */
void Pause_ByAgreement(int team, bool forMissingPlayer) {
	if (!s_CvarPausable.BoolValue || Engine_IsPaused()) {
		return;
	}
	PauseGame(team, PauseKind_Agreed, 0, forMissingPlayer);
}

/**
 * A player or referee asks for the unpause of the paused game.
 */
void Pause_RequestUnpause(int client) {
	if (!Engine_IsPaused() || s_Countdown != null) {
		return;
	}
	if (Pause_IsUnpauseVoted(client)) {
		Ready_Vote(client);
		return;
	}
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	ETF2L_PrintToChatAll("{highlight}%t", "Unpausing", name);
	StartCountdown();
}

/**
 * Unpauses after the countdown once every player is ready.
 */
void Pause_OnEveryoneReady() {
	if (!Engine_IsPaused() || s_Countdown != null) {
		return;
	}
	ETF2L_PrintToChatAll("{success}%t", "Ready all");
	StartCountdown();
}

static Action OnPauseCommand(int client, const char[] command, int argc) {
	if (!Pause_MayUseCommands(client)) {
		return Plugin_Handled;
	}
	if (!Engine_IsPaused()) {
		RequestPause(client);
	} else if (s_Countdown == null) {
		Pause_RequestUnpause(client);
	} else {
		CancelCountdown(client);
	}
	return Plugin_Handled;
}

static Action OnSetPauseCommand(int client, const char[] command, int argc) {
	if (!Pause_MayUseCommands(client)) {
		return Plugin_Handled;
	}
	if (!Engine_IsPaused()) {
		RequestPause(client);
	} else if (s_Countdown != null) {
		CancelCountdown(client);
	}
	return Plugin_Handled;
}

static Action OnUnpauseCommand(int client, const char[] command, int argc) {
	if (!Pause_MayUseCommands(client)) {
		return Plugin_Handled;
	}
	Pause_RequestUnpause(client);
	return Plugin_Handled;
}

/**
 * Pause_MayUse for a pause command, sm_ready or the panel, which tells a
 * client in the game who may not use it why: sv_pausable 0, or a live
 * match it does not play in.
 */
bool Pause_MayUseCommands(int client) {
	if (Pause_MayUse(client)) {
		return true;
	}
	if (client != 0 && IsClientInGame(client)) {
		ETF2L_PrintToChat(client, "{warning}%t", s_CvarPausable.BoolValue ? "Not in match" : "Not pausable");
	}
	return false;
}

// A pause command while the game runs.
static void RequestPause(int client) {
	if (!Pause_IsTeamPause(client)) {
		PauseGame(TEAM_NONE, PauseKind_Unbound, client, false);
		return;
	}
	Pause_ForTeam(GetClientTeam(client), PauseKind_Manual, client);
}

static void PauseGame(int team, PauseKind kind, int client, bool forMissingPlayer) {
	// An unpause by something else that the next frame would notice ends
	// the old pause before the new one takes its place.
	NoticeChange();
	s_Team = team;
	s_Kind = kind;
	s_ForMissingPlayer = forMissingPlayer;
	s_Own = true;
	Engine_SetPaused(true);
	NoticeChange();
	AnnouncePause(client);
}

static void AnnouncePause(int client) {
	char team[ESCAPED_TEAM_NAME_LENGTH];
	if (s_Team != TEAM_NONE) {
		Match_GetEscapedTeamName(s_Team, team, sizeof(team));
	}
	switch (s_Kind) {
		case PauseKind_Unbound: {
			AnnouncePausedBy(client);
		}
		case PauseKind_Manual: {
			AnnouncePausedBy(client);
			AnnouncePausesLeft(team, "Manual pauses left");
		}
		case PauseKind_Auto: {
			ETF2L_PrintToChatAll("{warning}%t", "Paused automatically", team);
			AnnouncePausesLeft(team, "Automatic pauses left");
		}
		case PauseKind_Agreed: {
			char opponents[ESCAPED_TEAM_NAME_LENGTH];
			Match_GetEscapedTeamName(Game_OpponentOf(s_Team), opponents, sizeof(opponents));
			ETF2L_PrintToChatAll("{highlight}%t", "Paused by agreement", opponents, team);
		}
		case PauseKind_Extra: {
			if (s_ForMissingPlayer) {
				ETF2L_PrintToChatAll("{warning}%t", "Paused automatically", team);
			} else {
				AnnouncePausedBy(client);
			}
			ETF2L_PrintToChatAll("{highlight}%t", "Extra taken", team);
		}
	}
	float seconds = Budget_PauseLength();
	if (seconds == NO_TIME_LIMIT) {
		return;
	}
	char length[16];
	Duration_Format(RoundToFloor(seconds), length, sizeof(length));
	ETF2L_PrintToChatAll("{muted}%t", "Pause ends", length);
}

static void AnnouncePausedBy(int client) {
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	ETF2L_PrintToChatAll("{highlight}%t", "Paused", name);
}

static void AnnouncePausesLeft(const char[] team, const char[] phrase) {
	int left = Budget_PausesLeft(s_Team, s_Kind);
	if (left == NO_LIMIT) {
		return;
	}
	ETF2L_PrintToChatAll("{muted}%t", phrase, team, left);
}

// Tells the plugin when the game got paused or unpaused, by whomever: with
// the pause that began, or the one that ended, which is forgotten first.
static void NoticeChange() {
	bool paused = Engine_IsPaused();
	if (paused == s_WasPaused) {
		return;
	}
	s_WasPaused = paused;
	if (paused) {
		s_PausedSince = GetEngineTime();
		OnGamePaused(s_Team, s_Kind);
		return;
	}
	StopCountdown();
	int team = s_Team;
	bool forMissingPlayer = s_ForMissingPlayer;
	ForgetPause();
	OnGameUnpaused(team, forMissingPlayer);
}

static void ForgetPause() {
	s_Team = TEAM_NONE;
	s_Kind = PauseKind_Unbound;
	s_ForMissingPlayer = false;
	s_Own = false;
	s_CountdownForced = false;
}

// Whether the running pause is limited and has no more time left than a
// countdown lasts.
static bool IsTimeRunningOut() {
	float secondsLeft = Budget_PauseSecondsLeft();
	return secondsLeft != NO_TIME_LIMIT && secondsLeft <= float(s_CvarCountdownSeconds.IntValue);
}

// Starts the countdown, which ends the ready vote and ends with the pause's
// time when that comes first: its first step is then shorter than a second.
static void StartCountdown() {
	Ready_Reset();
	float seconds = float(s_CvarCountdownSeconds.IntValue);
	s_CountdownForced = IsTimeRunningOut();
	if (s_CountdownForced) {
		seconds = Budget_PauseSecondsLeft();
	}
	s_SecondsLeft = RoundToCeil(seconds);
	if (s_SecondsLeft <= 0) {
		UnpauseGame();
		return;
	}
	s_CountdownEndsAt = GetEngineTime() + seconds;
	ETF2L_PrintToChatAll("{value}%t", "Countdown", s_SecondsLeft);
	ScheduleCountdownStep();
}

// Times the next step for when s_SecondsLeft - 1 seconds are left.
static void ScheduleCountdownStep() {
	float stepAt = s_CountdownEndsAt - float(s_SecondsLeft - 1);
	float delay = stepAt - GetEngineTime();
	s_Countdown = CreateTimer(delay > 0.0 ? delay : 0.0, OnCountdownStep, _, TIMER_FLAG_NO_MAPCHANGE);
}

static void CancelCountdown(int client) {
	if (s_CountdownForced) {
		if (client != 0) {
			ETF2L_PrintToChat(client, "{warning}%t", "Time is up no cancel");
		}
		return;
	}
	StopCountdown();
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	ETF2L_PrintToChatAll("{warning}%t", "Cancelled", name);
}

static void StopCountdown() {
	delete s_Countdown;
}

static Action OnCountdownStep(Handle timer) {
	// This step's timer ends with it; forget it before anything stops it.
	s_Countdown = null;
	s_SecondsLeft--;
	if (s_SecondsLeft > 0) {
		ETF2L_PrintToChatAll("{value}%t", "Countdown", s_SecondsLeft);
		ScheduleCountdownStep();
		return Plugin_Stop;
	}
	UnpauseGame();
	return Plugin_Stop;
}

static void UnpauseGame() {
	Engine_SetPaused(false);
	NoticeChange();
	ETF2L_PrintToChatAll("{success}%t", "Unpaused");
}
