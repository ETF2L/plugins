/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The parts of etf2l-sourcetv without game state: cleaning team names for file
 * names, demo file names and paths, and formatting. The sm-runner tests in
 * tests/ call its stocks directly.
 */

#if defined _etf2l_sourcetv_names_included
#endinput
#endif
#define _etf2l_sourcetv_names_included

#define TEAM_NAME_MAX_BYTES 32

// Makes a team name safe for file names: ASCII letters, digits, "_", "-"
// and "." and visible UTF-8 characters stay, spaces become "_", other ASCII
// and invisible or combining characters go. Runs of "_" and of "." collapse,
// "_", "-" and "." are trimmed off both ends, and the result is cut to
// TEAM_NAME_MAX_BYTES without splitting a character. Empty becomes fallback.
stock void CleanTeamName(char[] name, int maxlen, const char[] fallback) {
	int length = strlen(name);
	int position = 0;
	char clean[TEAM_NAME_MAX_BYTES + 1];
	int written = 0;
	while (position < length) {
		int codepoint;
		int bytes = DecodeUtf8(name, length, position, codepoint);
		if (bytes == 0) {
			position++;
			continue;
		}

		if (IsSpaceCodepoint(codepoint) || codepoint == '_') {
			if (written > 0 && clean[written - 1] != '_' && written < TEAM_NAME_MAX_BYTES) {
				clean[written++] = '_';
			}
		} else if (codepoint == '.') {
			// The engine refuses demo paths with "..".
			if (written > 0 && clean[written - 1] != '.' && written < TEAM_NAME_MAX_BYTES) {
				clean[written++] = '.';
			}
		} else if (IsKeptCodepoint(codepoint)) {
			if (written + bytes > TEAM_NAME_MAX_BYTES) {
				break;
			}
			for (int i = 0; i < bytes; i++) {
				clean[written++] = name[position + i];
			}
		}
		position += bytes;
	}
	clean[written] = '\0';

	TrimFileNameEnds(clean);
	strcopy(name, maxlen, clean[0] == '\0' ? fallback : clean);
}

// The byte count of the UTF-8 character at position with its code point, or
// 0 for a malformed sequence.
stock int DecodeUtf8(const char[] text, int length, int position, int &codepoint) {
	int lead = text[position] & 0xFF;
	if (lead < 0x80) {
		codepoint = lead;
		return 1;
	}
	int bytes;
	if (lead >= 0xC2 && lead <= 0xDF) {
		bytes = 2;
		codepoint = lead & 0x1F;
	} else if (lead >= 0xE0 && lead <= 0xEF) {
		bytes = 3;
		codepoint = lead & 0x0F;
	} else if (lead >= 0xF0 && lead <= 0xF4) {
		bytes = 4;
		codepoint = lead & 0x07;
	} else {
		return 0;
	}

	if (position + bytes > length) {
		return 0;
	}
	for (int i = 1; i < bytes; i++) {
		int continuation = text[position + i] & 0xFF;
		if ((continuation & 0xC0) != 0x80) {
			return 0;
		}
		codepoint = (codepoint << 6) | (continuation & 0x3F);
	}
	return bytes;
}

stock bool IsSpaceCodepoint(int codepoint) {
	return codepoint == ' ' || codepoint == '\t'
		|| codepoint == 0x00A0 || codepoint == 0x1680
		|| (codepoint >= 0x2000 && codepoint <= 0x200A)
		|| codepoint == 0x202F || codepoint == 0x205F || codepoint == 0x3000;
}

stock bool IsKeptCodepoint(int codepoint) {
	if (codepoint < 0x80) {
		return IsCharAlpha(codepoint) || IsCharNumeric(codepoint)
			|| codepoint == '_' || codepoint == '-' || codepoint == '.';
	}
	return !IsInvisibleCodepoint(codepoint);
}

