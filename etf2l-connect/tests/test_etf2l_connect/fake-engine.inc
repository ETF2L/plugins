/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The engine's stand-in. smrunner has no engine, no game events and no
 * SDKTools or DHooks, and test.sh compiles the plugin with both extensions
 * optional, so this plugin answers for them:
 *
 * - The command line is GetCommandLine mocked, with -enablefakeip unless the
 *   test's name holds "WithoutSdr".
 * - The fake address: GameData.GetAddress is mocked to give two fake
 *   addresses for the engine's globals, and LoadFromAddress reads the fake
 *   IP and ports from this plugin's globals (169.254.236.50, game port 41888,
 *   SourceTV 41889). "Pending" in a test's name starts without a fake IP,
 *   "WithoutSourceTvPort" without a SourceTV port, "WithoutGamedata" leaves
 *   the gamedata unresolved and "WithoutFakePortsSymbol" only the fake
 *   ports' global. "ByDisplacement" resolves the globals as on 64-bit
 *   Windows: only their "::displacement" entries, whose displacements
 *   LoadFromAddress gives, lead to them.
 * - The status detour: this plugin provides DynamicDetour.FromConf and
 *   DynamicDetour.Enable, keeps the post callback the plugin enables and has
 *   a "status" command of its own that calls it, as the engine's status
 *   callback returns. "WithoutGamedata" gives no detour, "DetourFails" one
 *   that cannot be enabled.
 * - SourceTV's tv_port and tv_password are created here, as the simulated
 *   server has neither.
 * - Game events: HookEvent is mocked to keep the plugin's callbacks of
 *   player_connect and player_connect_client, which the tests call with a
 *   fake event whose Event natives are mocked to answer from this plugin's
 *   globals. AddGameLogHook is mocked the same way, for the game log lines.
 * - CreateDialog (the connect dialog of the offer) and QueryClientConVar are
 *   mocked: the dialog is kept, the query answered by the test.
 */

// The callbacks the mocks get are cells; this plugin's own native gives
// them back as functions.
native Function Test_CellToFunction(any cell);

enum DetourStandIn {
	Detour_Enabled = 0,
	Detour_Missing,
	Detour_EnableFails
};

// The engine as the stand-ins answer it.
bool g_LaunchedWithFakeIp;
bool g_GamedataResolves;
bool g_FakePortsResolve;
bool g_GlobalsByDisplacement;
int g_FakeIp;
int g_SourceTvFakePort;
DetourStandIn g_Detour;

// The status detour's post callback, once enabled.
Handle g_StatusPlugin;
Function g_StatusCallback;

// The game event callbacks, the fake event's values and what was set on it.
Handle g_EventPlugin;
Function g_PlayerConnectCallback;
Function g_PlayerConnectClientCallback;
int g_EventIndex;
char g_EventAddress[64];
char g_EventName[64];
bool g_EventBot;
bool g_EventBroadcastDisabled;

// The game log hook.
Handle g_LogHookPlugin;
Function g_LogHook;

// The last connect dialog and the cvar query waiting for its answer.
int g_DialogCount;
char g_DialogTitle[512];
float g_DialogTime;
Handle g_QueryPlugin;
Function g_QueryCallback;
int g_QueryClient;

// --------------------------------------------------------------- setup

// The natives provided in place of DHooks' detour and the one that gives a
// mock's callback back as a function, before the plugin loads.
void CreateEngineNatives() {
	CreateNative("DynamicDetour.FromConf", Native_DetourFromConf);
	CreateNative("DynamicDetour.Enable", Native_DetourEnable);
	CreateNative("Test_CellToFunction", Native_CellToFunction);
}

// SourceTV's cvars and the engine's status command, which the simulated
// server does not have.
void CreateEngineCommands() {
	CreateConVar("tv_port", "27020", "SourceTV's port, which the simulated server does not have");
	CreateConVar("tv_password", "", "SourceTV's password, which the simulated server does not have");
	RegConsoleCmd("status", Command_Status, "The engine's status, which ends in the plugin's post-detour");
}

