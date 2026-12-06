/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The ETF2L API v2 for plugins, through the etf2l-api plugin (library
 * "etf2l-api"), as methodmaps: a plugin asks with a Fetch method and a
 * callback and reads the answer through properties and methods. It needs
 * neither HTTP nor JSON.
 *
 * A request is answered on a later frame, never inside the Fetch call. Its
 * callback gets an ETF2LStatus and, when the status is ETF2LStatus_OK or
 * ETF2LStatus_Stale, the answer as an object. Objects, and everything read
 * out of them, are valid ONLY UNTIL THE CALLBACK RETURNS: copy what you need
 * into your own variables. They are never deleted by the plugin that gets
 * them.
 *
 * Answers are kept on disk and used again while they are younger than the
 * maxAge of a request, and as ETF2LStatus_Stale when the API cannot be
 * reached. The API allows 60 requests a minute for everyone behind the same
 * address, so ask with the highest maxAge that will do.
 */

// no critic (ProhibitLongFiles) - the whole API is one public include, so a plugin includes one file

#if defined _etf2l_api_included
#endinput
#endif
#define _etf2l_api_included

// maxAge of a request: the value of sm_etf2l_api_maxage.
#define ETF2L_MAXAGE_DEFAULT -1
// maxAge of a request: always ask the API. A stored answer is still used as
// ETF2LStatus_Stale when that fails.
#define ETF2L_MAXAGE_NONE 0

// Buffer sizes that hold what the API sends.
#define ETF2L_NAME_LENGTH 128
#define ETF2L_STEAMID_LENGTH 24
#define ETF2L_URL_LENGTH 256

// How a request ended.
enum ETF2LStatus {
	ETF2LStatus_OK = 0,      // the object is the API's answer, new or stored and young enough
	ETF2LStatus_Stale,       // the API failed; the object is an older stored answer
	ETF2LStatus_NotFound,    // ETF2L knows no such player, team, competition or match
	ETF2LStatus_RateLimited, // the API's rate limit was hit twice in a row, nothing is stored
	ETF2LStatus_Failed       // no usable answer (network, timeout, server error), nothing is stored
}

// A member's standing in a team, ordered by rank.
enum ETF2LRole {
	ETF2LRole_Unknown = 0, // no role, or one this include does not know
	ETF2LRole_Inactive,
	ETF2LRole_Buddy,
	ETF2LRole_Coach,
	ETF2LRole_Member,
	ETF2LRole_Deputy,
	ETF2LRole_Leader
}

// The requests of the API. The Fetch methods below pick the right one;
// ETF2L_Request takes it directly.
enum ETF2LEndpoint {
	ETF2LEndpoint_Bans = 0,           // GET /bans
	ETF2LEndpoint_Competitions,       // GET /competition/list
	ETF2LEndpoint_Competition,        // GET /competition/<id>
	ETF2LEndpoint_CompetitionTeams,   // GET /competition/<id>/teams
	ETF2LEndpoint_CompetitionResults, // GET /competition/<id>/results
	ETF2LEndpoint_CompetitionMatches, // GET /competition/<id>/matches
	ETF2LEndpoint_CompetitionTables,  // GET /competition/<id>/tables
	ETF2LEndpoint_Demos,              // GET /demos
	ETF2LEndpoint_Matches,            // GET /matches
	ETF2LEndpoint_Match,              // GET /matches/<id>
	ETF2LEndpoint_Player,             // GET /player/<id>
	ETF2LEndpoint_PlayerTransfers,    // GET /player/<id>/transfers
	ETF2LEndpoint_PlayerResults,      // GET /player/<id>/results
	ETF2LEndpoint_RecruitmentPlayers, // GET /recruitment/players
	ETF2LEndpoint_RecruitmentTeams,   // GET /recruitment/teams
	ETF2LEndpoint_Team,               // GET /team/<id>
	ETF2LEndpoint_TeamTransfers,      // GET /team/<id>/transfers
	ETF2LEndpoint_TeamResults,        // GET /team/<id>/results
	ETF2LEndpoint_TeamMatches,        // GET /team/<id>/matches
	ETF2LEndpoint_Whitelists,         // GET /whitelists
	ETF2LEndpoint_Count
}

// ----------------------------------------------------------------- objects

/**
 * Anything the API answered. The typed methodmaps below read their fields
 * through these methods; use them directly only for a field that has no
 * property yet.
 *
 * A path names a field, with dots into nested objects: "steam.id64". A
 * field that is missing or null reads as 0, false, an empty string, a
 * length of 0 or a null object.
 *
 * Every method throws an error for an object whose callback has returned,
 * and for a path with a part longer than 63 characters.
 */
methodmap ETF2LObject __nullable__ {
	// True when the field is there and not null.
	public native bool Has(const char[] path);

	// The field as a number, defaultValue when it is missing or null.
	public native int GetInt(const char[] path, int defaultValue = 0);

	// The field as a truth value; a number counts as true unless it is 0.
	public native bool GetBool(const char[] path);

	// Copies a text field. False, and an empty buffer, when it is missing,
	// null or no text. A text longer than 65535 bytes is cut there.
	public native bool GetString(const char[] path, char[] buffer, int maxlength);

	// The number of items of a list field.
	public native int GetLength(const char[] path);

	// A nested object, null when the field is missing, null or no object.
	public native ETF2LObject GetObject(const char[] path);

	// An object in a list field, null when the index is out of range or the
	// item is no object.
	public native ETF2LObject GetItem(const char[] path, int index);

	// Copies a text in a list field. False when the index is out of range.
	// A text longer than 65535 bytes is cut there.
	public native bool GetItemString(const char[] path, int index, char[] buffer, int maxlength);
}

/**
 * A list of objects. The typed lists below add Get(index). A list the API
 * sends in pages holds one page; ask for another one with the Page of an
 * ETF2LQuery.
 */
methodmap ETF2LList < ETF2LObject {
	// The number of items in this list (of this page).
	property int Length {
		public get() {
			return this.GetLength("items");
		}
	}

	// The number of this page, starting at 1.
	property int Page {
		public get() {
			return this.GetInt("page", 1);
		}
	}

	// How many pages there are.
	property int PageCount {
		public get() {
			return this.GetInt("pages", 1);
		}
	}

	// How many items a page holds at most.
	property int PerPage {
		public get() {
			return this.GetInt("per_page");
		}
	}

	// The number of items over all pages.
	property int Total {
		public get() {
			return this.GetInt("total");
		}
	}

	// True when a page follows this one.
	property bool HasNextPage {
		public get() {
			return this.Page < this.PageCount;
		}
	}
}

// ----------------------------------------------------------------- queries

