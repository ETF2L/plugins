/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * etf2l-demo-additions-server-info: writes what the server is and runs into
 * the SourceTV demo being recorded, through the demoadddata extension of
 * tf2-demo-add-data.
 *
 * Table "server-info/server", stateful, every record a text under a key: the
 * map, tick rate and versions, the cvars listed in
 * configs/etf2l-demo-additions-server-info.txt, the loaded plugins and the
 * running extensions. With the smcrypto extension every plugin and
 * extension carries the SHA-256 of its file. Everything
 * is written when it changes, also while nothing is recorded, and the
 * extension starts every demo with the last record of each key; an empty
 * record removes a key. docs/server-info.md documents the keys.
 */

#include <sourcemod>
#include <demo-add-data>
#include <demo-add-stocks>

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

#undef REQUIRE_EXTENSIONS
#include <smcrypto>
#define REQUIRE_EXTENSIONS

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif

public Plugin myinfo = {
	name = "ETF2L Demo Additions Server Info",
	author = "ETF2L Contributors, davenonymous",
	description = "Writes the server's map, cvars, plugins and extensions into SourceTV demos",
	version = ETF2L_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

#define CVAR_LIST_FILE "configs/etf2l-demo-additions-server-info.txt"
#define MAX_LISTED_CVARS 256
#define CVAR_NAME_LENGTH 128
#define CRYPTO_LIBRARY "smcrypto"
/* The gamedata whose offset "ServerBits" tells 32 or 64: SourceMod reads
 * the key of the running server's platform. */
#define GAMEDATA_FILE "etf2l-demo-additions-server-info.games"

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

DemoTable g_Server;
/* The listed cvars that exist, each hooked for its changes. */
ArrayList g_ListedCvars;
/* What the table holds, by key: the values written last, without their
 * hash, to write only what changed and to remove what is gone. */
StringMap g_CvarsWritten;
StringMap g_PluginsWritten;
StringMap g_ExtensionsWritten;
/* Records waiting for their hash, by key, and the key of each hashing job. */
StringMap g_Pending;
StringMap g_PendingKeys;
/* Where SourceMod looks for the running server's extensions. */
char g_ExtensionDirectory[PLATFORM_MAX_PATH];

static const char PLUGIN_STATUS_NAMES[][] = {
	"running", "paused", "error", "loaded", "failed", "created", "uncompiled", "badload", "evicted"
};
/* SourceMod's lookup of an extension's file for TF2 (core/logic/ExtensionSys.cpp): the
 * first that exists. "%1$s" is the directory, "%2$s" the extension's name. */
static const char EXTENSION_FILE_FORMATS[][] = {
	"%s/%s.2.tf2.so", "%s/%s.2.ep2v.so", "%s/auto.%s/%s.so", "%s/%s.so"
};

public void OnPluginStart() {
	ReadExtensionDirectory();
	g_Server = DemoTable.Declare("server-info/server", MAX_KEYS, true);
	DemoAdd_WriteVersion(g_Server, SERVER_VERSION);
	g_ListedCvars = new ArrayList();
	g_CvarsWritten = new StringMap();
	g_PluginsWritten = new StringMap();
	g_ExtensionsWritten = new StringMap();
	g_Pending = new StringMap();
	g_PendingKeys = new StringMap();

	WriteVersions();
	LoadListedCvars();
	CreateTimer(CHECK_SECONDS, Timer_Check, _, TIMER_REPEAT);
}

/* The extension directory of the server's architecture; the plugin does not
 * run without the gamedata that tells it. */
void ReadExtensionDirectory() {
	GameData gamedata = new GameData(GAMEDATA_FILE);
	if (gamedata == null) {
		SetFailState("gamedata/%s.txt is missing", GAMEDATA_FILE);
	}
	int bits = gamedata.GetOffset("ServerBits");
	delete gamedata;
	if (bits != 32 && bits != 64) {
		SetFailState("gamedata/%s.txt has no offset ServerBits of 32 or 64 for this platform", GAMEDATA_FILE);
	}
	BuildPath(Path_SM, g_ExtensionDirectory, sizeof(g_ExtensionDirectory), bits == 64 ? "extensions/x64" :
	          "extensions");
}

public void OnAllPluginsLoaded() {
	WriteChanges();
}

/* Jobs of an extension that is gone end without callbacks: their records
 * are written without a hash. */
public void OnLibraryRemoved(const char[] name) {
	if (StrEqual(name, CRYPTO_LIBRARY)) {
		WritePendingWithoutHash();
	}
}

/* Whether an optional extension's native can be called: SourceMod binds
 * the natives of an extension loaded after this plugin only when the
 * plugin loads again. */
bool IsNativeAvailable(const char[] name) {
	return GetFeatureStatus(FeatureType_Native, name) == FeatureStatus_Available;
}

bool CanHash() {
	return IsNativeAvailable("Crypto.HashFile");
}

public void OnMapStart() {
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	WriteField("map", map);
	char tickRate[12];
	IntToString(RoundToNearest(1.0 / GetTickInterval()), tickRate, sizeof(tickRate));
	WriteText("tickrate", tickRate);
}

/* The map's configs ran: cvars of plugins loaded since and changed values. */
public void OnConfigsExecuted() {
	LoadListedCvars();
	WriteVersions();
}

public void OnDemoRecordingStarted() {
	char now[12];
	IntToString(GetTime(), now, sizeof(now));
	WriteText("recorded", now);
}

Action Timer_Check(Handle timer) {
	WriteChanges();
	return Plugin_Continue;
}

void WriteChanges() {
	WritePluginChanges();
	WriteExtensionChanges();
}

/* Writes a record whose text is already in the format; true when the table took it. */
bool WriteText(const char[] key, const char[] text) {
	char fitted[KEY_LENGTH];
	DemoAdd_FitKey(key, fitted, sizeof(fitted));
	return g_Server.WriteString(fitted, text) != DemoWrite_NoRoomForKey;
}

/* Writes a record of one field. */
bool WriteField(const char[] key, const char[] value) {
	char escaped[VALUE_LENGTH];
	DemoAdd_Escape(value, escaped, sizeof(escaped));
	return WriteText(key, escaped);
}

/* Appends a field to a record's text, separated by a tab. */
void AppendField(char[] text, int maxlength, const char[] value) {
	char escaped[FIELD_LENGTH];
	DemoAdd_Escape(value, escaped, sizeof(escaped));
	if (text[0] != '\0') {
		StrCat(text, maxlength, "\t");
	}
	StrCat(text, maxlength, escaped);
}

void WriteVersions() {
	WriteCvarAs("hostname", "hostname");
	WriteCvarAs("sourcemod", "sourcemod_version");
	WriteCvarAs("metamod", "metamod_version");
}

/* Writes a cvar's value under a key of its own, if the cvar exists. */
void WriteCvarAs(const char[] key, const char[] cvarName) {
	ConVar cvar = FindConVar(cvarName);
	if (cvar == null) {
		return;
	}
	char value[FIELD_LENGTH];
	cvar.GetString(value, sizeof(value));
	WriteField(key, value);
}

/* Writes a listed cvar's value when it differs from what the table holds. */
void WriteCvar(ConVar cvar) {
	char name[CVAR_NAME_LENGTH];
	cvar.GetName(name, sizeof(name));
	char value[FIELD_LENGTH];
	cvar.GetString(value, sizeof(value));
	char written[FIELD_LENGTH];
	if (g_CvarsWritten.GetString(name, written, sizeof(written)) && StrEqual(written, value)) {
		return;
	}
	char key[KEY_LENGTH];
	Format(key, sizeof(key), "cvar:%s", name);
	if (WriteField(key, value)) {
		g_CvarsWritten.SetString(name, value);
	}
}

void OnListedCvarChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	WriteCvar(cvar);
}

