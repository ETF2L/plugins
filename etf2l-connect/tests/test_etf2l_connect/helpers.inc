/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Helpers of the tests: players that connect directly or through SDR, the
 * engine's connect events, game log lines, the client's answer to the cvar
 * query, console lines and the reconnect at a map change.
 */

int ConnectSdrClient(const char[] name = "kaiser", const char[] steamId = "") {
	return Runner.ConnectClient(name, steamId, true, SDR_IP);
}

int ConnectDirectClient(const char[] name = "mirai") {
	return Runner.ConnectClient(name, "", true, DIRECT_IP);
}

int ConnectAdmin(const char[] name = "tobi") {
	int admin = ConnectDirectClient(name);
	SetUserFlagBits(admin, ADMFLAG_GENERIC);
	return admin;
}

// An admin with one flag for the SDR client's address, known before the
// player connects, so the admin check finds the flag.
void CreateSdrAdmin(AdminFlag flag) {
	AdminId admin = CreateAdmin("kaiser");
	admin.BindIdentity(AUTHMETHOD_IP, SDR_CLIENT_ADDRESS);
	admin.SetFlag(flag, true);
}

// The engine's player_connect and player_connect_client for the next free
// slot, as a player with the address and name connects.
void FireConnectEvents(const char[] name, const char[] address, bool bot = false) {
	int slot = 1;
	while (IsClientConnected(slot)) {
		slot++;
	}
	g_EventIndex = slot - 1;
	strcopy(g_EventAddress, sizeof(g_EventAddress), address);
	strcopy(g_EventName, sizeof(g_EventName), name);
	g_EventBot = bot;
	g_EventBroadcastDisabled = false;
	FireFakeEvent(g_PlayerConnectCallback, "player_connect");
	FireFakeEvent(g_PlayerConnectClientCallback, "player_connect_client");
}

void FireFakeEvent(Function callback, const char[] name) {
	Call_StartFunction(g_EventPlugin, callback);
	Call_PushCell(FAKE_EVENT);
	Call_PushString(name);
	Call_PushCell(false);
	Call_Finish();
}

// The game log hook's answer to a line.
Action LogLine(const char[] line) {
	Action result = Plugin_Continue;
	Call_StartFunction(g_LogHookPlugin, g_LogHook);
	Call_PushString(line);
	Call_Finish(result);
	return result;
}

// The answer of the client to the plugin's query of cl_showpluginmessages.
void AnswerPluginMessagesQuery(const char[] value) {
	Call_StartFunction(g_QueryPlugin, g_QueryCallback);
	Call_PushCell(1);
	Call_PushCell(g_QueryClient);
	Call_PushCell(ConVarQuery_Okay);
	Call_PushString("cl_showpluginmessages");
	Call_PushString(value);
	Call_Finish();
}

// Whether the client's console got exactly this line, without a prefix.
bool ConsoleLineIs(int client, const char[] line) {
	char expected[TEXT_LENGTH];
	FormatEx(expected, sizeof(expected), "%s\n", line);
	for (int i = 0; i < Runner.ClientMessageCount(client); i++) {
		char text[TEXT_LENGTH];
		if (Runner.GetClientMessage(client, i, text, sizeof(text)) == RunnerMessage_Console &&
		    StrEqual(text, expected)) {
			return true;
		}
	}
	return false;
}

// SourceMod's sequence for a client the engine connects again at a map
// change: OnClientDisconnect, the connect and the admin check, under the
// same index and user ID, run on the plugin's own callbacks, as smrunner's
// ChangeMap disconnects every client instead. Returns whether the plugin's
// OnClientConnect let the client in.
bool ReconnectAtMapChange(int client) {
	Handle plugin = FindPluginByFile(PLUGIN_FILE ... ".smx");
	CallClientCallback(plugin, "OnClientDisconnect", client);
	Call_StartFunction(plugin, GetFunctionByName(plugin, "OnClientConnect"));
	Call_PushCell(client);
	char reject[128];
	Call_PushStringEx(reject, sizeof(reject), SM_PARAM_STRING_UTF8 | SM_PARAM_STRING_COPY, SM_PARAM_COPYBACK);
	Call_PushCell(sizeof(reject));
	bool allowed;
	Call_Finish(allowed);
	if (!allowed) {
		return false;
	}
	CallClientCallback(plugin, "OnClientConnected", client);
	CallClientCallback(plugin, "OnClientPostAdminCheck", client);
	return true;
}

// The plugin's admin check for a client connected without authorization,
// whose admin check smrunner never runs.
void RunAdminCheck(int client) {
	CallClientCallback(FindPluginByFile(PLUGIN_FILE ... ".smx"), "OnClientPostAdminCheck", client);
}

void CallClientCallback(Handle plugin, const char[] name, int client) {
	Call_StartFunction(plugin, GetFunctionByName(plugin, name));
	Call_PushCell(client);
	Call_Finish();
}

void SetPassword(const char[] cvar, const char[] password) {
	FindConVar(cvar).SetString(password);
}

void RepeatChar(char[] buffer, int length, int character) {
	for (int i = 0; i < length; i++) {
		buffer[i] = character;
	}
	buffer[length] = '\0';
}