/**
 * The filters and the page of a list request. A query is used up by the
 * Fetch call it is given to and must not be used again. It belongs to
 * etf2l-api, so it is never deleted by the plugin that made it; one that is
 * never given to a Fetch call is deleted when that plugin unloads.
 *
 * The typed queries below name the filters of their list. A filter that is
 * never set does not limit the list.
 */
methodmap ETF2LQuery __nullable__ {
	public native ETF2LQuery();

	// Sets a query parameter by its name in the API, replacing its value. A
	// name starts with a lower case letter and goes on with lower case
	// letters, digits and "_", at most 31 characters; a value at most 127
	// characters. Anything else is an error.
	public native void SetString(const char[] name, const char[] value);
	public native void SetInt(const char[] name, int value);

	// Adds a value to a list parameter of the API ("class", "players").
	public native void AddString(const char[] name, const char[] value);
	public native void AddInt(const char[] name, int value);

	// The page to fetch, starting at 1.
	property int Page {
		public set(int page) {
			this.SetInt("page", page);
		}
	}

	// Items per page; the API sends 20 without it.
	property int Limit {
		public set(int limit) {
			this.SetInt("limit", limit);
		}
	}
}

methodmap ETF2LBanQuery < ETF2LQuery {
	public ETF2LBanQuery() {
		return view_as<ETF2LBanQuery>(new ETF2LQuery());
	}

	// Only the bans of this ETF2L player id.
	property int Player {
		public set(int playerId) {
			this.SetInt("player", playerId);
		}
	}

	// True: only bans still running, false: only bans that are over.
	property bool Active {
		public set(bool active) {
			this.SetString("status", active ? "active" : "expired");
		}
	}

	// Only bans with this reason, such as "VAC" or "Cheating".
	public void SetReason(const char[] reason) {
		this.SetString("reason", reason);
	}
}

methodmap ETF2LCompetitionQuery < ETF2LQuery {
	public ETF2LCompetitionQuery() {
		return view_as<ETF2LCompetitionQuery>(new ETF2LQuery());
	}

	// True: only archived competitions, false: only running ones.
	property bool Archived {
		public set(bool archived) {
			this.SetInt("archived", archived ? 1 : 0);
		}
	}

	// Only the competition with this id.
	property int Id {
		public set(int competitionId) {
			this.SetInt("competition", competitionId);
		}
	}

	// Search in the names or the descriptions.
	public void SetName(const char[] name) {
		this.SetString("name", name);
	}
	public void SetDescription(const char[] description) {
		this.SetString("description", description);
	}

	// Only this kind of competition, such as "6v6 Season".
	public void SetCategory(const char[] category) {
		this.SetString("category", category);
	}

	// Only this format, such as "Swiss".
	public void SetFormat(const char[] format) {
		this.SetString("comp_type", format);
	}

	// Only for this team type, such as "6on6".
	public void SetTeamType(const char[] teamType) {
		this.SetString("team_type", teamType);
	}
}

methodmap ETF2LDemoQuery < ETF2LQuery {
	public ETF2LDemoQuery() {
		return view_as<ETF2LDemoQuery>(new ETF2LQuery());
	}

	// Only demos uploaded by this ETF2L player id.
	property int Player {
		public set(int playerId) {
			this.SetInt("player", playerId);
		}
	}

	// False: only demos that can still be downloaded.
	property bool Pruned {
		public set(bool pruned) {
			this.SetInt("pruned", pruned ? 1 : 0);
		}
	}

	// Only demos uploaded after or before this time (Unix time).
	property int From {
		public set(int time) {
			this.SetInt("from", time);
		}
	}
	property int To {
		public set(int time) {
			this.SetInt("to", time);
		}
	}

	// Only these kinds of demos; at least one must be true, none is an
	// error.
	public void SetTypes(bool stv, bool firstPerson) {
		if (!stv && !firstPerson) {
			ThrowError("ETF2LDemoQuery.SetTypes needs at least one kind of demo");
		}
		if (stv && firstPerson) {
			this.SetString("type", "stv,first_person");
			return;
		}
		this.SetString("type", stv ? "stv" : "first_person");
	}
}

methodmap ETF2LMatchQuery < ETF2LQuery {
	public ETF2LMatchQuery() {
		return view_as<ETF2LMatchQuery>(new ETF2LQuery());
	}

	// Only matches with this team id as the first or the second team.
	property int Team1 {
		public set(int teamId) {
			this.SetInt("clan1", teamId);
		}
	}
	property int Team2 {
		public set(int teamId) {
			this.SetInt("clan2", teamId);
		}
	}

	// Only matches with this team id on either side.
	property int Team {
		public set(int teamId) {
			this.SetInt("vs", teamId);
		}
	}

	// True: only matches still to play, false: only played ones.
	property bool Scheduled {
		public set(bool scheduled) {
			this.SetInt("scheduled", scheduled ? 1 : 0);
		}
	}

	// Only matches of this competition id.
	property int Competition {
		public set(int competitionId) {
			this.SetInt("competition", competitionId);
		}
	}

	// Only matches after or before this time (Unix time).
	property int From {
		public set(int time) {
			this.SetInt("from", time);
		}
	}
	property int To {
		public set(int time) {
			this.SetInt("to", time);
		}
	}

	// Only matches of the division with this name.
	public void SetDivision(const char[] division) {
		this.SetString("division", division);
	}

	// Only for this team type, such as "6on6".
	public void SetTeamType(const char[] teamType) {
		this.SetString("team_type", teamType);
	}

	// Only this round, such as "Semi-Final".
	public void SetRound(const char[] round) {
		this.SetString("round", round);
	}

	// Only matches one of the added ETF2L player ids played in.
	public void AddPlayer(int playerId) {
		this.AddInt("players", playerId);
	}
}

methodmap ETF2LRecruitmentQuery < ETF2LQuery {
	public ETF2LRecruitmentQuery() {
		return view_as<ETF2LRecruitmentQuery>(new ETF2LQuery());
	}

	// Only posts written by this ETF2L player id.
	property int Author {
		public set(int playerId) {
			this.SetInt("user", playerId);
		}
	}

	// Only posts from this country.
	public void SetCountry(const char[] country) {
		this.SetString("country", country);
	}

	// Only posts for this team type, such as "6v6".
	public void SetTeamType(const char[] teamType) {
		this.SetString("type", teamType);
	}

	// Only posts for one of the added classes ("Medic") or skill levels
	// ("Mid").
	public void AddClass(const char[] className) {
		this.AddString("class", className);
	}
	public void AddSkill(const char[] skill) {
		this.AddString("skill", skill);
	}
}

// ----------------------------------------------------------------- natives

