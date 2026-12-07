/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The records of "server-info/server", stateful, every record a text under
 * a key: the map, tick rate and versions, the listed cvars, the loaded
 * plugins and the running extensions, with the SHA-256 of their files when
 * smcrypto runs. A record is written when it changes, and an empty one
 * removes a key that is gone.
 */

#if defined _etf2l_demo_additions_server_info_records_included
#endinput
#endif
#define _etf2l_demo_additions_server_info_records_included

#include <demo-add-data>
#include <demo-add-stocks>
#include <etf2l-common/serverinfo>

#define CVAR_LIST_FILE "configs/etf2l-demo-additions-server-info.txt"
#define MAX_LISTED_CVARS 256
#define CVAR_NAME_LENGTH 128

/* How often the loaded plugins and running extensions are looked at. */
#define CHECK_SECONDS 5.0

/* The keys the table holds at once. */
#define MAX_KEYS 2048
/* The format of "server-info/server", under its ".version" key. */
#define SERVER_VERSION 1

#define KEY_LENGTH (DEMO_TABLE_MAX_NAME + 1)
#define VALUE_LENGTH 2048
#define FIELD_LENGTH 1024
#define JOB_LENGTH 12

/* A record whose file is being hashed: written once the hash arrives. */
enum struct PendingRecord {
	int job;
	char record[VALUE_LENGTH];
}

static DemoTable s_Server;
/* The listed cvars that exist, each hooked for its changes. */
static ArrayList s_ListedCvars;
/* What the table holds, by key: the values written last, without their
 * hash, to write only what changed and to remove what is gone. */
static StringMap s_CvarsWritten;
static StringMap s_PluginsWritten;
static StringMap s_ExtensionsWritten;
/* Records waiting for their hash, by key, and the key of each hashing job. */
static StringMap s_Pending;
static StringMap s_PendingKeys;
/* Where SourceMod looks for the running server's extensions. */
static char s_ExtensionDirectory[PLATFORM_MAX_PATH];

/**
 * Finds the extension directory, declares the table, writes the versions
 * and the listed cvars and starts the checks of plugins and extensions.
 */
void Records_Init() {
	ReadExtensionDirectory();
	s_Server = DemoTable.Declare("server-info/server", MAX_KEYS, true);
	DemoAdd_WriteVersion(s_Server, SERVER_VERSION);
	s_ListedCvars = new ArrayList();
	s_CvarsWritten = new StringMap();
	s_PluginsWritten = new StringMap();
	s_ExtensionsWritten = new StringMap();
	s_Pending = new StringMap();
	s_PendingKeys = new StringMap();

	WriteVersions();
	LoadListedCvars();
	CreateTimer(CHECK_SECONDS, Timer_Check, _, TIMER_REPEAT);
}

// The extension directory of the server's architecture; the plugin does not
// run without the gamedata that tells it.
static void ReadExtensionDirectory() {
	char error[PLATFORM_MAX_PATH];
	if (!ServerInfo_ReadExtensionDirectory(s_ExtensionDirectory, sizeof(s_ExtensionDirectory), error,
	                                       sizeof(error))) {
		SetFailState("%s", error);
	}
}

/**
 * The map and its tick rate.
 */
void Records_OnMapStart() {
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	WriteField("map", map);
	char tickRate[12];
	IntToString(RoundToNearest(1.0 / GetTickInterval()), tickRate, sizeof(tickRate));
	WriteText("tickrate", tickRate);
}

/**
 * The map's configs ran: cvars of plugins loaded since and changed values.
 */
void Records_OnConfigsExecuted() {
	LoadListedCvars();
	WriteVersions();
}

/**
 * The time a recording started.
 */
void Records_OnRecordingStarted() {
	char now[12];
	IntToString(GetTime(), now, sizeof(now));
	WriteText("recorded", now);
}

static Action Timer_Check(Handle timer) {
	Records_WriteChanges();
	return Plugin_Continue;
}

/**
 * Writes the plugins and extensions that changed.
 */
void Records_WriteChanges() {
	WritePluginChanges();
	WriteExtensionChanges();
}

/* Writes a record whose text is already in the format; true when the table took it. */
static bool WriteText(const char[] key, const char[] text) {
	char fitted[KEY_LENGTH];
	DemoAdd_FitKey(key, fitted, sizeof(fitted));
	return s_Server.WriteString(fitted, text) != DemoWrite_NoRoomForKey;
}

/* Writes a record of one field. */
static bool WriteField(const char[] key, const char[] value) {
	char escaped[VALUE_LENGTH];
	DemoAdd_Escape(value, escaped, sizeof(escaped));
	return WriteText(key, escaped);
}

