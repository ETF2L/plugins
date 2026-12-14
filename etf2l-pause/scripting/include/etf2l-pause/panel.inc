/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The pause panel: what the teams may still pause, the extra pause, the
 * running pause, the request for an agreed pause and the ready vote, with
 * what the player can do about it. A player opens it with sm_pause (!pause in chat) or from the
 * entry "pause" of the ETF2L menu, when the etf2l plugin runs; it stays
 * open until closed and is redrawn once a second.
 *
 * It is an ETF2L panel with its items on fixed keys and Back or Exit on 0.
 * On every pause it is forced open for each player who has no panel open,
 * also for one who joins meanwhile, without the 0 key, and closes with the
 * unpause.
 */

#if defined _etf2l_pause_panel_included
#endinput
#endif
#define _etf2l_pause_panel_included

#define PANEL_REDRAW_INTERVAL 1.0
// The forced panel is sent for this long and redrawn every second while the
// game is paused. Cancelling a menu sends nothing to the client, so after
// the unpause the client hides it once this time runs out.
#define FORCED_PANEL_SECONDS 2
#define PANEL_ID "pause"
#define PANEL_KEY_ACTION 6
#define PANEL_KEY_RESET 7
#define PANEL_KEY_OPT_OUT 8
#define PANEL_ITEM_ACTION "action"
#define PANEL_ITEM_RESET "reset"
#define PANEL_ITEM_OPT_OUT "optout"
#define RESET_CONFIRM_SECONDS 5.0
// A press of the action key this soon after a redraw changed what it does
// was meant for what it did before, and is ignored.
#define ACTION_CHANGE_GRACE 1.0
// The ready line names the players who are not ready when this few are.
#define NOT_READY_NAMED 3
#define NAME_SHOWN_LENGTH 16

// How a client's panel was opened; PanelOrigin_None while it has none.
enum PanelOrigin {
	PanelOrigin_None,
	// By the pause: without the 0 key.
	PanelOrigin_Forced,
	// From the ETF2L menu: 0 goes back to it.
	PanelOrigin_Menu,
	// With sm_pause: 0 closes it.
	PanelOrigin_Command
};

// What the action key does for a client. The ones after PanelAction_None
// are shown disabled and do nothing.
enum PanelAction {
	PanelAction_Pause,
	PanelAction_Ask,
	PanelAction_Accept,
	PanelAction_Ready,
	PanelAction_Unready,
	PanelAction_Unpause,
	PanelAction_Cancel,
	PanelAction_None,
	PanelAction_NoPauseLeft,
	PanelAction_AskLater,
	PanelAction_Accepted,
	PanelAction_CancelBlocked
};

static PanelOrigin s_Origin[MAXPLAYERS + 1];
// Whether the client's panel was forced open, or the client had one, in
// this pause.
static bool s_SeenThisPause[MAXPLAYERS + 1];
static float s_ResetArmedUntil[MAXPLAYERS + 1];
// The action the client's panel shows on its action key, and the engine
// time from which a press of it counts, after a redraw changed it.
static PanelAction s_ShownAction[MAXPLAYERS + 1] = {PanelAction_None, ...};
static float s_ActionSettlesAt[MAXPLAYERS + 1];
static float s_NextRedraw;

/**
 * Registers sm_pause, which shows the pause panel.
 */
void Panel_Init() {
	RegConsoleCmd("sm_pause", OnPauseCommand, "Shows the pause panel");
}

/**
 * Opens the panel for everyone at the start of a pause.
 */
void Panel_OnPaused() {
	for (int client = 1; client <= MaxClients; client++) {
		s_SeenThisPause[client] = s_Origin[client] != PanelOrigin_None;
	}
	ForceOpen();
}

/**
 * The forced panels close; the ones the players opened stay.
 */
void Panel_OnUnpaused() {
	for (int client = 1; client <= MaxClients; client++) {
		if (s_Origin[client] != PanelOrigin_Forced) {
			continue;
		}
		s_Origin[client] = PanelOrigin_None;
		if (IsClientInGame(client)) {
			CancelClientMenu(client);
		}
	}
	RedrawAll();
}

/**
 * Redraws the open panels every PANEL_REDRAW_INTERVAL, and opens them for
 * everyone during a pause.
 */