/**
 * Sends a request of the API. The Fetch methods below call it with the
 * callback type that fits the endpoint; call it yourself only with one of
 * those callback types.
 *
 * @param endpoint  The request.
 * @param id        The id in the request's path: a positive number in
 *                  digits only, for the player endpoints an ETF2L player id
 *                  or a SteamID in any form. Empty for requests without one.
 * @param query     Filters and page, null for none. Used up by the call.
 * @param callback  function void (ETF2LStatus status, <object> answer, any data)
 * @param data      Passed to the callback.
 * @param maxAge    Seconds a stored answer may be old to be used instead of
 *                  asking the API; ETF2L_MAXAGE_DEFAULT, ETF2L_MAXAGE_NONE.
 * @error           Invalid endpoint, id, query or maxAge.
 */
native void ETF2L_Request(ETF2LEndpoint endpoint, const char[] id, ETF2LQuery query, Function callback, any data = 0,
                          int maxAge = ETF2L_MAXAGE_DEFAULT);

/**
 * Asks for several players at once, 25 per request to the API. Only the
 * players that have no stored answer younger than maxAge are asked for;
 * requests that ask the API for the same players while one for them is on
 * its way share it. ETF2LPlayerList.Fetch calls it.
 *
 * @param steamIds64  ArrayList of SteamID64 strings; it stays the caller's.
 * @param callback    An ETF2LPlayerListCallback.
 * @param data        Passed to the callback.
 * @param maxAge      As for ETF2L_Request.
 * @error             Invalid list, an entry that is no SteamID64, or an
 *                    invalid maxAge.
 */
native void ETF2L_RequestPlayers(ArrayList steamIds64, Function callback, any data = 0,
                                 int maxAge = ETF2L_MAXAGE_DEFAULT);

/**
 * What the etf2l-api plugin is doing, for diagnostics; ETF2L_GetApiStatus
 * fills it.
 */
enum struct ETF2LApiStatus {
	// Requests waiting to be sent.
	int queued;
	// Requests on their way to the API.
	int inFlight;
	// Requests left in the API's rate limit, as its last answer said; -1
	// when no answer said.
	int rateLimitLeft;
	// Seconds until sending goes on after the rate limit was used up; 0
	// while requests are sent.
	int waitSeconds;
	// Whether the last request failed.
	bool isFailing;
	// Answers stored on disk.
	int storedAnswers;
}

/**
 * Tells what the etf2l-api plugin is doing: its queue, the rate limit and
 * the stored answers. Counting the stored answers reads their directory, so
 * call it on demand, not every frame.
 *
 * @param status  An ETF2LApiStatus to fill.
 * @param size    sizeof(ETF2LApiStatus); a smaller size, of an older
 *                include, gets the fields it has.
 * @error         A size below 1.
 */
native void ETF2L_GetApiStatus(any[] status, int size = sizeof(ETF2LApiStatus));

// ETF2L_Request for the endpoints whose id is a number.
stock void ETF2L_RequestById(ETF2LEndpoint endpoint, int id, ETF2LQuery query, Function callback, any data,
                             int maxAge) {
	char text[12];
	IntToString(id, text, sizeof(text));
	ETF2L_Request(endpoint, text, query, callback, data, maxAge);
}

// The role the API names in a team's player list.
stock ETF2LRole ETF2L_ParseRole(const char[] role) {
	if (StrEqual(role, "Leader")) {
		return ETF2LRole_Leader;
	}
	if (StrEqual(role, "Deputy")) {
		return ETF2LRole_Deputy;
	}
	if (StrEqual(role, "Member")) {
		return ETF2LRole_Member;
	}
	if (StrEqual(role, "Coach")) {
		return ETF2LRole_Coach;
	}
	if (StrEqual(role, "Buddy")) {
		return ETF2LRole_Buddy;
	}
	if (StrEqual(role, "Inactive")) {
		return ETF2LRole_Inactive;
	}
	return ETF2LRole_Unknown;
}

// --------------------------------------------------------------- callbacks
//
// Every callback gets the status first. The object is null unless the status
// is ETF2LStatus_OK or ETF2LStatus_Stale.

typedef ETF2LBanListCallback = function void (ETF2LStatus status, ETF2LBanList bans, any data);
typedef ETF2LCompetitionCallback = function void (ETF2LStatus status, ETF2LCompetition competition, any data);
typedef ETF2LCompetitionListCallback = function void (ETF2LStatus status, ETF2LCompetitionList competitions, any data);
typedef ETF2LCompetitionTeamListCallback = function void (ETF2LStatus status, ETF2LCompetitionTeamList teams, any data);
typedef ETF2LTableCallback = function void (ETF2LStatus status, ETF2LTable table, any data);
typedef ETF2LDemoListCallback = function void (ETF2LStatus status, ETF2LDemoList demos, any data);
typedef ETF2LMatchCallback = function void (ETF2LStatus status, ETF2LMatch match, any data);
typedef ETF2LMatchListCallback = function void (ETF2LStatus status, ETF2LMatchList matches, any data);
typedef ETF2LPlayerCallback = function void (ETF2LStatus status, ETF2LPlayer player, any data);
typedef ETF2LPlayerListCallback = function void (ETF2LStatus status, ETF2LPlayerList players, any data);
typedef ETF2LTransferListCallback = function void (ETF2LStatus status, ETF2LTransferList transfers, any data);
typedef ETF2LRecruitmentListCallback = function void (ETF2LStatus status, ETF2LRecruitmentList posts, any data);
typedef ETF2LTeamCallback = function void (ETF2LStatus status, ETF2LTeam team, any data);
typedef ETF2LWhitelistListCallback = function void (ETF2LStatus status, ETF2LWhitelistList whitelists, any data);

// ---------------------------------------------------------- small objects

// The division a team plays a competition in.
methodmap ETF2LDivision < ETF2LObject {
	// The division's id; 0 in the competitions of a team or player, where
	// the API does not send it.
	property int Id {
		public get() {
			return this.GetInt("id");
		}
	}

	// The tier, 0 is the highest; -1 without a division (cups).
	property int Tier {
		public get() {
			return this.GetInt("tier", -1);
		}
	}

	// What a match in this division adds to a player's skill, 0 without a
	// division.
	property int SkillContribution {
		public get() {
			return this.GetInt("skill_contrib");
		}
	}

	// The division's name, such as "Premiership". False without a division.
	public bool GetName(char[] buffer, int maxlength) {
		return this.GetString("name", buffer, maxlength);
	}
}