/* Appends a field to a record's text, separated by a tab. */
static void AppendField(char[] text, int maxlength, const char[] value) {
	char escaped[FIELD_LENGTH];
	DemoAdd_Escape(value, escaped, sizeof(escaped));
	if (text[0] != '\0') {
		StrCat(text, maxlength, "\t");
	}
	StrCat(text, maxlength, escaped);
}

static void WriteVersions() {
	WriteCvarAs("hostname", "hostname");
	WriteCvarAs("sourcemod", "sourcemod_version");
	WriteCvarAs("metamod", "metamod_version");
}

/* Writes a cvar's value under a key of its own, if the cvar exists. */
static void WriteCvarAs(const char[] key, const char[] cvarName) {
	ConVar cvar = FindConVar(cvarName);
	if (cvar == null) {
		return;
	}
	char value[FIELD_LENGTH];
	cvar.GetString(value, sizeof(value));
	WriteField(key, value);
}

/* Writes a listed cvar's value when it differs from what the table holds. */
static void WriteCvar(ConVar cvar) {
	char name[CVAR_NAME_LENGTH];
	cvar.GetName(name, sizeof(name));
	char value[FIELD_LENGTH];
	cvar.GetString(value, sizeof(value));
	char written[FIELD_LENGTH];
	if (s_CvarsWritten.GetString(name, written, sizeof(written)) && StrEqual(written, value)) {
		return;
	}
	char key[KEY_LENGTH];
	FormatEx(key, sizeof(key), "cvar:%s", name);
	if (WriteField(key, value)) {
		s_CvarsWritten.SetString(name, value);
	}
}

static void OnListedCvarChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	WriteCvar(cvar);
}

/* Reads the listed cvars anew, hooks those that exist and writes their
 * values; a cvar that is no longer listed or gone is removed. */
static void LoadListedCvars() {
	for (int i = 0; i < s_ListedCvars.Length; i++) {
		ConVar hooked = s_ListedCvars.Get(i);
		hooked.RemoveChangeHook(OnListedCvarChanged);
	}
	s_ListedCvars.Clear();

	ArrayList names = new ArrayList(ByteCountToCells(CVAR_NAME_LENGTH));
	DemoAdd_LoadNameList(CVAR_LIST_FILE, names, MAX_LISTED_CVARS, false);
	StringMap listed = new StringMap();
	for (int i = 0; i < names.Length; i++) {
		char name[CVAR_NAME_LENGTH];
		names.GetString(i, name, sizeof(name));
		ConVar cvar = FindConVar(name);
		if (cvar == null || s_ListedCvars.FindValue(cvar) != -1) {
			continue;
		}
		cvar.AddChangeHook(OnListedCvarChanged);
		s_ListedCvars.Push(cvar);
		cvar.GetName(name, sizeof(name));
		listed.SetValue(name, true);
		WriteCvar(cvar);
	}
	delete names;
	RemoveMissing(s_CvarsWritten, listed, "cvar:");
	delete listed;
}

/* Writes the record of a file when it differs from what the table holds:
 * at once without sm-crypto, else once the file's hash arrives. */
static void WriteFileRecord(StringMap written, const char[] prefix, const char[] name, const char[] path,
                            const char[] record) {
	char writtenRecord[VALUE_LENGTH];
	if (written.GetString(name, writtenRecord, sizeof(writtenRecord)) && StrEqual(writtenRecord, record)) {
		return;
	}
	written.SetString(name, record);
	char key[KEY_LENGTH];
	FormatEx(key, sizeof(key), "%s%s", prefix, name);
	CancelPending(key);
	if (!ServerInfo_CanHash()) {
		WriteWithHash(key, record, "");
		return;
	}
	PendingRecord pending;
	pending.job = Crypto.HashFile(CryptoHash_SHA256, path, OnFileHashed);
	strcopy(pending.record, sizeof(pending.record), record);
	s_Pending.SetArray(key, pending, sizeof(pending));
	char job[JOB_LENGTH];
	IntToString(pending.job, job, sizeof(job));
	s_PendingKeys.SetString(job, key);
}

static void OnFileHashed(int job, CryptoError error, const char[] path, const char[] digest, int digestLength,
                         any data) {
	char jobText[JOB_LENGTH];
	IntToString(job, jobText, sizeof(jobText));
	char key[KEY_LENGTH];
	if (!s_PendingKeys.GetString(jobText, key, sizeof(key))) {
		return;
	}
	s_PendingKeys.Remove(jobText);
	PendingRecord pending;
	s_Pending.GetArray(key, pending, sizeof(pending));
	s_Pending.Remove(key);
	if (error != CryptoError_None) {
		char reason[64];
		Crypto.ErrorString(error, reason, sizeof(reason));
		ETF2L_LogError("Could not hash %s: %s", path, reason);
	}
	WriteWithHash(key, pending.record, digest);
}

