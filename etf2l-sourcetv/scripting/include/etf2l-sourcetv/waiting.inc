/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The plugin's side of rewrites.inc: whether demoadddata rewrites a stopped
 * demo, the waits for it, OnDemoRewritten and the timeout. Its callers say
 * what goes on once the demo is final; this module knows none of them.
 */

#if defined _etf2l_sourcetv_waiting_included
#endinput
#endif
#define _etf2l_sourcetv_waiting_included

static ArrayList s_Waits;

/**
 * Creates the list of the waits.
 */
void Waiting_Init() {
	s_Waits = new ArrayList(sizeof(RewriteWait));
}

/**
 * Calls the callback with the demo and data once the demo is final: at once
 * without demoadddata, a pending rewrite or a timeout; otherwise when its
 * rewrite is reported, or after the timeout.
 */
void Waiting_WhenDemoIsFinal(const char[] demo, DemoFinalCallback callback, any data) {
	float timeout = g_CvarRewriteTimeout.FloatValue;
	if (timeout <= 0.0 || !IsRewritePending(demo)) {
		CallDemoFinal(callback, demo, data);
		return;
	}

	int serial = RewriteWaits_Add(s_Waits, demo, callback, data);
	CreateTimer(timeout, Timer_RewriteTimeout, serial);
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	ETF2L_LogInfo("Waiting for the rewrite of %s (its events go in)", shownDemo);
}

static bool IsRewritePending(const char[] demo) {
	return ETF2L_IsPluginNativeAvailable("DemoIsRewritePending")
		&& DemoIsRewritePending(demo);
}

public void OnDemoRewritten(const char[] path, bool success) {
	ArrayList taken = new ArrayList(sizeof(RewriteWait));
	RewriteWaits_TakeForDemo(s_Waits, path, taken);
	for (int index = 0; index < taken.Length; index++) {
		RewriteWait wait;
		taken.GetArray(index, wait);
		CallDemoFinal(wait.callback, wait.demo, wait.data);
	}
	delete taken;
}

public Action Timer_RewriteTimeout(Handle timer, int serial) {
	RewriteWait wait;
	if (!RewriteWaits_TakeBySerial(s_Waits, serial, wait)) {
		return Plugin_Stop;
	}
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(wait.demo, shownDemo, sizeof(shownDemo));
	ETF2L_LogError("The rewrite of %s took longer than %.0f seconds, going on with the demo as it is", shownDemo,
	               g_CvarRewriteTimeout.FloatValue);
	CallDemoFinal(wait.callback, wait.demo, wait.data);
	return Plugin_Stop;
}

static void CallDemoFinal(DemoFinalCallback callback, const char[] demo, any data) {
	Call_StartFunction(null, callback);
	Call_PushString(demo);
	Call_PushCell(data);
	Call_Finish();
}
