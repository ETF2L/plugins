/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The game events, commands and cvar that move the match from one state to
 * the next, each handed to its Match_ transition, which decides what it
 * changes; and the restarts of the tournament the plugin runs itself when
 * the teams or the server empty out, since the game's ready state is
 * unreliable then.
 */

#if defined _etf2l_tournament_state_events_included
#endinput
#endif
#define _etf2l_tournament_state_events_included

// ETF2LTournament_OnAboutToEnd fires when the time limit has this many seconds left.
#define ABOUT_TO_END_SECONDS 5

/**
 * Hooks the game's events the match follows.
 */
void Events_Init() {
	// The countdown starts.
	HookEvent("teamplay_round_restart_seconds", Event_RoundRestartSeconds, EventHookMode_PostNoCopy);
	// Game over: max rounds, time limit, win limit, win difference.
	HookEvent("tf_game_over", Event_GameOver, EventHookMode_PostNoCopy);
	HookEvent("teamplay_game_over", Event_GameOver, EventHookMode_PostNoCopy);
	// Called before teamplay_round_start.
	HookEvent("teamplay_restart_round", Event_RestartRound, EventHookMode_PostNoCopy);
	HookEvent("teamplay_round_start", Event_RoundStart, EventHookMode_PostNoCopy);
	// Stalemates come as teamplay_round_win with team 0 too; teamplay_round_stalemate (sudden death) is left out.
	HookEvent("teamplay_round_win", Event_RoundWin);
	// The stopwatch's setup end and captures.
	HookEvent("teamplay_setup_finished", Event_SetupFinished, EventHookMode_PostNoCopy);
	HookEvent("teamplay_point_captured", Event_PointCaptured);
	// A team unreadies.
	HookEvent("tournament_stateupdate", Event_TournamentStateUpdate);
	// A player leaving a team unreadies it; empty teams restart the tournament.
	HookEvent("player_team", Event_PlayerTeam, EventHookMode_PostNoCopy);
	// The last player leaving the server restarts the tournament.
	HookEvent("player_disconnect", Event_PlayerDisconnect);

	RegServerCmd("mp_tournament_restart", Command_TournamentRestart);
	Conditions_TournamentConVar().AddChangeHook(OnTournamentModeChanged);

	// The time limit only shows by polling.
	CreateTimer(1.0, Timer_CheckTimeLeft, _, TIMER_REPEAT);
}

static void Event_RoundRestartSeconds(Event event, const char[] name, bool dontBroadcast) {
	Match_Start(true);
}

static void Event_GameOver(Event event, const char[] name, bool dontBroadcast) {
	Match_GameOver();
}

static void Event_RestartRound(Event event, const char[] name, bool dontBroadcast) {
	Match_Start(false);
}

static void Event_RoundStart(Event event, const char[] name, bool dontBroadcast) {
	Match_RoundStarted();
}

static void Event_RoundWin(Event event, const char[] name, bool dontBroadcast) {
	Match_RoundWon(event.GetInt("team"), event.GetBool("full_round"),
	               view_as<ETF2LWinReason>(event.GetInt("winreason")),
	               event.GetFloat("round_time"));
}

static void Event_SetupFinished(Event event, const char[] name, bool dontBroadcast) {
	Match_SetupFinished();
}

static void Event_PointCaptured(Event event, const char[] name, bool dontBroadcast) {
	Match_PointCaptured(event.GetInt("team"));
}

// Only a team unreadying stops the match, so mp_switchteams in the warmup
// does not.
static void Event_TournamentStateUpdate(Event event, const char[] name, bool dontBroadcast) {
	if (event.GetBool("namechange") || event.GetBool("readystate")) {
		return;
	}
	Match_Stop();
}

// The player is still on the old team during the event.
static void Event_PlayerTeam(Event event, const char[] name, bool dontBroadcast) {
	RequestFrame(Frame_CheckTeamsEmpty);
}

// Emptied teams confuse the game: a player who goes to spectator in the
// countdown and joins a team again resumes it. Only after both teams were
// ready (a match runs), so a single person can still ready both teams.
static void Frame_CheckTeamsEmpty(any data) {
	if (!Match_IsRunning() || GetTeamClientCount(TEAM_RED) + GetTeamClientCount(TEAM_BLU) > 0) {
		return;
	}
	ETF2L_LogInfo("The teams emptied during the match: restarting the tournament");
	ServerCommand("mp_tournament_restart");
}

// An emptied server confuses the game: when one team readied, everyone
// left and someone readies the other team, nothing happens. Outside
// tournament mode there is no ready state, and the game ignores the restart.
static void Event_PlayerDisconnect(Event event, const char[] name, bool dontBroadcast) {
	if (!Conditions_IsTournamentEnabled()) {
		return;
	}
	int leaving = GetClientOfUserId(event.GetInt("userid"));
	for (int client = 1; client <= MaxClients; client++) {
		if (client != leaving && IsClientInGame(client) && !IsClientSourceTV(client)) {
			return;
		}
	}
	ETF2L_LogInfo("The last player left the server: restarting the tournament");
	ServerCommand("mp_tournament_restart");
}

static Action Command_TournamentRestart(int args) {
	Match_Stop();
	return Plugin_Continue;
}

static void OnTournamentModeChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (StringToInt(newValue) == 0 && StringToInt(oldValue) != 0) {
		Match_Stop();
	}
}

static Action Timer_CheckTimeLeft(Handle timer) {
	int timeLeft = Conditions_GetTimeLeft();
	if (timeLeft != -1 && timeLeft <= ABOUT_TO_END_SECONDS) {
		Match_AboutToEnd();
	}
	return Plugin_Continue;
}
