/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The server's addresses and how to connect to them, for the game and for
 * SourceTV. The fake address is read from the engine's globals g_nFakeIP and
 * g_arFakePorts, which Steam fills some time after the start of a server
 * launched with -enablefakeip; until then they read 0, the fake address is
 * pending and they are polled once a second. The direct address comes from
 * sm_etf2l_connect_direct_address, which may be a host name, else from the ip
 * cvar or the public IP Steam reports through the SteamWorks extension, with
 * hostport. The default port 27015 is left out, as clients assume it. The
 * connect commands and steam links of these addresses are made here as well,
 * with the password when sm_etf2l_connect_password shares it.
 */

#if defined _etf2l_connect_address_included
#endinput
#endif
#define _etf2l_connect_address_included

#define GAMEDATA "etf2l-connect.games"
#define FAKE_IP_SYMBOL "etf2l-connect::g_nFakeIP"
#define FAKE_PORTS_SYMBOL "etf2l-connect::g_arFakePorts"
#define LAUNCH_OPTION "-enablefakeip"
#define COMMAND_LINE_LENGTH 2048
#define POLL_INTERVAL 1.0
#define DEFAULT_PORT_SUFFIX ":27015"
#define DEFAULT_PORT 27015
#define STEAM_LINK_PREFIX "steam://connect/"

// What a connect command or address is for: the game port or SourceTV.
enum ConnectTarget {
	ConnectTarget_Game = 0,
	ConnectTarget_SourceTv
};

// The fake address of a target: none on a server launched without
// -enablefakeip, pending until Steam allocated it, unavailable when the
// gamedata cannot find it in the engine, no port for SourceTV when Steam
// allocated none for it.
enum FakeAddressState {
	FakeAddress_NotSdr = 0,
	FakeAddress_Pending,
	FakeAddress_Unavailable,
	FakeAddress_NoPort,
	FakeAddress_Allocated
};

static const char PASSWORD_CVARS[ConnectTarget][] = {"sv_password", "tv_password"};

// Whether a password cvar's value goes into the connect commands and steam
// links. One too long to be read whole is never cut: what it would go into
// is told as too long instead.
enum PasswordShare {
	PasswordShare_None = 0,
	PasswordShare_Shared,
	PasswordShare_TooLong
};

static bool s_ServerIsSdr;
// Address_Null when the gamedata did not resolve: no fake address at all.
static Address s_FakeIpGlobal = Address_Null;
static Address s_FakePortsGlobal = Address_Null;
static char s_FakeAddress[ADDRESS_LENGTH];
static char s_SourceTvAddress[ADDRESS_LENGTH];
static Handle s_PollTimer;

/**
 * Finds the engine's fake address in the gamedata, notes whether the
 * server was launched with -enablefakeip and keeps
 * sm_etf2l_connect_sdr_address read only.
 */
void Address_Init() {
	g_CvarAddress.AddChangeHook(OnAddressCvarChanged);
	s_ServerIsSdr = LaunchedWithFakeIp();
	GameData gamedata = new GameData(GAMEDATA);
	s_FakeIpGlobal = gamedata.GetAddress(FAKE_IP_SYMBOL);
	s_FakePortsGlobal = gamedata.GetAddress(FAKE_PORTS_SYMBOL);
	delete gamedata;
	if (s_FakeIpGlobal == Address_Null || s_FakePortsGlobal == Address_Null) {
		ETF2L_LogError(
			"Cannot find %s or %s in the server's binaries (Linux servers only): the fake address stays unknown",
			FAKE_IP_SYMBOL, FAKE_PORTS_SYMBOL);
	}
}

// sm_etf2l_connect_sdr_address is read only: a value set by hand or by a
// config is put back to the fake address the plugin knows.
static void OnAddressCvarChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	if (!StrEqual(newValue, s_FakeAddress)) {
		cvar.SetString(s_FakeAddress);
	}
}

/**
 * Whether the server was launched with -enablefakeip and so takes connects
 * through SDR.
 */
bool Address_ServerIsSdr() {
	return s_ServerIsSdr;
}

