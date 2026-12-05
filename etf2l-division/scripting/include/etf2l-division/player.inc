/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Player records: what the plugin keeps about a player, copied once from the
 * object the etf2l-api plugin answers with, which only lives until its callback
 * returns. Each team the player is in is reduced to its newest competition
 * of any category and its newest season, so the seasons-only setting can
 * change at runtime without asking again.
 */

#if defined _etf2l_division_player_included
#endinput
#endif
#define _etf2l_division_player_included

#include <etf2l-api>
#include <regex>

// The names from ETF2L take etf2l-api's size for what the API sends.
#define TEAM_TYPE_LENGTH 32
#define TEAM_NAME_LENGTH ETF2L_NAME_LENGTH
#define EVENT_LENGTH ETF2L_NAME_LENGTH
#define DIVISION_LENGTH 64
#define PLAYER_NAME_LENGTH ETF2L_NAME_LENGTH
#define TITLE_LENGTH 64
#define NO_COMPETITION 0
#define NO_TIER -1

// The competition a team is judged by: its name, shortened to "Season N" when
// it is a season, and the division the team played it in.
enum struct Placement {
	int competitionId; // NO_COMPETITION when the team never played one
	char event[EVENT_LENGTH];
	char division[DIVISION_LENGTH]; // empty when the competition had no divisions
	int tier;                       // NO_TIER when the competition had no divisions
}

enum struct TeamRecord {
	char type[TEAM_TYPE_LENGTH]; // "6v6", "Highlander", "2v2", ...
	char name[TEAM_NAME_LENGTH];
	Placement latest; // the newest competition of any category
	Placement season; // the newest season

	void GetPlacement(bool seasonsOnly, Placement placement) {
		if (seasonsOnly) {
			placement = this.season;
			return;
		}
		placement = this.latest;
	}
}

enum struct PlayerRecord {
	int id;
	char name[PLAYER_NAME_LENGTH];
	char title[TITLE_LENGTH]; // empty when the player has none
	ArrayList teams;          // TeamRecord entries, null until parsed

	void Clear() {
		delete this.teams;
		this.id = 0;
		this.name[0] = '\0';
		this.title[0] = '\0';
	}

	// Copies the player's team of the given type into team, in any case: a
	// team of exactly that type, else one whose type starts with it, so that
	// a "6v6 Fun Team" counts as 6v6 when the player has no 6v6 team.
	bool GetTeam(const char[] type, TeamRecord team) {
		if (this.teams == null) {
			return false;
		}
		if (this.FindTeam(type, true, team)) {
			return true;
		}
		return type[0] != '\0' && this.FindTeam(type, false, team);
	}

	// Copies the first team whose type is type (isExact) or starts with it
	// into team.
	bool FindTeam(const char[] type, bool isExact, TeamRecord team) {
		for (int i = 0; i < this.teams.Length; i++) {
			this.teams.GetArray(i, team);
			bool isMatch = isExact ? StrEqual(team.type, type, false) : StrContains(team.type, type, false) == 0;
			if (isMatch) {
				return true;
			}
		}
		return false;
	}
}

// Copies the answered player into record. The record is cleared first.
// Fails only when the player carries no player id; everything else is
// optional and missing fields leave their defaults.
stock bool Player_Read(ETF2LPlayer player, PlayerRecord record) {
	record.Clear();
	if (player.Id == 0) {
		return false;
	}

	record.id = player.Id;
	player.GetName(record.name, sizeof(record.name));
	player.GetTitle(record.title, sizeof(record.title));
	record.teams = new ArrayList(sizeof(TeamRecord));

	int count = player.TeamCount;
	for (int i = 0; i < count; i++) {
		TeamRecord team;
		Player_ReadTeam(player.GetTeam(i), team);
		record.teams.PushArray(team);
	}
	return true;
}

static void Player_ReadTeam(ETF2LTeam answered, TeamRecord team) {
	answered.GetTeamType(team.type, sizeof(team.type));
	answered.GetName(team.name, sizeof(team.name));
	Player_ReadPlacement(answered.GetNewestCompetition(false), team.latest);
	Player_ReadPlacement(answered.GetNewestCompetition(true), team.season);
}

// The placement a competition gives, or the one of a team that never played
// (competition is null).
static void Player_ReadPlacement(ETF2LTeamCompetition competition, Placement placement) {
	placement.competitionId = NO_COMPETITION;
	placement.event[0] = '\0';
	placement.division[0] = '\0';
	placement.tier = NO_TIER;
	if (competition == null) {
		return;
	}

	placement.competitionId = competition.Id;
	competition.GetName(placement.event, sizeof(placement.event));
	if (competition.IsSeason) {
		Player_ShortenSeasonName(placement.event, sizeof(placement.event));
	}
	// Never null: without divisions the name stays empty and the tier is -1.
	ETF2LDivision division = competition.Division;
	division.GetName(placement.division, sizeof(placement.division));
	placement.tier = division.Tier;
}

// "Season 46 powered by someone: Mid Tier" becomes "Season 46". Names
// without a season number stay as they are.
static void Player_ShortenSeasonName(char[] event, int maxlength) {
	static Regex s_SeasonNumber = null;
	if (s_SeasonNumber == null) {
		s_SeasonNumber = new Regex("Season (\\d+)");
	}
	if (s_SeasonNumber.Match(event) <= 0) {
		return;
	}
	char number[8];
	s_SeasonNumber.GetSubString(1, number, sizeof(number));
	Format(event, maxlength, "Season %s", number);
}
