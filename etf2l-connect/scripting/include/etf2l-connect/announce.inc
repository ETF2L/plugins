/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * SDR clients in the connect and join messages. By sm_etf2l_connect_sdr_announce,
 * admins get a chat line of their own, or the stock lines are replaced for
 * everyone by ones that say "via SDR": the chat line "has joined the game"
 * the client shows for the player_connect_client event, and the console line
 * "connected", the game's #Game_connected TextMsg. The event comes before
 * SourceMod's OnClientConnect, where a client may still be refused, so both
 * chat lines wait for OnClientConnected, which only accepted connects reach.
 * In the game log, by sm_etf2l_connect_sdr_log: the lines "connected,
 * address" and "entered the game" of an SDR client get the property
 * (sdr "1") appended, in the log format's own way of adding data; the
 * original line is blocked and the tagged one logged in its place.
 */

#if defined _etf2l_connect_announce_included
#endinput
#endif
#define _etf2l_connect_announce_included

#include <etf2l-common/clientinfo>

#define NOTICE_OVERRIDE "sm_etf2l_connect_notice"
#define LOG_TAG " (sdr \"1\")"
#define LOG_CONNECTED ">\" connected, address \""
#define LOG_ENTERED ">\" entered the game"
#define LOG_LINE_LENGTH 1024
#define CONNECTED_TEXT "#Game_connected"
#define TEXT_LENGTH 256

enum AnnounceAudience {
	AnnounceAudience_None = 0,
	AnnounceAudience_Admins,
	AnnounceAudience_Everyone
};

// Whether the player connecting in a slot came through SDR, by the
// player_connect event, which carries the address. The engine sends
// player_connect_client right after it, before SourceMod knows the client.
static bool s_ConnectingSdr[MAXPLAYERS + 1];
// The chat line an SDR client's connect is told with once it is accepted:
// who hears it and the name from player_connect_client. A refused connect
// leaves it, until the slot's next player_connect clears it.
static AnnounceAudience s_PendingAudience[MAXPLAYERS + 1];
static char s_PendingName[MAXPLAYERS + 1][MAX_NAME_LENGTH];

/**
 * Hooks the connect events, the game log and the TextMsg user message the
 * announcements change.
 */
void Announce_Init() {
	HookEvent("player_connect", OnPlayerConnect, EventHookMode_Pre);
	HookEvent("player_connect_client", OnPlayerConnectClient, EventHookMode_Pre);
	AddGameLogHook(OnGameLog);
	UserMsg textMsg = GetUserMessageId("TextMsg");
	if (textMsg == INVALID_MESSAGE_ID) {
		ETF2L_LogError("The game has no TextMsg user message: the console line \"connected\" stays as it is");
		return;
	}
	HookUserMessage(textMsg, OnTextMsg, true);
}

// The stock #Game_connected of an SDR client is blocked and sent again on the
// next frame, since no message may be started inside a user message hook.
static Action OnTextMsg(UserMsg msgId, BfRead message, const int[] players, int playersNum, bool reliable, bool init) {
	if (view_as<AnnounceAudience>(g_CvarAnnounce.IntValue) != AnnounceAudience_Everyone) {
		return Plugin_Continue;
	}
	int destination = message.ReadByte();
	char text[TEXT_LENGTH];
	message.ReadString(text, sizeof(text));
	if (!StrEqual(text, CONNECTED_TEXT)) {
		return Plugin_Continue;
	}
	char playerName[MAX_NAME_LENGTH];
	message.ReadString(playerName, sizeof(playerName));
	if (!IsSdrClientNamed(playerName)) {
		return Plugin_Continue;
	}
	DataPack pack = new DataPack();
	pack.WriteCell(destination);
	pack.WriteString(playerName);
	pack.WriteCell(playersNum);
	for (int i = 0; i < playersNum; i++) {
		pack.WriteCell(GetClientUserId(players[i]));
	}
	RequestFrame(Frame_SendConnected, pack);
	return Plugin_Handled;
}

static void Frame_SendConnected(DataPack pack) {
	pack.Reset();
	int destination = pack.ReadCell();
	char playerName[MAX_NAME_LENGTH];
	pack.ReadString(playerName, sizeof(playerName));
	int count = pack.ReadCell();
	for (int i = 0; i < count; i++) {
		int recipient = GetClientOfUserId(pack.ReadCell());
		if (recipient != 0 && IsClientInGame(recipient)) {
			SendTextMsg(recipient, destination, playerName);
		}
	}
	delete pack;
}

// A TextMsg as the game sends it: the destination, the text and four empty
// parameters, which the client reads all of. The client prints the text as
// it is, so it carries its own line end.
static void SendTextMsg(int recipient, int destination, const char[] playerName) {
	char text[TEXT_LENGTH];
	FormatEx(text, sizeof(text), "%T\n", "Connected Via Sdr", recipient, playerName);
	BfWrite message = view_as<BfWrite>(StartMessageOne("TextMsg", recipient, USERMSG_RELIABLE));
	message.WriteByte(destination);
	message.WriteString(text);
	for (int i = 0; i < 4; i++) {
		message.WriteString("");
	}
	EndMessage();
}