// Characters that show nothing, change the direction of the text, stack on
// others (combining marks) or are reserved, as used to troll names.
stock bool IsInvisibleCodepoint(int codepoint) {
	return codepoint < 0xA0
		|| codepoint == 0x00AD
		|| (codepoint >= 0x0300 && codepoint <= 0x036F)
		|| codepoint == 0x034F
		|| (codepoint >= 0x0483 && codepoint <= 0x0489)
		|| codepoint == 0x061C
		|| codepoint == 0x115F || codepoint == 0x1160
		|| codepoint == 0x17B4 || codepoint == 0x17B5
		|| (codepoint >= 0x180B && codepoint <= 0x180F)
		|| (codepoint >= 0x1AB0 && codepoint <= 0x1AFF)
		|| (codepoint >= 0x1DC0 && codepoint <= 0x1DFF)
		|| (codepoint >= 0x200B && codepoint <= 0x200F)
		|| (codepoint >= 0x2028 && codepoint <= 0x202E)
		|| (codepoint >= 0x2060 && codepoint <= 0x206F)
		|| (codepoint >= 0x20D0 && codepoint <= 0x20FF)
		|| codepoint == 0x2800
		|| codepoint == 0x3164
		|| (codepoint >= 0xD800 && codepoint <= 0xDFFF)
		|| (codepoint >= 0xE000 && codepoint <= 0xF8FF)
		|| (codepoint >= 0xFE00 && codepoint <= 0xFE0F)
		|| (codepoint >= 0xFE20 && codepoint <= 0xFE2F)
		|| codepoint == 0xFEFF
		|| codepoint == 0xFFA0
		|| (codepoint >= 0xFFF0 && codepoint <= 0xFFFF)
		|| (codepoint >= 0x1D173 && codepoint <= 0x1D17A)
		|| (codepoint >= 0xE0000 && codepoint <= 0xE0FFF)
		|| codepoint >= 0xF0000;
}

stock void TrimFileNameEnds(char[] name) {
	int length = strlen(name);
	while (length > 0 && IsFileNameEdgeChar(name[length - 1])) {
		name[--length] = '\0';
	}

	int start = 0;
	while (start < length && IsFileNameEdgeChar(name[start])) {
		start++;
	}
	if (start == 0) {
		return;
	}
	for (int i = start; i <= length; i++) {
		name[i - start] = name[i];
	}
}

stock bool IsFileNameEdgeChar(int character) {
	return character == '_' || character == '-' || character == '.';
}

stock void LowercaseAscii(char[] text) {
	for (int i = 0; text[i] != '\0'; i++) {
		if (text[i] >= 'A' && text[i] <= 'Z') {
			text[i] = CharToLower(text[i]);
		}
	}
}

stock bool StrEndsWith(const char[] text, const char[] suffix) {
	int textLength = strlen(text);
	int suffixLength = strlen(suffix);
	return textLength >= suffixLength && StrEqual(text[textLength - suffixLength], suffix, false);
}

stock void FormatFileSize(int bytes, char[] buffer, int maxlen) {
	if (bytes < 0) {
		strcopy(buffer, maxlen, "?");
		return;
	}
	Format(buffer, maxlen, "%.1f MB", bytes / 1048576.0);
}

