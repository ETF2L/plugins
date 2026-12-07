/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Short texts for the panels' lines: a competition with its division as
 * "S53 Div2", "S37 Prem" or "Cup", and dates in the server's time zone.
 * Competitions are told apart by their category, such as "6v6 Season" or
 * "Fun Cup".
 */

#if defined _etf2l_team_labels_included
#endinput
#endif
#define _etf2l_team_labels_included

#include <etf2l-common/strings>

#define LABEL_LENGTH 32
// A competition shown by its name is cut to this many characters, not
// bytes, so that a name in UTF-8 is never cut inside a character.
#define LABEL_NAME_CHARACTERS 16
#define LABEL_DATE_LENGTH 32

/**
 * A competition in a few characters: a season as "S<number>" with its
 * division, a cup as "Cup", any other competition, and a season without a
 * number in its name, by its name, cut short.
 */
void Labels_Competition(const char[] competitionName, const char[] category, const char[] divisionName,
                        char[] label, int maxlength) {
	bool isSeason = StrContains(category, "Season", false) != -1;
	if (!isSeason && StrContains(category, "Cup", false) != -1) {
		strcopy(label, maxlength, "Cup");
		return;
	}
	int season = isSeason ? SeasonNumber(competitionName) : 0;
	if (season == 0) {
		Strings_CutToCharacters(competitionName, LABEL_NAME_CHARACTERS, label, maxlength);
		return;
	}
	char division[LABEL_LENGTH];
	Labels_Division(divisionName, division, sizeof(division));
	FormatEx(label, maxlength, division[0] == '\0' ? "S%d" : "S%d %s", season, division);
}

/**
 * A division in a few characters: "Premiership" as "Prem", "Division 6B"
 * as "Div6B", any other as it is named.
 */
static void Labels_Division(const char[] divisionName, char[] label, int maxlength) {
	if (StrEqual(divisionName, "Premiership", false)) {
		strcopy(label, maxlength, "Prem");
		return;
	}
	static const char prefix[] = "Division ";
	if (StrContains(divisionName, prefix, false) == 0) {
		FormatEx(label, maxlength, "Div%s", divisionName[sizeof(prefix) - 1]);
		return;
	}
	strcopy(label, maxlength, divisionName);
}

/**
 * The number after "Season " in a competition's name, 0 when it has none.
 */
static int SeasonNumber(const char[] competitionName) {
	static const char word[] = "Season ";
	int start = StrContains(competitionName, word, false);
	if (start == -1) {
		return 0;
	}
	int season;
	return StringToIntEx(competitionName[start + sizeof(word) - 1], season) > 0 && season > 0 ? season : 0;
}
