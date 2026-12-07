/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The command sm_etf2l_maps, and the same subcommand "maps" of sm_etf2l,
 * read with the getopt extension: the menu, or the pools in the server
 * console; download and cancel for admins.
 */

#if defined _etf2l_maps_commands_included
#endinput
#endif
#define _etf2l_maps_commands_included

#include <getopt>

// The specs of sm_etf2l_maps and of the subcommand "maps" of sm_etf2l.
static GetoptSpec s_Spec;
static GetoptSpec s_SubSpec;

/**
 * Declares and registers the command.
 */
void Commands_Init() {
	s_Spec = DeclareCommand(new GetoptSpec(COMMAND_NAME));
	s_SubSpec = DeclareCommand(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegConsoleCmd(COMMAND_NAME, Command_Maps,
	              "sm_etf2l_maps [download <map>... [--force] | cancel] - the maps of ETF2L's competitions; admins change to one or download");
}

static GetoptSpec DeclareCommand(GetoptSpec spec) {
	spec.Description(COMMAND_DESCRIPTION);

	GetoptLevel download = spec.Command("download");
	download.Description("Downloads maps from the fast download server, one after the other (changemap flag)");
	download.Arg("map").Multiple().Required().Help("The maps, such as cp_process_f12");
	download.Option("force|f", "flag").Help("Download a map the server has again, replacing its file");
	download.Example("Two maps", "cp_process_f12 koth_product_final");

	spec.Command("cancel").Description("Cancels the running and the queued map downloads (changemap flag)");
	// Without a command: the menu, or the maps in the server console.
	spec.CommandRequired(false);
	spec.Validate();
	return spec;
}

static Action Command_Maps(int client, int args) {
	RunMaps(client, Getopt_ParseCommand(s_Spec, client));
	return Plugin_Handled;
}

/**
 * The subcommand "maps" of sm_etf2l.
 */
void Commands_OnMapsSubcommand(int client, int args) {
	RunMaps(client, ETF2L_ParseCommand(s_SubSpec, client));
}

// Takes the result of a parse, null when getopt has answered already.
static void RunMaps(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	char command[16];
	opt.GetCommand(command, sizeof(command));
	GetoptResult level = opt.Subcommand;
	delete opt;

	if (StrEqual(command, "download")) {
		RunDownload(client, level);
	} else if (StrEqual(command, "cancel")) {
		Requests_CancelDownloads(client);
	} else if (client == 0) {
		ReplyPools();
	} else {
		Menus_Open(client, false);
	}
	delete level;
}

static void RunDownload(int client, GetoptResult level) {
	if (!Requests_IsDownloadAllowed(client)) {
		return;
	}
	bool isForced = level.GetBool("force");
	int queued = 0;
	for (int i = 0; i < level.Count("map"); i++) {
		// One cell more than a valid name tells a longer one apart.
		char map[MAP_NAME_LENGTH + 1];
		level.GetStringAt("map", i, map, sizeof(map));
		if (!MapFiles_IsValidName(map)) {
			Requests_TellMap(client, "{error}", "ETF2L maps: Invalid map name", map);
			continue;
		}
		MapAvailability availability;
		Availability_Find(map, availability);
		if (!isForced && availability.IsOnServer()) {
			Requests_TellMap(client, "{warning}", "ETF2L maps: Already on server", map);
			continue;
		}
		if (Requests_Download(client, map, isForced) != 0) {
			queued++;
		}
	}
	if (queued > 0 && client != 0) {
		Progress_Watch(client, MenuReturn_Nothing);
	}
}

/** Lists every pool with maps in the server console, or says why there are none and starts a load. */
static void ReplyPools() {
	if (!Pools_IsLoaded()) {
		bool isLoading = Loader_IsLoading();
		ETF2L_Reply(0, isLoading ? "{muted}%t" : "{warning}%t",
		            isLoading ? "ETF2L maps: Loading" : "ETF2L maps: No pools");
		LoadPools();
		return;
	}

	MapGroup homeGroup;
	bool hasHomeGroup = Pools_FindHomeTeamGroup(homeGroup);
	bool hasListed = false;
	for (MapGroup group; group < MapGroup_Count; group++) {
		MapPool pool;
		Pools_Get(group, pool);
		if (pool.maps.Length > 0 && (!hasHomeGroup || group == homeGroup)) {
			ReplyPool(group, pool);
			hasListed = true;
		}
	}
	if (!hasListed) {
		ETF2L_Reply(0, "{warning}%t", "ETF2L maps: No maps");
	}
}

/** Lists a pool in the server console: the group, its competitions, its maps. */
static void ReplyPool(MapGroup group, MapPool pool) {
	char groupName[32];
	Pools_FormatGroupName(group, LANG_SERVER, groupName, sizeof(groupName));
	ArrayList maps = pool.maps;
	ETF2L_Reply(0, "%t", "ETF2L maps: Console group", groupName, maps.Length);
	// no critic (ProhibitRawOutput) - rows under the heading, without the prefix

	ArrayList competitions = pool.competitions;
	for (int i = 0; i < competitions.Length; i++) {
		char competition[COMPETITION_NAME_LENGTH];
		competitions.GetString(i, competition, sizeof(competition));
		ReplyToCommand(0, "  %T", pool.fromArchive ? "ETF2L maps: Console competition archived" :
		               "ETF2L maps: Console competition",
		               LANG_SERVER, competition);
	}

	for (int i = 0; i < maps.Length; i++) {
		char map[MAP_NAME_LENGTH];
		maps.GetString(i, map, sizeof(map));
		MapAvailability availability;
		Availability_Find(map, availability);
		if (!availability.IsOnServer()) {
			ReplyToCommand(0, "  %s %T", map, "ETF2L maps: Not on server", LANG_SERVER);
		} else if (availability.standing == MapStanding_Current) {
			ReplyToCommand(0, "  %s %T", map, "ETF2L maps: Current map", LANG_SERVER);
		} else {
			ReplyToCommand(0, "  %s", map);
		}
	}
}