/* Writes the record with its hash as the last field. */
static void WriteWithHash(const char[] key, const char[] record, const char[] hash) {
	char text[VALUE_LENGTH];
	strcopy(text, sizeof(text), record);
	StrCat(text, sizeof(text), "\t");
	StrCat(text, sizeof(text), hash);
	WriteText(key, text);
}

/* Forgets the hashing job of a key; its callback, if any, finds no key. */
static void CancelPending(const char[] key) {
	PendingRecord pending;
	if (!s_Pending.GetArray(key, pending, sizeof(pending))) {
		return;
	}
	s_Pending.Remove(key);
	char job[JOB_LENGTH];
	IntToString(pending.job, job, sizeof(job));
	s_PendingKeys.Remove(job);
	if (ServerInfo_CanHash()) {
		Crypto.Cancel(pending.job);
	}
}

/**
 * Writes the records waiting for their hash without one: smcrypto is gone,
 * and its jobs end without callbacks.
 */
void Records_WritePendingWithoutHash() {
	StringMapSnapshot keys = s_Pending.Snapshot();
	for (int i = 0; i < keys.Length; i++) {
		char key[KEY_LENGTH];
		keys.GetKey(i, key, sizeof(key));
		PendingRecord pending;
		s_Pending.GetArray(key, pending, sizeof(pending));
		WriteWithHash(key, pending.record, "");
	}
	delete keys;
	s_Pending.Clear();
	s_PendingKeys.Clear();
}

/* Writes every loaded plugin the table does not hold as it is now, and an
 * empty record for every plugin it holds that is gone. */
static void WritePluginChanges() {
	StringMap loaded = new StringMap();
	ArrayList plugins = ServerInfo_ListPlugins();
	for (int i = 0; i < plugins.Length; i++) {
		ServerInfoPlugin plugin;
		plugins.GetArray(i, plugin, sizeof(plugin));
		char description[VALUE_LENGTH];
		DescribePlugin(plugin, description, sizeof(description));
		loaded.SetValue(plugin.file, true);
		char path[PLATFORM_MAX_PATH];
		BuildPath(Path_SM, path, sizeof(path), "plugins/%s", plugin.file);
		WriteFileRecord(s_PluginsWritten, "plugin:", plugin.file, path, description);
	}
	delete plugins;
	RemoveMissing(s_PluginsWritten, loaded, "plugin:");
	delete loaded;
}

/* The file, name, version, author and status. */
static void DescribePlugin(ServerInfoPlugin plugin, char[] description, int maxlength) {
	description[0] = '\0';
	AppendField(description, maxlength, plugin.file);
	AppendField(description, maxlength, plugin.name);
	AppendField(description, maxlength, plugin.version);
	AppendField(description, maxlength, plugin.author);
	char status[SERVERINFO_STATUS_LENGTH];
	ServerInfo_GetStatusName(plugin.status, status, sizeof(status));
	AppendField(description, maxlength, status);
}

/* Writes every running extension the table does not hold as it is now, with
 * the file SourceMod loads for it, and an empty record for every extension
 * it holds that stopped. */
static void WriteExtensionChanges() {
	StringMap running = ServerInfo_FindRunningExtensions(s_ExtensionDirectory);
	StringMapSnapshot names = running.Snapshot();
	for (int i = 0; i < names.Length; i++) {
		char name[PLATFORM_MAX_PATH];
		names.GetKey(i, name, sizeof(name));
		char file[PLATFORM_MAX_PATH];
		running.GetString(name, file, sizeof(file));
		char record[VALUE_LENGTH];
		AppendField(record, sizeof(record), file);
		WriteFileRecord(s_ExtensionsWritten, "extension:", name, file, record);
	}
	delete names;
	RemoveMissing(s_ExtensionsWritten, running, "extension:");
	delete running;
}

/* Writes an empty record, which removes the key from the table, for every
 * name the table holds that is not among the present ones, and forgets a
 * hash still on its way for it. */
static void RemoveMissing(StringMap written, StringMap present, const char[] prefix) {
	StringMapSnapshot names = written.Snapshot();
	for (int i = 0; i < names.Length; i++) {
		char name[PLATFORM_MAX_PATH];
		names.GetKey(i, name, sizeof(name));
		if (present.ContainsKey(name)) {
			continue;
		}
		char key[PLATFORM_MAX_PATH + 16];
		FormatEx(key, sizeof(key), "%s%s", prefix, name);
		CancelPending(key);
		WriteText(key, "");
		written.Remove(name);
	}
	delete names;
}
