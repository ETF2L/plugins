/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The offer to reconnect through SDR, for !sdr_me, the Connect menu and the
 * native ETF2LConnect_OfferSdrConnect. A server cannot make a client connect
 * elsewhere: the offer shows the game's connect dialog, which the client
 * shows only with cl_showpluginmessages 1 and accepts with F3, and puts the
 * connect command into chat and console.
 */

#if defined _etf2l_connect_offer_included
#endinput
#endif
#define _etf2l_connect_offer_included

#define PLUGIN_MESSAGES_CVAR "cl_showpluginmessages"

/**
 * The offer for the caller of a command or menu, past its checks, which
 * leave only the fake address, pending or unavailable, to stop it.
 */
void Offer_ToCaller(int client) {
	FakeAddressState state = Offer_Show(client, g_CvarOfferTime.FloatValue);
	char phrase[PHRASE_LENGTH];
	if (Tell_GetFakeAddressProblem(state, phrase, sizeof(phrase))) {
		Output_Reply(client, phrase);
	}
}

/**
 * The connect dialog plus the command in chat and console, when the fake
 * address is allocated; the client is told when its setting hides the
 * dialog. A password longer than 254 characters (PasswordShare_TooLong) is
 * left out of the dialog; the command is told as too long whenever it does
 * not fit. Returns the state of the fake address: FakeAddress_Allocated when
 * the offer was shown.
 */
FakeAddressState Offer_Show(int client, float time) {
	char address[ADDRESS_LENGTH];
	FakeAddressState state = Address_GetFake(ConnectTarget_Game, address, sizeof(address));
	if (state != FakeAddress_Allocated) {
		return state;
	}
	char password[PASSWORD_LENGTH];
	Address_GetSharedPassword(ConnectTarget_Game, password, sizeof(password));
	DisplayAskConnectBox(client, time, address, password);
	char connect[CONNECT_COMMAND_LENGTH];
	Tell_FormatConnect(client, ConnectTarget_Game, address, connect, sizeof(connect));
	char highlighted[CONNECT_COMMAND_LENGTH + HIGHLIGHT_LENGTH];
	Output_Highlight(connect, highlighted, sizeof(highlighted));
	ETF2L_PrintToChat(client, "%t", "Offer Sdr", highlighted);
	Output_CopyableLine(client, connect);
	QueryClientConVar(client, PLUGIN_MESSAGES_CVAR, OnPluginMessagesQueried);
	return state;
}

static void OnPluginMessagesQueried(QueryCookie cookie, int client, ConVarQueryResult result, const char[] cvarName,
                                    const char[] cvarValue) {
	if (result != ConVarQuery_Okay || StringToInt(cvarValue) != 0 || !IsClientInGame(client)) {
		return;
	}
	ETF2L_PrintToChat(client, "{warning}%t", "Dialog Hidden");
}
