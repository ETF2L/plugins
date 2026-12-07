/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What the actions address, stv and info tell: the connect commands, direct
 * and, on an SDR server, through SDR, with whether the server is VAC secured
 * and steam links in the console; the SourceTV connect commands through SDR
 * and direct; and for admins the plugin's state and the SDR clients in the
 * console.
 */

#if defined _etf2l_connect_tell_included
#endinput
#endif
#define _etf2l_connect_tell_included

#define STEAM_LINK_LENGTH CONSOLE_LINE_LENGTH
#define PHRASE_LENGTH 32

// The server's VAC state as SteamWorks reports it: unknown while it is not
// logged on to Steam, where SteamWorks reports every server as insecure.
enum VacState {
	VacState_Unknown = 0,
	VacState_Secured,
	VacState_Insecure
};

static const char VAC_PHRASES[VacState][] = {"Vac Unknown", "Vac Secured", "Vac Insecure"};
static const char VAC_COLORS[VacState][] = {"{muted}", "{success}", "{warning}"};
// Why a fake address cannot be given, by its state; empty where it can be,
// or where there is none to give.
static const char FAKE_ADDRESS_PROBLEMS[FakeAddressState][] = {"", "Address Pending", "Address Unavailable", "", ""};

/**
 * The connect command as Address_FormatConnect gives it, or the phrase that
 * says it is too long, for the client's language.
 */
void Tell_FormatConnect(int client, ConnectTarget target, const char[] address, char[] buffer, int maxlength) {
	if (!Address_FormatConnect(target, address, buffer, maxlength)) {
		FormatEx(buffer, maxlength, "%T", "Command Too Long", client);
	}
}

/**
 * The phrase that tells why a fake address in this state cannot be given:
 * pending or unavailable. False, with an empty phrase, for any other state.
 */
bool Tell_GetFakeAddressProblem(FakeAddressState state, char[] phrase, int maxlength) {
	strcopy(phrase, maxlength, FAKE_ADDRESS_PROBLEMS[state]);
	return phrase[0] != '\0';
}

// Tells in chat and console why the fake address cannot be given, if it
// cannot.
static void TellFakeAddressProblem(int client, FakeAddressState state) {
	char phrase[PHRASE_LENGTH];
	if (Tell_GetFakeAddressProblem(state, phrase, sizeof(phrase))) {
		Output_Tell(client, "{warning}", phrase);
	}
}

/**
 * The connect commands, direct (where sm_etf2l_connect_direct_show lets the
 * client read it) and, on an SDR server, through SDR, then whether the server
 * is VAC secured and the steam links in the console.
 */
void Tell_Address(int client) {
	char direct[ADDRESS_LENGTH];
	bool hasDirect = Visibility_ShowsDirectTo(client) && Address_GetDirect(ConnectTarget_Game, direct, sizeof(direct));
	char fake[ADDRESS_LENGTH];
	FakeAddressState fakeState = Address_GetFake(ConnectTarget_Game, fake, sizeof(fake));
	bool hasFake = fakeState == FakeAddress_Allocated;
	if (!hasDirect && !hasFake) {
		Output_Tell(client, "{warning}", fakeState == FakeAddress_Pending ? "Address Pending" : "Address Unknown");
		return;
	}
	char connect[CONNECT_COMMAND_LENGTH];
	if (hasDirect) {
		Tell_FormatConnect(client, ConnectTarget_Game, direct, connect, sizeof(connect));
		Output_Tell(client, "", "Direct Command", connect);
	}
	if (hasFake) {
		Tell_FormatConnect(client, ConnectTarget_Game, fake, connect, sizeof(connect));
		Output_Tell(client, "", "Sdr Command", connect);
	} else {
		TellFakeAddressProblem(client, fakeState);
	}
	VacState vac = GetVacState();
	Output_Tell(client, VAC_COLORS[vac], VAC_PHRASES[vac]);
	if (hasDirect) {
		TellSteamLink(client, direct);
	}
	if (hasFake) {
		TellSteamLink(client, fake);
	}
	Output_CopyHint(client);
}

static VacState GetVacState() {
	if (!SteamWorks_IsConnected()) {
		return VacState_Unknown;
	}
	return SteamWorks_IsVACEnabled() ? VacState_Secured : VacState_Insecure;
}

// The steam link for an address in the console, to copy, or that it is too
// long.
static void TellSteamLink(int client, const char[] address) {
	char link[STEAM_LINK_LENGTH];
	if (!Address_FormatSteamLink(address, link, sizeof(link))) {
		ETF2L_PrintToConsole(client, "{warning}%t", "Link Too Long");
		return;
	}
	Output_CopyableLine(client, link);
}