// The engine's state by the test's name and the mocks that answer from it,
// before the plugin starts.
void BootFakeEngine(const char[] test) {
	g_LaunchedWithFakeIp = StrContains(test, "WithoutSdr") == -1;
	g_GamedataResolves = StrContains(test, "WithoutGamedata") == -1;
	g_FakePortsResolve = StrContains(test, "WithoutFakePortsSymbol") == -1;
	g_GlobalsByDisplacement = StrContains(test, "ByDisplacement") != -1;
	g_FakeIp = StrContains(test, "Pending") == -1 ? FAKE_IP : 0;
	g_SourceTvFakePort = StrContains(test, "WithoutSourceTvPort") == -1 ? SOURCETV_FAKE_PORT : 0;
	g_Detour = Detour_Enabled;
	if (!g_GamedataResolves) {
		g_Detour = Detour_Missing;
	} else if (StrContains(test, "DetourFails") != -1) {
		g_Detour = Detour_EnableFails;
	}

	Runner.MockNative("GetCommandLine", Mock_GetCommandLine);
	Runner.MockNative("GameData.GetAddress", Mock_GameDataGetAddress);
	Runner.MockNative("LoadFromAddress", Mock_LoadFromAddress);
	Runner.MockNative("HookEvent", Mock_HookEvent);
	Runner.MockNative("Event.GetInt", Mock_EventGetInt);
	Runner.MockNative("Event.GetBool", Mock_EventGetBool);
	Runner.MockNative("Event.GetString", Mock_EventGetString);
	Runner.MockNative("Event.BroadcastDisabled.set", Mock_EventSetBroadcastDisabled);
	Runner.MockNative("AddGameLogHook", Mock_AddGameLogHook);
	Runner.MockNative("CreateDialog", Mock_CreateDialog);
	Runner.MockNative("QueryClientConVar", Mock_QueryClientConVar);
}

// ----------------------------------------------------------- stand-ins

static any Mock_GetCommandLine(RunnerCall call) {
	call.SetArgString(1, g_LaunchedWithFakeIp ? LAUNCH_WITH_FAKE_IP : LAUNCH_WITHOUT_FAKE_IP, call.Arg(2));
	return true;
}

static any Mock_GameDataGetAddress(RunnerCall call) {
	if (!g_GamedataResolves) {
		return Address_Null;
	}
	char name[64];
	call.GetArgString(2, name, sizeof(name));
	bool isDisplacement = StrContains(name, "::displacement") != -1;
	if (g_GlobalsByDisplacement != isDisplacement) {
		return Address_Null;
	}
	if (isDisplacement) {
		return StrContains(name, "g_nFakeIP") != -1 ? FAKE_IP_DISPLACEMENT : FAKE_PORTS_DISPLACEMENT;
	}
	if (StrContains(name, "g_nFakeIP") != -1) {
		return FAKE_IP_GLOBAL;
	}
	return g_FakePortsResolve ? FAKE_PORTS_GLOBAL : Address_Null;
}

static any Mock_LoadFromAddress(RunnerCall call) {
	Address address = view_as<Address>(call.Arg(1));
	// A displacement counts from its own end, 4 bytes on.
	if (address == FAKE_IP_DISPLACEMENT) {
		return view_as<int>(FAKE_IP_GLOBAL) - view_as<int>(FAKE_IP_DISPLACEMENT) - 4;
	}
	if (address == FAKE_PORTS_DISPLACEMENT) {
		return view_as<int>(FAKE_PORTS_GLOBAL) - view_as<int>(FAKE_PORTS_DISPLACEMENT) - 4;
	}
	if (address == FAKE_IP_GLOBAL) {
		return g_FakeIp;
	}
	if (address == FAKE_PORTS_GLOBAL) {
		return g_FakeIp != 0 ? FAKE_PORT : 0;
	}
	if (address == FAKE_PORTS_GLOBAL + view_as<Address>(2)) {
		return g_FakeIp != 0 ? g_SourceTvFakePort : 0;
	}
	return ThrowNativeError(SP_ERROR_NATIVE, "no stand-in for the address %x", address);
}

