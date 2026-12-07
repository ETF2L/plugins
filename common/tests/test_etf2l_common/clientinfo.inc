/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of clientinfo.inc.
 */

public void Test_HumansLeaveOutBots() {
	Assert.False(ClientInfo_HasHumans(ClientPresence_Connected));
	Runner.ConnectBot("bot");
	int kaiser = Runner.ConnectClient("kaiser");
	Assert.Equal(ClientInfo_CountHumans(ClientPresence_InGame), 1);
	int[] clients = new int[MaxClients];
	Assert.Equal(ClientInfo_ListHumans(clients, ClientPresence_Connected), 1);
	Assert.Equal(clients[0], kaiser);
}

public void Test_SdrAddressesAreTheLinkLocalRange() {
	Assert.True(ClientInfo_IsSdrAddress("169.254.7.8:41888"));
	Assert.False(ClientInfo_IsSdrAddress("127.0.0.1:27005"));
	int relayed = Runner.ConnectClient("relayed", "", true, "169.254.0.1:27005");
	int direct = Runner.ConnectClient("direct");
	Assert.True(ClientInfo_IsSdr(relayed));
	Assert.False(ClientInfo_IsSdr(direct));
}

public void Test_SteamId64FindsTheAuthorizedPlayer() {
	int kaiser = Runner.ConnectClient("kaiser", "[U:1:1]");
	char steamId64[CLIENTINFO_STEAMID64_LENGTH];
	Assert.True(ClientInfo_GetSteamId64(kaiser, steamId64, sizeof(steamId64)));
	Assert.StrEqual(steamId64, "76561197960265729");
	Assert.Equal(ClientInfo_FindBySteamId64("76561197960265729"), kaiser);
	Assert.Equal(ClientInfo_FindBySteamId64("76561197960265730"), 0);
}