void Panel_OnGameFrame() {
	float now = GetEngineTime();
	if (now < s_NextRedraw) {
		return;
	}
	s_NextRedraw = now + PANEL_REDRAW_INTERVAL;
	if (Engine_IsPaused()) {
		ForceOpen();
	}
	RedrawAll();
}

/**
 * Forgets every client's panel.
 */
void Panel_OnMapEnd() {
	for (int client = 1; client <= MaxClients; client++) {
		Panel_OnClientDisconnect(client);
	}
}

/**
 * Forgets the panel of a client who left.
 */
void Panel_OnClientDisconnect(int client) {
	s_Origin[client] = PanelOrigin_None;
	s_SeenThisPause[client] = false;
	s_ResetArmedUntil[client] = 0.0;
	s_ActionSettlesAt[client] = 0.0;
}

static Action OnPauseCommand(int client, int args) {
	if (client == 0 || !IsClientInGame(client)) {
		ETF2L_Reply(client, "{warning}%t", "Panel in game only");
		return Plugin_Handled;
	}
	Open(client, PanelOrigin_Command);
	return Plugin_Handled;
}

/**
 * Opens the panel from the entry of the ETF2L menu, with Back to it.
 */
void Panel_OpenFromMenu(int client) {
	Open(client, PanelOrigin_Menu);
}

/**
 * The label of the entry of the ETF2L menu: the pause's state.
 */
void Panel_FormatMenuEntry(int client, char[] label, int maxlength) {
	if (Pause_IsCountingDown()) {
		FormatEx(label, maxlength, "%T", "Entry unpausing", client);
	} else if (Engine_IsPaused()) {
		char clock[16];
		Duration_Format(RoundToFloor(Pause_SecondsPaused()), clock, sizeof(clock));
		FormatEx(label, maxlength, "%T", "Entry paused", client, clock);
	} else if (Agree_AskingTeam() != TEAM_NONE) {
		char team[TEAM_NAME_LENGTH];
		Match_TeamName(Agree_AskingTeam(), team, sizeof(team));
		FormatEx(label, maxlength, "%T", "Entry asks", client, team);
	} else {
		FormatEx(label, maxlength, "%T", "Entry", client);
	}
}

// A new panel; the one the client may have open closes first, which forgets
// its origin, so the new origin is set after.
static void Open(int client, PanelOrigin origin) {
	s_SeenThisPause[client] = true;
	if (BuildPanel(client, origin).Show(client, ETF2LPanelPlace_Root)) {
		s_Origin[client] = origin;
	}
}

// Forces the panel open for every player who has not had one in this pause,
// unless a vote runs or the player has another menu open: it would cancel
// them, and a vote would lose the player's vote.
static void ForceOpen() {
	if (IsVoteInProgress()) {
		return;
	}
	for (int client = 1; client <= MaxClients; client++) {
		if (s_SeenThisPause[client] || !Match_IsPlayer(client) || GetClientMenu(client) != MenuSource_None) {
			continue;
		}
		Open(client, PanelOrigin_Forced);
	}
}

// Redraws every open panel for what happened meanwhile, which may change
// what its action key does.
static void RedrawAll() {
	for (int client = 1; client <= MaxClients; client++) {
		if (s_Origin[client] == PanelOrigin_None) {
			continue;
		}
		PanelAction shown = s_ShownAction[client];
		Redraw(client);
		if (s_ShownAction[client] != shown) {
			s_ActionSettlesAt[client] = GetEngineTime() + ACTION_CHANGE_GRACE;
		}
	}
}

// The panel in place of the open one; a client whose panel is no longer open
// has none.
static void Redraw(int client) {
	if (!BuildPanel(client, s_Origin[client]).Redraw(client)) {
		s_Origin[client] = PanelOrigin_None;
	}
}

// 0 as Back or Exit, another menu, a timeout or the client leaving: the
// panel is closed, the include leads Back to the ETF2L menu. A selected item
// redraws it, so it never closes as selected.
static void OnPanelClose(int client, const char[] panelId, ETF2LPanelCloseReason reason) {
	s_Origin[client] = PanelOrigin_None;
}

// ---------------------------------------------------------------- drawing

