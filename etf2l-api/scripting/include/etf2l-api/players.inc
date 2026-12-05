/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Several players at once, for ETF2L_RequestPlayers: they are asked for
 * with POST /players, PLAYERS_BATCH_SIZE per request and only those not
 * stored young enough; each player found is stored as the answer of
 * "player/<steamid64>", each one missing as its 404, so that single
 * requests for them use these answers too. Requests for several players
 * that ask the API for the same players while one for them is on its way
 * share it.
 *
 * A request for several players is a group; the players it asks the API
 * for go out in batches, one POST /players each, which take the group's
 * place in the order of requests. The callback runs as api.inc runs it,
 * on a later frame and inside an object scope.
 */

#if defined _etf2l_api_players_included
#endinput
#endif
#define _etf2l_api_players_included

#include <etf2l-api/json>
#include <etf2l-api>
#include <etf2l-api/answers>
#include <etf2l-api/normalize>
#include <etf2l-api/objects>
#include <etf2l-api/http>
#include <etf2l-api/endpoints>
#include <etf2l-api/api>

#define PLAYERS_BATCH_SIZE 25

// A request for several players, in s_Groups under its number. Its players,
// normalized, come from the stored answers and from its batches, which take
// its order.
enum struct Group {
	PrivateForward callback;
	any data;
	int maxAge;
	int order;
	ArrayList steamIds64;
	JsonArray players;
	int openBatches;
	bool hasFailed;
}

// One POST /players, in s_Batches under its number and in s_OpenBatches
// under its key, the sorted SteamID64s it asks for. The groups that need
// those players share it.
enum struct Batch {
	char key[API_KEY_LENGTH];
	ArrayList groups;
	ArrayList steamIds64;
}

static IntMap s_Groups;
static IntMap s_Batches;
static StringMap s_OpenBatches;
static int s_LastNumber;

stock void Players_Init() {
	s_Groups = new IntMap();
	s_Batches = new IntMap();
	s_OpenBatches = new StringMap();
}

stock void Players_CreateNatives() {
	CreateNative("ETF2L_RequestPlayers", Players_Native_Request);
}

static any Players_Native_Request(Handle plugin, int numParams) {
	ArrayList given = GetNativeCell(1);
	if (given == null) {
		return ThrowNativeError(SP_ERROR_PARAM, "The list of SteamID64s is null");
	}
	Function callback = GetNativeFunction(2);
	if (callback == INVALID_FUNCTION) {
		return ThrowNativeError(SP_ERROR_PARAM, "A request needs a callback");
	}
	int maxAge;
	if (!Api_ReadMaxAge(4, maxAge)) {
		return 0;
	}

	ArrayList steamIds64 = new ArrayList(ByteCountToCells(ETF2L_STEAMID_LENGTH));
	for (int i = 0; i < given.Length; i++) {
		char steamId64[ETF2L_STEAMID_LENGTH];
		given.GetString(i, steamId64, sizeof(steamId64));
		if (!Endpoints_IsSteamId64(steamId64)) {
			delete steamIds64;
			return ThrowNativeError(SP_ERROR_PARAM, "Entry %d of the list, \"%s\", is no SteamID64", i, steamId64);
		}
		if (steamIds64.FindString(steamId64) == -1) {
			steamIds64.PushString(steamId64);
		}
	}

	Group group;
	group.callback = Api_NewCallback(plugin, callback);
	group.data = GetNativeCell(3);
	group.maxAge = maxAge;
	group.steamIds64 = steamIds64;
	group.order = Api_NextOrder();
	group.players = new JsonArray();
	int number = ++s_LastNumber;
	s_Groups.SetArray(number, group, sizeof(group));
	RequestFrame(Players_Frame_BeginGroup, number);
	return 0;
}