// A ban, of the ban list or of a player.
methodmap ETF2LBan < ETF2LObject {
	// When the ban starts and ends (Unix time).
	property int Start {
		public get() {
			return this.GetInt("start");
		}
	}
	property int End {
		public get() {
			return this.GetInt("end");
		}
	}

	// True when the ban is over: its end has passed (an end of 0 counts as
	// passed) or the API's "expired" flag says it was lifted early. The flag
	// only tells how things stood when the answer was fetched, so it cannot
	// keep a ban running past its end.
	property bool Expired {
		public get() {
			return this.End <= GetTime() || this.GetBool("expired");
		}
	}

	public bool GetReason(char[] buffer, int maxlength) {
		return this.GetString("reason", buffer, maxlength);
	}

	// The banned player. Only in the ban list; a player's own bans do not
	// repeat them.
	public bool GetName(char[] buffer, int maxlength) {
		return this.GetString("name", buffer, maxlength);
	}
	public bool GetSteamId64(char[] buffer, int maxlength) {
		return this.GetString("steamid64", buffer, maxlength);
	}
	// The SteamID3 without its brackets: "U:1:896222182".
	public bool GetSteamId3(char[] buffer, int maxlength) {
		return this.GetString("steamid", buffer, maxlength);
	}
	// The player's Steam profile page.
	public bool GetProfileUrl(char[] buffer, int maxlength) {
		return this.GetString("profile", buffer, maxlength);
	}
}

methodmap ETF2LBanList < ETF2LList {
	public ETF2LBan Get(int index) {
		return view_as<ETF2LBan>(this.GetItem("items", index));
	}

	/**
	 * Asks for the bans ETF2L gave, newest first.
	 */
	public static void Fetch(ETF2LBanListCallback callback, any data = 0, ETF2LBanQuery query = null,
	                         int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_Bans, "", query, callback, data, maxAge);
	}
}

// A demo uploaded to ETF2L: in the demo list, or as a match names its
// demos (then without Id, MatchId, the owner's name and the file).
methodmap ETF2LDemo < ETF2LObject {
	property int Id {
		public get() {
			return this.GetInt("id");
		}
	}

	// When it was uploaded (Unix time).
	property int Time {
		public get() {
			return this.GetInt("time");
		}
	}

	// The id of the match it shows.
	property int MatchId {
		public get() {
			return this.GetInt("match");
		}
	}

	// A SourceTV demo, a first person demo.
	property bool Stv {
		public get() {
			return this.GetBool("stv");
		}
	}
	property bool FirstPerson {
		public get() {
			return this.GetBool("first_person");
		}
	}

	property int Downloads {
		public get() {
			return this.GetInt("downloads");
		}
	}

	// True when ETF2L archived it and it can no longer be downloaded.
	property bool Pruned {
		public get() {
			return this.GetBool("pruned");
		}
	}

	// The ETF2L player id and name of the uploader.
	property int OwnerId {
		public get() {
			return this.GetInt("owner");
		}
	}
	public bool GetOwnerName(char[] buffer, int maxlength) {
		return this.GetString("owner_name", buffer, maxlength);
	}

	public bool GetDownloadUrl(char[] buffer, int maxlength) {
		return this.GetString("download_url", buffer, maxlength);
	}
	// The file's name on ETF2L without its extension, and the extension.
	public bool GetFile(char[] buffer, int maxlength) {
		return this.GetString("file", buffer, maxlength);
	}
	public bool GetExtension(char[] buffer, int maxlength) {
		return this.GetString("extension", buffer, maxlength);
	}
}

methodmap ETF2LDemoList < ETF2LList {
	public ETF2LDemo Get(int index) {
		return view_as<ETF2LDemo>(this.GetItem("items", index));
	}

	/**
	 * Asks for the demos uploaded to ETF2L, newest first.
	 */
	public static void Fetch(ETF2LDemoListCallback callback, any data = 0, ETF2LDemoQuery query = null,
	                         int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_Demos, "", query, callback, data, maxAge);
	}
}

// A whitelist ETF2L publishes.
methodmap ETF2LWhitelist < ETF2LObject {
	// When it last changed (Unix time).
	property int LastChange {
		public get() {
			return this.GetInt("last_change");
		}
	}

	// Its title, such as "ETF2L Season 22".
	public bool GetName(char[] buffer, int maxlength) {
		return this.GetString("name", buffer, maxlength);
	}
	// Its file name without extension, such as "etf2l_whitelist_6v6".
	public bool GetFilename(char[] buffer, int maxlength) {
		return this.GetString("filename", buffer, maxlength);
	}
}

methodmap ETF2LWhitelistList < ETF2LList {
	public ETF2LWhitelist Get(int index) {
		return view_as<ETF2LWhitelist>(this.GetItem("items", index));
	}

	/**
	 * Asks for the whitelists. They come in one list, without pages.
	 */
	public static void Fetch(ETF2LWhitelistListCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_Whitelists, "", null, callback, data, maxAge);
	}
}

// ------------------------------------------------------------ competitions

// A competition: in the competition list, as ETF2LCompetition.Fetch gives
// it, or as a match names the one it belongs to.
methodmap ETF2LCompetition < ETF2LObject {
	property int Id {
		public get() {
			return this.GetInt("id");
		}
	}

	// True when the competition is over and archived. Not in a match.
	property bool Archived {
		public get() {
			return this.GetBool("archived");
		}
	}

	// True when the competition is a season ("6v6 Season", "Highlander
	// Season"), the kind whose divisions say how good a team is. Cups are
	// not.
	property bool IsSeason {
		public get() {
			char category[64];
			this.GetString("category", category, sizeof(category));
			return StrContains(category, "Season", false) != -1;
		}
	}

	public bool GetName(char[] buffer, int maxlength) {
		return this.GetString("name", buffer, maxlength);
	}
	// The kind of competition, such as "6v6 Season" or "Fun Cup".
	public bool GetCategory(char[] buffer, int maxlength) {
		return this.GetString("category", buffer, maxlength);
	}
	// The team type, such as "6v6" or "Highlander".
	public bool GetTeamType(char[] buffer, int maxlength) {
		return this.GetString("type", buffer, maxlength);
	}
	// Not in a match.
	public bool GetDescription(char[] buffer, int maxlength) {
		return this.GetString("description", buffer, maxlength);
	}

	// Only from ETF2LCompetition.Fetch: the map pool and the sign-ups.
	property int MapCount {
		public get() {
			return this.GetLength("pool");
		}
	}
	public bool GetMap(int index, char[] buffer, int maxlength) {
		return this.GetItemString("pool", index, buffer, maxlength);
	}
	property int MaxTeams {
		public get() {
			return this.GetInt("teams.max");
		}
	}
	property int SignedUpTeams {
		public get() {
			return this.GetInt("teams.signedup");
		}
	}

	/**
	 * Asks for one competition with its map pool and sign-ups.
	 */
	public static void Fetch(int competitionId, ETF2LCompetitionCallback callback, any data = 0,
	                         int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_Competition, competitionId, null, callback, data, maxAge);
	}
}

methodmap ETF2LCompetitionList < ETF2LList {
	public ETF2LCompetition Get(int index) {
		return view_as<ETF2LCompetition>(this.GetItem("items", index));
	}

	/**
	 * Asks for the competitions, newest first.
	 */
	public static void Fetch(ETF2LCompetitionListCallback callback, any data = 0, ETF2LCompetitionQuery query = null,
	                         int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_Competitions, "", query, callback, data, maxAge);
	}
}