static ETF2LPanel BuildPanel(int client, PanelOrigin origin) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_ID, OnPanelSelect);
	if (origin == PanelOrigin_Forced) {
		panel.Time = FORCED_PANEL_SECONDS;
	}
	char line[ETF2L_PANEL_TEXT_LENGTH];

	FormatTitle(client, line, sizeof(line));
	panel.SetTitle("%s", line);
	// Blocks are separated by a blank line; a block without lines adds none.
	if (Match_IsLive()) {
		panel.AddText(" ");
		AddBudget(panel, client, TEAM_RED);
		AddBudget(panel, client, TEAM_BLU);
		if (Extra_IsEnabled()) {
			Extra_Describe(client, line, sizeof(line));
			panel.AddText("%s", line);
		}
	}
	if (HasState()) {
		panel.AddText(" ");
		AddState(panel, client);
	}

	PanelAction action = ActionOf(client);
	s_ShownAction[client] = action;
	bool mayReset = MayReset(client);
	if (action != PanelAction_None || mayReset) {
		panel.AddText(" ");
	}
	if (action != PanelAction_None) {
		FormatAction(client, action, line, sizeof(line));
		panel.AddItemOnKey(PANEL_KEY_ACTION, PANEL_ITEM_ACTION, line, action > PanelAction_None);
	}
	if (mayReset) {
		bool armed = GetEngineTime() < s_ResetArmedUntil[client];
		FormatEx(line, sizeof(line), "%T", armed ? "Panel reset confirm" : "Panel reset", client);
		panel.AddItemOnKey(PANEL_KEY_RESET, PANEL_ITEM_RESET, line);
	}
	if (Auto_IsEnabled()) {
		panel.AddText(" ");
		FormatEx(line, sizeof(line), "%s %T", Auto_HasOptedOut(client) ? "[ ]" : "[X]", "Panel opt out", client);
		panel.AddItemOnKey(PANEL_KEY_OPT_OUT, PANEL_ITEM_OPT_OUT, line);
	}
	if (origin == PanelOrigin_Forced) {
		panel.HideZeroKey();
	}
	panel.OnClose(OnPanelClose);
	return panel;
}

static void FormatTitle(int client, char[] title, int maxlength) {
	if (Pause_IsCountingDown()) {
		FormatEx(title, maxlength, "%T", "Panel title countdown", client, Pause_CountdownSecondsLeft());
		return;
	}
	if (!Engine_IsPaused()) {
		bool requested = Agree_AskingTeam() != TEAM_NONE;
		FormatEx(title, maxlength, "%T", requested ? "Panel title request" : "Panel title", client);
		return;
	}
	char clock[16];
	Duration_Format(RoundToFloor(Pause_SecondsPaused()), clock, sizeof(clock));
	int owner = Pause_Team();
	char team[TEAM_NAME_LENGTH];
	if (owner != TEAM_NONE) {
		Match_TeamName(owner, team, sizeof(team));
	}
	switch (Pause_Kind()) {
		case PauseKind_Manual: {
			FormatEx(title, maxlength, "%T", "Panel title manual", client, clock, team);
		}
		case PauseKind_Auto: {
			FormatEx(title, maxlength, "%T", "Panel title automatic", client, clock, team);
		}
		case PauseKind_Agreed: {
			FormatEx(title, maxlength, "%T", "Panel title agreed", client, clock, team);
		}
		case PauseKind_Extra: {
			FormatEx(title, maxlength, "%T", "Panel title extra", client, clock, team);
		}
		case PauseKind_Unbound: {
			bool byReferee = Match_IsLive();
			FormatEx(title, maxlength, "%T", byReferee ? "Panel title referee" : "Panel title paused", client, clock);
		}
	}
}

static void AddBudget(ETF2LPanel panel, int client, int team) {
	char name[TEAM_NAME_LENGTH];
	Match_TeamName(team, name, sizeof(name));
	char budget[96];
	Budget_Describe(team, client, budget, sizeof(budget));
	panel.AddText("%s: %s", name, budget);
}

// Whether AddState adds any line.
static bool HasState() {
	if (!Engine_IsPaused()) {
		return Agree_AskingTeam() != TEAM_NONE;
	}
	if (Budget_PauseSecondsLeft() != NO_TIME_LIMIT) {
		return true;
	}
	return Ready_IsRequired() && !Pause_IsCountingDown();
}

