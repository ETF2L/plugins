/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of cvarlock.inc. The lock is engaged once for the plugin's run, so
 * one test checks it from guarding to the reverted change.
 */

public void Test_LockRevertsAChangeAndSaysSo() {
	ConVar cvar = CreateConVar("sm_etf2l_common_test_locked", "first");
	CvarLock_Guard(cvar);
	cvar.SetString("second");
	CvarLock_Engage();
	Assert.True(CvarLock_IsEngaged());

	cvar.SetString("third");
	char value[16];
	cvar.GetString(value, sizeof(value));
	Assert.StrEqual(value, "second");
	Assert.ConsoleContains("sm_etf2l_common_test_locked is locked to \"second\" until the plugin is reloaded");
}
