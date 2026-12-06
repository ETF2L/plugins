/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The sections of the report, each as lines for a fenced block. A file's
 * SHA-256 comes from the digests the report collected, by the file's path;
 * a file without one shows "-".
 */

#if defined _etf2l_feedback_sections_included
#endinput
#endif
#define _etf2l_feedback_sections_included

#define SECTIONS_VALUE_LENGTH 512
#define SECTIONS_DIGEST_LENGTH 72
#define SECTIONS_LOG_LINES 50
#define SECTIONS_CVAR_PREFIX "sm_etf2l_"

// Cvars that hold secrets without being FCVAR_PROTECTED, or that must stay
// masked should the flag ever go.
static const char SECRET_CVARS[][] = {
	"sm_etf2l_sourcetv_demostf_apikey"
};

// The versions of the plugins, SourceMod and Metamod:Source, the platform,
// the map and the clients.
stock ArrayList Sections_Versions() {
	ArrayList lines = Text_NewLines();
	Text_Add(lines, "ETF2L plugins:  %s", PLUGIN_VERSION);
	char value[SECTIONS_VALUE_LENGTH];
	ReadCvar("sourcemod_version", value, sizeof(value));
	Text_Add(lines, "SourceMod:      %s", value);
	ReadCvar("metamod_version", value, sizeof(value));
	Text_Add(lines, "Metamod:Source: %s", value);

	int bits;
	char error[PLATFORM_MAX_PATH];
	if (ServerInfo_ReadServerBits(bits, error, sizeof(error))) {
		Text_Add(lines, "Platform:       %d-bit", bits);
	} else {
		Text_Add(lines, "Platform:       unknown: %s", error);
	}
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	Text_Add(lines, "Map:            %s", map);
	Text_Add(lines, "Tick rate:      %d", RoundToNearest(1.0 / GetTickInterval()));
	Text_Add(lines, "Clients:        %d of %d", GetClientCount(false), MaxClients);
	FormatTime(value, sizeof(value), "%Y-%m-%d %H:%M:%S %z");
	Text_Add(lines, "Server time:    %s", value);
	return lines;
}

// A cvar's value, "(no such cvar)" for one the server does not have.
static void ReadCvar(const char[] name, char[] value, int maxlength) {
	ConVar cvar = FindConVar(name);
	if (cvar == null) {
		strcopy(value, maxlength, "(no such cvar)");
		return;
	}
	cvar.GetString(value, maxlength);
}

// The loaded plugins: file, status, name, version, author and SHA-256.
stock ArrayList Sections_Plugins(ArrayList plugins, StringMap digests) {
	ArrayList lines = Text_NewLines();
	for (int i = 0; i < plugins.Length; i++) {
		ServerInfoPlugin plugin;
		plugins.GetArray(i, plugin, sizeof(plugin));
		char status[SERVERINFO_STATUS_LENGTH];
		ServerInfo_GetStatusName(plugin.status, status, sizeof(status));
		char path[PLATFORM_MAX_PATH];
		BuildPath(Path_SM, path, sizeof(path), "plugins/%s", plugin.file);
		char digest[SECTIONS_DIGEST_LENGTH];
		DigestOf(digests, path, digest, sizeof(digest));
		Text_Add(lines, "%s [%s] \"%s\" (%s) by %s, sha256 %s", plugin.file, status, plugin.name, plugin.version,
		         plugin.author, digest);
	}
	return lines;
}

// The plugins that failed to load with their errors, the lines after
// "Errors:" of SourceMod's plugin list: SourceMod gives plugins no handle of
// a plugin that failed while it loaded.
stock ArrayList Sections_LoadErrors() {
	ArrayList output = Text_CommandOutput("sm plugins list");
	ArrayList lines = Text_NewLines();
	bool isInErrors = false;
	for (int i = 0; i < output.Length; i++) {
		char line[TEXT_LINE_LENGTH];
		output.GetString(i, line, sizeof(line));
		if (isInErrors) {
			lines.PushString(line);
		}
		isInErrors = isInErrors || StrEqual(line, "Errors:");
	}
	delete output;
	return lines;
}

// The running extensions: name, file and SHA-256; the reason when the
// extension directory is not known.
stock ArrayList Sections_Extensions(StringMap running, const char[] directoryError, StringMap digests) {
	ArrayList lines = Text_NewLines();
	if (directoryError[0] != '\0') {
		Text_Add(lines, "The extension directory is not known: %s", directoryError);
		return lines;
	}
	StringMapSnapshot names = running.Snapshot();
	ArrayList sorted = Text_NewLines();
	for (int i = 0; i < names.Length; i++) {
		char name[PLATFORM_MAX_PATH];
		names.GetKey(i, name, sizeof(name));
		sorted.PushString(name);
	}
	delete names;
	sorted.Sort(Sort_Ascending, Sort_String);
	for (int i = 0; i < sorted.Length; i++) {
		char name[PLATFORM_MAX_PATH];
		sorted.GetString(i, name, sizeof(name));
		char file[PLATFORM_MAX_PATH];
		running.GetString(name, file, sizeof(file));
		char digest[SECTIONS_DIGEST_LENGTH];
		DigestOf(digests, file, digest, sizeof(digest));
		Text_Add(lines, "%s %s, sha256 %s", name, file, digest);
	}
	delete sorted;
	return lines;
}