// A competition a team played, in a team or in the teams of a player, with
// the division the team played it in.
methodmap ETF2LTeamCompetition < ETF2LCompetition {
	// Never null; a competition without divisions has Tier -1.
	property ETF2LDivision Division {
		public get() {
			return view_as<ETF2LDivision>(this.GetObject("division"));
		}
	}
}

// A team's row in the table of a competition.
methodmap ETF2LTableRow < ETF2LObject {
	property int TeamId {
		public get() {
			return this.GetInt("id");
		}
	}

	// The team's place in its division's table, starting at 1.
	property int Position {
		public get() {
			return this.GetInt("position");
		}
	}

	property int DivisionId {
		public get() {
			return this.GetInt("division_id");
		}
	}

	// True when the team was dropped from the competition.
	property bool Dropped {
		public get() {
			return this.GetBool("drop");
		}
	}

	property int MapsPlayed {
		public get() {
			return this.GetInt("maps_played");
		}
	}
	property int MapsWon {
		public get() {
			return this.GetInt("maps_won");
		}
	}
	property int MapsLost {
		public get() {
			return this.GetInt("maps_lost");
		}
	}
	property int GoldenCapsWon {
		public get() {
			return this.GetInt("gc_won");
		}
	}
	property int GoldenCapsLost {
		public get() {
			return this.GetInt("gc_lost");
		}
	}
	property int PenaltyPoints {
		public get() {
			return this.GetInt("penalty_points");
		}
	}
	property int Score {
		public get() {
			return this.GetInt("score");
		}
	}
	property int Byes {
		public get() {
			return this.GetInt("byes");
		}
	}
	property int SeededPoints {
		public get() {
			return this.GetInt("seeded_points");
		}
	}

	// The team's final placement once the season is over (1 to 3), else 0.
	property int Placement {
		public get() {
			return this.GetInt("ach");
		}
	}

	public bool GetTeamName(char[] buffer, int maxlength) {
		return this.GetString("name", buffer, maxlength);
	}
	public bool GetCountry(char[] buffer, int maxlength) {
		return this.GetString("country", buffer, maxlength);
	}
	public bool GetDivisionName(char[] buffer, int maxlength) {
		return this.GetString("division_name", buffer, maxlength);
	}
}

// The tables of a competition as one list without pages: the rows of one
// division after the other, each division in the order of its table.
methodmap ETF2LTable < ETF2LList {
	public ETF2LTableRow Get(int index) {
		return view_as<ETF2LTableRow>(this.GetItem("items", index));
	}

	/**
	 * Asks for the tables of a competition.
	 */
	public static void Fetch(int competitionId, ETF2LTableCallback callback, any data = 0,
	                         int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_CompetitionTables, competitionId, null, callback, data, maxAge);
	}
}

// ------------------------------------------------------------------- teams

// What every mention of a team has: in a match, a transfer, a competition's
// team list.
methodmap ETF2LTeamInfo < ETF2LObject {
	property int Id {
		public get() {
			return this.GetInt("id");
		}
	}

	// True when the team was dropped from the competition; in a match and in
	// a competition's team list.
	property bool Dropped {
		public get() {
			return this.GetBool("drop") || this.GetBool("dropped");
		}
	}

	// Only in a player's results: whether the player was in this team then.
	property bool WasInTeam {
		public get() {
			return this.GetBool("was_in_team");
		}
	}

	public bool GetName(char[] buffer, int maxlength) {
		return this.GetString("name", buffer, maxlength);
	}
	// Not in a transfer.
	public bool GetCountry(char[] buffer, int maxlength) {
		return this.GetString("country", buffer, maxlength);
	}
	// The URL of the team's avatar image.
	public bool GetAvatar(char[] buffer, int maxlength) {
		return this.GetString("steam.avatar", buffer, maxlength);
	}
	// The team type, such as "6v6" or "Highlander". In a transfer and in a
	// player's teams; ETF2LTeam.Fetch does not give it.
	public bool GetTeamType(char[] buffer, int maxlength) {
		return this.GetString("type", buffer, maxlength);
	}
	// The URL of the team's Steam group. False when it has none.
	public bool GetSteamGroup(char[] buffer, int maxlength) {
		return this.GetString("steam.steam_group", buffer, maxlength) ||
			this.GetString("steam.group", buffer, maxlength);
	}
}

methodmap ETF2LCompetitionTeamList < ETF2LList {
	public ETF2LTeamInfo Get(int index) {
		return view_as<ETF2LTeamInfo>(this.GetItem("items", index));
	}

	/**
	 * Asks for the teams that take or took part in a competition.
	 */
	public static void Fetch(int competitionId, ETF2LCompetitionTeamListCallback callback, any data = 0,
	                         ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_CompetitionTeams, competitionId, query, callback, data, maxAge);
	}
}

// ----------------------------------------------------------------- players

// What every mention of a player has: in a team, a transfer, a match.
methodmap ETF2LPlayerInfo < ETF2LObject {
	// The ETF2L player id.
	property int Id {
		public get() {
			return this.GetInt("id");
		}
	}

	public bool GetName(char[] buffer, int maxlength) {
		return this.GetString("name", buffer, maxlength);
	}
	public bool GetCountry(char[] buffer, int maxlength) {
		return this.GetString("country", buffer, maxlength);
	}
	public bool GetSteamId64(char[] buffer, int maxlength) {
		return this.GetString("steam.id64", buffer, maxlength);
	}
	// "STEAM_1:1:22101769"
	public bool GetSteamId2(char[] buffer, int maxlength) {
		return this.GetString("steam.id", buffer, maxlength);
	}
	// "[U:1:44203539]"
	public bool GetSteamId3(char[] buffer, int maxlength) {
		return this.GetString("steam.id3", buffer, maxlength);
	}
	// The URL of the player's Steam avatar.
	public bool GetAvatar(char[] buffer, int maxlength) {
		return this.GetString("steam.avatar", buffer, maxlength);
	}
}

// A player in a team's roster.
methodmap ETF2LTeamMember < ETF2LPlayerInfo {
	property ETF2LRole Role {
		public get() {
			char role[32];
			this.GetString("role", role, sizeof(role));
			return ETF2L_ParseRole(role);
		}
	}

	// The role as the API names it: "Leader", "Deputy", "Member", "Coach",
	// "Buddy", "Inactive".
	public bool GetRole(char[] buffer, int maxlength) {
		return this.GetString("role", buffer, maxlength);
	}
}

// A player who played in a match.
methodmap ETF2LMatchPlayer < ETF2LPlayerInfo {
	// The id of the team they played for.
	property int TeamId {
		public get() {
			return this.GetInt("team_id");
		}
	}
}

