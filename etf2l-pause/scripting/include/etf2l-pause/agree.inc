/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The agreement vote (sm_etf2l_pause_agree): a team without a pause left asks
 * its opponents for one. The players of the other team agree with sm_agree
 * (!agree in chat); the game is paused for the asking team as soon as
 * sm_etf2l_pause_agree_min of them did (all of them when the team is
 * smaller), and the vote fails after VOTE_SECONDS. The pause costs the asking
 * team nothing. A team asks again only ASK_INTERVAL seconds after its last
 * vote began, also after a switch of sides. Turning sm_etf2l_pause_agree off
 * ends a running vote without a message. No menu is shown for it: the game
 * runs during the vote, and an open menu takes the number keys from the
 * weapons. A player who opens the pause panel can agree there.
 */

#if defined _etf2l_pause_agree_included
#endinput
#endif
#define _etf2l_pause_agree_included

#define VOTE_SECONDS 20
#define ASK_INTERVAL 60.0

static ConVar s_Enabled;
static ConVar s_Min;
// The team whose vote runs, TEAM_NONE without one.
static int s_AskingTeam = TEAM_NONE;
static float s_VoteEndsAt;
static int s_YesNeeded;
// Whether the plugin asks for a missing player of the team, not a player.
static bool s_ForMissingPlayer;
static bool s_Agreed[MAXPLAYERS + 1];
// The engine time from which each roster may ask again.
static float s_MayAskAt[ROSTERS];

void Agree_Init() {
	s_Enabled = CreateConVar("sm_etf2l_pause_agree", "0",
	                         "Whether a team without a pause left can pause a match when its opponents agree in a vote",
	                         _, true, 0.0, true, 1.0);
	s_Enabled.AddChangeHook(OnEnabledChanged);
	s_Min = CreateConVar("sm_etf2l_pause_agree_min", "3",
	                     "How many players of the other team must agree to such a pause "
	                     ... "(all of them when the team is smaller)",
	                     _, true, 1.0);
	RegConsoleCmd("sm_agree", OnAgreeCommand, "Agrees to the pause the other team asks for");
}

void Agree_OnMapStart() {
	EndVote();
	for (int roster = 0; roster < ROSTERS; roster++) {
		s_MayAskAt[roster] = 0.0;
	}
}

// Starts the vote of the team's opponents, or tells the player who asked
// (0 for the plugin, which is told nothing) why there is none. The plugin
// asks for a missing player of the team.
void Agree_Ask(int team, int client, bool forMissingPlayer) {
	if (!s_Enabled.BoolValue) {
		Refuse(client, "No pauses left");
		return;
	}
	if (s_AskingTeam != TEAM_NONE) {
		Refuse(client, "Agree running");
		return;
	}
	float now = GetEngineTime();
	int roster = Match_RosterOf(team);
	if (now < s_MayAskAt[roster]) {
		Refuse(client, "Agree wait", RoundToCeil(s_MayAskAt[roster] - now));
		return;
	}
	int opponents = Match_OpponentOf(team);
	int voters = CountPlayers(opponents);
	if (voters == 0) {
		Refuse(client, "Agree nobody");
		return;
	}
	s_AskingTeam = team;
	s_VoteEndsAt = now + float(VOTE_SECONDS);
	s_MayAskAt[roster] = now + ASK_INTERVAL;
	s_ForMissingPlayer = forMissingPlayer;
	s_YesNeeded = s_Min.IntValue < voters ? s_Min.IntValue : voters;

	char asking[ESCAPED_TEAM_NAME_LENGTH];
	Match_GetEscapedTeamName(team, asking, sizeof(asking));
	char asked[ESCAPED_TEAM_NAME_LENGTH];
	Match_GetEscapedTeamName(opponents, asked, sizeof(asked));
	ETF2L_PrintToChatAll("{warning}%t", "Agree ask", asking, asked, s_YesNeeded, VOTE_SECONDS);
}

