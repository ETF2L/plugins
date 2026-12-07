/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L SourceTV: records SourceTV demos of tournament matches and uploads
 * them to demos.tf. Combines F2's recordstv
 * (https://github.com/F2/F2s-sourcemod-plugins) and the demos.tf uploader by
 * Icewind and sappho.io (https://demos.tf).
 *
 * A match recording starts when the first round of a match starts and stops
 * when the match ends; it is uploaded when the match ended at game over, or
 * midgame with enough rounds played. The etf2l-tournament-state plugin tells when;
 * this file passes its forwards on to recording.inc, mapchange.inc and
 * uploads.inc, whose automatic uploads wait until no match runs.
 * Admins record manually and upload any demo in the record path
 * (commands.inc, menu.inc).
 *
 * With the smarchive extension it compresses a demo after its upload, in
 * the format of sm_etf2l_sourcetv_compress_format (compress.inc).
 *
 * When tf2-demo-add-data's demoadddata extension rewrites a stopped demo to
 * put events in (stv-director's cut), the upload and the deletion of a
 * discarded demo wait for it (rewrites.inc, waiting.inc).
 *
 * It also holds back a changelevel during or after a match until SourceTV's
 * viewers saw the end (F2's waitforstv, mapchange.inc), unless the SourceTV
 * Manager extension tells that nobody watches, and reloads the map
 * of an empty server when SourceTV is enabled without its bot (F2's
 * fixstvslot, slot.inc).
 *
 * sm_etf2l_sourcetv and its short form sm_record are read with the getopt
 * extension; in game without a command they open the SourceTV menu. While
 * the etf2l plugin runs, the same is its subcommand "sourcetv" and an
 * entry of its menu; this plugin does not need it.
 *
 * Other plugins read its state and run the command's actions through the
 * natives of etf2l-sourcetv.inc (natives.inc).
 */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <SteamWorks>
#include <getopt>
#include <etf2l-tournament-state>
#undef REQUIRE_EXTENSIONS
#include <smarchive>
#include <demo-add-data>
#include <sourcetvmanager>
#define REQUIRE_EXTENSIONS
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-sourcetv/names>
#include <etf2l-sourcetv/rewrites>
#include <etf2l-sourcetv>

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

public Plugin myinfo = {
	name = "ETF2L SourceTV",
	author = "ETF2L Contributors, davenonymous, F2, Icewind, sappho.io",
	description = "Records SourceTV demos of matches and uploads them to demos.tf",
	version = PLUGIN_VERSION,
	url = "https://github.com/davenonymous"
};

ConVar g_CvarPath = null;
ConVar g_CvarFilename = null;
ConVar g_CvarManualFilename = null;
ConVar g_CvarStopDelay = null;
ConVar g_CvarMinRounds = null;
ConVar g_CvarMinFootage = null;
ConVar g_CvarListMax = null;
ConVar g_CvarApiKey = null;
ConVar g_CvarApiUrl = null;
ConVar g_CvarUploadDelay = null;
ConVar g_CvarUploadTimeout = null;
ConVar g_CvarRewriteTimeout = null;
ConVar g_CvarCompress = null;
ConVar g_CvarCompressFormat = null;
ConVar g_CvarCompressLevel = null;
ConVar g_CvarCompressKeep = null;
ConVar g_CvarWaitMapChange = null;
ConVar g_CvarCountViewers = null;
ConVar g_CvarFixSlot = null;
ConVar g_CvarRedTeamName = null;
ConVar g_CvarBlueTeamName = null;
ConVar g_CvarTvEnable = null;
ConVar g_CvarTvDelay = null;
ConVar g_CvarTvDelayMapChangeProtect = null;

// The owner of the temp files, in their mark (etf2l-common/tempfiles.inc).
#define TEMP_OWNER "etf2l-sourcetv"
#define MENU_ENTRY_ID "sourcetv"
#define MENU_ENTRY_ORDER 50

#include <etf2l-common/tempfiles>
#include <etf2l-sourcetv/messages>
#include <etf2l-sourcetv/owncommands>
#include <etf2l-sourcetv/recording>
#include <etf2l-sourcetv/hint>
#include <etf2l-sourcetv/mapchange>
#include <etf2l-sourcetv/slot>
#include <etf2l-sourcetv/demos>
#include <etf2l-sourcetv/uploadstate>
#include <etf2l-sourcetv/demostf>
#include <etf2l-sourcetv/uploads>
#include <etf2l-sourcetv/waiting>
#include <etf2l-sourcetv/compress>
#include <etf2l-sourcetv/actions>
#include <etf2l-sourcetv/status>
#include <etf2l-sourcetv/commands>
#include <etf2l-sourcetv/menu>
#include <etf2l-sourcetv/natives>

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int errorLength) {
	RegPluginLibrary("etf2l-sourcetv");
	Natives_Register();
	return APLRes_Success;
}

public void OnPluginStart() {
	LoadTranslations("etf2l-sourcetv.phrases");
	ETF2L_SetTag("SourceTV");
	CreateConVars();
	g_CvarPath.AddChangeHook(OnRecordPathChanged);
	g_CvarFilename.AddChangeHook(OnFilenameTemplateChanged);
	g_CvarManualFilename.AddChangeHook(OnFilenameTemplateChanged);
	g_CvarCompressFormat.AddChangeHook(OnCompressFormatChanged);
	RestoreInvalidCvars();
	AutoExecConfig(true, "etf2l-sourcetv");

	g_CvarRedTeamName = FindConVar("mp_tournament_redteamname");
	g_CvarBlueTeamName = FindConVar("mp_tournament_blueteamname");
	g_CvarTvEnable = FindConVar("tv_enable");
	g_CvarTvDelay = FindConVar("tv_delay");
	g_CvarTvDelayMapChangeProtect = FindConVar("tv_delaymapchange_protect");

	OwnCommands_Init();
	Recording_Init();
	MapChange_Init();
	Slot_Init();
	Uploads_Init();
	Waiting_Init();
	Commands_Init();
}

// The plugin's cvars, in the order of its config file.
static void CreateConVars() {
	CreateConVar("sm_etf2l_sourcetv_version", PLUGIN_VERSION, "ETF2L SourceTV version",
	             FCVAR_NOTIFY | FCVAR_DONTRECORD);
	CreateRecordingConVars();
	CreateUploadConVars();
	CreateCompressionConVars();
	CreateMapChangeConVars();
}

static void CreateRecordingConVars() {
	g_CvarPath = CreateConVar("sm_etf2l_sourcetv_path", "demos",
	                          "Directory of the demos, relative to the game directory.\n" ...
	                          "Takes the placeholders of sm_etf2l_sourcetv_filename, " ...
	                          "but not in its first directory.");
	g_CvarFilename = CreateConVar("sm_etf2l_sourcetv_filename", "match-#Y#m#d-#H#M#S-#map",
	                              "Name of match demos, without .dem.\n" ...
	                              "Placeholders: #Y year, #m month, #d day, #H hour, #M minute, #S second, " ...
	                              "#map map, #red and #blue team names.");
	g_CvarManualFilename = CreateConVar("sm_etf2l_sourcetv_manual_filename", "manual-#Y#m#d-#H#M#S-#map",
	                                    "Name of manual demos, without .dem. " ...
	                                    "Placeholders as in sm_etf2l_sourcetv_filename.");
	g_CvarStopDelay = CreateConVar("sm_etf2l_sourcetv_stop_delay", "5",
	                               "Seconds the recording goes on after game over.", _, true, 0.0);
	g_CvarMinRounds = CreateConVar("sm_etf2l_sourcetv_min_rounds", "1",
	                               "Rounds a match ended midgame must have played to be uploaded.", _, true, 0.0);
	g_CvarMinFootage = CreateConVar("sm_etf2l_sourcetv_min_footage", "60",
	                                "Seconds of footage a demo of a reset match must have to be kept.", _, true, 0.0);
	g_CvarListMax = CreateConVar("sm_etf2l_sourcetv_list_max", "20",
	                             "Demos the list and the menus show.", _, true, 1.0);
}

static void CreateUploadConVars() {
	g_CvarApiKey = CreateConVar("sm_etf2l_sourcetv_demostf_apikey", "", "API key for demos.tf.", FCVAR_PROTECTED);
	g_CvarApiUrl = CreateConVar("sm_etf2l_sourcetv_demostf_url", "https://demos.tf", "Base URL of demos.tf.");
	g_CvarUploadDelay = CreateConVar("sm_etf2l_sourcetv_upload_delay", "3",
	                                 "Seconds between the end of a recording and its upload.", _, true, 0.0);
	g_CvarUploadTimeout = CreateConVar("sm_etf2l_sourcetv_upload_timeout", "300",
	                                   "Seconds an upload may take in total.", _, true, 1.0);
	g_CvarRewriteTimeout = CreateConVar("sm_etf2l_sourcetv_rewrite_timeout", "30",
	                                    "Seconds an upload or the deletion of a discarded demo waits for " ...
	                                    "demoadddata's rewrite of the stopped demo (which puts events in), " ...
	                                    "then goes on with the demo as it is; 0 does not wait.",
	                                    _, true, 0.0);
}

static void CreateCompressionConVars() {
	g_CvarCompress = CreateConVar("sm_etf2l_sourcetv_compress", "1",
	                              "Compress a demo after its upload (needs the smarchive extension).",
	                              _, true, 0.0, true, 1.0);
	g_CvarCompressFormat = CreateConVar("sm_etf2l_sourcetv_compress_format", "bzip2",
	                                    "Format of the compression: bzip2 (.dem.bz2), gzip (.dem.gz), " ...
	                                    "xz (.dem.xz), zstd (.dem.zst), lz4 (.dem.lz4) or brotli (.dem.br).");
	g_CvarCompressLevel = CreateConVar("sm_etf2l_sourcetv_compress_level", "9",
	                                   "Level of the compression, clamped to the format's range: " ...
	                                   "bzip2 and gzip 1 to 9, xz 0 to 9, zstd 1 to 22, lz4 1 to 12, " ...
	                                   "brotli 0 to 11.",
	                                   _, true, 0.0, true, 22.0);
	g_CvarCompressKeep = CreateConVar("sm_etf2l_sourcetv_compress_keep", "0",
	                                  "Keep the .dem next to its compressed demo.", _, true, 0.0, true, 1.0);
}

static void CreateMapChangeConVars() {
	g_CvarWaitMapChange = CreateConVar("sm_etf2l_sourcetv_wait_mapchange", "1",
	                                   "Hold back a changelevel during or after a match until SourceTV's " ...
	                                   "viewers saw the end.\n" ...
	                                   "Forces tv_delaymapchange_protect to 0 while on.",
	                                   _, true, 0.0, true, 1.0);
	g_CvarCountViewers = CreateConVar("sm_etf2l_sourcetv_count_viewers", "1",
	                                  "Hold back a changelevel only while someone watches SourceTV " ...
	                                  "(a relay counts as a viewer).\n" ...
	                                  "Needs the SourceTV Manager extension; without it the changelevel " ...
	                                  "is always held back.",
	                                  _, true, 0.0, true, 1.0);
	g_CvarFixSlot = CreateConVar("sm_etf2l_sourcetv_fix_slot", "1",
	                             "Reload the map of an empty server when tv_enable turns on, " ...
	                             "so the SourceTV bot joins.",
	                             _, true, 0.0, true, 1.0);
}

public void OnConfigsExecuted() {
	Compress_NoteIfUnavailable();
}

// The path and the file name templates go into tv_record's argument; a
// value that would break out of it, or list the whole game directory, is
// refused and the old one kept.
public void OnFilenameTemplateChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	if (IsValidFileNameTemplate(newValue)) {
		return;
	}
	char name[64];
	cvar.GetName(name, sizeof(name));
	char shownOldValue[SHOWN_PATH_LENGTH];
	ETF2L_Escape(oldValue, shownOldValue, sizeof(shownOldValue));
	ETF2L_LogWarning("%s must not be empty, start with a dot or contain slashes, quotes, semicolons or control "
	                 ... "characters, keeping \"%s\"", name, shownOldValue);
	cvar.SetString(oldValue);
}

public void OnRecordPathChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	RecordPathFault fault = RecordPathFaultOf(newValue);
	if (fault == RecordPathFault_None) {
		return;
	}
	char problem[96];
	DescribeRecordPathFault(fault, problem, sizeof(problem));
	char shownOldValue[SHOWN_PATH_LENGTH];
	ETF2L_Escape(oldValue, shownOldValue, sizeof(shownOldValue));
	ETF2L_LogWarning("sm_etf2l_sourcetv_path %s, keeping \"%s\"", problem, shownOldValue);
	cvar.SetString(oldValue);
}

static void DescribeRecordPathFault(RecordPathFault fault, char[] problem, int maxlength) {
	if (fault == RecordPathFault_CommandCharacter) {
		strcopy(problem, maxlength, "must not contain quotes, semicolons or control characters");
		return;
	}
	strcopy(problem, maxlength, "must not have a placeholder in its first directory");
}

// A plugin reload keeps the cvars' values, which may have been set while no
// change hook ran; an invalid one goes back to its default.
static void RestoreInvalidCvars() {
	char value[PLATFORM_MAX_PATH];
	g_CvarPath.GetString(value, sizeof(value));
	if (RecordPathFaultOf(value) != RecordPathFault_None) {
		char shownValue[SHOWN_PATH_LENGTH];
		ETF2L_Escape(value, shownValue, sizeof(shownValue));
		ETF2L_LogWarning("sm_etf2l_sourcetv_path \"%s\" is invalid, restoring its default", shownValue);
		g_CvarPath.RestoreDefault();
	}
	RestoreInvalidTemplate(g_CvarFilename);
	RestoreInvalidTemplate(g_CvarManualFilename);
	char format[64];
	g_CvarCompressFormat.GetString(format, sizeof(format));
	if (DemoCodecByName(format) == DemoCodec_None) {
		char shownFormat[sizeof(format) + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(format, shownFormat, sizeof(shownFormat));
		ETF2L_LogWarning("sm_etf2l_sourcetv_compress_format \"%s\" is no format, restoring its default",
		                 shownFormat);
		g_CvarCompressFormat.RestoreDefault();
	}
}

static void RestoreInvalidTemplate(ConVar cvar) {
	char value[PLATFORM_MAX_PATH];
	cvar.GetString(value, sizeof(value));
	if (IsValidFileNameTemplate(value)) {
		return;
	}
	char name[64];
	cvar.GetName(name, sizeof(name));
	char shownValue[SHOWN_PATH_LENGTH];
	ETF2L_Escape(value, shownValue, sizeof(shownValue));
	ETF2L_LogWarning("%s \"%s\" is invalid, restoring its default", name, shownValue);
	cvar.RestoreDefault();
}

public void OnMapStart() {
	OwnCommands_OnMapStart();
	Recording_OnMapStart();
	MapChange_OnMapStart();
	Hint_OnMapStart();
}

public void OnMapEnd() {
	MapChange_OnMapEnd();
	Hint_OnMapEnd();
	Recording_OnMapEnd();
}

// ------------------------------------------------- etf2l-tournament-state

public void ETF2LTournament_OnStart() {
	MapChange_OnMatchStart();
}

public void ETF2LTournament_OnRoundStart(int round, bool isFirst) {
	if (isFirst) {
		Recording_OnFirstRoundStart();
	}
}

public void ETF2LTournament_OnReset() {
	MapChange_OnMatchOver();
	Recording_OnMatchReset();
	Uploads_OnMatchOver();
}

public void ETF2LTournament_OnEnd(bool endedMidgame) {
	MapChange_OnMatchOver();
	Recording_OnMatchEnd(endedMidgame);
	Uploads_OnMatchOver();
}

// --------------------------------------------------------------- clients

public void OnClientPostAdminCheck(int client) {
	Hint_OnClientPostAdminCheck(client);
}

public void OnClientDisconnect(int client) {
	Menu_OnClientDisconnect(client);
}

// ------------------------------------------------------------ etf2l plugin

// The etf2l plugin forgets its registrations when it is reloaded, and this
// plugin runs without it.
public void OnAllPluginsLoaded() {
	if (LibraryExists("etf2l")) {
		RegisterWithEtf2l();
	}
}

public void OnLibraryAdded(const char[] name) {
	if (StrEqual(name, "etf2l")) {
		RegisterWithEtf2l();
	}
}

static void RegisterWithEtf2l() {
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Commands_OnSourceTVSubcommand, COMMAND_DESCRIPTION);
	ETF2L_AddMenuEntry(MENU_ENTRY_ID, "SourceTV", Menu_OnSelect, MENU_ENTRY_ORDER, 0, Menu_OnDisplay);
}

static void Menu_OnDisplay(int client, const char[] id, char[] label, int maxlength) {
	FormatEx(label, maxlength, "%T", "Menu entry", client);
}

static void Menu_OnSelect(int client, const char[] id) {
	Menu_ShowSourceTV(client, true);
}