// An earlier name of a team.
methodmap ETF2LNameChange < ETF2LObject {
	// When the name changed (Unix time).
	property int Time {
		public get() {
			return this.GetInt("time");
		}
	}

	public bool GetFrom(char[] buffer, int maxlength) {
		return this.GetString("from", buffer, maxlength);
	}
	public bool GetTo(char[] buffer, int maxlength) {
		return this.GetString("to", buffer, maxlength);
	}
}

// A team with its details: from ETF2LTeam.Fetch, or as one of a player's
// teams (then without members and name changes).
methodmap ETF2LTeam < ETF2LTeamInfo {
	// The competitions the team played, in the order of the API (oldest
	// first).
	property int CompetitionCount {
		public get() {
			return this.GetLength("competitions");
		}
	}
	public ETF2LTeamCompetition GetCompetition(int index) {
		return view_as<ETF2LTeamCompetition>(this.GetItem("competitions", index));
	}

	// The newest competition the team played, the one with the highest id,
	// with the division the team played it in; with seasonsOnly the newest
	// season. Null when the team never played one.
	public ETF2LTeamCompetition GetNewestCompetition(bool seasonsOnly = false) {
		int count = this.CompetitionCount;
		ETF2LTeamCompetition newest = null;
		for (int i = 0; i < count; i++) {
			ETF2LTeamCompetition competition = this.GetCompetition(i);
			if (seasonsOnly && !competition.IsSeason) {
				continue;
			}
			if (newest == null || competition.Id > newest.Id) {
				newest = competition;
			}
		}
		return newest;
	}

	// The roster. Only from ETF2LTeam.Fetch.
	property int MemberCount {
		public get() {
			return this.GetLength("players");
		}
	}
	public ETF2LTeamMember GetMember(int index) {
		return view_as<ETF2LTeamMember>(this.GetItem("players", index));
	}

	// The team's earlier names. Only from ETF2LTeam.Fetch.
	property int NameChangeCount {
		public get() {
			return this.GetLength("name_changes");
		}
	}
	public ETF2LNameChange GetNameChange(int index) {
		return view_as<ETF2LNameChange>(this.GetItem("name_changes", index));
	}

	public bool GetTag(char[] buffer, int maxlength) {
		return this.GetString("tag", buffer, maxlength);
	}
	public bool GetHomepage(char[] buffer, int maxlength) {
		return this.GetString("homepage", buffer, maxlength);
	}
	// The address of the team's game server.
	public bool GetServer(char[] buffer, int maxlength) {
		return this.GetString("server", buffer, maxlength);
	}
	public bool GetIrcChannel(char[] buffer, int maxlength) {
		return this.GetString("irc.channel", buffer, maxlength);
	}
	public bool GetIrcNetwork(char[] buffer, int maxlength) {
		return this.GetString("irc.network", buffer, maxlength);
	}

	/**
	 * Asks for a team with its competitions, roster and earlier names.
	 */
	public static void Fetch(int teamId, ETF2LTeamCallback callback, any data = 0, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_Team, teamId, null, callback, data, maxAge);
	}
}

// A player with their details, from ETF2LPlayer.Fetch and ETF2LPlayerList.Fetch.
methodmap ETF2LPlayer < ETF2LPlayerInfo {
	// When they registered at ETF2L (Unix time).
	property int Registered {
		public get() {
			return this.GetInt("registered");
		}
	}

	// Every ban the player ever got, oldest first.
	property int BanCount {
		public get() {
			return this.GetLength("bans");
		}
	}
	public ETF2LBan GetBan(int index) {
		return view_as<ETF2LBan>(this.GetItem("bans", index));
	}

	// True while one of the bans is running: it has started and is not
	// Expired.
	property bool Banned {
		public get() {
			int now = GetTime();
			int count = this.BanCount;
			for (int i = 0; i < count; i++) {
				ETF2LBan ban = this.GetBan(i);
				if (ban.Start <= now && !ban.Expired) {
					return true;
				}
			}
			return false;
		}
	}

	// The classes the player says they play: "Scout", "Medic", ...
	property int ClassCount {
		public get() {
			return this.GetLength("classes");
		}
	}
	public bool GetClass(int index, char[] buffer, int maxlength) {
		return this.GetItemString("classes", index, buffer, maxlength);
	}

	// The teams the player is in, one per team type.
	property int TeamCount {
		public get() {
			return this.GetLength("teams");
		}
	}
	public ETF2LTeam GetTeam(int index) {
		return view_as<ETF2LTeam>(this.GetItem("teams", index));
	}

	// The player's team of a team type ("6v6", "Highlander", ...), null
	// when they have none.
	public ETF2LTeam FindTeam(const char[] teamType) {
		int count = this.TeamCount;
		for (int i = 0; i < count; i++) {
			ETF2LTeam team = this.GetTeam(i);
			char type[32];
			team.GetTeamType(type, sizeof(type));
			if (StrEqual(type, teamType, false)) {
				return team;
			}
		}
		return null;
	}

	// The player's title on ETF2L, such as "Player" or "League Admin".
	public bool GetTitle(char[] buffer, int maxlength) {
		return this.GetString("title", buffer, maxlength);
	}

	/**
	 * Asks for a player.
	 *
	 * @param id        ETF2L player id or SteamID in any form (SteamID64,
	 *                  "STEAM_0:1:2", "[U:1:5]").
	 */
	public static void Fetch(const char[] id, ETF2LPlayerCallback callback, any data = 0,
	                         int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_Player, id, null, callback, data, maxAge);
	}

	/**
	 * Asks for the player a client is.
	 *
	 * @return          False when the client has no SteamID yet (not
	 *                  authorized, a bot, a LAN server); nothing is asked
	 *                  and the callback never runs.
	 */
	public static bool FetchClient(int client, ETF2LPlayerCallback callback, any data = 0,
	                               int maxAge = ETF2L_MAXAGE_DEFAULT) {
		char steamId64[ETF2L_STEAMID_LENGTH];
		if (!GetClientAuthId(client, AuthId_SteamID64, steamId64, sizeof(steamId64))) {
			return false;
		}
		ETF2L_Request(ETF2LEndpoint_Player, steamId64, null, callback, data, maxAge);
		return true;
	}
}

