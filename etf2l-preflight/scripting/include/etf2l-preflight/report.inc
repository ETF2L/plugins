/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The checklist as text: one line per check in the reader's language, with
 * why a check failed, for the chat of a blocked ready-up, the console and
 * the answers of sm_etf2l_preflight, and the heading and warn-only note the
 * panel shows too. It shows a checklist it is given and runs no check.
 */

#if defined _etf2l_preflight_report_included
#endinput
#endif
#define _etf2l_preflight_report_included

#define REPORT_LINE_LENGTH 384

/** Where Report_Print prints the checklist. */
enum ReportDestination {
	ReportTo_Reply = 0, // the server console, or wherever the command came from
	ReportTo_Console    // the client's console
};

/**
 * Formats a check's line for a reader: its name, the reason where it
 * failed, and "(and N more)" for the entries of a list the verdict had no
 * room for.
 *
 * @param reader  A client, or 0 for the server's language.
 */
void Report_FormatLine(Verdict verdict, int reader, char[] line, int maxlength) {
	char name[VERDICT_PHRASE_LENGTH];
	Checks_GetNamePhrase(verdict.check, name, sizeof(name));
	if (verdict.state == Verdict_Off) {
		FormatEx(line, maxlength, "{muted}- %T: %T", name, reader, "Turned off", reader);
		return;
	}
	if (verdict.state == Verdict_Failed) {
		FormatEx(line, maxlength, "{error}:cross:{default} {highlight}%T{default}: %T", name, reader, verdict.phrase,
		         reader, verdict.text, verdict.number);
		if (verdict.leftOut > 0) {
			Format(line, maxlength, "%s %T", line, "More entries", reader, verdict.leftOut);
		}
		return;
	}
	FormatEx(line, maxlength, "{success}:check:{default} %T", name, reader);
}

/**
 * Formats the heading of a checklist: whose players it looks at.
 */
void Report_FormatHeading(Checklist checklist, int reader, char[] line, int maxlength) {
	if (checklist.scope.team == SCOPE_BOTH_TEAMS) {
		FormatEx(line, maxlength, "%T", "Heading both", reader);
		return;
	}
	char team[SCOPE_TEAM_NAME_LENGTH];
	Scope_GetTeamName(checklist.scope.team, team, sizeof(team));
	FormatEx(line, maxlength, "%T", "Heading team", reader, team);
}

/**
 * Formats the note that the checklist's failed checks do not block a
 * ready-up.
 *
 * @return  Whether the checklist needs the note: false when its failed
 *          checks block.
 */
bool Report_FormatWarnOnlyNote(Checklist checklist, int reader, char[] line, int maxlength) {
	if (checklist.enforced) {
		return false;
	}
	FormatEx(line, maxlength, "%T", "Not enforced", reader);
	return true;
}

/**
 * Prints the checklist, heading first, in the language of the client it
 * is printed for.
 *
 * @param client       Who asked, 0 for the server console.
 * @param destination  ReportTo_Reply prints to the server console, or
 *                     wherever the client's command came from;
 *                     ReportTo_Console prints to the client's console.
 */
void Report_Print(Checklist checklist, int client, ReportDestination destination) {
	char line[REPORT_LINE_LENGTH];
	Report_FormatHeading(checklist, client, line, sizeof(line));
	Print(client, destination, line);
	for (int check = 0; check < view_as<int>(Check_Count); check++) {
		Report_FormatLine(checklist.verdicts[check], client, line, sizeof(line));
		Print(client, destination, line);
	}
	if (Report_FormatWarnOnlyNote(checklist, client, line, sizeof(line))) {
		Format(line, sizeof(line), "{warning}%s", line);
		Print(client, destination, line);
	}
}

static void Print(int client, ReportDestination destination, const char[] line) {
	if (destination == ReportTo_Console) {
		ETF2L_PrintToConsole(client, "%s", line);
		return;
	}
	ETF2L_Reply(client, "%s", line);
}