// The frame after several players were asked for: the ones stored young
// enough are taken from disk, the others go to the API in batches, sorted,
// so that groups asking for the same players make the same batches. The
// batches take the group's place in the order of requests.
static void Players_Frame_BeginGroup(int number) {
	Group group;
	s_Groups.GetArray(number, group, sizeof(group));

	ArrayList askedIds = new ArrayList(ByteCountToCells(ETF2L_STEAMID_LENGTH));
	for (int i = 0; i < group.steamIds64.Length; i++) {
		char steamId64[ETF2L_STEAMID_LENGTH];
		group.steamIds64.GetString(i, steamId64, sizeof(steamId64));
		char key[API_KEY_LENGTH];
		Players_Key(steamId64, key, sizeof(key));
		JsonObject stored;
		switch (Answers_FindYoung(ETF2LEndpoint_Player, key, group.maxAge, stored)) {
			case Stored_Answer: {
				group.players.Push(stored);
				delete stored;
				continue;
			}
			case Stored_NotFound: {
				continue;
			}
		}
		askedIds.PushString(steamId64);
	}
	askedIds.Sort(Sort_Ascending, Sort_String);

	for (int first = 0; first < askedIds.Length; first += PLAYERS_BATCH_SIZE) {
		ArrayList batchIds = new ArrayList(ByteCountToCells(ETF2L_STEAMID_LENGTH));
		for (int i = first; i < askedIds.Length && i < first + PLAYERS_BATCH_SIZE; i++) {
			char steamId64[ETF2L_STEAMID_LENGTH];
			askedIds.GetString(i, steamId64, sizeof(steamId64));
			batchIds.PushString(steamId64);
		}
		Players_JoinBatch(number, group.order, batchIds);
		group.openBatches++;
	}
	delete askedIds;

	s_Groups.SetArray(number, group, sizeof(group));
	if (group.openBatches == 0) {
		Players_DeliverGroup(number);
	}
}

// Adds the group to the POST /players for these SteamID64s, which takes
// them over, starting it when none for them is on its way.
static void Players_JoinBatch(int groupNumber, int order, ArrayList steamIds64) {
	Batch batch;
	Players_BatchKey(steamIds64, batch.key, sizeof(batch.key));
	int number;
	if (s_OpenBatches.GetValue(batch.key, number)) {
		s_Batches.GetArray(number, batch, sizeof(batch));
		batch.groups.Push(groupNumber);
		delete steamIds64;
		return;
	}
	batch.groups = new ArrayList();
	batch.groups.Push(groupNumber);
	batch.steamIds64 = steamIds64;
	number = ++s_LastNumber;
	s_Batches.SetArray(number, batch, sizeof(batch));
	s_OpenBatches.SetValue(batch.key, number);
	Http_Post(ENDPOINTS_PLAYERS_PATH, Players_NewBatchBody(steamIds64), order, Players_OnBatchAnswered, number);
}

// The key of a batch: its SteamID64s, which are sorted, joined by commas.
static void Players_BatchKey(ArrayList steamIds64, char[] key, int maxlength) {
	strcopy(key, maxlength, ENDPOINTS_PLAYERS_PATH ... ":");
	for (int i = 0; i < steamIds64.Length; i++) {
		char steamId64[ETF2L_STEAMID_LENGTH];
		steamIds64.GetString(i, steamId64, sizeof(steamId64));
		Format(key, maxlength, "%s%s%s", key, i > 0 ? "," : "", steamId64);
	}
}

static void Players_Key(const char[] steamId64, char[] key, int maxlength) {
	Endpoints_FormatKey(ETF2LEndpoint_Player, steamId64, "", key, maxlength);
}

static void Players_OnBatchAnswered(ETF2LStatus status, JsonObject answer, int number) {
	Batch batch;
	s_Batches.GetArray(number, batch, sizeof(batch));
	s_Batches.Remove(number);
	// A group asking for these players from now on makes a new batch.
	s_OpenBatches.Remove(batch.key);

	JsonArray found = status == ETF2LStatus_OK ? answer.GetArray("players") : null;
	if (status == ETF2LStatus_OK && found == null) {
		ETF2L_LogError("The ETF2L API's answer to %s is not what it sends for it, ignoring it", batch.key);
	}
	JsonArray players = null;
	if (found != null) {
		players = Players_TakeBatchPlayers(batch.steamIds64, found);
		delete found;
	}
	for (int i = 0; i < batch.groups.Length; i++) {
		Players_EndBatchOfGroup(batch.groups.Get(i), players, batch.steamIds64);
	}
	delete players;
	delete batch.groups;
	delete batch.steamIds64;
}

// Gives a group the players of one of its batches: what the batch found,
// shared with the other groups of the batch, or what is stored of them
// when the batch failed (players is null).
static void Players_EndBatchOfGroup(int groupNumber, JsonArray players, ArrayList steamIds64) {
	Group group;
	s_Groups.GetArray(groupNumber, group, sizeof(group));
	if (players == null) {
		group.hasFailed = true;
		Players_AddStalePlayers(group.players, steamIds64);
	} else {
		Players_AddAll(group.players, players);
	}

	group.openBatches--;
	s_Groups.SetArray(groupNumber, group, sizeof(group));
	if (group.openBatches == 0) {
		Players_DeliverGroup(groupNumber);
	}
}