// playerName as the game sends it in #Game_connected, with every "%" of the
// name replaced by a space (the engine drops them from names already, see
// docs/sdr-internals.md).
static bool IsSdrClientNamed(const char[] playerName) {
	for (int client = 1; client <= MaxClients; client++) {
		char clientName[MAX_NAME_LENGTH];
		if (!Clients_IsSdr(client) || !GetClientName(client, clientName, sizeof(clientName))) {
			continue;
		}
		ReplaceString(clientName, sizeof(clientName), "%", " ");
		if (StrEqual(clientName, playerName)) {
			return true;
		}
	}
	return false;
}

static Action OnPlayerConnect(Event event, const char[] name, bool dontBroadcast) {
	int client = SlotClient(event);
	if (client == 0) {
		return Plugin_Continue;
	}
	char address[ADDRESS_LENGTH];
	event.GetString("address", address, sizeof(address));
	s_ConnectingSdr[client] = !event.GetBool("bot") && ClientInfo_IsSdrAddress(address);
	s_PendingAudience[client] = AnnounceAudience_None;
	return Plugin_Continue;
}

static Action OnPlayerConnectClient(Event event, const char[] name, bool dontBroadcast) {
	int client = SlotClient(event);
	if (client == 0 || !s_ConnectingSdr[client]) {
		return Plugin_Continue;
	}
	s_ConnectingSdr[client] = false;
	s_PendingAudience[client] = view_as<AnnounceAudience>(g_CvarAnnounce.IntValue);
	event.GetString("name", s_PendingName[client], sizeof(s_PendingName[]));
	if (s_PendingAudience[client] == AnnounceAudience_Everyone) {
		event.BroadcastDisabled = true;
	}
	return Plugin_Continue;
}

/**
 * The chat line of an accepted SDR client's connect, right after the
 * suppressed stock one would have been shown.
 */
void Announce_OnClientConnected(int client) {
	AnnounceAudience audience = s_PendingAudience[client];
	s_PendingAudience[client] = AnnounceAudience_None;
	switch (audience) {
		case AnnounceAudience_Admins: {
			NotifyAdmins(s_PendingName[client]);
		}
		case AnnounceAudience_Everyone: {
			char name[MAX_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
			ETF2L_Escape(s_PendingName[client], name, sizeof(name));
			ETF2L_PrintToChatAll("%t", "Joined Via Sdr", name);
		}
	}
}

// The client index of the event's "index", the player's slot; 0 when out
// of range.
static int SlotClient(Event event) {
	int client = event.GetInt("index") + 1;
	return client >= 1 && client <= MaxClients ? client : 0;
}

static void NotifyAdmins(const char[] playerName) {
	char name[MAX_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(playerName, name, sizeof(name));
	for (int admin = 1; admin <= MaxClients; admin++) {
		if (IsClientInGame(admin) && !IsFakeClient(admin) &&
		    CheckCommandAccess(admin, NOTICE_OVERRIDE, ADMFLAG_GENERIC, true)) {
			ETF2L_PrintToChat(admin, "{admin}%t", "Connecting Via Sdr", name);
		}
	}
}

static Action OnGameLog(const char[] message) {
	if (!g_CvarLog.BoolValue) {
		return Plugin_Continue;
	}
	char line[LOG_LINE_LENGTH];
	strcopy(line, sizeof(line), message);
	TrimString(line);
	if (!IsSdrConnectedLine(line) && !IsSdrEnteredLine(line)) {
		return Plugin_Continue;
	}
	LogToGame("%s" ... LOG_TAG, line);
	return Plugin_Handled;
}

// "Name<userid><steamid><>" connected, address "ip:port", taken by its last
// marker, after which only the address and the closing quote may follow.
static bool IsSdrConnectedLine(const char[] line) {
	int marker = LastIndexOf(line, LOG_CONNECTED);
	if (marker == -1) {
		return false;
	}
	int address = marker + strlen(LOG_CONNECTED);
	int quote = FindCharInString(line[address], '"');
	if (quote != strlen(line[address]) - 1) {
		return false;
	}
	return ClientInfo_IsSdrAddress(line[address]);
}

// "Name<userid><steamid><team>" entered the game, at the end of the line.
static bool IsSdrEnteredLine(const char[] line) {
	int marker = strlen(line) - strlen(LOG_ENTERED);
	if (marker <= 0 || !StrEqual(line[marker], LOG_ENTERED)) {
		return false;
	}
	int client = GetClientOfUserId(ParseLogUserId(line, marker));
	return client != 0 && Clients_IsSdr(client);
}

static int LastIndexOf(const char[] text, const char[] marker) {
	int found = -1;
	int offset = 0;
	int next;
	while ((next = StrContains(text[offset], marker)) != -1) {
		found = offset + next;
		offset = found + 1;
	}
	return found;
}

// The user ID of a player block "Name<userid><steamid><team>" ending at end,
// found from the back, since the name may hold any character; 0 when the
// block is malformed.
static int ParseLogUserId(const char[] line, int end) {
	int brackets = 0;
	for (int i = end; i > 0; i--) {
		if (line[i] != '<') {
			continue;
		}
		brackets++;
		if (brackets == 3) {
			return StringToInt(line[i + 1]);
		}
	}
	return 0;
}
