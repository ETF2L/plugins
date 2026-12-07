/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Refusing SDR clients while sm_etf2l_connect_sdr_block is on. Without
 * sm_etf2l_connect_sdr_block_immunity they are refused at connect, before they
 * load the map; with it, the admin check has to come first, so those
 * without the flag are kicked right after it. Other plugins may let a client
 * in or change the message through ETF2LConnect_OnBlockSdrConnection.
 * Players on the server stay when blocking is turned on: the engine connects
 * every client again at a map change, and SourceMod runs the connect and the
 * admin check again for it, but under the same user ID, which marks the
 * client as one that stays.
 */

#if defined _etf2l_connect_block_included
#endinput
#endif
#define _etf2l_connect_block_included

#define DIRECT_PLACEHOLDER "{direct}"
// Room for the refusal message before it is cut to what the client reads.
#define REASON_LENGTH 512
// SourceMod's KickClient formats its message into 256 bytes.
#define KICK_MESSAGE_LENGTH 256

// The flags of sm_etf2l_connect_sdr_block_immunity, 0 when it is empty or holds no
// flag letter; parsed when it changes.
static int s_ImmunityFlags;
// Whether a client was judged at its connect (blocking on, SDR, no immunity
// flags), so the admin check leaves it alone whatever changed since.
static bool s_JudgedAtConnect[MAXPLAYERS + 1];
// The user ID of the client in each slot that is on the server: it passed
// the admin check unrefused, or was in game when the plugin loaded. A new
// connect in the slot has a new user ID.
static int s_StayingUserId[MAXPLAYERS + 1];

/**
 * Reads the immunity flags and notes the players already in game, who stay
 * on a late load.
 */
void Block_Init() {
	g_CvarBlockImmunity.AddChangeHook(OnImmunityChanged);
	ParseImmunity();
	for (int client = 1; client <= MaxClients; client++) {
		if (IsClientInGame(client)) {
			s_StayingUserId[client] = GetClientUserId(client);
		}
	}
}

static void OnImmunityChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	ParseImmunity();
}

// An unknown letter is logged at once and makes nobody immune.
static void ParseImmunity() {
	char letters[32];
	g_CvarBlockImmunity.GetString(letters, sizeof(letters));
	s_ImmunityFlags = ReadFlagString(letters);
	if (letters[0] != '\0' && s_ImmunityFlags == 0) {
		char escapedLetters[sizeof(letters) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(letters, escapedLetters, sizeof(escapedLetters));
		ETF2L_LogWarning("sm_etf2l_connect_sdr_block_immunity \"%s\" holds no admin flag letter, nobody is immune",
		                 escapedLetters);
	}
}

/**
 * Whether the connecting client may stay; when not, message holds why.
 * Without immunity flags the decision cannot wait for the admin check.
 */
bool Block_AllowsConnect(int client, char[] message, int maxlength) {
	s_JudgedAtConnect[client] = false;
	if (IsStaying(client) || !g_CvarBlock.BoolValue || s_ImmunityFlags != 0 || !Clients_ComesThroughSdr(client)) {
		return true;
	}
	s_JudgedAtConnect[client] = true;
	return !RefusesAfterAsking(client, message, maxlength);
}

/**
 * Whether the SDR client may stay once its admin rights are known; one who
 * may not is kicked here. Decided by the immunity flags of now, also when
 * they or blocking changed while the client was loading. One that may stay
 * is on the server from now on.
 */
bool Block_AllowsAfterAdminCheck(int client) {
	if (IsStaying(client)) {
		return true;
	}
	if (KickIfRefused(client)) {
		return false;
	}
	s_StayingUserId[client] = GetClientUserId(client);
	return true;
}

// Whether the client is the one that is on the server in its slot,
// connected again by a map change.
static bool IsStaying(int client) {
	return s_StayingUserId[client] == GetClientUserId(client);
}

// Kicks the client when blocking refuses it at its admin check; whether it
// did.
static bool KickIfRefused(int client) {
	if (!g_CvarBlock.BoolValue || s_JudgedAtConnect[client] || IsImmune(client)) {
		return false;
	}
	char message[KICK_MESSAGE_LENGTH];
	if (!RefusesAfterAsking(client, message, sizeof(message))) {
		return false;
	}
	KickClient(client, "%s", message);
	return true;
}

// Builds the stock message, asks the other plugins through
// ETF2LConnect_OnBlockSdrConnection and logs a refusal. The direct address
// goes in where sm_etf2l_connect_direct_show lets the client read it; at
// connect its admin rights are not known yet. The fallback for an unknown or
// hidden direct address is in the server's language, as the client's is
// not known at connect. The message is built whole and cut to maxlength,
// the engine's limit at connect, only at the end, with a warning, as a cut
// may lose the address it exists to give.
static bool RefusesAfterAsking(int client, char[] message, int maxlength) {
	char reason[REASON_LENGTH];
	g_CvarBlockMessage.GetString(reason, sizeof(reason));
	char direct[ADDRESS_LENGTH];
	if (!Visibility_ShowsDirectTo(client) || !Address_GetDirect(ConnectTarget_Game, direct, sizeof(direct))) {
		FormatEx(direct, sizeof(direct), "%T", "Direct Address Fallback", LANG_SERVER);
	}
	ReplaceString(reason, sizeof(reason), DIRECT_PLACEHOLDER, direct);
	if (Api_FireBlockConnection(client, reason, sizeof(reason))) {
		return false;
	}
	if (strlen(reason) >= maxlength) {
		char escapedReason[REASON_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(reason, escapedReason, sizeof(escapedReason));
		ETF2L_LogWarning("The refusal message is longer than %d bytes, the client reads it cut: %s", maxlength - 1,
		                 escapedReason);
	}
	strcopy(message, maxlength, reason);
	char ip[ADDRESS_LENGTH];
	GetClientIP(client, ip, sizeof(ip));
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	ETF2L_LogInfo("Refused SDR client %s (%s)", name, ip);
	return true;
}

// Root counts as every flag, as in SourceMod; without immunity flags nobody
// is immune.
static bool IsImmune(int client) {
	return s_ImmunityFlags != 0 && (GetUserFlagBits(client) & (s_ImmunityFlags | ADMFLAG_ROOT)) != 0;
}
