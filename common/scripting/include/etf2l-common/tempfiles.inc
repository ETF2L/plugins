/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Temp files of a plugin, named so that servers sharing a directory never
 * write the same one: a temp file's name holds the mark of its plugin and
 * server, ".<plugin>-<port>-" (TempFiles_FormatMark). Those a run left
 * behind are removed by the next one (TempFiles_RemoveIn); those of other
 * servers only once they are TEMPFILES_STALE_SECONDS old, which no running
 * work of theirs takes.
 */

#if defined _etf2l_common_tempfiles_included
#endinput
#endif
#define _etf2l_common_tempfiles_included

#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

// ".", the plugin's name, "-", a port and "-".
#define TEMPFILES_MARK_LENGTH 64
#define TEMPFILES_STALE_SECONDS 86400

/**
 * The mark of this server's temp files of the plugin named owner, such as
 * ".etf2l-maps-27015-": by the server's port, which no other server on the
 * host has.
 */
stock void TempFiles_FormatMark(const char[] owner, char[] mark, int maxlength) {
	FormatEx(mark, maxlength, ".%s-%d-", owner, FindConVar("hostport").IntValue);
}

/**
 * Deletes the temp files of the plugin named owner in a directory: this
 * server's at once, other servers' when they are stale. Every deleted file
 * is logged.
 */
stock void TempFiles_RemoveIn(const char[] directory, const char[] owner) {
	DirectoryListing listing = OpenDirectory(directory);
	if (listing == null) {
		return;
	}
	char ownerMark[TEMPFILES_MARK_LENGTH];
	FormatEx(ownerMark, sizeof(ownerMark), ".%s-", owner);
	char ownMark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark(owner, ownMark, sizeof(ownMark));
	char name[PLATFORM_MAX_PATH];
	FileType type;
	while (listing.GetNext(name, sizeof(name), type)) {
		if (type != FileType_File || StrContains(name, ownerMark) == -1) {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		FormatEx(path, sizeof(path), "%s/%s", directory, name);
		bool isOwn = StrContains(name, ownMark) != -1;
		bool isStale = GetTime() - GetFileTime(path, FileTime_LastChange) > TEMPFILES_STALE_SECONDS;
		if (!(isOwn || isStale) || !DeleteFile(path)) {
			continue;
		}
		char shownPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(path, shownPath, sizeof(shownPath));
		ETF2L_LogInfo("Deleted %s, a temp file an earlier run left behind", shownPath);
	}
	delete listing;
}