/**
 * The SourceTV connect commands: through SDR on an SDR server, direct
 * whenever the direct address is known and the client may read it.
 */
void Tell_SourceTv(int client) {
	char address[ADDRESS_LENGTH];
	FakeAddressState fakeState = Address_GetFake(ConnectTarget_SourceTv, address, sizeof(address));
	bool told = fakeState == FakeAddress_Allocated;
	char connect[CONNECT_COMMAND_LENGTH];
	if (told) {
		Tell_FormatConnect(client, ConnectTarget_SourceTv, address, connect, sizeof(connect));
		Output_Tell(client, "", "Stv Sdr Command", connect);
	} else {
		TellFakeAddressProblem(client, fakeState);
	}
	if (Visibility_ShowsDirectTo(client) && Address_GetDirect(ConnectTarget_SourceTv, address, sizeof(address))) {
		Tell_FormatConnect(client, ConnectTarget_SourceTv, address, connect, sizeof(connect));
		Output_Tell(client, "", "Stv Direct Command", connect);
		told = true;
	}
	if (!told) {
		Output_Tell(client, "{warning}", "Stv Unknown");
		return;
	}
	Output_CopyHint(client);
}

/**
 * The plugin's state and the SDR clients, in the console.
 */
void Tell_Info(int client) {
	if (GetCmdReplySource() == SM_REPLY_TO_CHAT && client != 0) {
		ETF2L_PrintToChat(client, "{muted}%t", "See Console");
	}
	InfoLine(client, SteamWorks_IsConnected() ? "Info Logged On" : "Info Not Logged On");
	InfoLine(client, VAC_PHRASES[GetVacState()]);
	char steamIp[ADDRESS_LENGTH];
	if (Address_GetSteamPublicIp(steamIp, sizeof(steamIp))) {
		InfoLine(client, "Info Public Ip", steamIp);
	} else {
		InfoLine(client, "Info Public Ip Unknown");
	}
	InfoLine(client, Address_ServerIsSdr() ? "Info Sdr Server" : "Info Not Sdr Server");
	TellInfoFakeAddress(client);
	char direct[ADDRESS_LENGTH];
	if (Address_GetDirect(ConnectTarget_Game, direct, sizeof(direct))) {
		InfoLine(client, "Info Direct Address", direct);
	} else {
		InfoLine(client, "Info Direct Address Unknown");
	}
	TellInfoDirectPublic(client);
	InfoLine(client, g_CvarBlock.BoolValue ? "Info Blocking" : "Info Not Blocking");
	InfoLine(client, Status_IsDetoured() ? "Info Sdr Lines" : "Info No Sdr Lines");
	Status_PrintSdrClients(client, true);
}

// The info line of whether players read the direct address, by
// sm_etf2l_connect_direct_show.
static void TellInfoDirectPublic(int client) {
	bool isPublic = Visibility_IsDirectPublic();
	if (Visibility_DependsOnSdr()) {
		InfoLine(client, isPublic ? "Info Direct Public Without Sdr Now Yes" : "Info Direct Public Without Sdr Now No");
		return;
	}
	InfoLine(client, isPublic ? "Info Direct Public" : "Info Direct Not Public");
}

// The info line of the fake addresses, or why there is none.
static void TellInfoFakeAddress(int client) {
	char address[ADDRESS_LENGTH];
	switch (Address_GetFake(ConnectTarget_Game, address, sizeof(address))) {
		case FakeAddress_NotSdr: {
			InfoLine(client, "Info Fake Address None");
		}
		case FakeAddress_Pending: {
			InfoLine(client, "Info Fake Address Pending");
		}
		case FakeAddress_Unavailable: {
			InfoLine(client, "Info Fake Address Unavailable");
		}
		default: {
			char sourceTvAddress[ADDRESS_LENGTH];
			if (Address_GetFake(ConnectTarget_SourceTv, sourceTvAddress, sizeof(sourceTvAddress)) ==
			    FakeAddress_Allocated) {
				InfoLine(client, "Info Fake Addresses", address, sourceTvAddress);
			} else {
				InfoLine(client, "Info Fake Address Without Stv", address);
			}
		}
	}
}

// A line of the info in the console, with the prefix, in the reader's
// language; the arguments are the phrase's, addresses that go in escaped,
// as the direct address may be the one of sm_etf2l_connect_direct_address.
static void InfoLine(int client, const char[] phrase, const char[] first = "", const char[] second = "") {
	char escapedFirst[ADDRESS_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(first, escapedFirst, sizeof(escapedFirst));
	char escapedSecond[ADDRESS_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(second, escapedSecond, sizeof(escapedSecond));
	ETF2L_PrintToConsole(client, "%t", phrase, escapedFirst, escapedSecond);
}
