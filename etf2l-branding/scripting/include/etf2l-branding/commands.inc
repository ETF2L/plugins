/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The command sm_etf2l_branding, and the same subcommand "branding" of
 * sm_etf2l, read with the getopt extension. Without a command it opens the
 * branding panels in game and lists the medals in the console:
 *
 *     sm_etf2l_branding medal add <look> [--style S] [--paint P] -- <x y z> <pitch yaw roll> <height>
 *     sm_etf2l_branding medal show <look> [--style S] [--paint P] -- <x y z> <pitch yaw roll> <height>
 *     sm_etf2l_branding medal list
 *     sm_etf2l_branding medal remove <number>
 *     sm_etf2l_branding reload
 *
 * Numbers that start with a dash need the "--" before them, as getopt
 * would read them as options otherwise. "medal add" saves the medal to the
 * map file at once, as the panels do; "medal show" places it for the
 * current map only, for a map's cfg or RCON, numbered s1, s2, ... Who may
 * run it follows the override sm_etf2l_branding, the config flag by
 * default.
 */

#if defined _etf2l_branding_commands_included
#endinput
#endif
#define _etf2l_branding_commands_included

#include <getopt>
#include <etf2l-branding/catalog>
#include <etf2l-branding/medal>
#include <etf2l-branding/store>
#include <etf2l-branding/editor>

#define COMMAND_NAME "sm_etf2l_branding"
#define COMMAND_WORD_LENGTH 16
#define LIST_LINE_LENGTH 256

// The specs of sm_etf2l_branding and of the subcommand "branding" of
// sm_etf2l: the same declarations under two names.
static GetoptSpec s_Spec;
static GetoptSpec s_SubSpec;

/**
 * Declares and registers sm_etf2l_branding.
 */