// A callback a mock got as a cell, as the function it is.
static any Native_CellToFunction(Handle plugin, int numParams) {
	return GetNativeCell(1);
}

// A real handle given to the plugin, which it may delete.
static any Native_DetourFromConf(Handle plugin, int numParams) {
	if (g_Detour == Detour_Missing) {
		return 0;
	}
	DataPack detour = new DataPack();
	Handle clone = CloneHandle(detour, plugin);
	delete detour;
	return clone;
}

static any Native_DetourEnable(Handle plugin, int numParams) {
	if (g_Detour == Detour_EnableFails) {
		return false;
	}
	g_StatusPlugin = plugin;
	g_StatusCallback = GetNativeFunction(3);
	return true;
}

// The engine's status: the plugin's listener noted the caller before this,
// and its post-detour runs as the command returns.
static Action Command_Status(int client, int args) {
	// no critic (ProhibitRawOutput) - the engine's own output, without a prefix
	ReplyToCommand(client, "hostname: test");
	if (g_StatusPlugin == null) {
		return Plugin_Handled;
	}
	Call_StartFunction(g_StatusPlugin, g_StatusCallback);
	Call_PushCell(0);
	Call_Finish();
	return Plugin_Handled;
}

static any Mock_HookEvent(RunnerCall call) {
	char name[64];
	call.GetArgString(1, name, sizeof(name));
	g_EventPlugin = call.Caller;
	if (StrEqual(name, "player_connect")) {
		g_PlayerConnectCallback = Test_CellToFunction(call.Arg(2));
	} else if (StrEqual(name, "player_connect_client")) {
		g_PlayerConnectClientCallback = Test_CellToFunction(call.Arg(2));
	}
	return 0;
}

static any Mock_EventGetInt(RunnerCall call) {
	char key[32];
	call.GetArgString(2, key, sizeof(key));
	return StrEqual(key, "index") ? g_EventIndex : call.Arg(3);
}

static any Mock_EventGetBool(RunnerCall call) {
	char key[32];
	call.GetArgString(2, key, sizeof(key));
	return StrEqual(key, "bot") ? g_EventBot : call.Arg(3);
}

static any Mock_EventGetString(RunnerCall call) {
	char key[32];
	call.GetArgString(2, key, sizeof(key));
	if (StrEqual(key, "address")) {
		call.SetArgString(3, g_EventAddress, call.Arg(4));
	} else if (StrEqual(key, "name")) {
		call.SetArgString(3, g_EventName, call.Arg(4));
	} else {
		call.SetArgString(3, "", call.Arg(4));
	}
	return 0;
}

static any Mock_EventSetBroadcastDisabled(RunnerCall call) {
	g_EventBroadcastDisabled = call.Arg(2);
	return 0;
}

static any Mock_AddGameLogHook(RunnerCall call) {
	g_LogHookPlugin = call.Caller;
	g_LogHook = Test_CellToFunction(call.Arg(1));
	return 0;
}

static any Mock_CreateDialog(RunnerCall call) {
	KeyValues kv = view_as<KeyValues>(call.Arg(2));
	kv.GetString("title", g_DialogTitle, sizeof(g_DialogTitle));
	g_DialogTime = kv.GetFloat("time");
	g_DialogCount++;
	return 0;
}

static any Mock_QueryClientConVar(RunnerCall call) {
	g_QueryPlugin = call.Caller;
	g_QueryCallback = Test_CellToFunction(call.Arg(3));
	g_QueryClient = call.Arg(1);
	return 1;
}
