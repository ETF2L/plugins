/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * ETF2L Feedback: writes a report about the server for bug reports, in
 * Markdown, to addons/sourcemod/logs/etf2l_feedback_<date>-<time>.txt and,
 * when the server console asked, to the server console: versions and
 * platform, the loaded plugins and running extensions (with the SHA-256 of
 * their files when the smcrypto extension runs), the plugins that failed to
 * load, the sm_etf2l_* cvars with protected ones masked, the state of the
 * etf2l, etf2l-tournament-state and etf2l-api plugins, and the last lines of
 * the shared ETF2L log and SourceMod's error log. docs/report.md documents
 * the report.
 *
 * sm_etf2l_feedback, for root admins, is read with the getopt extension;
 * when the etf2l plugin runs, which this plugin does not need, the same is
 * its subcommand "feedback".
 */

#include <sourcemod>
#include <getopt>
#undef REQUIRE_PLUGIN
#include <etf2l>
#include <etf2l-api>
#include <etf2l-tournament-state>
#define REQUIRE_PLUGIN

#undef REQUIRE_EXTENSIONS
#include <smcrypto>
#define REQUIRE_EXTENSIONS

#include <etf2l-common/serverinfo>

#pragma semicolon 1
#pragma newdecls required
// The captured console output and the report's lines are large locals.
#pragma dynamic 131072

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define PLUGIN_VERSION ETF2L_VERSION

public Plugin myinfo = {
	name = "ETF2L Feedback",
	author = "ETF2L Contributors, davenonymous",
	description = "Writes a report about the server for bug reports",
	version = PLUGIN_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

#define COMMAND_NAME "sm_etf2l_feedback"
#define SUBCOMMAND_NAME "feedback"
#define COMMAND_DESCRIPTION "Writes a report about the server for bug reports"

#include <etf2l-feedback/text>
#include <etf2l-feedback/sections>
#include <etf2l-feedback/hashes>
#include <etf2l-feedback/report>

GetoptSpec g_Spec;
GetoptSpec g_SubSpec;

public void OnPluginStart() {
	CreateConVar("sm_etf2l_feedback_version", PLUGIN_VERSION, "ETF2L Feedback version",
	             FCVAR_SPONLY | FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_DONTRECORD);
	LoadTranslations("etf2l-feedback.phrases");
	ETF2L_SetTag("Feedback");

	g_Spec = DeclareCommand(new GetoptSpec(COMMAND_NAME));
	g_SubSpec = DeclareCommand(ETF2L_CreateCommandSpec(SUBCOMMAND_NAME));
	RegAdminCmd(COMMAND_NAME, Command_Feedback, ADMFLAG_ROOT, "sm_etf2l_feedback - " ... COMMAND_DESCRIPTION);
}

static GetoptSpec DeclareCommand(GetoptSpec spec) {
	spec.Description(COMMAND_DESCRIPTION);
	spec.Option("no-hashes|n").Help("Leave out the SHA-256 of the files, which smcrypto computes");
	spec.Validate();
	return spec;
}

// The etf2l plugin forgets its subcommands when it is reloaded, and this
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

// Hashing jobs of an extension that is gone end without callbacks.
public void OnLibraryRemoved(const char[] name) {
	if (StrEqual(name, "smcrypto")) {
		Hashes_Abandon();
	}
}

static void RegisterWithEtf2l() {
	ETF2L_RegisterCommand(SUBCOMMAND_NAME, Subcommand_Feedback, COMMAND_DESCRIPTION, ADMFLAG_ROOT);
}

static Action Command_Feedback(int client, int args) {
	RunCommand(client, Getopt_ParseCommand(g_Spec, client));
	return Plugin_Handled;
}

static void Subcommand_Feedback(int client, int args) {
	RunCommand(client, ETF2L_ParseCommand(g_SubSpec, client));
}

// Takes the result of a parse, null when getopt has answered already.
static void RunCommand(int client, GetoptResult opt) {
	if (opt == null) {
		return;
	}
	bool withHashes = !opt.IsSet("no-hashes");
	delete opt;
	Report_Start(client, withHashes);
}