static void DigestOf(StringMap digests, const char[] path, char[] digest, int maxlength) {
	if (!digests.GetString(path, digest, maxlength) || digest[0] == '\0') {
		strcopy(digest, maxlength, "-");
	}
}

// Every sm_etf2l_* cvar with its value, sorted; protected and secret ones
// show only whether they are set.
stock ArrayList Sections_Cvars() {
	ArrayList names = FindEtf2lCvars();
	ArrayList lines = Text_NewLines();
	for (int i = 0; i < names.Length; i++) {
		char name[TEXT_LINE_LENGTH];
		names.GetString(i, name, sizeof(name));
		ConVar cvar = FindConVar(name);
		char value[SECTIONS_VALUE_LENGTH];
		cvar.GetString(value, sizeof(value));
		if (IsSecret(cvar, name)) {
			strcopy(value, sizeof(value), value[0] == '\0' ? "<empty>" : "<set>");
		}
		Text_Add(lines, "%s \"%s\"", name, value);
	}
	delete names;
	return lines;
}

static ArrayList FindEtf2lCvars() {
	ArrayList names = Text_NewLines();
	char name[TEXT_LINE_LENGTH];
	bool isCommand;
	int flags;
	Handle search = FindFirstConCommand(name, sizeof(name), isCommand, flags);
	if (search == null) {
		return names;
	}
	do {
		if (!isCommand && StrContains(name, SECTIONS_CVAR_PREFIX) == 0) {
			names.PushString(name);
		}
	} while (FindNextConCommand(search, name, sizeof(name), isCommand, flags));
	delete search;
	names.Sort(Sort_Ascending, Sort_String);
	return names;
}

static bool IsSecret(ConVar cvar, const char[] name) {
	if ((cvar.Flags & FCVAR_PROTECTED) != 0) {
		return true;
	}
	for (int i = 0; i < sizeof(SECRET_CVARS); i++) {
		if (StrEqual(name, SECRET_CVARS[i], false)) {
			return true;
		}
	}
	return false;
}

// Whether the etf2l plugin runs, and the state of etf2l-tournament-state
// and etf2l-api.
stock ArrayList Sections_State() {
	ArrayList lines = Text_NewLines();
	Text_Add(lines, "etf2l:                  %s", LibraryExists("etf2l") ? "running" : "not loaded");
	char state[SECTIONS_VALUE_LENGTH];
	DescribeTournament(state, sizeof(state));
	Text_Add(lines, "etf2l-tournament-state: %s", state);
	DescribeApi(state, sizeof(state));
	Text_Add(lines, "etf2l-api:              %s", state);
	return lines;
}

static bool IsNativeAvailable(const char[] name) {
	return GetFeatureStatus(FeatureType_Native, name) == FeatureStatus_Available;
}

static void DescribeTournament(char[] state, int maxlength) {
	if (!LibraryExists("etf2l-tournament-state") || !IsNativeAvailable("ETF2LTournament.IsInMatch")) {
		strcopy(state, maxlength, "not loaded");
		return;
	}
	if (ETF2LTournament.IsCountdownRunning()) {
		strcopy(state, maxlength, "ready-up countdown");
		return;
	}
	if (!ETF2LTournament.IsInMatch()) {
		strcopy(state, maxlength, "no match");
		return;
	}
	FormatEx(state, maxlength, "match running, %d rounds played, time left %d seconds",
	         ETF2LTournament.GetRoundsPlayed(), ETF2LTournament.GetTimeLeft());
}

static void DescribeApi(char[] state, int maxlength) {
	if (!LibraryExists("etf2l-api")) {
		strcopy(state, maxlength, "not loaded");
		return;
	}
	if (!IsNativeAvailable("ETF2L_GetApiStatus")) {
		strcopy(state, maxlength, "running, too old to tell its status");
		return;
	}
	ETF2LApiStatus status;
	ETF2L_GetApiStatus(status, sizeof(status));
	FormatEx(state, maxlength,
	         "%d queued, %d on their way, rate limit left %d, wait %d seconds, %s, %d stored answers",
	         status.queued, status.inFlight, status.rateLimitLeft, status.waitSeconds,
	         status.isFailing ? "failing" : "not failing", status.storedAnswers);
}

// The last lines of a log file of today.
stock ArrayList Sections_LogTail(const char[] path) {
	ArrayList lines = Text_TailOfFile(path, SECTIONS_LOG_LINES);
	if (lines == null) {
		lines = Text_NewLines();
		Text_Add(lines, "(no file %s)", path);
	}
	return lines;
}