// Several players in one list without pages.
methodmap ETF2LPlayerList < ETF2LList {
	public ETF2LPlayer Get(int index) {
		return view_as<ETF2LPlayer>(this.GetItem("items", index));
	}

	// The player with this SteamID64, null when the list does not have them.
	public ETF2LPlayer Find(const char[] steamId64) {
		int count = this.Length;
		for (int i = 0; i < count; i++) {
			ETF2LPlayer player = this.Get(i);
			char id[ETF2L_STEAMID_LENGTH];
			player.GetSteamId64(id, sizeof(id));
			if (StrEqual(id, steamId64)) {
				return player;
			}
		}
		return null;
	}

	/**
	 * Asks for several players at once, which costs one request to the API
	 * per 25 players that are not stored young enough.
	 *
	 * The list holds the registered ones. With ETF2LStatus_OK a player
	 * missing from it is not registered; with ETF2LStatus_Stale a request
	 * failed, the list holds what is stored, and a missing player may be
	 * registered all the same. There is no ETF2LStatus_NotFound, and a
	 * failure always gives ETF2LStatus_Stale with a list, which may be
	 * empty.
	 *
	 * @param steamIds64  ArrayList of SteamID64 strings; it stays the
	 *                    caller's.
	 */
	public static void Fetch(ArrayList steamIds64, ETF2LPlayerListCallback callback, any data = 0,
	                         int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestPlayers(steamIds64, callback, data, maxAge);
	}
}

// --------------------------------------------------------------- transfers

// A player joining or leaving a team.
methodmap ETF2LTransfer < ETF2LObject {
	// When it happened (Unix time).
	property int Time {
		public get() {
			return this.GetInt("time");
		}
	}

	// True for joining the team, false for leaving it.
	property bool Joined {
		public get() {
			char type[16];
			this.GetString("type", type, sizeof(type));
			return StrEqual(type, "joined");
		}
	}

	// Never null.
	property ETF2LTeamInfo Team {
		public get() {
			return view_as<ETF2LTeamInfo>(this.GetObject("team"));
		}
	}

	// The player who was transferred. Only in a team's transfers; a
	// player's own transfers do not repeat them, it is null there.
	property ETF2LPlayerInfo Player {
		public get() {
			return view_as<ETF2LPlayerInfo>(this.GetObject("who"));
		}
	}

	// The player who made the transfer; null when the API names none.
	property ETF2LPlayerInfo By {
		public get() {
			return view_as<ETF2LPlayerInfo>(this.GetObject("by"));
		}
	}

	// The transfer as the API names it: "joined" or "left".
	public bool GetType(char[] buffer, int maxlength) {
		return this.GetString("type", buffer, maxlength);
	}
}

methodmap ETF2LTransferList < ETF2LList {
	public ETF2LTransfer Get(int index) {
		return view_as<ETF2LTransfer>(this.GetItem("items", index));
	}

	/**
	 * Asks for the transfers of a player, newest first.
	 *
	 * @param id        ETF2L player id or SteamID in any form.
	 */
	public static void FetchOfPlayer(const char[] id, ETF2LTransferListCallback callback, any data = 0,
	                                 ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_PlayerTransfers, id, query, callback, data, maxAge);
	}

	/**
	 * Asks for the transfers into and out of a team, newest first.
	 */
	public static void FetchOfTeam(int teamId, ETF2LTransferListCallback callback, any data = 0,
	                               ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_TeamTransfers, teamId, query, callback, data, maxAge);
	}
}

// ----------------------------------------------------------------- matches

// A logs.tf log of a map of a match.
methodmap ETF2LLog < ETF2LObject {
	// The log's id on logs.tf.
	property int Id {
		public get() {
			return this.GetInt("log_id");
		}
	}

	// The ETF2L player id of who submitted it.
	property int SubmittedBy {
		public get() {
			return this.GetInt("submitted_by_user");
		}
	}

	public bool GetUrl(char[] buffer, int maxlength) {
		return this.GetString("url", buffer, maxlength);
	}
}

// The result of one map of a match.
methodmap ETF2LMapResult < ETF2LObject {
	// The map's place in the match, starting at 1.
	property int Order {
		public get() {
			return this.GetInt("match_order");
		}
	}

	// The rounds of the first and of the second team.
	property int Score1 {
		public get() {
			return this.GetInt("clan1");
		}
	}
	property int Score2 {
		public get() {
			return this.GetInt("clan2");
		}
	}

	// True when the map was decided by a golden cap.
	property bool GoldenCap {
		public get() {
			return this.GetBool("golden_cap");
		}
	}

	property int LogCount {
		public get() {
			return this.GetLength("logs");
		}
	}
	public ETF2LLog GetLog(int index) {
		return view_as<ETF2LLog>(this.GetItem("logs", index));
	}

	public bool GetMap(char[] buffer, int maxlength) {
		return this.GetString("map", buffer, maxlength);
	}
}

// A match, played or still to play: in a list of matches or results, or
// with its details from ETF2LMatch.Fetch.
methodmap ETF2LMatch < ETF2LObject {
	property int Id {
		public get() {
			return this.Has("id") ? this.GetInt("id") : this.GetInt("result");
		}
	}

	// When it is or was scheduled (Unix time), 0 when it is not scheduled.
	property int Time {
		public get() {
			return this.GetInt("time");
		}
	}

	// The week of the competition, and the round's name ("Week 5",
	// "Semi-Final").
	property int Week {
		public get() {
			return this.GetInt("week");
		}
	}
	public bool GetRound(char[] buffer, int maxlength) {
		return this.GetString("round", buffer, maxlength);
	}

	// True when the match has a result.
	property bool Played {
		public get() {
			return this.Has("r1") && this.Has("r2");
		}
	}

	// The rounds or maps the first and the second team won; 0 while the
	// match is not played.
	property int Score1 {
		public get() {
			return this.GetInt("r1");
		}
	}
	property int Score2 {
		public get() {
			return this.GetInt("r2");
		}
	}

	// True when the match was not played and given to one team.
	property bool DefaultWin {
		public get() {
			return this.GetBool("defaultwin");
		}
	}

	// Only in a player's results: the player played as a merc.
	property bool Merced {
		public get() {
			return this.GetBool("merced");
		}
	}

	// When the result was submitted (Unix time), 0 when the API does not
	// tell.
	property int Submitted {
		public get() {
			return this.GetInt("submitted");
		}
	}

	// The two teams; null for a side that is not decided yet.
	property ETF2LTeamInfo Team1 {
		public get() {
			return view_as<ETF2LTeamInfo>(this.GetObject("clan1"));
		}
	}
	property ETF2LTeamInfo Team2 {
		public get() {
			return view_as<ETF2LTeamInfo>(this.GetObject("clan2"));
		}
	}

	// Never null.
	property ETF2LCompetition Competition {
		public get() {
			return view_as<ETF2LCompetition>(this.GetObject("competition"));
		}
	}
	property ETF2LDivision Division {
		public get() {
			return view_as<ETF2LDivision>(this.GetObject("division"));
		}
	}

	// The maps of the match.
	property int MapCount {
		public get() {
			return this.GetLength("maps");
		}
	}
	public bool GetMap(int index, char[] buffer, int maxlength) {
		return this.GetItemString("maps", index, buffer, maxlength);
	}

	// The match's page on etf2l.org. Not in every list.
	public bool GetUrl(char[] buffer, int maxlength) {
		return this.GetString("urls.self", buffer, maxlength);
	}

	// Only from ETF2LMatch.Fetch: who played, the result of each map with
	// its logs, the demos, and whether it is a bye week.
	property int PlayerCount {
		public get() {
			return this.GetLength("players");
		}
	}
	public ETF2LMatchPlayer GetPlayer(int index) {
		return view_as<ETF2LMatchPlayer>(this.GetItem("players", index));
	}
	property int MapResultCount {
		public get() {
			return this.GetLength("map_results");
		}
	}
	public ETF2LMapResult GetMapResult(int index) {
		return view_as<ETF2LMapResult>(this.GetItem("map_results", index));
	}
	property int DemoCount {
		public get() {
			return this.GetLength("demos");
		}
	}
	public ETF2LDemo GetDemo(int index) {
		return view_as<ETF2LDemo>(this.GetItem("demos", index));
	}
	property bool ByeWeek {
		public get() {
			return this.GetBool("bye_week");
		}
	}

	/**
	 * Asks for one match with its details.
	 */
	public static void Fetch(int matchId, ETF2LMatchCallback callback, any data = 0,
	                         int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_Match, matchId, null, callback, data, maxAge);
	}
}

