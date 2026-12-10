/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The gate: when a team (mp_tournament_readymode 0) or a player (readymode
 * 1) readies up, the checks run for that team or player. With
 * sm_etf2l_preflight_enforce 1 a failed check blocks the ready-up and the
 * team, or the player, is told which checks failed; with 0 the ready-up
 * goes through and everyone, or the player, is told. Who was told is not
 * told again for a few seconds: the team in enforce mode, everyone in
 * warn-only mode.
 */

#if defined _etf2l_preflight_gate_included
#endinput
#endif
#define _etf2l_preflight_gate_included

// A team, or everyone, that was told is not told again this soon; only who
// readies up is.
#define GATE_REPEAT_SECONDS 5.0
#define GATE_TEAMS          4
#define GATE_EVERYONE       GATE_TEAMS // the slot of warn-only mode, after the teams'

// When each team was last told, and in the last slot everyone.
static float s_ToldAt[GATE_TEAMS + 1];

/**
 * Answers etf2l-tournament-state's question whether the ready-up may go
 * through.
 */
Action Gate_OnReadyUp(int client, int team, bool isPlayerReady) {
	Scope scope;
	Scope_OfReadyUp(client, team, isPlayerReady, scope);
	Checklist checklist;
	Checklist_Run(scope, checklist);
	if (checklist.failed == 0) {
		return Plugin_Continue;
	}

	int told = checklist.enforced ? team : GATE_EVERYONE;
	bool toldLately = s_ToldAt[told] > 0.0 && GetEngineTime() - s_ToldAt[told] < GATE_REPEAT_SECONDS;
	bool onlyPresser = isPlayerReady || toldLately;
	if (!onlyPresser) {
		s_ToldAt[told] = GetEngineTime();
	}
	for (int recipient = 1; recipient <= MaxClients; recipient++) {
		if (IsRecipient(recipient, client, team, onlyPresser, checklist.enforced)) {
			Tell(recipient, checklist);
		}
	}
	Log(client, team, checklist);
	return checklist.enforced ? Plugin_Handled : Plugin_Continue;
}

// Who readies up is always told; their team when the ready-up is blocked,
// everyone when it is not.
static bool IsRecipient(int recipient, int presser, int team, bool onlyPresser, bool enforced) {
	if (recipient == presser) {
		return true;
	}
	if (onlyPresser || !ETF2L_IsChatRecipient(recipient)) {
		return false;
	}
	return !enforced || GetClientTeam(recipient) == team;
}

static void Tell(int recipient, Checklist checklist) {
	bool enforced = checklist.enforced;
	ETF2L_PrintToChat(recipient, enforced ? "{error}%t" : "{warning}%t", enforced ? "Blocked" : "Warned");
	for (int check = 0; check < view_as<int>(Check_Count); check++) {
		if (checklist.verdicts[check].state != Verdict_Failed) {
			continue;
		}
		char line[REPORT_LINE_LENGTH];
		Report_FormatLine(checklist.verdicts[check], recipient, line, sizeof(line));
		ETF2L_PrintToChat(recipient, "%s", line);
	}
	if (enforced) {
		ETF2L_PrintToChat(recipient, "{muted}%t", "Checklist hint");
	}
}

static void Log(int client, int team, Checklist checklist) {
	char failed[128];
	for (int check = 0; check < view_as<int>(Check_Count); check++) {
		if (checklist.verdicts[check].state != Verdict_Failed) {
			continue;
		}
		char key[CHECK_KEY_LENGTH];
		Checks_GetKey(view_as<PreflightCheck>(check), key, sizeof(key));
		Format(failed, sizeof(failed), "%s%s%s", failed, failed[0] == '\0' ? "" : ", ", key);
	}
	char player[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, player, sizeof(player));
	char teamName[SCOPE_TEAM_NAME_LENGTH];
	Scope_GetTeamName(team, teamName, sizeof(teamName));
	ETF2L_LogInfo("Ready-up of %s (%s) %s, failed checks: %s", player, teamName,
	              checklist.enforced ? "blocked" : "not blocked (sm_etf2l_preflight_enforce 0)", failed);
}
