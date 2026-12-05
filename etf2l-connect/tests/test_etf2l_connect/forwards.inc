/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The plugin's forwards, counted and recorded for the tests; the block
 * forward answers as the test sets g_BlockAnswer.
 */

// What the forwards were called with, and the block forward's answer.
int g_AllocatedCount;
char g_AllocatedAddress[64];
char g_AllocatedSourceTvAddress[64];
Action g_BlockAnswer = Plugin_Continue;
int g_BlockAskedCount;
int g_ClientSdrCount;
int g_LastClientSdr;

public void ETF2LConnect_OnFakeAddressAllocated(const char[] address, const char[] sourceTvAddress) {
	g_AllocatedCount++;
	strcopy(g_AllocatedAddress, sizeof(g_AllocatedAddress), address);
	strcopy(g_AllocatedSourceTvAddress, sizeof(g_AllocatedSourceTvAddress), sourceTvAddress);
}

public Action ETF2LConnect_OnBlockSdrConnection(int client, char[] message, int maxlength) {
	g_BlockAskedCount++;
	if (g_BlockAnswer == Plugin_Changed) {
		strcopy(message, maxlength, "SDR is blocked for this match.");
	}
	return g_BlockAnswer;
}

public void ETF2LConnect_OnClientSdr(int client) {
	g_ClientSdrCount++;
	g_LastClientSdr = client;
}
