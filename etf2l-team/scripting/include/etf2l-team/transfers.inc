/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The players who joined and left the home team, newest first, copied out
 * of the team's transfers the etf2l-api plugin answers with.
 */

#if defined _etf2l_team_transfers_included
#endinput
#endif
#define _etf2l_team_transfers_included

#include <etf2l-api>

#define TRANSFER_PLAYER_LENGTH 64

enum struct TransferEntry {
	int time;
	bool joined;
	char player[TRANSFER_PLAYER_LENGTH];
}

static ArrayList s_Transfers;

/**
 * Creates the list of transfers.
 */
void Transfers_Init() {
	s_Transfers = new ArrayList(sizeof(TransferEntry));
}

/**
 * A null list, for a team ETF2L does not know, empties the transfers.
 */
void Transfers_Replace(ETF2LTransferList transfers) {
	s_Transfers.Clear();
	int count = transfers == null ? 0 : transfers.Length;
	for (int i = 0; i < count; i++) {
		ETF2LTransfer transfer = transfers.Get(i);
		TransferEntry entry;
		entry.time = transfer.Time;
		entry.joined = transfer.Joined;
		ETF2LPlayerInfo player = transfer.Player;
		if (player != null) {
			player.GetName(entry.player, sizeof(entry.player));
		}
		s_Transfers.PushArray(entry);
	}
}

/**
 * Forgets the transfers.
 */
void Transfers_Clear() {
	s_Transfers.Clear();
}

/**
 * The number of transfers.
 */
int Transfers_Count() {
	return s_Transfers.Length;
}

/**
 * The transfer at the index, in the order ETF2L answered.
 */
void Transfers_Get(int index, TransferEntry entry) {
	s_Transfers.GetArray(index, entry);
}