/* Reads the listed cvars anew, hooks those that exist and writes their
 * values; a cvar that is no longer listed or gone is removed. */
void LoadListedCvars() {
	for (int i = 0; i < g_ListedCvars.Length; i++) {
		ConVar hooked = g_ListedCvars.Get(i);
		hooked.RemoveChangeHook(OnListedCvarChanged);
	}
	g_ListedCvars.Clear();

	ArrayList names = new ArrayList(ByteCountToCells(CVAR_NAME_LENGTH));
	DemoAdd_LoadNameList(CVAR_LIST_FILE, names, MAX_LISTED_CVARS, false);
	StringMap listed = new StringMap();
	for (int i = 0; i < names.Length; i++) {
		char name[CVAR_NAME_LENGTH];
		names.GetString(i, name, sizeof(name));
		ConVar cvar = FindConVar(name);
		if (cvar == null || g_ListedCvars.FindValue(cvar) != -1) {
			continue;
		}
		cvar.AddChangeHook(OnListedCvarChanged);
		g_ListedCvars.Push(cvar);
		cvar.GetName(name, sizeof(name));
		listed.SetValue(name, true);
		WriteCvar(cvar);
	}
	delete names;
	RemoveMissing(g_CvarsWritten, listed, "cvar:");
	delete listed;
}

