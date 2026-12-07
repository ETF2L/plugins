/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Waiting for the rewrite of a stopped demo. A plugin such as stv-director
 * puts events into the demo being recorded (its director's cut) through
 * tf2-demo-add-data's demoadddata extension, which rewrites the demo after
 * the recording stopped; the demo is final once the extension reported it
 * with OnDemoRewritten. An upload and the deletion of a discarded demo wait
 * for that, at most sm_etf2l_sourcetv_rewrite_timeout seconds, and then go on
 * with the demo as it is. Without demoadddata, or without a pending rewrite,
 * they go on at once.
 *
 * The waits are kept in an ArrayList of RewriteWait, each with the callback
 * that goes on once the demo is final; the stocks that keep them know
 * nothing of the extension or of what the callbacks do, so the plugin's
 * tests drive them.
 */

#if defined _etf2l_sourcetv_rewrites_included
#endinput
#endif
#define _etf2l_sourcetv_rewrites_included

// no critic (ProhibitStockOutsideSharedIncludes) - the test plugin includes this file and calls its stocks

/** Goes on once the demo is final, with the data its wait was added with. */
typedef DemoFinalCallback = function void (const char[] demo, any data);

enum struct RewriteWait {
	int serial;
	DemoFinalCallback callback;
	any data;
	char demo[PLATFORM_MAX_PATH];
}

static int s_LastWaitSerial;

/** Keeps a wait for the demo; returns its serial, which no other wait has. */
stock int RewriteWaits_Add(ArrayList waits, const char[] demo, DemoFinalCallback callback, any data) {
	RewriteWait wait;
	wait.serial = ++s_LastWaitSerial;
	wait.callback = callback;
	wait.data = data;
	strcopy(wait.demo, sizeof(wait.demo), demo);
	waits.PushArray(wait);
	return wait.serial;
}

/** Removes every wait for the demo from waits and appends them to taken, in
 * the order they were added. Returns how many. */
stock int RewriteWaits_TakeForDemo(ArrayList waits, const char[] demo, ArrayList taken) {
	int count = 0;
	for (int index = 0; index < waits.Length;) {
		RewriteWait wait;
		waits.GetArray(index, wait);
		if (!StrEqual(wait.demo, demo)) {
			index++;
			continue;
		}
		taken.PushArray(wait);
		waits.Erase(index);
		count++;
	}
	return count;
}

/** Removes the wait of the serial; false when it was taken before. */
stock bool RewriteWaits_TakeBySerial(ArrayList waits, int serial, RewriteWait wait) {
	for (int index = 0; index < waits.Length; index++) {
		waits.GetArray(index, wait);
		if (wait.serial == serial) {
			waits.Erase(index);
			return true;
		}
	}
	return false;
}
