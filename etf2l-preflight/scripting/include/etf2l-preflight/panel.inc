/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The checklist panel: one item per check with its state, drawn from a
 * checklist it is given. Selecting a check or Refresh runs the checks once
 * more: a check tells in chat what it found in that run, and both show the
 * panel again from it.
 */

#if defined _etf2l_preflight_panel_included
#endinput
#endif
#define _etf2l_preflight_panel_included

#define PANEL_ID      "preflight"
#define PANEL_REFRESH "refresh"
#define PANEL_LABEL_LENGTH 128

// The phrase of each state of a check, by VerdictState.
static const char s_StatePhrases[][] = {"State passed", "State failed", "State off"};

/**
 * Shows the checklist to the player: their team's, or both teams' to a
 * spectator.
 */
void Panel_Show(int client, Checklist checklist) {
	Build(client, checklist).Show(client);
}

static ETF2LPanel Build(int client, Checklist checklist) {
	ETF2LPanel panel = new ETF2LPanel(PANEL_ID, Panel_OnSelect);
	panel.SetTitle("%T", "Panel title", client);
	char text[PANEL_LABEL_LENGTH];
	Report_FormatHeading(checklist, client, text, sizeof(text));
	panel.AddText("%s", text);
	if (Report_FormatWarnOnlyNote(checklist, client, text, sizeof(text))) {
		panel.AddText("%s", text);
	}
	for (int check = 0; check < view_as<int>(Check_Count); check++) {
		char key[CHECK_KEY_LENGTH];
		Checks_GetKey(view_as<PreflightCheck>(check), key, sizeof(key));
		char name[VERDICT_PHRASE_LENGTH];
		Checks_GetNamePhrase(view_as<PreflightCheck>(check), name, sizeof(name));
		FormatEx(text, sizeof(text), "%T: %T", name, client, s_StatePhrases[checklist.verdicts[check].state], client);
		panel.AddItem(key, text);
	}
	FormatEx(text, sizeof(text), "%T", "Panel refresh", client);
	panel.AddItem(PANEL_REFRESH, text);
	return panel;
}

// An item is a check by its key, or Refresh; an unknown id tells nothing.
static void Panel_OnSelect(int client, const char[] panelId, const char[] itemId) {
	Checklist checklist;
	Checklist_RunForViewer(client, checklist);
	PreflightCheck check;
	if (Checks_FromKey(itemId, check)) {
		TellCheck(client, checklist.verdicts[check]);
	}
	Build(client, checklist).Redraw(client);
}

static void TellCheck(int client, Verdict verdict) {
	char line[REPORT_LINE_LENGTH];
	Report_FormatLine(verdict, client, line, sizeof(line));
	ETF2L_PrintToChat(client, "%s", line);
}