void Agree_OnGameFrame() {
	if (s_AskingTeam == TEAM_NONE) {
		return;
	}
	int team = s_AskingTeam;
	if (Engine_IsPaused() || !Match_IsLive()) {
		// Paused by someone else or no match left: nothing to agree to.
		EndVote();
		return;
	}
	if (CountAgreed(Match_OpponentOf(team)) >= s_YesNeeded) {
		bool forMissingPlayer = s_ForMissingPlayer;
		EndVote();
		Pause_ByAgreement(team, forMissingPlayer);
		return;
	}
	if (GetEngineTime() < s_VoteEndsAt) {
		return;
	}
	EndVote();
	char asking[ESCAPED_TEAM_NAME_LENGTH];
	Match_GetEscapedTeamName(team, asking, sizeof(asking));
	char asked[ESCAPED_TEAM_NAME_LENGTH];
	Match_GetEscapedTeamName(Match_OpponentOf(team), asked, sizeof(asked));
	ETF2L_PrintToChatAll("{warning}%t", "Agree declined", asked, asking);
}

void Agree_OnClientDisconnect(int client) {
	s_Agreed[client] = false;
}

bool Agree_IsEnabled() {
	return s_Enabled.BoolValue;
}

// The team whose vote runs, TEAM_NONE without one.
int Agree_AskingTeam() {
	return s_AskingTeam;
}

int Agree_SecondsLeft() {
	if (s_AskingTeam == TEAM_NONE) {
		return 0;
	}
	float left = s_VoteEndsAt - GetEngineTime();
	return left > 0.0 ? RoundToCeil(left) : 0;
}

// How many more players of the asked team must agree.
int Agree_MoreNeeded() {
	if (s_AskingTeam == TEAM_NONE) {
		return 0;
	}
	int more = s_YesNeeded - CountAgreed(Match_OpponentOf(s_AskingTeam));
	return more > 0 ? more : 0;
}

// The seconds until the team may ask again, 0 when it may.
int Agree_SecondsUntilAsk(int team) {
	float wait = s_MayAskAt[Match_RosterOf(team)] - GetEngineTime();
	return wait > 0.0 ? RoundToCeil(wait) : 0;
}

// Whether the client is a player of the team that is asked.
bool Agree_IsAsked(int client) {
	return s_AskingTeam != TEAM_NONE
		&& Match_IsPlayer(client)
		&& GetClientTeam(client) == Match_OpponentOf(s_AskingTeam);
}

bool Agree_HasAgreed(int client) {
	return s_Agreed[client];
}

// An asked player agrees to the pause.
void Agree_Accept(int client) {
	if (!Agree_IsAsked(client)) {
		ThrowError("Client %d is not asked for a pause", client);
	}
	if (s_Agreed[client]) {
		return;
	}
	s_Agreed[client] = true;
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	ETF2L_PrintToChatAll("%t", "Agree count", name, CountAgreed(GetClientTeam(client)), s_YesNeeded);
}

// Turned off, the vote ends like one whose match is no longer live: without
// a message.
static void OnEnabledChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (convar.BoolValue) {
		return;
	}
	EndVote();
}

static Action OnAgreeCommand(int client, int args) {
	if (!Agree_IsAsked(client)) {
		ETF2L_Reply(client, "{muted}%t", "Agree nothing");
		return Plugin_Handled;
	}
	Agree_Accept(client);
	return Plugin_Handled;
}

static void Refuse(int client, const char[] phrase, int seconds = 0) {
	if (client == 0) {
		return;
	}
	ETF2L_PrintToChat(client, "{warning}%t", phrase, seconds);
}

static int CountPlayers(int team) {
	int players = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (Match_IsPlayer(client) && GetClientTeam(client) == team) {
			players++;
		}
	}
	return players;
}

// The players of the asked team who agreed; who left it is not counted.
static int CountAgreed(int team) {
	int agreed = 0;
	for (int client = 1; client <= MaxClients; client++) {
		if (s_Agreed[client] && Match_IsPlayer(client) && GetClientTeam(client) == team) {
			agreed++;
		}
	}
	return agreed;
}

static void EndVote() {
	s_AskingTeam = TEAM_NONE;
	s_ForMissingPlayer = false;
	for (int client = 1; client <= MaxClients; client++) {
		s_Agreed[client] = false;
	}
}