/* Writes the record of a file when it differs from what the table holds:
 * at once without sm-crypto, else once the file's hash arrives. */
void WriteFileRecord(StringMap written, const char[] prefix, const char[] name, const char[] path,
                     const char[] record) {
	char writtenRecord[VALUE_LENGTH];
	if (written.GetString(name, writtenRecord, sizeof(writtenRecord)) && StrEqual(writtenRecord, record)) {
		return;
	}
	written.SetString(name, record);
	char key[KEY_LENGTH];
	Format(key, sizeof(key), "%s%s", prefix, name);
	CancelPending(key);
	if (!CanHash()) {
		WriteWithHash(key, record, "");
		return;
	}
	PendingRecord pending;
	pending.job = Crypto.HashFile(CryptoHash_SHA256, path, OnFileHashed);
	strcopy(pending.record, sizeof(pending.record), record);
	g_Pending.SetArray(key, pending, sizeof(pending));
	char job[JOB_LENGTH];
	IntToString(pending.job, job, sizeof(job));
	g_PendingKeys.SetString(job, key);
}

void OnFileHashed(int job, CryptoError error, const char[] path, const char[] digest, int digestLength, any data) {
	char jobText[JOB_LENGTH];
	IntToString(job, jobText, sizeof(jobText));
	char key[KEY_LENGTH];
	if (!g_PendingKeys.GetString(jobText, key, sizeof(key))) {
		return;
	}
	g_PendingKeys.Remove(jobText);
	PendingRecord pending;
	g_Pending.GetArray(key, pending, sizeof(pending));
	g_Pending.Remove(key);
	if (error != CryptoError_None) {
		char reason[64];
		Crypto.ErrorString(error, reason, sizeof(reason));
		ETF2L_LogError("Could not hash %s: %s", path, reason);
	}
	WriteWithHash(key, pending.record, digest);
}

/* Writes the record with its hash as the last field. */
void WriteWithHash(const char[] key, const char[] record, const char[] hash) {
	char text[VALUE_LENGTH];
	strcopy(text, sizeof(text), record);
	StrCat(text, sizeof(text), "\t");
	StrCat(text, sizeof(text), hash);
	WriteText(key, text);
}

/* Forgets the hashing job of a key; its callback, if any, finds no key. */
void CancelPending(const char[] key) {
	PendingRecord pending;
	if (!g_Pending.GetArray(key, pending, sizeof(pending))) {
		return;
	}
	g_Pending.Remove(key);
	char job[JOB_LENGTH];
	IntToString(pending.job, job, sizeof(job));
	g_PendingKeys.Remove(job);
	if (CanHash()) {
		Crypto.Cancel(pending.job);
	}
}

void WritePendingWithoutHash() {
	StringMapSnapshot keys = g_Pending.Snapshot();
	for (int i = 0; i < keys.Length; i++) {
		char key[KEY_LENGTH];
		keys.GetKey(i, key, sizeof(key));
		PendingRecord pending;
		g_Pending.GetArray(key, pending, sizeof(pending));
		WriteWithHash(key, pending.record, "");
	}
	delete keys;
	g_Pending.Clear();
	g_PendingKeys.Clear();
}

/* Writes every loaded plugin the table does not hold as it is now, and an
 * empty record for every plugin it holds that is gone. */
void WritePluginChanges() {
	StringMap loaded = new StringMap();
	Handle plugins = GetPluginIterator();
	while (MorePlugins(plugins)) {
		/* A plugin that failed while it loaded has no handle, and the natives
		 * would read none as this plugin. */
		Handle plugin = ReadPlugin(plugins);
		if (plugin == null) {
			continue;
		}
		char file[PLATFORM_MAX_PATH];
		GetPluginFilename(plugin, file, sizeof(file));
		char description[VALUE_LENGTH];
		DescribePlugin(plugin, file, description, sizeof(description));
		loaded.SetValue(file, true);
		char path[PLATFORM_MAX_PATH];
		BuildPath(Path_SM, path, sizeof(path), "plugins/%s", file);
		WriteFileRecord(g_PluginsWritten, "plugin:", file, path, description);
	}
	delete plugins;
	RemoveMissing(g_PluginsWritten, loaded, "plugin:");
	delete loaded;
}

