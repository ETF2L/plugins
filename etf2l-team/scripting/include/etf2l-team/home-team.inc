/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The home team and its refresh. Its id comes from sm_etf2l_team_id, which
 * this module creates and puts under the cvar lock (lock.inc); the rest is
 * asked from the etf2l-api plugin at every HomeTeam_Refresh: name, tag,
 * homepage, game server and IRC channel and the roster from the team, its
 * type from the type of its newest competition, since the team itself has
 * none, and its results, fixtures and transfers for the panels. This
 * module decides what each answer's status does: a new or stored answer
 * replaces what it is about, a team ETF2L does not know empties everything,
 * and without an answer everything stays as it is.
 *
 * The requests of each refresh are one generation. Until the current one's
 * team has been answered, or HOME_TEAM_SETTLE_SECONDS passed, the roster is
 * not settled: the plugin gives and takes rights but does not tell players.
 * Late answers of an older generation still update the roster.
 */

#if defined _etf2l_team_home_team_included
#endinput
#endif
#define _etf2l_team_home_team_included

#include <etf2l-api>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-team>
#include <etf2l-team/roster>
#include <etf2l-team/matches>
#include <etf2l-team/transfers>
#include <etf2l-team/lock>

#define HOME_TEAM_TEXT_LENGTH 128
#define HOME_TEAM_TYPE_LENGTH 32
// The roster counts as settled at the latest this long after a refresh,
// even when the team's answer never came.
#define HOME_TEAM_SETTLE_SECONDS 60.0
// How many results, fixtures and transfers are fetched for the panels.
#define HOME_TEAM_LIST_LIMIT 40
// A team id of at most this many digits fits an int whatever its digits.
#define HOME_TEAM_ID_MAX_DIGITS 9
// Longer than any team id, so that a too long value is still seen as such.
#define HOME_TEAM_ID_TEXT_LENGTH 32

typedef HomeTeamEventCallback = function void ();

enum struct HomeTeamDetails {
	char name[HOME_TEAM_TEXT_LENGTH];
	char tag[HOME_TEAM_TEXT_LENGTH];
	char homepage[HOME_TEAM_TEXT_LENGTH];
	char server[HOME_TEAM_TEXT_LENGTH];
	char ircChannel[HOME_TEAM_TEXT_LENGTH];
	char ircNetwork[HOME_TEAM_TEXT_LENGTH];
	// The competition with the highest id, 0 when the team never played one.
	int newestCompetitionId;
}

static ConVar s_CvarId;
static int s_Id;
static bool s_IsLoaded;
// Whether ETF2L answered that it knows no team with the id.
static bool s_IsUnknownToEtf2l;
static HomeTeamDetails s_Details;
static ETF2LTeamType s_Type;
// The type as the newest competition names it, such as "6v6 Fun Team".
static char s_TypeName[HOME_TEAM_TYPE_LENGTH];

static int s_Generation;
static bool s_IsRosterSettled = true;
static Function s_OnRoster;
static Function s_OnChanged;

// Creates sm_etf2l_team_id under the lock. onRoster: called after every
// answer about the team, usable or not, and when the roster settles without
// one; the roster or whether it is settled may have changed. onChanged:
// called after every answer that replaced the team, or emptied it for a
// team ETF2L does not know, and after the type of its newest competition
// arrived.
stock void HomeTeam_Init(HomeTeamEventCallback onRoster, HomeTeamEventCallback onChanged) {
	s_CvarId = CreateConVar("sm_etf2l_team_id", "",
	                        "ETF2L team id of the team this server is for, empty for none; locked after server start");
	Lock_Guard(s_CvarId);
	s_OnRoster = onRoster;
	s_OnChanged = onChanged;
	Matches_Init();
	Transfers_Init();
}

// Reads the team id from the locked sm_etf2l_team_id: a positive number of
// at most HOME_TEAM_ID_MAX_DIGITS digits. An empty value means no home
// team, and so does anything else, which is logged.
stock void HomeTeam_LoadId() {
	char value[HOME_TEAM_ID_TEXT_LENGTH];
	s_CvarId.GetString(value, sizeof(value));
	TrimString(value);
	s_Id = HomeTeam_ParseId(value);
}

