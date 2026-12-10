/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What a check found: passed, failed or turned off, with the phrase that
 * says why. Every such phrase has the format "{1:s},{2:d}" and takes the
 * verdict's text and number, whether it uses them or not. The verdict
 * escapes the text it is given, and builds the lists of players or plugins
 * a reason names: an entry goes in only whole, and the entries that do not
 * fit are counted for the note "(and N more)" at the end of the line.
 */

#if defined _etf2l_preflight_verdict_included
#endinput
#endif
#define _etf2l_preflight_verdict_included

#define VERDICT_PHRASE_LENGTH  48
#define VERDICT_TEXT_LENGTH    192
#define VERDICT_LIST_SEPARATOR ", "

enum VerdictState {
	Verdict_Passed = 0,
	Verdict_Failed,
	Verdict_Off // turned off by its cvar
};

/** What one check found. */
enum struct Verdict {
	PreflightCheck check;
	VerdictState state;
	char phrase[VERDICT_PHRASE_LENGTH]; // why it failed; empty otherwise
	char text[VERDICT_TEXT_LENGTH];     // the phrase's {1}, escaped for a message
	int number;                         // the phrase's {2}
	int leftOut;                        // the entries of a list that text has no room for
}

/** The entries of a list for a verdict's text, escaped and separated by commas. */
enum struct VerdictList {
	char text[VERDICT_TEXT_LENGTH];
	int count;   // every entry added, left out or not
	int leftOut; // the entries text has no room for
}

/**
 * Makes the verdict a pass.
 */
void Verdict_Pass(Verdict verdict) {
	Set(verdict, Verdict_Passed, "", "", 0, 0);
}

/**
 * Makes the verdict a failure for the reason the phrase gives.
 *
 * @param text    The phrase's {1} as it is, such as a file name; escaped
 *                here, and cut when it is longer than the verdict holds.
 * @param number  The phrase's {2}.
 */
void Verdict_Fail(Verdict verdict, const char[] phrase, const char[] text = "", int number = 0) {
	char escaped[VERDICT_TEXT_LENGTH];
	if (text[0] != '\0') {
		ETF2L_Escape(text, escaped, sizeof(escaped));
	}
	Set(verdict, Verdict_Failed, phrase, escaped, number, 0);
}

/**
 * Makes the verdict a failure for the reason the phrase gives, with the
 * list as the phrase's {1} and the number of its entries as {2}.
 */
void Verdict_FailWithList(Verdict verdict, const char[] phrase, VerdictList list) {
	Set(verdict, Verdict_Failed, phrase, list.text, list.count, list.leftOut);
}

/**
 * Makes the verdict a failure for a plugin the check needs and the server
 * does not run.
 */
void Verdict_FailWithoutPlugin(Verdict verdict, const char[] plugin) {
	Verdict_Fail(verdict, "Missing plugin", plugin);
}

/**
 * Makes the verdict that of a check turned off.
 */
void Verdict_TurnOff(Verdict verdict) {
	Set(verdict, Verdict_Off, "", "", 0, 0);
}

/**
 * Adds a player's name, escaped, to the list.
 */
void Verdict_AddPlayer(VerdictList list, int client) {
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	AddEscaped(list, name);
}

/**
 * Adds a text from outside the plugin, such as a plugin's file name or
 * version, escaped, to the list.
 */
void Verdict_AddText(VerdictList list, const char[] text) {
	char escaped[ETF2L_ESCAPE_TEXT_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(text, escaped, sizeof(escaped));
	AddEscaped(list, escaped);
}

// An entry goes in whole or not at all; once one is left out, so are the
// entries after it, so that "and N more" stands for the end of the list.
static void AddEscaped(VerdictList list, const char[] escaped) {
	list.count++;
	int separatorLength = list.text[0] == '\0' ? 0 : strlen(VERDICT_LIST_SEPARATOR);
	bool fits = strlen(list.text) + separatorLength + strlen(escaped) < sizeof(list.text);
	if (list.leftOut > 0 || !fits) {
		list.leftOut++;
		return;
	}
	if (separatorLength > 0) {
		StrCat(list.text, sizeof(list.text), VERDICT_LIST_SEPARATOR);
	}
	StrCat(list.text, sizeof(list.text), escaped);
}

static void Set(Verdict verdict, VerdictState state, const char[] phrase, const char[] escapedText, int number,
                int leftOut) {
	verdict.state = state;
	strcopy(verdict.phrase, sizeof(verdict.phrase), phrase);
	strcopy(verdict.text, sizeof(verdict.text), escapedText);
	verdict.number = number;
	verdict.leftOut = leftOut;
}
