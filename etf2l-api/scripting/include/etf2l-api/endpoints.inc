/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The endpoints of the ETF2L API v2 the API client asks, one row each:
 * the path as a format with the id, which ids it takes, the field of the
 * answer that holds what was asked for, and the shape normalize.inc brings
 * the answer into the normalized form from. Adding an endpoint is a value
 * of ETF2LEndpoint in etf2l-api.inc and a row here.
 */

#if defined _etf2l_api_endpoints_included
#endinput
#endif
#define _etf2l_api_endpoints_included

#include <etf2l-api>
#include <etf2l-api/util>

// The longest id a request can name, with its end.
#define ENDPOINTS_ID_LENGTH 48
#define API_STEAMID64_DIGITS 17
// The path of POST /players, which asks for several players by SteamID64
// and is no ETF2LEndpoint: its answer is stored player by player as that of
// ETF2LEndpoint_Player.
#define ENDPOINTS_PLAYERS_PATH "players"

// What the id in an endpoint's path is.
enum IdKind {
	Id_None,   // the path has no id
	Id_Number, // a positive number
	Id_Player  // an ETF2L player id or a SteamID in any form
}

// How the API sends an endpoint's answer, which normalize.inc reads.
enum AnswerShape {
	Shape_Page,               // a list, as one of the API's three kinds of page
	Shape_Object,             // one object under the payload key, as it is
	Shape_Player,             // a player under the payload key
	Shape_Team,               // a team under the payload key
	Shape_Tables,             // tables keyed by division
	Shape_CompetitionMatches, // a page of matches with their score inside "result"
	Shape_Whitelists,         // whitelists keyed by title
	Shape_PlayerRecruitment,  // a page of posts that name their player by URL
	Shape_TeamRecruitment     // a page of posts that name their team by URL
}

enum struct Endpoint {
	char path[32];
	IdKind idKind;
	// The field of the answer that holds what was asked for; empty where
	// the answer itself is the page.
	char payloadKey[16];
	AnswerShape shape;
}

static const Endpoint s_Endpoints[ETF2LEndpoint_Count] =
	{
		{"bans", Id_None, "bans", Shape_Page},                                      // ETF2LEndpoint_Bans
		{"competition/list", Id_None, "competitions", Shape_Page},                  // ETF2LEndpoint_Competitions
		{"competition/%s", Id_Number, "competition", Shape_Object},                 // ETF2LEndpoint_Competition
		{"competition/%s/teams", Id_Number, "teams", Shape_Page},                   // ETF2LEndpoint_CompetitionTeams
		{"competition/%s/results", Id_Number, "results", Shape_Page},               // ETF2LEndpoint_CompetitionResults
		{"competition/%s/matches", Id_Number, "matches", Shape_CompetitionMatches}, // ETF2LEndpoint_CompetitionMatches
		{"competition/%s/tables", Id_Number, "tables", Shape_Tables},               // ETF2LEndpoint_CompetitionTables
		{"demos", Id_None, "demos", Shape_Page},                                    // ETF2LEndpoint_Demos
		{"matches", Id_None, "results", Shape_Page},                                // ETF2LEndpoint_Matches
		{"matches/%s", Id_Number, "match", Shape_Object},                           // ETF2LEndpoint_Match
		{"player/%s", Id_Player, "player", Shape_Player},                           // ETF2LEndpoint_Player
		{"player/%s/transfers", Id_Player, "", Shape_Page},                         // ETF2LEndpoint_PlayerTransfers
		{"player/%s/results", Id_Player, "", Shape_Page},                           // ETF2LEndpoint_PlayerResults
		{"recruitment/players", Id_None, "recruitment", Shape_PlayerRecruitment},   // ETF2LEndpoint_RecruitmentPlayers
		{"recruitment/teams", Id_None, "recruitment", Shape_TeamRecruitment},       // ETF2LEndpoint_RecruitmentTeams
		{"team/%s", Id_Number, "team", Shape_Team},                                 // ETF2LEndpoint_Team
		{"team/%s/transfers", Id_Number, "", Shape_Page},                           // ETF2LEndpoint_TeamTransfers
		{"team/%s/results", Id_Number, "", Shape_Page},                             // ETF2LEndpoint_TeamResults
		{"team/%s/matches", Id_Number, "matches", Shape_Page},                      // ETF2LEndpoint_TeamMatches
		{"whitelists", Id_None, "whitelists", Shape_Whitelists}                     // ETF2LEndpoint_Whitelists
	};

/**
 * The key of a request to the endpoint: its path with the id URL-encoded,
 * then "?" and the query string unless that is empty. False when the key
 * does not fit; it is then cut off.
 */
bool Endpoints_FormatKey(ETF2LEndpoint endpoint, const char[] id, const char[] query, char[] key,
                         int maxlength) {
	char encodedId[ENDPOINTS_ID_LENGTH * 3];
	bool isIdEncoded = Strings_AppendUrlEncoded(encodedId, sizeof(encodedId), id);
	// One character more than the key holds tells whether it was cut.
	int formattedLength = maxlength + 1;
	char[] formatted = new char[formattedLength];
	FormatEx(formatted, formattedLength, s_Endpoints[endpoint].path, encodedId);
	if (query[0] != '\0') {
		Format(formatted, formattedLength, "%s?%s", formatted, query);
	}
	strcopy(key, maxlength, formatted);
	return isIdEncoded && strlen(formatted) < maxlength;
}

/**
 * The field of the endpoint's answer that holds what was asked for; empty
 * where the answer itself is the page.
 */
void Endpoints_GetPayloadKey(ETF2LEndpoint endpoint, char[] payloadKey, int maxlength) {
	strcopy(payloadKey, maxlength, s_Endpoints[endpoint].payloadKey);
}

/**
 * The shape of the endpoint's answers.
 */
AnswerShape Endpoints_GetShape(ETF2LEndpoint endpoint) {
	return s_Endpoints[endpoint].shape;
}

/**
 * Whether the id is one the endpoint takes, empty for one without an id.
 */
bool Endpoints_IsValidId(ETF2LEndpoint endpoint, const char[] id) {
	return IsValidIdOfKind(s_Endpoints[endpoint].idKind, id);
}

static bool IsValidIdOfKind(IdKind kind, const char[] id) {
	switch (kind) {
		case Id_None: {
			return id[0] == '\0';
		}
		case Id_Number: {
			return IsPositiveNumber(id);
		}
	}
	if (id[0] == '\0') {
		return false;
	}
	for (int i = 0; id[i] != '\0'; i++) {
		bool isAllowed = IsCharAlpha(id[i]) || IsCharNumeric(id[i]) || id[i] == '_' || id[i] == ':' || id[i] == '[' ||
			id[i] == ']';
		if (!isAllowed) {
			return false;
		}
	}
	return true;
}

// Only digits, without a sign or white space, and not 0.
static bool IsPositiveNumber(const char[] id) {
	if (id[0] == '\0') {
		return false;
	}
	for (int i = 0; id[i] != '\0'; i++) {
		if (!IsCharNumeric(id[i])) {
			return false;
		}
	}
	return StringToInt(id) > 0;
}

/**
 * Whether the text is a SteamID64: API_STEAMID64_DIGITS digits.
 */
bool Endpoints_IsSteamId64(const char[] steamId64) {
	if (strlen(steamId64) != API_STEAMID64_DIGITS) {
		return false;
	}
	for (int i = 0; i < API_STEAMID64_DIGITS; i++) {
		if (!IsCharNumeric(steamId64[i])) {
			return false;
		}
	}
	return true;
}