// Matches, newest first. "Matches" lists hold played matches and ones still
// to play, "Results" lists only played ones.
methodmap ETF2LMatchList < ETF2LList {
	public ETF2LMatch Get(int index) {
		return view_as<ETF2LMatch>(this.GetItem("items", index));
	}

	/**
	 * Asks for the matches of all competitions.
	 */
	public static void Fetch(ETF2LMatchListCallback callback, any data = 0, ETF2LMatchQuery query = null,
	                         int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_Matches, "", query, callback, data, maxAge);
	}

	/**
	 * Asks for the matches or the results of a competition.
	 */
	public static void FetchOfCompetition(int competitionId, ETF2LMatchListCallback callback, any data = 0,
	                                      ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_CompetitionMatches, competitionId, query, callback, data, maxAge);
	}
	public static void FetchResultsOfCompetition(int competitionId, ETF2LMatchListCallback callback, any data = 0,
	                                             ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_CompetitionResults, competitionId, query, callback, data, maxAge);
	}

	/**
	 * Asks for the matches or the results of a team.
	 */
	public static void FetchOfTeam(int teamId, ETF2LMatchListCallback callback, any data = 0, ETF2LQuery query = null,
	                               int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_TeamMatches, teamId, query, callback, data, maxAge);
	}
	public static void FetchResultsOfTeam(int teamId, ETF2LMatchListCallback callback, any data = 0,
	                                      ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_RequestById(ETF2LEndpoint_TeamResults, teamId, query, callback, data, maxAge);
	}

	/**
	 * Asks for the results of a player.
	 *
	 * @param id        ETF2L player id or SteamID in any form.
	 */
	public static void FetchResultsOfPlayer(const char[] id, ETF2LMatchListCallback callback, any data = 0,
	                                        ETF2LQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_PlayerResults, id, query, callback, data, maxAge);
	}
}

// ------------------------------------------------------------- recruitment

// A recruitment post: a player looking for a team, or a team looking for
// players.
methodmap ETF2LRecruitment < ETF2LObject {
	property int Id {
		public get() {
			return this.GetInt("id");
		}
	}

	// The ETF2L player id of the player looking for a team; 0 in a team's
	// post.
	property int PlayerId {
		public get() {
			return this.GetInt("player_id");
		}
	}

	// The id of the team looking for players; 0 in a player's post.
	property int TeamId {
		public get() {
			return this.GetInt("team_id");
		}
	}

	// The classes looked for or offered.
	property int ClassCount {
		public get() {
			return this.GetLength("classes");
		}
	}
	public bool GetClass(int index, char[] buffer, int maxlength) {
		return this.GetItemString("classes", index, buffer, maxlength);
	}

	property int CommentCount {
		public get() {
			return this.GetInt("comments.count");
		}
	}

	// The name of the player or team.
	public bool GetName(char[] buffer, int maxlength) {
		return this.GetString("name", buffer, maxlength);
	}
	// The skill level, such as "Mid" or "High".
	public bool GetSkill(char[] buffer, int maxlength) {
		return this.GetString("skill", buffer, maxlength);
	}
	// The team type, such as "6v6".
	public bool GetTeamType(char[] buffer, int maxlength) {
		return this.GetString("type", buffer, maxlength);
	}
	// The SteamID64 of the post's author.
	public bool GetSteamId64(char[] buffer, int maxlength) {
		return this.GetString("steam.id64", buffer, maxlength);
	}
	// The post's page on etf2l.org.
	public bool GetUrl(char[] buffer, int maxlength) {
		return this.GetString("urls.recruitment", buffer, maxlength);
	}
}

methodmap ETF2LRecruitmentList < ETF2LList {
	public ETF2LRecruitment Get(int index) {
		return view_as<ETF2LRecruitment>(this.GetItem("items", index));
	}

	/**
	 * Asks for the posts of players looking for a team, newest first.
	 */
	public static void FetchPlayers(ETF2LRecruitmentListCallback callback, any data = 0,
	                                ETF2LRecruitmentQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_RecruitmentPlayers, "", query, callback, data, maxAge);
	}

	/**
	 * Asks for the posts of teams looking for players, newest first.
	 */
	public static void FetchTeams(ETF2LRecruitmentListCallback callback, any data = 0,
	                              ETF2LRecruitmentQuery query = null, int maxAge = ETF2L_MAXAGE_DEFAULT) {
		ETF2L_Request(ETF2LEndpoint_RecruitmentTeams, "", query, callback, data, maxAge);
	}
}

public SharedPlugin __pl_etf2l_api = {
	name = "etf2l-api",
	file = "etf2l-api.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public void __pl_etf2l_api_SetNTVOptional() {
	MarkNativeAsOptional("ETF2L_Request");
	MarkNativeAsOptional("ETF2L_RequestPlayers");
	MarkNativeAsOptional("ETF2L_GetApiStatus");
	MarkNativeAsOptional("ETF2LObject.Has");
	MarkNativeAsOptional("ETF2LObject.GetInt");
	MarkNativeAsOptional("ETF2LObject.GetBool");
	MarkNativeAsOptional("ETF2LObject.GetString");
	MarkNativeAsOptional("ETF2LObject.GetLength");
	MarkNativeAsOptional("ETF2LObject.GetObject");
	MarkNativeAsOptional("ETF2LObject.GetItem");
	MarkNativeAsOptional("ETF2LObject.GetItemString");
	MarkNativeAsOptional("ETF2LQuery.ETF2LQuery");
	MarkNativeAsOptional("ETF2LQuery.SetString");
	MarkNativeAsOptional("ETF2LQuery.SetInt");
	MarkNativeAsOptional("ETF2LQuery.AddString");
	MarkNativeAsOptional("ETF2LQuery.AddInt");
}
#endif
