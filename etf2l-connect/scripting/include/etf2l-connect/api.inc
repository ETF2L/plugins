/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The natives and forwards of include/etf2l-connect.inc.
 */

#if defined _etf2l_connect_api_included
#endinput
#endif
#define _etf2l_connect_api_included

static GlobalForward s_FakeAddressAllocated;
static GlobalForward s_BlockConnection;
static GlobalForward s_ClientSdr;

/**
 * Creates the natives and forwards of etf2l-connect.inc.
 */
void Api_Init() {
	CreateNative("ETF2LConnect_IsServerSdr", Native_IsServerSdr);
	CreateNative("ETF2LConnect_GetFakeAddress", Native_GetFakeAddress);
	CreateNative("ETF2LConnect_GetDirectAddress", Native_GetDirectAddress);
	CreateNative("ETF2LConnect_IsClientSdr", Native_IsClientSdr);
	CreateNative("ETF2LConnect_OfferSdrConnect", Native_OfferSdrConnect);
	s_FakeAddressAllocated = new GlobalForward("ETF2LConnect_OnFakeAddressAllocated", ET_Ignore, Param_String,
	                                           Param_String);
	s_BlockConnection = new GlobalForward("ETF2LConnect_OnBlockSdrConnection", ET_Hook, Param_Cell, Param_String,
	                                      Param_Cell);
	s_ClientSdr = new GlobalForward("ETF2LConnect_OnClientSdr", ET_Ignore, Param_Cell);
	RegPluginLibrary("etf2l-connect");
}

/**
 * Calls ETF2LConnect_OnFakeAddressAllocated with the fake addresses of the
 * server and of SourceTV.
 */
void Api_FireFakeAddressAllocated(const char[] address, const char[] sourceTvAddress) {
	Call_StartForward(s_FakeAddressAllocated);
	Call_PushString(address);
	Call_PushString(sourceTvAddress);
	Call_Finish();
}

/**
 * Whether another plugin lets the client in; message is replaced only on
 * Plugin_Changed.
 */
bool Api_FireBlockConnection(int client, char[] message, int maxlength) {
	char[] changed = new char[maxlength];
	strcopy(changed, maxlength, message);
	Action result = Plugin_Continue;
	Call_StartForward(s_BlockConnection);
	Call_PushCell(client);
	Call_PushStringEx(changed, maxlength, SM_PARAM_STRING_UTF8 | SM_PARAM_STRING_COPY, SM_PARAM_COPYBACK);
	Call_PushCell(maxlength);
	Call_Finish(result);
	if (result >= Plugin_Handled) {
		return true;
	}
	if (result == Plugin_Changed) {
		strcopy(message, maxlength, changed);
	}
	return false;
}

/**
 * Calls ETF2LConnect_OnClientSdr for a client that came through SDR and
 * stays.
 */
void Api_FireClientSdr(int client) {
	Call_StartForward(s_ClientSdr);
	Call_PushCell(client);
	Call_Finish();
}

static any Native_IsServerSdr(Handle plugin, int numParams) {
	return Address_ServerIsSdr();
}

static any Native_GetFakeAddress(Handle plugin, int numParams) {
	ConnectTarget target = GetNativeCell(3) ? ConnectTarget_SourceTv : ConnectTarget_Game;
	char address[ADDRESS_LENGTH];
	bool known = Address_GetFake(target, address, sizeof(address)) == FakeAddress_Allocated;
	SetNativeString(1, address, GetNativeCell(2));
	return known;
}

static any Native_GetDirectAddress(Handle plugin, int numParams) {
	char address[ADDRESS_LENGTH];
	bool known = Address_GetDirect(ConnectTarget_Game, address, sizeof(address));
	SetNativeString(1, address, GetNativeCell(2));
	return known;
}

static any Native_IsClientSdr(Handle plugin, int numParams) {
	int client = GetNativeCell(1);
	if (client < 1 || client > MaxClients || !IsClientConnected(client)) {
		ThrowNativeError(SP_ERROR_NATIVE, "Client %d is not connected", client);
	}
	return Clients_IsSdr(client);
}

static any Native_OfferSdrConnect(Handle plugin, int numParams) {
	int client = GetNativeCell(1);
	if (client < 1 || client > MaxClients || !IsClientInGame(client)) {
		ThrowNativeError(SP_ERROR_NATIVE, "Client %d is not in game", client);
	}
	float time = GetNativeCell(2);
	if (time <= 0.0) {
		ThrowNativeError(SP_ERROR_NATIVE, "The dialog's time %.1f is not positive", time);
	}
	return Offer_Show(client, time) == FakeAddress_Allocated;
}