static bool IsFakeAddressReadable() {
	return s_FakeIpGlobal != Address_Null && s_FakePortsGlobal != Address_Null;
}

static bool HasFakeAddress() {
	return s_FakeAddress[0] != '\0';
}

/**
 * The target's fake address in buffer, empty unless it is allocated.
 */
FakeAddressState Address_GetFake(ConnectTarget target, char[] buffer, int maxlength) {
	buffer[0] = '\0';
	if (!s_ServerIsSdr) {
		return FakeAddress_NotSdr;
	}
	if (!HasFakeAddress()) {
		return IsFakeAddressReadable() ? FakeAddress_Pending : FakeAddress_Unavailable;
	}
	if (target == ConnectTarget_SourceTv && s_SourceTvAddress[0] == '\0') {
		return FakeAddress_NoPort;
	}
	strcopy(buffer, maxlength, target == ConnectTarget_SourceTv ? s_SourceTvAddress : s_FakeAddress);
	return FakeAddress_Allocated;
}

/**
 * The public IP Steam sees, asked anew each time; false while the server is
 * not logged on to Steam or Steam has not told it yet.
 */
bool Address_GetSteamPublicIp(char[] buffer, int maxlength) {
	int octets[4];
	if (!SteamWorks_GetPublicIP(octets) || octets[0] == 0) {
		buffer[0] = '\0';
		return false;
	}
	FormatEx(buffer, maxlength, "%d.%d.%d.%d", octets[0], octets[1], octets[2], octets[3]);
	return true;
}

/**
 * The target's direct address; false when it is unknown. SourceTV's is the
 * game's host with tv_port, which is never left out: SourceTV has no default
 * port clients would assume.
 */
bool Address_GetDirect(ConnectTarget target, char[] buffer, int maxlength) {
	if (!GetDirectGameAddress(buffer, maxlength)) {
		return false;
	}
	if (target == ConnectTarget_SourceTv) {
		ReplacePort(buffer, maxlength, FindConVar("tv_port").IntValue);
	}
	return true;
}

static bool GetDirectGameAddress(char[] buffer, int maxlength) {
	g_CvarDirectAddress.GetString(buffer, maxlength);
	if (buffer[0] != '\0') {
		StripDefaultPort(buffer);
		return true;
	}
	char ip[ADDRESS_LENGTH];
	FindConVar("ip").GetString(ip, sizeof(ip));
	if (!IsRoutableIp(ip) && !Address_GetSteamPublicIp(ip, sizeof(ip))) {
		buffer[0] = '\0';
		return false;
	}
	int port = FindConVar("hostport").IntValue;
	if (port == DEFAULT_PORT) {
		strcopy(buffer, maxlength, ip);
		return true;
	}
	FormatEx(buffer, maxlength, "%s:%d", ip, port);
	return true;
}

static void ReplacePort(char[] address, int maxlength, int port) {
	int portSeparator = FindCharInString(address, ':', true);
	if (portSeparator != -1) {
		address[portSeparator] = '\0';
	}
	Format(address, maxlength, "%s:%d", address, port);
}

static void StripDefaultPort(char[] address) {
	int suffix = strlen(address) - strlen(DEFAULT_PORT_SUFFIX);
	if (suffix > 0 && StrEqual(address[suffix], DEFAULT_PORT_SUFFIX)) {
		address[suffix] = '\0';
	}
}

/**
 * Re-reads the engine's globals once per map, in case Steam allocated a new
 * fake address, and polls until there is one.
 */
