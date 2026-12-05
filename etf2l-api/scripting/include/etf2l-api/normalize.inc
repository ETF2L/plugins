/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Brings the API's answers into the one form the methodmaps of etf2l-api.inc
 * read, right after an answer arrived or was read from disk:
 *
 *   - the payload is taken out of its envelope ("player", "team", ...);
 *   - every list becomes { items, page, pages, per_page, total }, whichever
 *     of its three ways the API used to send the page and its numbers, and
 *     also when it sent no pages at all;
 *   - objects the API keys by id or name become lists with the key as a
 *     field: the competitions of a team, the tables of a competition (one
 *     list, each row with its position in its division), the whitelists;
 *   - a match in the matches of a competition gets its score where every
 *     other match has it;
 *   - a recruitment post gets the id of its player or team, which the API
 *     only gives inside a URL.
 *
 * The payload key and the shape of each endpoint's answer come from its row
 * in endpoints.inc. Every function here changes the tree it is given and
 * must see a tree only once. Whether an answer normalizes is the one check
 * of whether it is what the API sends; answers.inc stores a fresh answer
 * only when a copy of it normalized.
 */

#if defined _etf2l_api_normalize_included
#endinput
#endif
#define _etf2l_api_normalize_included

#include <etf2l-api/json>
#include <etf2l-api>
#include <etf2l-api/endpoints>

#define NORMALIZE_KEY_LENGTH 128
#define NORMALIZE_TEXT_LENGTH 512

// The object to hand out for an endpoint's answer, null when the answer
// lacks what the endpoint always sends. The caller deletes it.
stock JsonObject Normalize_Answer(ETF2LEndpoint endpoint, JsonObject answer) {
	char payloadKey[NORMALIZE_KEY_LENGTH];
	Endpoints_GetPayloadKey(endpoint, payloadKey, sizeof(payloadKey));
	switch (Endpoints_GetShape(endpoint)) {
		case Shape_Object: {
			return answer.GetObject(payloadKey);
		}
		case Shape_Player: {
			JsonObject player = answer.GetObject(payloadKey);
			if (player != null) {
				Normalize_Player(player);
			}
			return player;
		}
		case Shape_Team: {
			JsonObject team = answer.GetObject(payloadKey);
			if (team != null) {
				Normalize_Competitions(team);
			}
			return team;
		}
		case Shape_Tables: {
			return Normalize_Tables(answer, payloadKey);
		}
		case Shape_CompetitionMatches: {
			return Normalize_CompetitionMatches(answer, payloadKey);
		}
		case Shape_Whitelists: {
			return Normalize_Whitelists(answer, payloadKey);
		}
		case Shape_PlayerRecruitment: {
			return Normalize_Recruitment(answer, payloadKey, "player", "player_id");
		}
		case Shape_TeamRecruitment: {
			return Normalize_Recruitment(answer, payloadKey, "team", "team_id");
		}
	}
	return Normalize_Page(answer, payloadKey);
}

// A list without pages around the items.
stock JsonObject Normalize_NewList(JsonArray items) {
	JsonObject list = new JsonObject();
	list.Set("items", items);
	list.SetInt("page", 1);
	list.SetInt("pages", 1);
	list.SetInt("per_page", items.Length);
	list.SetInt("total", items.Length);
	return list;
}

// A player's teams each carry their competitions keyed by id.
static void Normalize_Player(JsonObject player) {
	JsonArray teams = player.GetArray("teams");
	if (teams == null) {
		return;
	}
	for (int i = 0; i < teams.Length; i++) {
		JsonObject team = teams.GetObject(i);
		if (team == null) {
			continue;
		}
		Normalize_Competitions(team);
		delete team;
	}
	delete teams;
}

// The API sends a page in three ways: as a field of the answer with the
// page numbers next to its "data", as the answer itself, and as the
// answer's "data" with the numbers in "meta".
static JsonObject Normalize_Page(JsonObject answer, const char[] payloadKey) {
	JsonObject page = payloadKey[0] == '\0' ? null : answer.GetObject(payloadKey);
	JsonObject holder = page == null ? answer : page;
	JsonArray items = holder.GetArray("data");
	if (items == null) {
		delete page;
		return null;
	}
	JsonObject meta = holder.GetObject("meta");
	JsonObject numbers = meta == null ? holder : meta;

	JsonObject list = new JsonObject();
	list.Set("items", items);
	list.SetInt("page", numbers.GetInt("current_page", 1));
	list.SetInt("pages", numbers.GetInt("last_page", 1));
	list.SetInt("per_page", numbers.GetInt("per_page", items.Length));
	list.SetInt("total", numbers.GetInt("total", items.Length));
	delete meta;
	delete items;
	delete page;
	return list;
}