/* The file, name, version, author and status. */
void DescribePlugin(Handle plugin, const char[] file, char[] description, int maxlength) {
	description[0] = '\0';
	AppendField(description, maxlength, file);
	PluginInfo fields[] = {PlInfo_Name, PlInfo_Version, PlInfo_Author};
	for (int i = 0; i < sizeof(fields); i++) {
		char info[FIELD_LENGTH];
		GetPluginInfo(plugin, fields[i], info, sizeof(info));
		AppendField(description, maxlength, info);
	}
	AppendField(description, maxlength, PLUGIN_STATUS_NAMES[GetPluginStatus(plugin)]);
}

/* Writes every running extension the table does not hold as it is now, with
 * the file SourceMod loads for it, and an empty record for every extension
 * it holds that stopped. */
void WriteExtensionChanges() {
	StringMap running = new StringMap();
	FindRunningExtensions(running);
	StringMapSnapshot names = running.Snapshot();
	for (int i = 0; i < names.Length; i++) {
		char name[PLATFORM_MAX_PATH];
		names.GetKey(i, name, sizeof(name));
		char file[PLATFORM_MAX_PATH];
		running.GetString(name, file, sizeof(file));
		char record[VALUE_LENGTH];
		AppendField(record, sizeof(record), file);
		WriteFileRecord(g_ExtensionsWritten, "extension:", name, file, record);
	}
	delete names;
	RemoveMissing(g_ExtensionsWritten, running, "extension:");
	delete running;
}

/* The extension's name of a file name: "x.ext" of "x.ext.2.tf2.so"; false
 * for a file that is no extension. */
bool ExtensionNameOf(const char[] fileName, char[] name, int maxlength) {
	int suffix = StrContains(fileName, ".ext.");
	if (suffix == -1) {
		return false;
	}
	strcopy(name, maxlength, fileName);
	if (suffix + 4 < maxlength) {
		name[suffix + 4] = '\0';
	}
	return true;
}

/* SourceMod gives plugins no list of its extensions, only the state of one
 * by name: every extension file of the server's extension directory is
 * asked, and the running ones are kept by name with the file SourceMod
 * loads for the name. */
void FindRunningExtensions(StringMap running) {
	DirectoryListing files = OpenDirectory(g_ExtensionDirectory);
	if (files == null) {
		return;
	}
	char fileName[PLATFORM_MAX_PATH];
	FileType type;
	while (files.GetNext(fileName, sizeof(fileName), type)) {
		if (type != FileType_File) {
			continue;
		}
		char name[PLATFORM_MAX_PATH];
		if (!ExtensionNameOf(fileName, name, sizeof(name)) || running.ContainsKey(name)
		    || GetExtensionFileStatus(name) != 1) {
			continue;
		}
		char file[PLATFORM_MAX_PATH];
		FindExtensionFile(name, file, sizeof(file));
		running.SetString(name, file);
	}
	delete files;
}

/* The file SourceMod loads for an extension's name, by its lookup order. */
void FindExtensionFile(const char[] name, char[] file, int maxlength) {
	for (int i = 0; i < sizeof(EXTENSION_FILE_FORMATS); i++) {
		if (StrContains(EXTENSION_FILE_FORMATS[i], "auto.") != -1) {
			Format(file, maxlength, EXTENSION_FILE_FORMATS[i], g_ExtensionDirectory, name, name);
		} else {
			Format(file, maxlength, EXTENSION_FILE_FORMATS[i], g_ExtensionDirectory, name);
		}
		if (FileExists(file)) {
			return;
		}
	}
}

/* Writes an empty record, which removes the key from the table, for every
 * name the table holds that is not among the present ones, and forgets a
 * hash still on its way for it. */
void RemoveMissing(StringMap written, StringMap present, const char[] prefix) {
	StringMapSnapshot names = written.Snapshot();
	for (int i = 0; i < names.Length; i++) {
		char name[PLATFORM_MAX_PATH];
		names.GetKey(i, name, sizeof(name));
		if (present.ContainsKey(name)) {
			continue;
		}
		char key[PLATFORM_MAX_PATH + 16];
		Format(key, sizeof(key), "%s%s", prefix, name);
		CancelPending(key);
		WriteText(key, "");
		written.Remove(name);
	}
	delete names;
}