void Commands_Init() {
	s_Spec = DeclareCommands(new GetoptSpec(COMMAND_NAME));
	s_SubSpec = DeclareCommands(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegAdminCmd(COMMAND_NAME, Command_Branding, EDITOR_FLAGS,
	            "sm_etf2l_branding [medal add|show|list|remove|reload] - places medals on the map; opens the menu "
	            ... "in game");
}

static GetoptSpec DeclareCommands(GetoptSpec spec) {
	spec.Description(COMMAND_DESCRIPTION);
	GetoptLevel medal = spec.Command("medal").Description("The medals of the current map");
	medal.CommandRequired(true);

	GetoptLevel add = medal.Command("add").Description("Places a medal and saves it to the map file");
	DeclarePlacement(add);
	add.Example("A gold medal of 2012, 64 units tall, facing +y", "etf2l_sixs_placement_2012 --style gold -- "
	            ... "120 -340 260 0 90 0 64");
	add.Example("A painted BLU medal of 2014", "etf2l_2014_6v6_1st_place -s blu -p 5027 -- 0 0 128 0 180 0 50");

	GetoptLevel show = medal.Command("show").Description(
		"Places a medal for this map only, not saved: for a map's cfg or RCON; numbered s1, s2, ...");
	DeclarePlacement(show);
	show.Example("A gold medal of 2012 for this map", "etf2l_sixs_placement_2012 --style gold -- "
	             ... "120 -340 260 0 90 0 64");

	medal.Command("list").Description("Lists the medals, as the arguments of medal add or medal show");
	GetoptLevel remove = medal.Command("remove").Description("Removes a medal, an original with its mirror");
	remove.Arg("number").Required().Help("The medal's number, as medal list shows it: 3, or s2 for a shown medal");
	remove.Example("Medal 3", "3");
	remove.Example("The second shown medal", "s2");

	spec.Command("reload").Description("Reads the map file again; shown medals stay");
	spec.CommandRequired(false);
	spec.Validate();
	return spec;
}

// The options and args of medal add and medal show.
static void DeclarePlacement(GetoptLevel level) {
	level.Option("style|s", "string").Help("The style, such as gold, red or blu; the look's first without");
	level.Option("paint|p", "int").Default("0").Min(0).Help("A paint can's item number, such as 5027; 0 for none");
	level.Arg("look").Required().Help("The look, the model's file name, such as etf2l_2014_6v6_1st_place");
	level.Arg("x", "float").Required().Help("The visual centre's x");
	level.Arg("y", "float").Required().Help("The visual centre's y");
	level.Arg("z", "float").Required().Help("The visual centre's z");
	level.Arg("pitch", "float").Required().Help("Pitch of the upright medal, -360 to 360; 0 0 0 faces +x");
	level.Arg("yaw", "float").Required().Help("Yaw of the upright medal, -360 to 360");
	level.Arg("roll", "float").Required().Help("Roll of the upright medal, -360 to 360");
	level.Arg("height", "float").Required().MinFloat(MEDAL_HEIGHT_MIN).MaxFloat(MEDAL_HEIGHT_MAX)
		.Help("The height in game units");
}

static Action Command_Branding(int client, int args) {
	RunCommand(client, Getopt_ParseCommand(s_Spec, client), false);
	return Plugin_Handled;
}

/**
 * The subcommand "branding" of sm_etf2l.
 */
void Commands_OnBrandingSubcommand(int client, int args) {
	RunCommand(client, ETF2L_ParseCommand(s_SubSpec, client), true);
}

// Runs what a parsed command line asks for; null when getopt has answered
// already.
static void RunCommand(int client, GetoptResult opt, bool viaEtf2l) {
	if (opt == null) {
		return;
	}
	ETF2LAsker asker;
	ETF2L_AskerOfCommand(client, asker);
	char command[COMMAND_WORD_LENGTH];
	opt.GetCommand(command, sizeof(command));
	GetoptResult level = opt.Subcommand;
	delete opt;

	if (StrEqual(command, "medal")) {
		RunMedalCommand(asker, level);
	} else if (StrEqual(command, "reload")) {
		Editor_ReloadAndAnswer(asker);
	} else if (client != 0) {
		Menus_ShowKinds(client, viaEtf2l);
	} else {
		AnswerList(asker);
	}
	delete level;
}

static void RunMedalCommand(ETF2LAsker asker, GetoptResult level) {
	char command[COMMAND_WORD_LENGTH];
	level.GetCommand(command, sizeof(command));
	GetoptResult sublevel = level.Subcommand;
	if (StrEqual(command, "add") || StrEqual(command, "show")) {
		Place(asker, sublevel, StrEqual(command, "show"));
	} else if (StrEqual(command, "remove")) {
		char number[MEDAL_NUMBER_LENGTH];
		sublevel.GetString("number", number, sizeof(number));
		Remove(asker, number);
	} else {
		AnswerList(asker);
	}
	delete sublevel;
}

// ---------------------------------------------------------- add and show

// Places a medal: saved for medal add, shown for medal show.
static void Place(ETF2LAsker asker, GetoptResult opt, bool shown) {
	Medal medal;
	char error[256];
	if (!ParsePlacement(opt, shown, medal, error, sizeof(error))) {
		char escaped[sizeof(error) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(error, escaped, sizeof(escaped));
		ETF2L_Answer(asker, "{error}%t", shown ? "Not shown invalid" : "Not added", escaped);
		return;
	}
	if (!Editor_Apply(asker, medal)) {
		return;
	}
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(medal.id, number, sizeof(number));
	ETF2L_Answer(asker, "%t", shown ? "Shown" : "Added", number);
}

static bool ParsePlacement(GetoptResult opt, bool shown, Medal medal, char[] error, int errorLength) {
	char look[LOOK_KEY_LENGTH];
	opt.GetString("look", look, sizeof(look));
	int lookIndex;
	if (!Medal_ParseLook(look, lookIndex, error, errorLength)) {
		return false;
	}
	Medal_Init(medal, Store_NewId(shown), lookIndex);
	char style[STYLE_KEY_LENGTH];
	opt.GetString("style", style, sizeof(style));
	if (!Medal_ParseStyle(lookIndex, style, medal.style, error, errorLength)) {
		return false;
	}
	medal.origin[0] = opt.GetFloat("x");
	medal.origin[1] = opt.GetFloat("y");
	medal.origin[2] = opt.GetFloat("z");
	medal.angles[0] = opt.GetFloat("pitch");
	medal.angles[1] = opt.GetFloat("yaw");
	medal.angles[2] = opt.GetFloat("roll");
	medal.height = opt.GetFloat("height");
	medal.paint = opt.GetInt("paint");
	return Medal_CheckOrigin(medal.origin, error, errorLength) && Medal_CheckAngles(medal.angles, error, errorLength)
		&& Medal_CheckPaint(lookIndex, medal.paint, error, errorLength);
}

// ---------------------------------------------------------------- remove

static void Remove(ETF2LAsker asker, const char[] text) {
	int id;
	Medal medal;
	if (!Medal_ParseNumber(text, id) || !Store_Find(id, medal)) {
		char escaped[MEDAL_NUMBER_LENGTH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(text, escaped, sizeof(escaped));
		ETF2L_Answer(asker, "{error}%t", "No such medal", escaped);
		return;
	}
	int mirrorId = Store_MirrorOf(id);
	if (!Editor_Delete(asker, id)) {
		return;
	}
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(id, number, sizeof(number));
	if (mirrorId == NO_MEDAL) {
		ETF2L_Answer(asker, "%t", "Deleted", number);
		return;
	}
	char mirrorNumber[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(mirrorId, mirrorNumber, sizeof(mirrorNumber));
	ETF2L_Answer(asker, "%t", "Deleted with mirror", number, mirrorNumber);
}

// ------------------------------------------------------------------ list

// Every medal as a line, the saved ones first, then the shown ones under a
// heading of their own: an original as the arguments of medal add or
// medal show, a mirror with its original.
static void AnswerList(ETF2LAsker asker) {
	if (!ETF2L_BeginAnswer(asker)) {
		return;
	}
	char map[PLATFORM_MAX_PATH];
	GetCurrentMap(map, sizeof(map));
	GetMapDisplayName(map, map, sizeof(map));
	int shown = Store_CountShown();
	char heading[LIST_LINE_LENGTH];
	FormatEx(heading, sizeof(heading), "%t", "List heading", map, Store_Count() - shown);
	ArrayList lines = ListLines(false);
	ETF2L_AnswerLines(asker, heading, lines);
	delete lines;
	if (shown == 0) {
		return;
	}
	ETF2L_BeginAnswer(asker);
	FormatEx(heading, sizeof(heading), "%t", "List shown heading", shown);
	lines = ListLines(true);
	ETF2L_AnswerLines(asker, heading, lines);
	delete lines;
}

// The lines of the saved or the shown medals, a list to delete.
static ArrayList ListLines(bool shown) {
	ArrayList lines = new ArrayList(ByteCountToCells(LIST_LINE_LENGTH));
	for (int index = 0; index < Store_Count(); index++) {
		Medal medal;
		Store_GetAt(index, medal);
		if (medal.shown != shown) {
			continue;
		}
		char line[LIST_LINE_LENGTH];
		ListLine(medal, line, sizeof(line));
		lines.PushString(line);
	}
	return lines;
}

static void ListLine(const Medal medal, char[] line, int maxlength) {
	char number[MEDAL_NUMBER_LENGTH];
	Medal_FormatNumber(medal.id, number, sizeof(number));
	if (Medal_IsMirror(medal)) {
		char original[MEDAL_NUMBER_LENGTH];
		Medal_FormatNumber(medal.mirrorOf, original, sizeof(original));
		FormatEx(line, maxlength, "%t", "List mirror line", number, original);
		return;
	}
	Look look;
	Catalog_GetLook(medal.look, look);
	Style style;
	Catalog_GetStyle(medal.style, style);
	char origin[VECTOR_TEXT_LENGTH];
	Numbers_FormatVector(medal.origin, origin, sizeof(origin));
	char angles[VECTOR_TEXT_LENGTH];
	Numbers_FormatVector(medal.angles, angles, sizeof(angles));
	char height[NUMBER_LENGTH];
	Numbers_Format(medal.height, height, sizeof(height));
	char arguments[LIST_LINE_LENGTH];
	FormatEx(arguments, sizeof(arguments), "%s --style %s --paint %d -- %s %s %s", look.key, style.key, medal.paint,
	         origin, angles, height);
	char escaped[LIST_LINE_LENGTH];
	ETF2L_Escape(arguments, escaped, sizeof(escaped));
	FormatEx(line, maxlength, "#%s: %s", number, escaped);
}