static void Players_AddAll(JsonArray players, JsonArray from) {
	for (int i = 0; i < from.Length; i++) {
		JsonObject player = from.GetObject(i);
		players.Push(player);
		delete player;
	}
}

// Stores every player a batch found as the answer of its own request and
// the asked players it did not find as not found; the players found,
// normalized.
static JsonArray Players_TakeBatchPlayers(ArrayList askedSteamIds64, JsonArray found) {
	JsonArray players = new JsonArray();
	ArrayList missing = askedSteamIds64.Clone();
	for (int i = 0; i < found.Length; i++) {
		JsonObject player = found.GetObject(i);
		if (player == null) {
			continue;
		}
		char steamId64[ETF2L_STEAMID_LENGTH];
		int asked = Players_ReadSteamId64(player, steamId64, sizeof(steamId64)) ? missing.FindString(steamId64) : -1;
		if (asked != -1) {
			missing.Erase(asked);
			Players_TakeFoundPlayer(players, steamId64, player);
		}
		delete player;
	}
	Players_StoreUnregistered(missing);
	delete missing;
	return players;
}

// Stores a player a batch found as the answer of GET /player for it and
// adds it, normalized, to the players.
static void Players_TakeFoundPlayer(JsonArray players, const char[] steamId64, JsonObject player) {
	char key[API_KEY_LENGTH];
	Players_Key(steamId64, key, sizeof(key));
	JsonObject normalized = Answers_StorePayload(ETF2LEndpoint_Player, key, player);
	if (normalized == null) {
		return;
	}
	players.Push(normalized);
	delete normalized;
}

static bool Players_ReadSteamId64(JsonObject player, char[] steamId64, int maxlength) {
	JsonObject steam = player.GetObject("steam");
	if (steam == null) {
		return false;
	}
	bool hasId = steam.GetString("id64", steamId64, maxlength);
	delete steam;
	return hasId;
}

static void Players_StoreUnregistered(ArrayList steamIds64) {
	for (int i = 0; i < steamIds64.Length; i++) {
		char steamId64[ETF2L_STEAMID_LENGTH];
		steamIds64.GetString(i, steamId64, sizeof(steamId64));
		char key[API_KEY_LENGTH];
		Players_Key(steamId64, key, sizeof(key));
		Answers_StoreNotFound(key);
	}
}

// What is stored of the players of a failed batch, however old.
static void Players_AddStalePlayers(JsonArray players, ArrayList steamIds64) {
	for (int i = 0; i < steamIds64.Length; i++) {
		char steamId64[ETF2L_STEAMID_LENGTH];
		steamIds64.GetString(i, steamId64, sizeof(steamId64));
		char key[API_KEY_LENGTH];
		Players_Key(steamId64, key, sizeof(key));
		JsonObject stored;
		if (Answers_FindAny(ETF2LEndpoint_Player, key, stored) == Stored_Answer) {
			players.Push(stored);
			delete stored;
		}
	}
}

// Ends a group: its callback runs with the players as a list.
static void Players_DeliverGroup(int number) {
	Group group;
	s_Groups.GetArray(number, group, sizeof(group));
	s_Groups.Remove(number);

	JsonObject list = Normalize_NewList(group.players);
	delete group.players;
	delete group.steamIds64;

	int scope = Objects_BeginScope();
	Api_Call(group.callback, group.data, group.hasFailed ? ETF2LStatus_Stale : ETF2LStatus_OK, Objects_Track(list));
	Objects_EndScope(scope);
}

// The body of a batch's POST /players: its players' SteamID64s. The caller
// deletes it.
static JsonObject Players_NewBatchBody(ArrayList steamIds64) {
	char joined[PLAYERS_BATCH_SIZE * ETF2L_STEAMID_LENGTH];
	for (int i = 0; i < steamIds64.Length; i++) {
		char steamId64[ETF2L_STEAMID_LENGTH];
		steamIds64.GetString(i, steamId64, sizeof(steamId64));
		Format(joined, sizeof(joined), "%s%s%s", joined, i > 0 ? "," : "", steamId64);
	}
	JsonObject body = new JsonObject();
	body.SetString("steam_id", joined);
	return body;
}