// The lines of the running pause or request.
static void AddState(ETF2LPanel panel, int client) {
	char line[ETF2L_PANEL_TEXT_LENGTH];
	char clock[16];
	if (Engine_IsPaused()) {
		float secondsLeft = Budget_PauseSecondsLeft();
		if (secondsLeft != NO_TIME_LIMIT) {
			Duration_Format(RoundToCeil(secondsLeft), clock, sizeof(clock));
			FormatEx(line, sizeof(line), "%T", "Panel time left", client, clock);
			panel.AddText("%s", line);
		}
		if (Ready_IsRequired() && !Pause_IsCountingDown()) {
			FormatReady(client, line, sizeof(line));
			panel.AddText("%s", line);
		}
		return;
	}
	int asking = Agree_AskingTeam();
	if (asking == TEAM_NONE) {
		return;
	}
	int asked = Game_OpponentOf(asking);
	char askingName[TEAM_NAME_LENGTH];
	Match_TeamName(asking, askingName, sizeof(askingName));
	char askedName[TEAM_NAME_LENGTH];
	Match_TeamName(asked, askedName, sizeof(askedName));
	int team = GetClientTeam(client);
	if (team == asked) {
		FormatEx(line, sizeof(line), "%T", "Panel request asked", client, askingName);
	} else if (team == asking) {
		FormatEx(line, sizeof(line), "%T", "Panel request asking", client, askedName);
	} else {
		FormatEx(line, sizeof(line), "%T", "Panel request others", client, askingName, askedName);
	}
	panel.AddText("%s", line);
	panel.AddText(" ");
	Duration_Format(Agree_SecondsLeft(), clock, sizeof(clock));
	FormatEx(line, sizeof(line), "%T", "Panel request needed", client, Agree_MoreNeeded(), askedName, clock);
	panel.AddText("%s", line);
}

static void FormatReady(int client, char[] line, int maxlength) {
	int voters = Ready_CountVoters();
	int ready = Ready_CountReady();
	int notReady = voters - ready;
	if (notReady > 0 && notReady <= NOT_READY_NAMED) {
		char names[NOT_READY_NAMED * (NAME_SHOWN_LENGTH + 2)];
		JoinNotReady(names, sizeof(names));
		FormatEx(line, maxlength, "%T", "Panel waiting for", client, names);
		return;
	}
	char red[TEAM_NAME_LENGTH];
	Match_TeamName(TEAM_RED, red, sizeof(red));
	char blu[TEAM_NAME_LENGTH];
	Match_TeamName(TEAM_BLU, blu, sizeof(blu));
	FormatEx(line, maxlength, "%T", "Panel ready", client, Ready_CountReadyOf(TEAM_RED), red,
	         Ready_CountReadyOf(TEAM_BLU), blu, ready, voters);
}

static void JoinNotReady(char[] names, int maxlength) {
	for (int voter = 1; voter <= MaxClients; voter++) {
		if (!Ready_IsVoter(voter) || Ready_IsReady(voter)) {
			continue;
		}
		// The buffer's size cuts the name short.
		char name[NAME_SHOWN_LENGTH + 1];
		GetClientName(voter, name, sizeof(name));
		if (names[0] != '\0') {
			StrCat(names, maxlength, ", ");
		}
		StrCat(names, maxlength, name);
	}
}

// ---------------------------------------------------------------- actions

// What key 6 does, by the rules of the pause commands.
static PanelAction ActionOf(int client) {
	if (!Pause_MayUse(client)) {
		return PanelAction_None;
	}
	if (Engine_IsPaused()) {
		return PausedActionOf(client);
	}
	if (!Pause_IsTeamPause(client)) {
		return PanelAction_Pause;
	}
	int team = GetClientTeam(client);
	int asking = Agree_AskingTeam();
	if (asking == team) {
		return PanelAction_None;
	}
	if (Agree_IsAsked(client)) {
		return Agree_HasAgreed(client) ? PanelAction_Accepted : PanelAction_Accept;
	}
	if (Budget_Has(team, PauseKind_Manual) || Extra_IsAvailable()) {
		return PanelAction_Pause;
	}
	if (!Agree_IsEnabled()) {
		return PanelAction_NoPauseLeft;
	}
	return Agree_SecondsUntilAsk(team) > 0 ? PanelAction_AskLater : PanelAction_Ask;
}