static int HomeTeam_ParseId(const char[] value) {
	if (value[0] == '\0') {
		return 0;
	}
	int length = strlen(value);
	int teamId;
	if (length > HOME_TEAM_ID_MAX_DIGITS || StringToIntEx(value, teamId) != length || teamId <= 0) {
		char escapedValue[HOME_TEAM_ID_TEXT_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(value, escapedValue, sizeof(escapedValue));
		ETF2L_LogError("sm_etf2l_team_id \"%s\" is no ETF2L team id; the server has no team", escapedValue);
		return 0;
	}
	return teamId;
}

// The configured team id, 0 when the server has no home team.
stock int HomeTeam_Id() {
	return s_Id;
}

stock bool HomeTeam_IsLoaded() {
	return s_IsLoaded;
}

// Whether ETF2L's last answer was that it knows no team with the id, so
// that the team will not load before the configured id changes.
stock bool HomeTeam_IsUnknownToEtf2l() {
	return s_IsUnknownToEtf2l;
}

stock void HomeTeam_GetDetails(HomeTeamDetails details) {
	details = s_Details;
}

stock ETF2LTeamType HomeTeam_Type() {
	return s_Type;
}

// The word for the type in the panel's header: 6v6, Highlander, or the type
// as the API names it for any other; empty while it is unknown.
stock void HomeTeam_GetTypeLabel(char[] buffer, int maxlength) {
	switch (s_Type) {
		case ETF2LTeamType_6v6: {
			strcopy(buffer, maxlength, "6v6");
		}
		case ETF2LTeamType_Highlander: {
			strcopy(buffer, maxlength, "Highlander");
		}
		default: {
			strcopy(buffer, maxlength, s_TypeName);
		}
	}
}

// Whether the roster of the latest refresh has been answered, or waited for
// long enough.
stock bool HomeTeam_IsRosterSettled() {
	return s_IsRosterSettled;
}

// Asks for the team, whatever age its stored answer has, and for its lists,
// which take a stored answer while it is young enough. Starts a new
// generation whose roster is unsettled until its answer.
stock void HomeTeam_Refresh() {
	if (s_Id == 0) {
		ThrowError("The server has no home team to refresh");
	}
	s_Generation++;
	s_IsRosterSettled = false;
	ETF2LTeam.Fetch(s_Id, HomeTeam_OnTeamAnswered, s_Generation, ETF2L_MAXAGE_NONE);

	ETF2LQuery results = new ETF2LQuery();
	results.Limit = HOME_TEAM_LIST_LIMIT;
	ETF2LMatchList.FetchResultsOfTeam(s_Id, HomeTeam_OnResultsAnswered, 0, results);

	ETF2LMatchQuery fixtures = new ETF2LMatchQuery();
	fixtures.Scheduled = true;
	fixtures.Limit = HOME_TEAM_LIST_LIMIT;
	ETF2LMatchList.FetchOfTeam(s_Id, HomeTeam_OnFixturesAnswered, 0, fixtures);

	ETF2LQuery transfers = new ETF2LQuery();
	transfers.Limit = HOME_TEAM_LIST_LIMIT;
	ETF2LTransferList.FetchOfTeam(s_Id, HomeTeam_OnTransfersAnswered, 0, transfers);

	CreateTimer(HOME_TEAM_SETTLE_SECONDS, HomeTeam_Timer_Settle, s_Generation, TIMER_FLAG_NO_MAPCHANGE);
}

// Settles the roster of a refresh whose team is still unanswered.
static Action HomeTeam_Timer_Settle(Handle timer, int generation) {
	if (generation != s_Generation || s_IsRosterSettled) {
		return Plugin_Stop;
	}
	ETF2L_LogWarning("The roster request of this map is unanswered after %.0f seconds; telling players their "
	                 ... "rights now", HOME_TEAM_SETTLE_SECONDS);
	s_IsRosterSettled = true;
	HomeTeam_Call(s_OnRoster);
	return Plugin_Stop;
}

// A new or stored team replaces the details and the roster, and asks for
// the type of its newest competition; a team ETF2L does not know loses
// them and its lists. Without an answer everything stays as it is.
static void HomeTeam_OnTeamAnswered(ETF2LStatus status, ETF2LTeam team, int generation) {
	if (generation == s_Generation) {
		s_IsRosterSettled = true;
	}
	switch (status) {
		case ETF2LStatus_OK, ETF2LStatus_Stale: {
			HomeTeam_Read(team);
			Roster_Replace(team);
			HomeTeam_RequestNewestCompetition();
		}
		case ETF2LStatus_NotFound: {
			ETF2L_LogError("ETF2L knows no team %d (sm_etf2l_team_id); its members get no rights", s_Id);
			HomeTeam_Forget();
			Roster_Clear();
			Matches_Clear();
			Transfers_Clear();
		}
		default: {
			HomeTeam_Call(s_OnRoster);
			return;
		}
	}
	HomeTeam_Call(s_OnRoster);
	HomeTeam_Call(s_OnChanged);
}

// Takes the details of a team the etf2l-api plugin answered with.
static void HomeTeam_Read(ETF2LTeam team) {
	team.GetName(s_Details.name, sizeof(s_Details.name));
	team.GetTag(s_Details.tag, sizeof(s_Details.tag));
	team.GetHomepage(s_Details.homepage, sizeof(s_Details.homepage));
	team.GetServer(s_Details.server, sizeof(s_Details.server));
	team.GetIrcChannel(s_Details.ircChannel, sizeof(s_Details.ircChannel));
	team.GetIrcNetwork(s_Details.ircNetwork, sizeof(s_Details.ircNetwork));
	ETF2LTeamCompetition newest = team.GetNewestCompetition();
	s_Details.newestCompetitionId = newest == null ? 0 : newest.Id;
	s_IsLoaded = true;
	s_IsUnknownToEtf2l = false;
	if (s_Details.newestCompetitionId == 0) {
		HomeTeam_SetType("");
	}
}

// Forgets the team's details, for a team ETF2L does not know.
static void HomeTeam_Forget() {
	HomeTeamDetails empty;
	s_Details = empty;
	s_IsLoaded = false;
	s_IsUnknownToEtf2l = true;
	HomeTeam_SetType("");
}

static void HomeTeam_RequestNewestCompetition() {
	int competitionId = s_Details.newestCompetitionId;
	if (competitionId != 0) {
		ETF2LCompetition.Fetch(competitionId, HomeTeam_OnCompetitionAnswered, competitionId);
	}
}

// The newest competition's type is the team's; an answer for a competition
// that is no longer the newest is dropped.
static void HomeTeam_OnCompetitionAnswered(ETF2LStatus status, ETF2LCompetition competition, int competitionId) {
	bool isUsable = status == ETF2LStatus_OK || status == ETF2LStatus_Stale;
	if (!isUsable || competitionId != s_Details.newestCompetitionId) {
		return;
	}
	char typeName[HOME_TEAM_TYPE_LENGTH];
	competition.GetTeamType(typeName, sizeof(typeName));
	HomeTeam_SetType(typeName);
	HomeTeam_Call(s_OnChanged);
}

// Takes the type of the team's newest competition, as the API names it.
static void HomeTeam_SetType(const char[] typeName) {
	strcopy(s_TypeName, sizeof(s_TypeName), typeName);
	s_Type = HomeTeam_ParseType(typeName);
}

// The kind of team a type of the API names: by its start, so that the fun
// team types count as their mode.
static ETF2LTeamType HomeTeam_ParseType(const char[] typeName) {
	if (typeName[0] == '\0') {
		return ETF2LTeamType_Unknown;
	}
	if (StrContains(typeName, "6v6", false) == 0) {
		return ETF2LTeamType_6v6;
	}
	if (StrContains(typeName, "Highlander", false) == 0) {
		return ETF2LTeamType_Highlander;
	}
	return ETF2LTeamType_Other;
}

// The lists keep what they have without an answer. The team id is read
// once per plugin load, so every answer is about the home team.
static void HomeTeam_OnResultsAnswered(ETF2LStatus status, ETF2LMatchList results, any data) {
	if (HomeTeam_IsListAnswered(status)) {
		Matches_ReplaceResults(results, s_Id);
	}
}

static void HomeTeam_OnFixturesAnswered(ETF2LStatus status, ETF2LMatchList fixtures, any data) {
	if (HomeTeam_IsListAnswered(status)) {
		Matches_ReplaceFixtures(fixtures, s_Id);
	}
}

static void HomeTeam_OnTransfersAnswered(ETF2LStatus status, ETF2LTransferList transfers, any data) {
	if (HomeTeam_IsListAnswered(status)) {
		Transfers_Replace(transfers);
	}
}

// Whether the status carries an answer to read: a list, or none for a team
// ETF2L does not know, which empties the list.
static bool HomeTeam_IsListAnswered(ETF2LStatus status) {
	return status == ETF2LStatus_OK || status == ETF2LStatus_Stale || status == ETF2LStatus_NotFound;
}

static void HomeTeam_Call(Function callback) {
	Call_StartFunction(null, callback);
	Call_Finish();
}
