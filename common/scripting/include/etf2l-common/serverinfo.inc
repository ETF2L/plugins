/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What a server runs, for the plugins that report it
 * (etf2l-demo-additions-server-info, etf2l-feedback): the loaded plugins with
 * their info and status, the running extensions with the file SourceMod
 * loads for each, and whether smcrypto can hash those files.
 *
 * SourceMod gives plugins no list of its extensions, only the state of one by
 * name, so every extension file of the server's extension directory is asked.
 * That directory is extensions/ on a 32-bit server and extensions/x64/ on a
 * 64-bit one; the gamedata file etf2l-common.games.txt, which a plugin using
 * these stocks ships, tells which one runs.
 */

#if defined _etf2l_common_serverinfo_included
#endinput
#endif
#define _etf2l_common_serverinfo_included

// The gamedata file whose offset "ServerBits" tells 32 or 64: SourceMod reads
// the key of the running server's platform.
#define SERVERINFO_GAMEDATA "etf2l-common.games"
#define SERVERINFO_FIELD_LENGTH 1024
#define SERVERINFO_STATUS_LENGTH 16

// A loaded plugin: its file below plugins/, the info it declares and its
// status.
enum struct ServerInfoPlugin {
	char file[PLATFORM_MAX_PATH];
	char name[SERVERINFO_FIELD_LENGTH];
	char version[SERVERINFO_FIELD_LENGTH];
	char author[SERVERINFO_FIELD_LENGTH];
	PluginStatus status;
}

static const char SERVERINFO_STATUS_NAMES[][] = {
	"running", "paused", "error", "loaded", "failed", "created", "uncompiled", "badload", "evicted"
};

// SourceMod's lookup of an extension's file for TF2 (core/logic/ExtensionSys.cpp): the first that exists.
// The first "%s" is the directory, the others the extension's name.
static const char SERVERINFO_EXTENSION_FILE_FORMATS[][] = {
	"%s/%s.2.tf2.so", "%s/%s.2.ep2v.so", "%s/auto.%s/%s.so", "%s/%s.so"
};

/**
 * Whether the running server is 32-bit or 64-bit.
 *
 * @return  False, with the reason in error, when the gamedata file is
 *          missing or tells no 32 or 64 for this platform.
 */
stock bool ServerInfo_ReadServerBits(int &bits, char[] error, int errorLength) {
	GameData gamedata = new GameData(SERVERINFO_GAMEDATA);
	if (gamedata == null) {
		FormatEx(error, errorLength, "gamedata/%s.txt is missing", SERVERINFO_GAMEDATA);
		return false;
	}
	bits = gamedata.GetOffset("ServerBits");
	delete gamedata;
	if (bits != 32 && bits != 64) {
		FormatEx(error, errorLength, "gamedata/%s.txt has no offset ServerBits of 32 or 64 for this platform",
		         SERVERINFO_GAMEDATA);
		return false;
	}
	return true;
}

/**
 * The extension directory of the running server, as a path below the game
 * directory.
 *
 * @return  False, with the reason in error, as ServerInfo_ReadServerBits.
 */
stock bool ServerInfo_ReadExtensionDirectory(char[] directory, int maxlength, char[] error, int errorLength) {
	int bits;
	if (!ServerInfo_ReadServerBits(bits, error, errorLength)) {
		return false;
	}
	BuildPath(Path_SM, directory, maxlength, bits == 64 ? "extensions/x64" : "extensions");
	return true;
}

/**
 * Whether the files of plugins and extensions can be hashed: the smcrypto
 * extension runs and its natives are bound. SourceMod binds the natives of
 * an extension loaded after the plugin only when the plugin loads again.
 */
stock bool ServerInfo_CanHash() {
	return GetFeatureStatus(FeatureType_Native, "Crypto.HashFile") == FeatureStatus_Available;
}

/**
 * The name of a plugin's status: "running", "paused", "error" ...
 */
stock void ServerInfo_GetStatusName(PluginStatus status, char[] name, int maxlength) {
	strcopy(name, maxlength, SERVERINFO_STATUS_NAMES[status]);
}

/**
 * The loaded plugins, as ServerInfoPlugin blocks, in SourceMod's order. A
 * plugin that failed while it loaded is not among them: SourceMod gives
 * plugins no handle of it. The caller deletes the list.
 */
stock ArrayList ServerInfo_ListPlugins() {
	ArrayList plugins = new ArrayList(sizeof(ServerInfoPlugin));
	Handle iterator = GetPluginIterator();
	while (MorePlugins(iterator)) {
		// Without a handle the natives would read none as the calling plugin.
		Handle plugin = ReadPlugin(iterator);
		if (plugin == null) {
			continue;
		}
		ServerInfoPlugin info;
		GetPluginFilename(plugin, info.file, sizeof(info.file));
		GetPluginInfo(plugin, PlInfo_Name, info.name, sizeof(info.name));
		GetPluginInfo(plugin, PlInfo_Version, info.version, sizeof(info.version));
		GetPluginInfo(plugin, PlInfo_Author, info.author, sizeof(info.author));
		info.status = GetPluginStatus(plugin);
		plugins.PushArray(info, sizeof(info));
	}
	delete iterator;
	return plugins;
}

/**
 * The running extensions of the directory, by their name ("sdktools.ext"),
 * each with the file SourceMod loads for the name. Empty when the directory
 * cannot be read. The caller deletes the map.
 */
stock StringMap ServerInfo_FindRunningExtensions(const char[] directory) {
	StringMap running = new StringMap();
	DirectoryListing files = OpenDirectory(directory);
	if (files == null) {
		return running;
	}
	char fileName[PLATFORM_MAX_PATH];
	FileType type;
	while (files.GetNext(fileName, sizeof(fileName), type)) {
		if (type != FileType_File) {
			continue;
		}
		char name[PLATFORM_MAX_PATH];
		if (!ServerInfo_ExtensionNameOf(fileName, name, sizeof(name)) || running.ContainsKey(name)
		    || GetExtensionFileStatus(name) != 1) {
			continue;
		}
		char file[PLATFORM_MAX_PATH];
		ServerInfo_FindExtensionFile(directory, name, file, sizeof(file));
		running.SetString(name, file);
	}
	delete files;
	return running;
}

/**
 * The extension's name of a file name: "x.ext" of "x.ext.2.tf2.so".
 *
 * @return  False for a file that is no extension.
 */
stock bool ServerInfo_ExtensionNameOf(const char[] fileName, char[] name, int maxlength) {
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

/**
 * The file SourceMod loads for an extension's name, by its lookup order; the
 * last candidate when none exists.
 */
stock void ServerInfo_FindExtensionFile(const char[] directory, const char[] name, char[] file, int maxlength) {
	for (int i = 0; i < sizeof(SERVERINFO_EXTENSION_FILE_FORMATS); i++) {
		if (StrContains(SERVERINFO_EXTENSION_FILE_FORMATS[i], "auto.") != -1) {
			FormatEx(file, maxlength, SERVERINFO_EXTENSION_FILE_FORMATS[i], directory, name, name);
		} else {
			FormatEx(file, maxlength, SERVERINFO_EXTENSION_FILE_FORMATS[i], directory, name);
		}
		if (FileExists(file)) {
			return;
		}
	}
}