static PanelAction PausedActionOf(int client) {
	if (Pause_IsCountingDown()) {
		return Pause_IsCountdownForced() ? PanelAction_CancelBlocked : PanelAction_Cancel;
	}
	if (!Pause_IsUnpauseVoted(client)) {
		return PanelAction_Unpause;
	}
	return Ready_IsReady(client) ? PanelAction_Unready : PanelAction_Ready;
}

static void FormatAction(int client, PanelAction action, char[] label, int maxlength) {
	int team = GetClientTeam(client);
	char opponents[TEAM_NAME_LENGTH];
	if (Game_IsPlayingTeam(team)) {
		Match_TeamName(Game_OpponentOf(team), opponents, sizeof(opponents));
	}
	char clock[16];
	switch (action) {
		case PanelAction_Pause: {
			FormatEx(label, maxlength, "%T", "Panel pause", client);
		}
		case PanelAction_Ask: {
			FormatEx(label, maxlength, "%T", "Panel ask", client, opponents);
		}
		case PanelAction_AskLater: {
			Duration_Format(Agree_SecondsUntilAsk(team), clock, sizeof(clock));
			FormatEx(label, maxlength, "%T", "Panel ask later", client, opponents, clock);
		}
		case PanelAction_NoPauseLeft: {
			FormatEx(label, maxlength, "%T", "Panel no pause left", client);
		}
		case PanelAction_Accept, PanelAction_Accepted: {
			FormatEx(label, maxlength, "%s %T", action == PanelAction_Accepted ? "[X]" : "[ ]", "Panel accept",
			         client);
		}
		case PanelAction_Ready, PanelAction_Unready: {
			FormatEx(label, maxlength, "%s %T", action == PanelAction_Unready ? "[X]" : "[ ]", "Panel ready item",
			         client);
		}
		case PanelAction_Unpause: {
			FormatEx(label, maxlength, "%T", "Panel unpause", client);
		}
		case PanelAction_Cancel, PanelAction_CancelBlocked: {
			FormatEx(label, maxlength, "%T", "Panel cancel", client);
		}
		default: {
			ThrowError("Action %d has no label", action);
		}
	}
}

static void Perform(int client, PanelAction action) {
	switch (action) {
		case PanelAction_Pause, PanelAction_Ask: {
			Pause_Start(client);
		}
		case PanelAction_Accept: {
			Agree_Accept(client);
		}
		case PanelAction_Ready, PanelAction_Unpause: {
			Pause_Unpause(client);
		}
		case PanelAction_Unready: {
			Ready_Withdraw(client);
		}
		case PanelAction_Cancel: {
			Pause_CancelUnpause(client);
		}
	}
}

static bool MayReset(int client) {
	return Match_IsLive() && Budget_MayReset(client);
}

// The first press arms the reset, a second one within RESET_CONFIRM_SECONDS
// resets.
static void PressReset(int client) {
	float now = GetEngineTime();
	if (now >= s_ResetArmedUntil[client]) {
		s_ResetArmedUntil[client] = now + RESET_CONFIRM_SECONDS;
		return;
	}
	s_ResetArmedUntil[client] = 0.0;
	Budget_ResetBy(client);
}

static void OnPanelSelect(int client, const char[] panelId, const char[] item) {
	if (s_Origin[client] == PanelOrigin_None) {
		return;
	}
	if (StrEqual(item, PANEL_ITEM_ACTION)) {
		// Only when the key still does what the panel showed, and did for
		// a while: a late "Pause now" must not unpause a game paused
		// meanwhile, also when the redraw reached the client first.
		PanelAction current = ActionOf(client);
		bool hasSettled = GetEngineTime() >= s_ActionSettlesAt[client];
		if (current == s_ShownAction[client] && hasSettled) {
			Perform(client, current);
		}
	} else if (StrEqual(item, PANEL_ITEM_RESET)) {
		if (MayReset(client)) {
			PressReset(client);
		}
	} else {
		Auto_SetOptedOut(client, !Auto_HasOptedOut(client));
	}
	// A selection closes the panel unless it is redrawn.
	if (s_Origin[client] != PanelOrigin_None && IsClientInGame(client)) {
		Redraw(client);
	}
}
