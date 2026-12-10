/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The checklist: one run of the checks for a scope, made once per request
 * (a command, a panel selection, a ready-up) and handed to whatever shows
 * it, so that everything one request shows comes from the same run. Each
 * check that is turned on asks its module (demo.inc, configs.inc, afk.inc,
 * sourcetv.inc, plugins.inc, whitelist.inc) what it finds.
 */

#if defined _etf2l_preflight_checklist_included
#endinput
#endif
#define _etf2l_preflight_checklist_included

/** One run of the checks. */
enum struct Checklist {
	Scope scope;
	Verdict verdicts[Check_Count]; // by check
	int failed;                    // the number of failed checks
	bool enforced;                 // whether the failed checks block a ready-up
}

/**
 * Runs every check for the scope.
 */
void Checklist_Run(Scope scope, Checklist checklist) {
	checklist.scope = scope;
	checklist.enforced = Checks_IsEnforced();
	checklist.failed = 0;
	for (int check = 0; check < view_as<int>(Check_Count); check++) {
		RunOne(view_as<PreflightCheck>(check), scope, checklist.verdicts[check]);
		if (checklist.verdicts[check].state == Verdict_Failed) {
			checklist.failed++;
		}
	}
}

/**
 * Runs every check for someone who asks for the checklist: for their team,
 * or both teams for a spectator and the server console.
 */
void Checklist_RunForViewer(int client, Checklist checklist) {
	Scope scope;
	Scope_OfViewer(client, scope);
	Checklist_Run(scope, checklist);
}

static void RunOne(PreflightCheck check, Scope scope, Verdict verdict) {
	verdict.check = check;
	if (!Checks_IsOn(check)) {
		Verdict_TurnOff(verdict);
		return;
	}
	switch (check) {
		case Check_Demo: {
			Demo_Check(scope, verdict);
		}
		case Check_Configs: {
			Configs_Check(verdict);
		}
		case Check_Afk: {
			Afk_Check(scope, verdict);
		}
		case Check_SourceTV: {
			SourceTV_Check(verdict);
		}
		case Check_Plugins: {
			Plugins_Check(verdict);
		}
		case Check_Whitelist: {
			Whitelist_Check(verdict);
		}
	}
}