stock void FormatDuration(int seconds, char[] buffer, int maxlen) {
	if (seconds >= 3600) {
		Format(buffer, maxlen, "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
	} else {
		Format(buffer, maxlen, "%d:%02d", seconds / 60, seconds % 60);
	}
}

// The formats a demo is compressed in, named as sm_etf2l_sourcetv_compress_format
// takes them; a compressed demo is <name>.dem.<suffix>.
enum DemoCodec {
	DemoCodec_None = -1,
	DemoCodec_Bzip2 = 0,
	DemoCodec_Gzip,
	DemoCodec_Xz,
	DemoCodec_Zstd,
	DemoCodec_Lz4,
	DemoCodec_Brotli,
	DemoCodec_Count
}

stock const char DEMO_CODEC_NAMES[DemoCodec_Count][] = {"bzip2", "gzip", "xz", "zstd", "lz4", "brotli"};
stock const char DEMO_CODEC_SUFFIXES[DemoCodec_Count][] = {"bz2", "gz", "xz", "zst", "lz4", "br"};
stock const int DEMO_CODEC_MIN_LEVELS[DemoCodec_Count] = {1, 1, 0, 1, 1, 0};
stock const int DEMO_CODEC_MAX_LEVELS[DemoCodec_Count] = {9, 9, 9, 22, 12, 11};

// The codec of that name, any case; DemoCodec_None for an unknown one.
stock DemoCodec DemoCodecByName(const char[] name) {
	for (DemoCodec codec = DemoCodec_Bzip2; codec < DemoCodec_Count; codec++) {
		if (StrEqual(name, DEMO_CODEC_NAMES[codec], false)) {
			return codec;
		}
	}
	return DemoCodec_None;
}

// The codec whose ".dem.<suffix>" ends the name; DemoCodec_None for a .dem
// or any other file.
stock DemoCodec CompressedDemoCodec(const char[] name) {
	for (DemoCodec codec = DemoCodec_Bzip2; codec < DemoCodec_Count; codec++) {
		char ending[16];
		FormatEx(ending, sizeof(ending), ".dem.%s", DEMO_CODEC_SUFFIXES[codec]);
		if (StrEndsWith(name, ending)) {
			return codec;
		}
	}
	return DemoCodec_None;
}

// The level clamped into the codec's range.
stock int ClampDemoCodecLevel(DemoCodec codec, int level) {
	if (level < DEMO_CODEC_MIN_LEVELS[codec]) {
		return DEMO_CODEC_MIN_LEVELS[codec];
	}
	if (level > DEMO_CODEC_MAX_LEVELS[codec]) {
		return DEMO_CODEC_MAX_LEVELS[codec];
	}
	return level;
}

// "bzip2, gzip, xz, zstd, lz4, brotli".
stock void ListDemoCodecNames(char[] buffer, int maxlen) {
	buffer[0] = '\0';
	for (DemoCodec codec = DemoCodec_Bzip2; codec < DemoCodec_Count; codec++) {
		if (codec != DemoCodec_Bzip2) {
			StrCat(buffer, maxlen, ", ");
		}
		StrCat(buffer, maxlen, DEMO_CODEC_NAMES[codec]);
	}
}

// The demo without its compression suffix: "a.dem.zst" becomes "a.dem", a
// .dem stays as it is.
stock void UncompressedDemoName(const char[] demo, char[] buffer, int maxlen) {
	strcopy(buffer, maxlen, demo);
	DemoCodec codec = CompressedDemoCodec(demo);
	if (codec == DemoCodec_None) {
		return;
	}
	int cut = strlen(demo) - strlen(DEMO_CODEC_SUFFIXES[codec]) - 1;
	if (cut < maxlen) {
		buffer[cut] = '\0';
	}
}

stock bool IsDemoFileName(const char[] name) {
	return StrEndsWith(name, ".dem") || IsCompressedDemo(name);
}

stock bool IsCompressedDemo(const char[] demo) {
	return CompressedDemoCodec(demo) != DemoCodec_None;
}

// text cut to fit in maxlen with "..." in its middle, keeping its last tail
// bytes; no UTF-8 character is split.
stock void ShortenInMiddle(const char[] text, int tail, char[] buffer, int maxlen) {
	int length = strlen(text);
	if (length < maxlen) {
		strcopy(buffer, maxlen, text);
		return;
	}
	int tailStart = length - tail;
	while (tailStart < length && IsUtf8Continuation(text[tailStart])) {
		tailStart++;
	}
	int head = maxlen - 1 - 3 - (length - tailStart);
	while (head > 0 && IsUtf8Continuation(text[head])) {
		head--;
	}
	strcopy(buffer, head + 1, text);
	StrCat(buffer, maxlen, "...");
	StrCat(buffer, maxlen, text[tailStart]);
}

stock bool IsUtf8Continuation(int byte) {
	return (byte & 0xC0) == 0x80;
}

stock bool IsDemoNamed(const char[] path, const char[] name) {
	char wanted[PLATFORM_MAX_PATH];
	strcopy(wanted, sizeof(wanted), name);
	if (!IsDemoFileName(wanted)) {
		StrCat(wanted, sizeof(wanted), ".dem");
	}

	if (StrEqual(path, wanted, false)) {
		return true;
	}
	int slash = FindCharInString(path, '/', true);
	return StrEqual(path[slash + 1], wanted, false);
}

// Whether a compressed demo is the one a name without the compression
// suffix means: "a" and "a.dem" name "demos/a.dem.bz2".
stock bool IsCompressedDemoNamed(const char[] path, const char[] name) {
	if (!IsCompressedDemo(path) || IsCompressedDemo(name)) {
		return false;
	}
	char uncompressed[PLATFORM_MAX_PATH];
	UncompressedDemoName(path, uncompressed, sizeof(uncompressed));
	return IsDemoNamed(uncompressed, name);
}

stock bool IsNumber(const char[] text) {
	if (text[0] == '\0') {
		return false;
	}
	for (int i = 0; text[i] != '\0'; i++) {
		if (!IsCharNumeric(text[i])) {
			return false;
		}
	}
	return true;
}

// KeyValues reads "/" in a key as a path into nested sections, so the
// demo's path is stored with "\\" instead.
stock void UploadKey(const char[] demo, char[] key, int maxlen) {
	strcopy(key, maxlen, demo);
	ReplaceString(key, maxlen, "/", "\\");
}

// The name the engine's tv_record writes to: it adds .dem only to names
// without any extension.
stock void AddDemoExtensionLikeEngine(char[] demo, int maxlen) {
	if (FindCharInString(demo, '.', true) <= FindCharInString(demo, '/', true)) {
		StrCat(demo, maxlen, ".dem");
	}
}

// A demo path as the demo list writes it: its directory normalized as
// NormalizeDirectory does, with the file name as it is. A file in the root
// directory keeps its "/".
stock void NormalizeDemoPath(char[] path, int maxlen) {
	ReplaceString(path, maxlen, "\\", "/");
	int slash = FindCharInString(path, '/', true);
	if (slash == -1) {
		return;
	}
	bool isAbsolute = path[0] == '/';
	char name[PLATFORM_MAX_PATH];
	strcopy(name, sizeof(name), path[slash + 1]);
	path[slash] = '\0';
	NormalizeDirectory(path, maxlen);
	if (path[0] != '\0') {
		Format(path, maxlen, "%s/%s", path, name);
		return;
	}
	Format(path, maxlen, "%s%s", isAbsolute ? "/" : "", name);
}

// The directory of a record path that holds no placeholder: the part before
// the first "#" up to its last "/", normalized as NormalizeDirectory does.
stock void ListRootOf(const char[] path, char[] directory, int maxlen) {
	strcopy(directory, maxlen, path);
	NormalizeDirectory(directory, maxlen);
	int placeholder = FindCharInString(directory, '#');
	if (placeholder == -1) {
		return;
	}
	directory[placeholder] = '\0';
	int slash = FindCharInString(directory, '/', true);
	directory[slash == -1 ? 0 : slash] = '\0';
	NormalizeDirectory(directory, maxlen);
}

// A directory below the game directory as the plugin writes it into demo
// paths, so that a demo recorded into it and the same demo found by the list
// have one path: "/" for "\\", trimmed, runs of "/" as one, no leading "./",
// no trailing "/" or "/." and "" for the game directory itself (".").
stock void NormalizeDirectory(char[] directory, int maxlen) {
	ReplaceString(directory, maxlen, "\\", "/");
	TrimString(directory);
	CollapseSlashRuns(directory, maxlen);
	while (strncmp(directory, "./", 2) == 0) {
		int length = strlen(directory);
		for (int i = 2; i <= length; i++) {
			directory[i - 2] = directory[i];
		}
	}
	int length = strlen(directory);
	while (length > 0 && directory[length - 1] == '/') {
		directory[--length] = '\0';
	}
	while (length >= 2 && directory[length - 2] == '/' && directory[length - 1] == '.') {
		length -= 2;
		directory[length] = '\0';
	}
	if (StrEqual(directory, ".")) {
		directory[0] = '\0';
	}
}

// Replaces every run of "/" in path by a single "/".
stock void CollapseSlashRuns(char[] path, int maxlen) {
	int replaced = ReplaceString(path, maxlen, "//", "/");
	while (replaced > 0) {
		replaced = ReplaceString(path, maxlen, "//", "/");
	}
}

// Whether text holds a character that ends a quoted console argument or the
// command it is in: a quote, ";" or a control character such as a line break.
stock bool HasCommandCharacter(const char[] text) {
	for (int i = 0; text[i] != '\0'; i++) {
		int character = text[i] & 0xFF;
		if (character == '"' || character == ';' || character < 0x20 || character == 0x7F) {
			return true;
		}
	}
	return false;
}

// Whether a file name template can be used: not empty and not starting with
// a dot, which would hide the demo from the list; no slashes, as it names a
// file in the record path; and nothing that would break out of tv_record's
// argument.
stock bool IsValidFileNameTemplate(const char[] template) {
	return template[0] != '\0' && template[0] != '.'
		&& FindCharInString(template, '/') == -1 && FindCharInString(template, '\\') == -1
		&& !HasCommandCharacter(template);
}

// What is wrong with a value of sm_etf2l_sourcetv_path.
enum RecordPathFault {
	RecordPathFault_None = 0,
	// A quote, ";" or a control character, which would break out of tv_record's argument.
	RecordPathFault_CommandCharacter,
	// Its first directory contains a placeholder, so the directory the demos
	// are listed from would be the whole game directory.
	RecordPathFault_LeadingPlaceholder
}

// The fault of a record path; an empty path (the game directory itself) has
// none.
stock RecordPathFault RecordPathFaultOf(const char[] path) {
	if (HasCommandCharacter(path)) {
		return RecordPathFault_CommandCharacter;
	}
	if (FindCharInString(path, '#') == -1) {
		return RecordPathFault_None;
	}
	char root[PLATFORM_MAX_PATH];
	ListRootOf(path, root, sizeof(root));
	return root[0] == '\0' ? RecordPathFault_LeadingPlaceholder : RecordPathFault_None;
}

#define SMARCHIVE_PATH_REFUSAL \
	"the path is absolute, holds a \"\\\" or has an empty, \".\" or \"..\" part, which smarchive refuses"

// Whether smarchive takes the path: it throws on one that is empty,
// absolute, a file:// URL, holds a "\\" or has an empty, "." or ".." part,
// which a demo's path may have. SMARCHIVE_PATH_REFUSAL says why it is not.
stock bool IsPathForSmarchive(const char[] path) {
	if (path[0] == '\0' || path[0] == '/' || StrContains(path, "file://") == 0 || FindCharInString(path, '\\') != -1) {
		return false;
	}
	int length = strlen(path);
	int partStart = 0;
	for (int i = 0; i <= length; i++) {
		if (i < length && path[i] != '/') {
			continue;
		}
		if (!IsPathPartForSmarchive(path[partStart], i - partStart)) {
			return false;
		}
		partStart = i + 1;
	}
	return true;
}

stock bool IsPathPartForSmarchive(const char[] part, int length) {
	if (length == 0) {
		return false;
	}
	bool isDot = length == 1 && part[0] == '.';
	bool isDotDot = length == 2 && part[0] == '.' && part[1] == '.';
	return !isDot && !isDotDot;
}
