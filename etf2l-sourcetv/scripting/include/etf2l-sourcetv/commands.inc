/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm_etf2l_sourcetv, its short form sm_record and the subcommand "sourcetv"
 * of sm_etf2l, read with the getopt extension: the same commands under
 * three names. Without a command a player gets the SourceTV menu, the
 * server console the status. Everyone may see the status; the rest needs
 * the changemap flag or the admin override sm_etf2l_sourcetv_admin.
 */

#if defined _etf2l_sourcetv_commands_included
#endinput
#endif
#define _etf2l_sourcetv_commands_included

#define COMMAND_NAME "sm_etf2l_sourcetv"
#define SHORT_COMMAND_NAME "sm_record"
#define SUBCOMMAND_NAME "sourcetv"
#define COMMAND_USAGE \
	"[status|start|stop|list|upload [demo]|setuploaded <demo|--all>|setnotuploaded <demo>|mapchange <cancel|now>]"
#define COMMAND_DESCRIPTION "SourceTV demos: the recording, manual recordings, demos.tf uploads and the map change wait"
#define MENU_ENTRY_ID "sourcetv"
#define MENU_ENTRY_ORDER 50

GetoptSpec g_spec;
GetoptSpec g_shortSpec;
GetoptSpec g_subSpec;

void Commands_Init() {
	g_spec = DeclareCommands(new GetoptSpec(COMMAND_NAME));
	g_shortSpec = DeclareCommands(new GetoptSpec(SHORT_COMMAND_NAME));
	g_subSpec = DeclareCommands(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegConsoleCmd(COMMAND_NAME, Command_SourceTV, "sm_etf2l_sourcetv " ... COMMAND_USAGE ... " - SourceTV demos");
	RegConsoleCmd(SHORT_COMMAND_NAME, Command_Record, "sm_record " ... COMMAND_USAGE ... " - SourceTV demos");
}

GetoptSpec DeclareCommands(GetoptSpec spec) {
	spec.Description(COMMAND_DESCRIPTION);
	spec.Command("status").Description(
		"The demo being recorded or the last one, and a map change waiting for SourceTV; the default in the console");
	spec.Command("start").Description("Starts a manual recording (changemap flag)");
	spec.Command("stop").Description(
		"Stops the manual recording; match recordings stop with the match (changemap flag)");
	spec.Command("list").Description(
		"The newest demos, uploaded ones with their URL; in game a menu to upload from (changemap flag)");

	GetoptLevel upload = spec.Command("upload");
	upload.Description(
		"Uploads a demo to demos.tf; without one, in game a menu of the demos left to upload (changemap flag)");
	upload.Arg("demo").Help("The demo's number in the list or its name, with or without directory and .dem");
	upload.Example("The newest demo", "1");
	upload.Example("A demo by its name", "match-20261116-201500-cp_process_f12");

	GetoptLevel setUploaded = spec.Command("setuploaded");
	setUploaded.Description(
		"Sets a demo as uploaded without uploading it, so it leaves the upload menu (changemap flag)");
	setUploaded.Arg("demo").Help("The demo's number in the list or its name, with or without directory and .dem");
	setUploaded.Option("all|a", "flag").Help("Every demo not uploaded yet, also beyond the list");
	setUploaded.Example("Every old demo", "--all");

	GetoptLevel setNotUploaded = spec.Command("setnotuploaded");
	setNotUploaded.Description("Forgets a demo's upload, so it can be uploaded again (changemap flag)");
	setNotUploaded.Arg("demo").Required().Help(
		"The demo's number in the list or its name, with or without directory and .dem");

	GetoptLevel mapChange = spec.Command("mapchange");
	mapChange.Description("Ends the map change waiting for SourceTV (changemap flag)");
	mapChange.Command("cancel").Description("Cancels the map change");
	mapChange.Command("now").Description("Changes the map now");

	spec.CommandRequired(false);
	spec.Validate();
	return spec;
}

public Action Command_SourceTV(int client, int args) {
	RunCommand(client, Getopt_ParseCommand(g_spec, client), false);
	return Plugin_Handled;
}

public Action Command_Record(int client, int args) {
	RunCommand(client, Getopt_ParseCommand(g_shortSpec, client), false);
	return Plugin_Handled;
}

void Subcommand_SourceTV(int client, int args) {
	RunCommand(client, ETF2L_ParseCommand(g_subSpec, client), true);
}

// Runs what a parsed command line asks for; null when getopt has answered
// already. viaEtf2l: the menu goes back to the menu of sm_etf2l.
void RunCommand(int client, GetoptResult opt, bool viaEtf2l) {
	if (opt == null) {
		return;
	}
	char command[16];
	opt.GetCommand(command, sizeof(command));
	GetoptResult level = opt.Subcommand;
	delete opt;

	if (command[0] == '\0') {
		if (client == 0) {
			ReplyStatus(client);
		} else {
			Menu_ShowSourceTV(client, viaEtf2l);
		}
	} else if (StrEqual(command, "status")) {
		ReplyStatus(client);
	} else if (StrEqual(command, "start")) {
		RecordStart(client);
	} else if (StrEqual(command, "stop")) {
		RecordStop(client);
	} else if (StrEqual(command, "list")) {
		RecordList(client);
	} else if (StrEqual(command, "upload")) {
		char argument[PLATFORM_MAX_PATH];
		level.GetString("demo", argument, sizeof(argument));
		RecordUpload(client, argument);
	} else if (StrEqual(command, "setuploaded")) {
		char argument[PLATFORM_MAX_PATH];
		level.GetString("demo", argument, sizeof(argument));
		RecordSetUploaded(client, argument, level.GetBool("all"));
	} else if (StrEqual(command, "setnotuploaded")) {
		char argument[PLATFORM_MAX_PATH];
		level.GetString("demo", argument, sizeof(argument));
		RecordSetNotUploaded(client, argument);
	} else if (StrEqual(command, "mapchange")) {
		char action[16];
		level.GetCommand(action, sizeof(action));
		RecordMapChange(client, StrEqual(action, "now"));
	}
	delete level;
}

// -----------------------------------------------------------------------
// The commands
// -----------------------------------------------------------------------

// The status, a line each: the recording or the last demo, and a map change
// waiting for SourceTV.
void ReplyStatus(int client) {
	ArrayList lines = StatusLines(client);
	for (int i = 0; i < lines.Length; i++) {
		char line[STATUS_LINE_LENGTH];
		lines.GetString(i, line, sizeof(line));
		Reply(client, "%s", line);
	}
	delete lines;
}

void RecordStart(int client) {
	if (!IsRecordAdmin(client)) {
		Reply(client, "{error}%t", "No access start");
		return;
	}
	TellActionResult(client, Action_Start(client), false);
}

void RecordStop(int client) {
	if (!IsRecordAdmin(client)) {
		Reply(client, "{error}%t", "No access stop");
		return;
	}
	TellActionResult(client, Action_Stop(), false);
}

void RecordList(int client) {
	if (!IsRecordAdmin(client)) {
		Reply(client, "{error}%t", "No access list");
		return;
	}
	if (client == 0) {
		PrintDemoList();
		return;
	}
	Menu_ShowDemosFromCommand(client, false);
}

void RecordUpload(int client, const char[] argument) {
	if (!IsRecordAdmin(client)) {
		Reply(client, "{error}%t", "No access upload");
		return;
	}
	if (argument[0] == '\0') {
		if (client == 0) {
			PrintDemoList();
		} else {
			Menu_ShowDemosFromCommand(client, true);
		}
		return;
	}

	ListedDemo demo;
	TellResult(client, Action_Upload(argument, demo), argument, demo, false);
}

void RecordSetUploaded(int client, const char[] argument, bool all) {
	if (!IsRecordAdmin(client)) {
		Reply(client, "{error}%t", "No access set uploaded");
		return;
	}
	bool hasDemo = argument[0] != '\0';
	if (all && hasDemo) {
		Reply(client, "{warning}%t", "Set uploaded demo and all");
		return;
	}
	if (all) {
		Reply(client, "{success}%t", "Set all uploaded", Action_SetAllUploaded());
		return;
	}
	if (!hasDemo) {
		Reply(client, "{warning}%t", "Set uploaded needs demo");
		return;
	}
	ListedDemo demo;
	TellSetResult(client, Action_SetUploaded(argument, demo), argument, demo, true, false);
}

void RecordSetNotUploaded(int client, const char[] argument) {
	if (!IsRecordAdmin(client)) {
		Reply(client, "{error}%t", "No access set not uploaded");
		return;
	}
	ListedDemo demo;
	TellSetResult(client, Action_SetNotUploaded(argument, demo), argument, demo, false, false);
}

void RecordMapChange(int client, bool now) {
	if (!IsRecordAdmin(client)) {
		Reply(client, "{error}%t", "No access mapchange");
		return;
	}
	TellActionResult(client, Action_EndMapChangeWait(now), false);
}

// The newest demos, numbered, in the server console.
void PrintDemoList() {
	ArrayList demos = ListDemos();
	int count = demos.Length < g_cvarListMax.IntValue ? demos.Length : g_cvarListMax.IntValue;
	if (count == 0) {
		ETF2L_PrintToServer("{muted}%t", "List empty");
	}

	ListedDemo demo;
	for (int i = 0; i < count; i++) {
		demos.GetArray(i, demo);
		char size[32];
		FormatFileSize(demo.file.size, size, sizeof(size));
		char date[32];
		FormatTime(date, sizeof(date), "%Y-%m-%d %H:%M", demo.file.modified);
		// An empty URL stays empty: the state tells an upload without one.
		char shownUrl[sizeof(demo.url) + ETF2L_ESCAPE_BYTES];
		if (demo.url[0] != '\0') {
			ETF2L_Escape(demo.url, shownUrl, sizeof(shownUrl));
		}
		char state[300];
		DescribeState(demo.state, shownUrl, LANG_SERVER, state, sizeof(state));
		char shownDemo[SHOWN_PATH_LENGTH];
		ETF2L_Escape(demo.file.path, shownDemo, sizeof(shownDemo));
		ETF2L_PrintToServer("%2d. %s (%s, %s) %s", i + 1, shownDemo, date, size, state);
	}
	delete demos;
}

// -----------------------------------------------------------------------
// The etf2l plugin
// -----------------------------------------------------------------------

void Commands_RegisterWithEtf2l() {
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Subcommand_SourceTV, COMMAND_DESCRIPTION);
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "SourceTV", Etf2lMenu_OnSelect, MENU_ENTRY_ORDER, 0, Etf2lMenu_OnDisplay);
}

void Etf2lMenu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu entry", client);
}

void Etf2lMenu_OnSelect(int client, const char[] id) {
	Menu_ShowSourceTV(client, true);
}
