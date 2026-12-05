/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Where the managed files are: in the repository's configs/ directory, and
 * on the server in tf/custom/etf2l/cfg/, where the game finds them only
 * when tf/custom/etf2l/ existed at its start. A listing of configs/ by the
 * git extension gives the names of its managed files that can be written.
 */

#if defined _etf2l_configs_files_included
#endinput
#endif
#define _etf2l_configs_files_included

#include <etf2l-configs/names>

#define REPO_DIR "configs"
#define DEST_DIR "custom/etf2l/cfg"

/**
 * Puts the managed files of a listing of configs/ into a list of names.
 * Managed files whose names cannot be written are left out, and go into
 * unwritable with their paths in the repository when it is given.
 */
stock void Files_Collect(GitTree tree, bool withMaps, ArrayList names, ArrayList unwritable = null) {
	names.Clear();
	int prefix = strlen(REPO_DIR) + 1;
	for (int i = 0; i < tree.Length; i++) {
		if (tree.GetType(i) != GitEntry_File) {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		tree.GetPath(i, path, sizeof(path));
		char name[PLATFORM_MAX_PATH];
		strcopy(name, sizeof(name), path[prefix]);
		if (!Names_IsManaged(name, withMaps)) {
			continue;
		}
		if (!Files_IsWritableName(name)) {
			if (unwritable != null) {
				unwritable.PushString(path);
			}
			continue;
		}
		names.PushString(name);
	}
}

/**
 * Whether the plugin can write a file of that name: the git extension
 * refuses backslashes in paths on the server, and the lists of names hold
 * CONFIG_NAME_LENGTH - 1 bytes.
 */
stock bool Files_IsWritableName(const char[] name) {
	return StrContains(name, "\\") == -1 && strlen(name) < CONFIG_NAME_LENGTH;
}

/** The path of a managed file in the repository, such as "configs/etf2l.cfg". */
stock void Files_RepoPath(const char[] name, char[] path, int maxlength) {
	FormatEx(path, maxlength, "%s/%s", REPO_DIR, name);
}

/** The path of a managed file on the server, below tf/, such as "custom/etf2l/cfg/etf2l.cfg". */
stock void Files_ServerPath(const char[] name, char[] path, int maxlength) {
	FormatEx(path, maxlength, "%s/%s", DEST_DIR, name);
}

/**
 * Whether the game finds a deployed file where exec looks, such as
 * "etf2l_6v6_5cp.cfg": only when tf/custom/etf2l/ existed at the server's
 * start.
 */
stock bool Files_IsMounted(const char[] name) {
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "cfg/%s", name);
	return FileExists(path, true, "custom_mod");
}
