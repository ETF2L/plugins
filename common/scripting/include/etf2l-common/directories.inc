/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Directories a plugin writes into, created with every missing parent and
 * the permissions the plugin asks for.
 */

#if defined _etf2l_common_directories_included
#endinput
#endif
#define _etf2l_common_directories_included

// rwxr-xr-x: only the server's user writes.
#define DIRECTORIES_MODE_PRIVATE (FPERM_U_READ | FPERM_U_WRITE | FPERM_U_EXEC | FPERM_G_READ | FPERM_G_EXEC \
                                  | FPERM_O_READ | FPERM_O_EXEC)
// rwxrwxr-x: the server's group writes too, such as a web server or another
// server sharing the directory.
#define DIRECTORIES_MODE_SHARED (DIRECTORIES_MODE_PRIVATE | FPERM_G_WRITE)

/**
 * Creates a directory (a path below the game directory, "/" between its
 * parts) and every missing parent, each with the mode, such as
 * DIRECTORIES_MODE_PRIVATE. Directories that exist keep theirs.
 *
 * @return           Whether the directory exists now.
 */
stock bool Directories_Create(const char[] path, int mode) {
	if (DirExists(path)) {
		return true;
	}
	char directory[PLATFORM_MAX_PATH];
	strcopy(directory, sizeof(directory), path);
	for (int i = 1; directory[i] != '\0'; i++) {
		if (directory[i] != '/') {
			continue;
		}
		directory[i] = '\0';
		if (!DirExists(directory)) {
			CreateDirectory(directory, mode);
		}
		directory[i] = '/';
	}
	return DirExists(path) || CreateDirectory(path, mode);
}
