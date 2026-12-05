/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The division line: the one-line summary of a player for chat and console,
 * built from where their lookup stands.
 *
 *   dave (davenonymous), Full Tilt, Season 46 Premiership [T0]
 *   newguy (nwg), Some Team, inactive
 *   random (rnd), no team
 *   lurker, unregistered
 *
 * The team shown is the one of the home team's type when etf2l-team
 * (optional) knows it as 6v6 or Highlander, else the one of the configured
 * team type, judged by its newest season or, with seasons-only off, its
 * newest competition of any kind. The line has the color roles of
 * etf2l.inc: the player's name in their team color, team and division
 * highlighted; the console gets it without colors. A configured team type
 * that does not start with one the API knows is logged as an error once
 * after the first configs and again whenever it is changed to one.
 */

#if defined _etf2l_division_line_included
#endinput
#endif
#define _etf2l_division_line_included

#include <etf2l-division/player>
#include <etf2l-division/lookup>

#undef REQUIRE_PLUGIN
#include <etf2l>
#include <etf2l-team>
#define REQUIRE_PLUGIN

// As long as a message of the etf2l stocks it is printed with.
#define LINE_LENGTH ETF2L_MESSAGE_LENGTH

static ConVar s_CvarTeamType;
static ConVar s_CvarSeasonsOnly;

// teamType: the cvar with the configured team type. seasonsOnly: the cvar
// that judges a team by its newest season only.
stock void Line_Init(ConVar teamType, ConVar seasonsOnly) {
	s_CvarTeamType = teamType;
	s_CvarSeasonsOnly = seasonsOnly;
}

// Call it after every execution of the configs. The first one checks the
// configured team type, since a value the config sets again after a reload
// is no change, and from then on every change is checked. Changes the first
// configs make are left to that one check, so a bad value is logged once.
stock void Line_OnConfigsExecuted() {
	static bool s_IsWatchingTeamType;
	if (s_IsWatchingTeamType) {
		return;
	}
	s_IsWatchingTeamType = true;
	Line_CheckTeamType();
	s_CvarTeamType.AddChangeHook(Line_OnTeamTypeChanged);
}

// Logs the configured team type when it does not start with one the API
// knows.
static void Line_CheckTeamType() {
	char teamType[TEAM_TYPE_LENGTH];
	s_CvarTeamType.GetString(teamType, sizeof(teamType));
	if (Line_IsKnownTeamType(teamType)) {
		return;
	}
	char escapedTeamType[TEAM_TYPE_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(teamType, escapedTeamType, sizeof(escapedTeamType));
	ETF2L_LogError("sm_etf2l_division_teamtype \"%s\" does not start with 6v6, Highlander, 2v2 or 1v1: registered "
	               ... "players show no team unless the type of a team of theirs starts with it",
	               escapedTeamType);
}

static void Line_OnTeamTypeChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	Line_CheckTeamType();
}

// Whether type starts with one of the team types the API knows, in any case,
// so that the fun team types ("6v6 Fun Team") count too.
static bool Line_IsKnownTeamType(const char[] type) {
	static const char teamTypes[][] = {"6v6", "Highlander", "2v2", "1v1"};
	for (int i = 0; i < sizeof(teamTypes); i++) {
		if (StrContains(type, teamTypes[i], false) == 0) {
			return true;
		}
	}
	return false;
}

// Builds client's line, translated for language (a client index or
// LANG_SERVER), with color roles; {team} is client's team color, so it is
// printed with client as the subject. withTitle appends the player's ETF2L
// title when they have one. The names from ETF2L and the game in it are
// escaped, so their codes and emotes stay text: print it through "%s" with
// the etf2l stocks, never as a format.
stock void Line_Format(int client, bool withTitle, int language, char[] line, int maxlength) {
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	Format(line, maxlength, "{team}%s{default}", name);

	PlayerState state = Lookup_State(client);
	if (state != Player_Registered) {
		char phrase[16];
		Line_StatePhrase(state, phrase, sizeof(phrase));
		Format(line, maxlength, "%s, %T", line, phrase, language);
		return;
	}

	PlayerRecord player;
	Lookup_Record(client, player);
	char playerName[PLAYER_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(player.name, playerName, sizeof(playerName));
	Format(line, maxlength, "%s (%s)", line, playerName);

	char teamType[TEAM_TYPE_LENGTH];
	Line_GetTeamType(teamType, sizeof(teamType));
	TeamRecord team;
	if (!player.GetTeam(teamType, team)) {
		Format(line, maxlength, "%s, %T", line, "No team", language);
	} else {
		char teamName[TEAM_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(team.name, teamName, sizeof(teamName));
		Format(line, maxlength, "%s, {highlight}%s{default}", line, teamName);
		Line_AppendPlacement(team, language, line, maxlength);
	}

	if (withTitle && player.title[0] != '\0') {
		char title[TITLE_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(player.title, title, sizeof(title));
		Format(line, maxlength, "%s - %s", line, title);
	}
}

// The team type to show: the home team's when etf2l-team runs and knows it
// as 6v6 or Highlander, else sm_etf2l_division_teamtype.
static void Line_GetTeamType(char[] teamType, int maxlength) {
	bool hasHomeTeam = GetFeatureStatus(FeatureType_Native, "ETF2LHomeTeam.GetType") == FeatureStatus_Available;
	switch (hasHomeTeam ? ETF2LHomeTeam.GetType() : ETF2LTeamType_Unknown) {
		case ETF2LTeamType_6v6: {
			strcopy(teamType, maxlength, "6v6");
		}
		case ETF2LTeamType_Highlander: {
			strcopy(teamType, maxlength, "Highlander");
		}
		default: {
			s_CvarTeamType.GetString(teamType, maxlength);
		}
	}
}

static void Line_AppendPlacement(TeamRecord team, int language, char[] line, int maxlength) {
	Placement placement;
	team.GetPlacement(s_CvarSeasonsOnly.BoolValue, placement);
	if (placement.competitionId == NO_COMPETITION) {
		Format(line, maxlength, "%s, %T", line, "Inactive", language);
		return;
	}
	char event[EVENT_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(placement.event, event, sizeof(event));
	Format(line, maxlength, "%s, %s", line, event);
	if (placement.division[0] == '\0') {
		return;
	}
	char division[DIVISION_LENGTH + ETF2L_ESCAPE_BYTES];
	ETF2L_Escape(placement.division, division, sizeof(division));
	Format(line, maxlength, "%s {highlight}%s{default}", line, division);
	if (placement.tier != NO_TIER) {
		Format(line, maxlength, "%s [T%d]", line, placement.tier);
	}
}

static void Line_StatePhrase(PlayerState state, char[] phrase, int maxlength) {
	switch (state) {
		case Player_Pending: {
			strcopy(phrase, maxlength, "Pending");
		}
		case Player_Unknown: {
			strcopy(phrase, maxlength, "Unknown");
		}
		default: {
			strcopy(phrase, maxlength, "Unregistered");
		}
	}
}
