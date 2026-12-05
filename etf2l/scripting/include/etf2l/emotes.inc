/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The emotes of ETF2L messages: ":code:" in a message becomes a symbol the
 * chat font of a TF2 client draws. Only symbols of the Basic Multilingual
 * Plane that were seen legible in a real client are here; emoji above
 * U+FFFF draw as boxes, and the client clips wide glyphs at their advance,
 * so no padding helps them (docs/chat-glyphs.md).
 */

#if defined _etf2l_emotes_included
#endinput
#endif
#define _etf2l_emotes_included

// The longest code between the colons, plus its terminator.
#define ETF2L_EMOTE_CODE_LENGTH 16
// The longest symbol in UTF-8, plus its terminator.
#define ETF2L_EMOTE_GLYPH_LENGTH 5

static char s_EmoteCodes[][ETF2L_EMOTE_CODE_LENGTH] = {
	"arrow_left", "arrow_up", "arrow_right", "arrow_down", "arrow_both", "arrow", "reload",
	"star", "star_empty", "sparkle", "box", "box_check", "box_x", "check", "check_heavy", "cross", "cross_heavy",
	"plus", "bullet", "degree",
	"heart", "heart_empty", "heart_heavy", "spades", "clubs", "diamond",
	"smile", "sun", "note", "notes", "flag", "home", "pencil", "play", "stop", "record",
	"one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten"
};

static char s_EmoteGlyphs[][ETF2L_EMOTE_GLYPH_LENGTH] = {
	"←", "↑", "→", "↓", "↔", "➜", "↻",
	"★", "☆", "✦", "☐", "☑", "☒", "✓", "✔", "✗", "✘",
	"✚", "•", "°",
	"♥", "♡", "❤", "♠", "♣", "♦",
	"☺", "☼", "♪", "♫", "⚑", "⌂", "✎", "▶", "■", "●",
	"➀", "➁", "➂", "➃", "➄", "➅", "➆", "➇", "➈", "➉"
};

/**
 * The symbol of an emote code, the name between the colons.
 *
 * @param code       The code, such as "heart".
 * @param glyph      Buffer for the symbol in UTF-8.
 * @param maxlength  Size of the buffer.
 * @return           False when there is no emote of that code; the buffer
 *                   is left alone then.
 */
stock bool ETF2L_GetEmote(const char[] code, char[] glyph, int maxlength) {
	for (int i = 0; i < sizeof(s_EmoteCodes); i++) {
		if (StrEqual(code, s_EmoteCodes[i])) {
			strcopy(glyph, maxlength, s_EmoteGlyphs[i]);
			return true;
		}
	}
	return false;
}

/**
 * The number of emotes, for listing them with ETF2L_GetEmoteAt.
 */
stock int ETF2L_GetEmoteCount() {
	return sizeof(s_EmoteCodes);
}

/**
 * The code and symbol of the emote at an index.
 *
 * @param index      0 to ETF2L_GetEmoteCount() - 1.
 * @error            Index out of range.
 */
stock void ETF2L_GetEmoteAt(int index, char[] code, int codeLength, char[] glyph, int glyphLength) {
	if (index < 0 || index >= sizeof(s_EmoteCodes)) {
		ThrowError("Emote index %d is out of range (0 to %d)", index, sizeof(s_EmoteCodes) - 1);
	}
	strcopy(code, codeLength, s_EmoteCodes[index]);
	strcopy(glyph, glyphLength, s_EmoteGlyphs[index]);
}