void Address_OnConfigsExecuted() {
	if (!s_ServerIsSdr || !IsFakeAddressReadable()) {
		return;
	}
	Update();
	if (HasFakeAddress() || s_PollTimer != null) {
		return;
	}
	s_PollTimer = CreateTimer(POLL_INTERVAL, Timer_PollFakeAddress, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

/**
 * Forgets the poll timer, which the map change kills.
 */
void Address_OnMapEnd() {
	// TIMER_FLAG_NO_MAPCHANGE kills the timer itself.
	s_PollTimer = null;
}

static Action Timer_PollFakeAddress(Handle timer) {
	Update();
	if (!HasFakeAddress()) {
		return Plugin_Continue;
	}
	s_PollTimer = null;
	return Plugin_Stop;
}

// Reads the globals; a new value is stored, published in
// sm_etf2l_connect_sdr_address, logged and forwarded. Without a SourceTV port the
// SourceTV address stays empty.
static void Update() {
	int fakeIp = LoadFromAddress(s_FakeIpGlobal, NumberType_Int32);
	if (fakeIp == 0) {
		return;
	}
	char address[ADDRESS_LENGTH];
	FormatFakeAddress(fakeIp, ReadFakePort(0), address, sizeof(address));
	int sourceTvPort = ReadFakePort(1);
	char sourceTvAddress[ADDRESS_LENGTH];
	if (sourceTvPort != 0) {
		FormatFakeAddress(fakeIp, sourceTvPort, sourceTvAddress, sizeof(sourceTvAddress));
	}
	if (StrEqual(address, s_FakeAddress) && StrEqual(sourceTvAddress, s_SourceTvAddress)) {
		return;
	}
	strcopy(s_FakeAddress, sizeof(s_FakeAddress), address);
	strcopy(s_SourceTvAddress, sizeof(s_SourceTvAddress), sourceTvAddress);
	g_CvarAddress.SetString(address);
	ETF2L_LogInfo("Fake address %s, SourceTV %s", address, sourceTvPort != 0 ? sourceTvAddress : "none");
	Api_FireFakeAddressAllocated(address, sourceTvAddress);
}

static int ReadFakePort(int index) {
	return LoadFromAddress(s_FakePortsGlobal + view_as<Address>(index * 2), NumberType_Int16) & 0xFFFF;
}

static void FormatFakeAddress(int ip, int port, char[] buffer, int maxlength) {
	FormatEx(buffer, maxlength, "%d.%d.%d.%d:%d", (ip >>> 24) & 0xFF, (ip >>> 16) & 0xFF, (ip >>> 8) & 0xFF, ip & 0xFF,
	         port);
}

// Neither unset, loopback, private (RFC 1918), carrier-grade NAT (RFC 6598,
// 100.64.0.0/10) nor link-local, the range of the fake addresses themselves.
static bool IsRoutableIp(const char[] ip) {
	if (ip[0] == '\0' || StrEqual(ip, "0.0.0.0") || StrEqual(ip, "localhost", false)) {
		return false;
	}
	static const char unroutablePrefixes[][] = {"127.", "10.", "192.168.", "169.254."};
	for (int i = 0; i < sizeof(unroutablePrefixes); i++) {
		if (StrContains(ip, unroutablePrefixes[i]) == 0) {
			return false;
		}
	}
	return !HasSecondOctetIn(ip, "172.", 16, 31) && !HasSecondOctetIn(ip, "100.", 64, 127);
}

// Whether ip starts with firstOctet (with its dot) and its second octet is
// within first and last.
static bool HasSecondOctetIn(const char[] ip, const char[] firstOctet, int first, int last) {
	if (StrContains(ip, firstOctet) != 0) {
		return false;
	}
	int secondOctet = StringToInt(ip[strlen(firstOctet)]);
	return secondOctet >= first && secondOctet <= last;
}

static bool LaunchedWithFakeIp() {
	char commandLine[COMMAND_LINE_LENGTH];
	if (!GetCommandLine(commandLine, sizeof(commandLine))) {
		ETF2L_LogError("Cannot read the server's command line, read as launched without " ... LAUNCH_OPTION);
		return false;
	}
	Format(commandLine, sizeof(commandLine), " %s ", commandLine);
	return StrContains(commandLine, " " ... LAUNCH_OPTION ... " ", false) != -1;
}

/**
 * The connect command for an address of the target, with the target's
 * password (sv_password or tv_password) when it is shared; false, with a
 * warning in the log, when the password or the whole command does not fit,
 * as a cut command would not work.
 */
bool Address_FormatConnect(ConnectTarget target, const char[] address, char[] buffer, int maxlength) {
	char password[PASSWORD_LENGTH];
	PasswordShare share = Address_GetSharedPassword(target, password, sizeof(password));
	buffer[0] = '\0';
	if (share == PasswordShare_TooLong) {
		return false;
	}
	int length = share == PasswordShare_Shared ?
		FormatEx(buffer, maxlength, "connect %s; password \"%s\"", address, password) :
		FormatEx(buffer, maxlength, "connect %s", address);
	if (length < maxlength - 1) {
		return true;
	}
	char escapedAddress[ADDRESS_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(address, escapedAddress, sizeof(escapedAddress));
	ETF2L_LogWarning("The connect command for %s with %s is longer than %d characters and is not told",
	                 escapedAddress, PASSWORD_CVARS[target], maxlength - 2);
	buffer[0] = '\0';
	return false;
}

/**
 * The target's password, when sm_etf2l_connect_password allows sharing it
 * and it is set. One with a quote cannot be given in a console command and
 * is left out, with a warning in the log; one that fills the buffer may be
 * cut and is too long, with a warning as well.
 */
PasswordShare Address_GetSharedPassword(ConnectTarget target, char[] buffer, int maxlength) {
	buffer[0] = '\0';
	if (!g_CvarPassword.BoolValue) {
		return PasswordShare_None;
	}
	FindConVar(PASSWORD_CVARS[target]).GetString(buffer, maxlength);
	if (buffer[0] == '\0') {
		return PasswordShare_None;
	}
	if (FindCharInString(buffer, '"') != -1) {
		ETF2L_LogWarning("%s holds a quote, the connect commands leave it out", PASSWORD_CVARS[target]);
		buffer[0] = '\0';
		return PasswordShare_None;
	}
	if (strlen(buffer) >= maxlength - 1) {
		ETF2L_LogWarning("%s is longer than %d characters, the connect commands and steam links are not told",
		                 PASSWORD_CVARS[target], maxlength - 2);
		buffer[0] = '\0';
		return PasswordShare_TooLong;
	}
	return PasswordShare_Shared;
}

/**
 * steam://connect/host[:port][/password] for a game address, with the
 * password shared under the same rule as in the connect commands and
 * percent-encoded, as it is a path segment of the link; false, with a
 * warning in the log, when the password or the whole link does not fit.
 */
bool Address_FormatSteamLink(const char[] address, char[] buffer, int maxlength) {
	char password[PASSWORD_LENGTH];
	PasswordShare share = Address_GetSharedPassword(ConnectTarget_Game, password, sizeof(password));
	buffer[0] = '\0';
	if (share == PasswordShare_TooLong) {
		return false;
	}
	if (share == PasswordShare_None) {
		FormatEx(buffer, maxlength, STEAM_LINK_PREFIX ... "%s", address);
		return true;
	}
	char encoded[PASSWORD_LENGTH * 3];
	PercentEncode(password, encoded, sizeof(encoded));
	if (FormatEx(buffer, maxlength, STEAM_LINK_PREFIX ... "%s/%s", address, encoded) < maxlength - 1) {
		return true;
	}
	char escapedAddress[ADDRESS_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(address, escapedAddress, sizeof(escapedAddress));
	ETF2L_LogWarning("The steam link for %s with the password is longer than %d characters and is not told",
	                 escapedAddress, maxlength - 2);
	buffer[0] = '\0';
	return false;
}

// Every byte but the unreserved characters of RFC 3986 as %XX.
static void PercentEncode(const char[] text, char[] buffer, int maxlength) {
	int written = 0;
	for (int i = 0; text[i] != '\0' && written < maxlength - 3; i++) {
		int byte = text[i] & 0xFF;
		if (IsUnreservedUrlByte(byte)) {
			buffer[written++] = byte;
			continue;
		}
		written += FormatEx(buffer[written], maxlength - written, "%%%02X", byte);
	}
	buffer[written] = '\0';
}

static bool IsUnreservedUrlByte(int byte) {
	return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') ||
		byte == '-' || byte == '.' || byte == '_' || byte == '~';
}
