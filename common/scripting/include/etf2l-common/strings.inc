/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Text that several plugins handle alike: suffixes, lower case, line
 * breaks, cutting UTF-8 text without splitting a character, directories as
 * a path below the game directory, and URL encoding.
 */

#if defined _etf2l_common_strings_included
#endinput
#endif
#define _etf2l_common_strings_included

/**
 * Whether text ends with the suffix; an empty suffix ends every text.
 */
stock bool Strings_EndsWith(const char[] text, const char[] suffix, bool caseSensitive = true) {
	int offset = strlen(text) - strlen(suffix);
	return offset >= 0 && StrEqual(text[offset], suffix, caseSensitive);
}

/**
 * Lowers the letters A to Z of a text; every other byte, also those of
 * UTF-8 characters, stays as it is.
 */
stock void Strings_ToLowerAscii(char[] text) {
	for (int i = 0; text[i] != '\0'; i++) {
		if (text[i] >= 'A' && text[i] <= 'Z') {
			text[i] = CharToLower(text[i]);
		}
	}
}

/**
 * Removes the line breaks ("\n" and "\r") at the end of a line.
 */
stock void Strings_TrimLineBreaks(char[] line) {
	int length = strlen(line);
	while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
		line[--length] = '\0';
	}
}

/**
 * Whether a byte continues a UTF-8 character rather than starting one.
 */
stock bool Strings_IsUtf8Continuation(int byte) {
	return (byte & 0xC0) == 0x80;
}

/**
 * The first characters of a text, never splitting a UTF-8 character, as
 * many as the buffer holds.
 */
stock void Strings_CutToCharacters(const char[] text, int characters, char[] buffer, int maxlength) {
	int bytes = 0;
	for (int character = 0; character < characters && text[bytes] != '\0'; character++) {
		int characterBytes = IsCharMB(text[bytes]);
		characterBytes = characterBytes == 0 ? 1 : characterBytes;
		if (bytes + characterBytes >= maxlength) {
			break;
		}
		bytes += characterBytes;
	}
	strcopy(buffer, bytes + 1, text);
}

/**
 * A text cut to fit the buffer with "..." in its middle, keeping its last
 * tail bytes; no UTF-8 character is split. A text that fits is copied.
 */
stock void Strings_ShortenInMiddle(const char[] text, int tail, char[] buffer, int maxlength) {
	int length = strlen(text);
	if (length < maxlength) {
		strcopy(buffer, maxlength, text);
		return;
	}
	int tailStart = length - tail;
	while (tailStart < length && Strings_IsUtf8Continuation(text[tailStart])) {
		tailStart++;
	}
	int head = maxlength - 1 - 3 - (length - tailStart);
	while (head > 0 && Strings_IsUtf8Continuation(text[head])) {
		head--;
	}
	strcopy(buffer, head + 1, text);
	StrCat(buffer, maxlength, "...");
	StrCat(buffer, maxlength, text[tailStart]);
}

/**
 * A directory below the game directory in one spelling, so that two
 * spellings of it compare equal: "/" for "\", trimmed, runs of "/" as one,
 * no leading "./", no trailing "/" or "/.", and "" for the game directory
 * itself (".").
 */
stock void Strings_NormalizeDirectory(char[] directory, int maxlength) {
	ReplaceString(directory, maxlength, "\\", "/");
	TrimString(directory);
	int replaced = ReplaceString(directory, maxlength, "//", "/");
	while (replaced > 0) {
		replaced = ReplaceString(directory, maxlength, "//", "/");
	}
	while (strncmp(directory, "./", 2) == 0) {
		// strcopy may not copy within one buffer.
		int remaining = strlen(directory);
		for (int i = 2; i <= remaining; i++) {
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

/**
 * Appends a text to output, every byte but the unreserved characters of
 * RFC 3986 (letters, digits, "-", "_", "." and "~") as %XX.
 *
 * @return           False when output is too small; it is then cut off
 *                   before the first byte that does not fit.
 */
stock bool Strings_AppendUrlEncoded(char[] output, int maxlength, const char[] text) {
	int write = strlen(output);
	static const char hex[] = "0123456789ABCDEF";
	for (int read = 0; text[read] != '\0'; read++) {
		int character = text[read] & 0xFF;
		bool isUnreserved = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z')
			|| (character >= '0' && character <= '9') || character == '-' || character == '_' || character == '.'
			|| character == '~';
		int needed = isUnreserved ? 1 : 3;
		if (write + needed >= maxlength) {
			output[write] = '\0';
			return false;
		}
		if (isUnreserved) {
			output[write++] = character;
			continue;
		}
		output[write++] = '%';
		output[write++] = hex[character >> 4];
		output[write++] = hex[character & 0xF];
	}
	output[write] = '\0';
	return true;
}