// Replaces "competitions", keyed by competition id, with a list whose
// items have the id as "id" and the competition's name as "name", as every
// other competition has it.
static void Normalize_Competitions(JsonObject team) {
	JsonObject keyed = team.GetObject("competitions");
	JsonArray competitions = new JsonArray();
	if (keyed != null) {
		ArrayList keys = keyed.Keys(NORMALIZE_KEY_LENGTH);
		for (int i = 0; i < keys.Length; i++) {
			char id[NORMALIZE_KEY_LENGTH];
			keys.GetString(i, id, sizeof(id));
			JsonObject competition = keyed.GetObject(id);
			if (competition == null) {
				continue;
			}
			competition.SetInt("id", StringToInt(id));
			char name[NORMALIZE_TEXT_LENGTH];
			if (competition.GetString("competition", name, sizeof(name))) {
				competition.SetString("name", name);
			}
			competitions.Push(competition);
			delete competition;
		}
		delete keys;
		delete keyed;
	}
	team.Set("competitions", competitions);
	delete competitions;
}

// A field that holds things keyed by name: an object, or an empty array
// when there are none (an array has no keys); null for anything else. The
// caller deletes it.
static JsonObject Normalize_GetKeyed(JsonObject answer, const char[] key) {
	JsonValue value = answer.Get(key);
	if (value == null || value.IsObject) {
		return view_as<JsonObject>(value);
	}
	bool isNone = value.IsArray && view_as<JsonArray>(value).Length == 0;
	if (!isNone) {
		delete value;
	}
	return view_as<JsonObject>(value);
}

// The tables come keyed by division name, each a list of rows in the order
// of the table; no tables come as an empty array.
static JsonObject Normalize_Tables(JsonObject answer, const char[] payloadKey) {
	JsonObject tables = Normalize_GetKeyed(answer, payloadKey);
	if (tables == null) {
		return null;
	}
	JsonArray rows = new JsonArray();
	ArrayList divisions = tables.Keys(NORMALIZE_KEY_LENGTH);
	for (int index = 0; index < divisions.Length; index++) {
		char division[NORMALIZE_KEY_LENGTH];
		divisions.GetString(index, division, sizeof(division));
		JsonArray table = tables.GetArray(division);
		if (table == null) {
			continue;
		}
		for (int i = 0; i < table.Length; i++) {
			JsonObject row = table.GetObject(i);
			if (row == null) {
				continue;
			}
			row.SetInt("position", i + 1);
			rows.Push(row);
			delete row;
		}
		delete table;
	}
	delete divisions;
	delete tables;

	JsonObject list = Normalize_NewList(rows);
	delete rows;
	return list;
}

// The whitelists come keyed by their title; none come as an empty array.
static JsonObject Normalize_Whitelists(JsonObject answer, const char[] payloadKey) {
	JsonObject keyed = Normalize_GetKeyed(answer, payloadKey);
	if (keyed == null) {
		return null;
	}
	JsonArray whitelists = new JsonArray();
	ArrayList names = keyed.Keys(NORMALIZE_KEY_LENGTH);
	for (int i = 0; i < names.Length; i++) {
		char name[NORMALIZE_KEY_LENGTH];
		names.GetString(i, name, sizeof(name));
		JsonObject whitelist = keyed.GetObject(name);
		if (whitelist == null) {
			continue;
		}
		whitelist.SetString("name", name);
		whitelists.Push(whitelist);
		delete whitelist;
	}
	delete names;
	delete keyed;

	JsonObject list = Normalize_NewList(whitelists);
	delete whitelists;
	return list;
}

// The matches of a competition carry their score as "result": { r1, r2 },
// where every other match has "r1" and "r2" itself.
static JsonObject Normalize_CompetitionMatches(JsonObject answer, const char[] payloadKey) {
	JsonObject list = Normalize_Page(answer, payloadKey);
	if (list == null) {
		return null;
	}
	JsonArray matches = list.GetArray("items");
	for (int i = 0; i < matches.Length; i++) {
		JsonObject match = matches.GetObject(i);
		if (match == null) {
			continue;
		}
		JsonObject result = match.GetObject("result");
		if (result != null) {
			Normalize_CopyInt(result, "r1", match);
			Normalize_CopyInt(result, "r2", match);
			match.Remove("result");
			delete result;
		}
		delete match;
	}
	delete matches;
	return list;
}

// Copies a number that is there and not null.
static void Normalize_CopyInt(JsonObject from, const char[] key, JsonObject to) {
	if (from.Has(key)) {
		to.SetInt(key, from.GetInt(key));
	}
}

// A recruitment post names its player or team only as the URL of the API
// for it, which ends in the id.
static JsonObject Normalize_Recruitment(JsonObject answer, const char[] payloadKey, const char[] urlKey,
                                        const char[] idField) {
	JsonObject list = Normalize_Page(answer, payloadKey);
	if (list == null) {
		return null;
	}

	JsonArray posts = list.GetArray("items");
	for (int i = 0; i < posts.Length; i++) {
		JsonObject post = posts.GetObject(i);
		if (post == null) {
			continue;
		}
		JsonObject urls = post.GetObject("urls");
		char url[NORMALIZE_TEXT_LENGTH];
		if (urls != null && urls.GetString(urlKey, url, sizeof(url))) {
			post.SetInt(idField, StringToInt(url[FindCharInString(url, '/', true) + 1]));
		}
		delete urls;
		delete post;
	}
	delete posts;
	return list;
}
