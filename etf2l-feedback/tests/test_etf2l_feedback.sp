/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l-feedback plugin with the real etf2l plugin,
 * without etf2l-api, etf2l-tournament-state and smcrypto: the report is
 * written at once, its files have no SHA-256 and the other plugins' state is
 * "not loaded". The report is read from the server console and from its
 * file in logs/.
 *
 * Not tested: the SHA-256 of the files with smcrypto, the state of
 * etf2l-api and etf2l-tournament-state while they run, the game's version
 * (smrunner has no "version" command) and a plugin that failed to load.
 *
 * This file sets the tests up; the tests are in test_etf2l_feedback/, one
 * Test_ function each, a file per topic.
 */

#include <sourcemod>
#include <smrunner>

#pragma semicolon 1
#pragma newdecls required
#pragma dynamic 65536

#define REPORT_LENGTH 32768
#define LINE_LENGTH 1024
// Frames enough for the report, which is written on the frame after the command.
#define WRITE_FRAMES 2

// ------------------------------------------------------------------ setup

// Cvars as other ETF2L plugins have them: a protected one with a value, a
// protected empty one and the demos.tf key without the flag.
public void OnPluginStart() {
	CreateConVar("sm_etf2l_test_secret", "hunter2", "a protected cvar", FCVAR_PROTECTED);
	CreateConVar("sm_etf2l_test_empty", "", "a protected empty cvar", FCVAR_PROTECTED);
	CreateConVar("sm_etf2l_sourcetv_demostf_apikey", "a1b2c3", "a secret without the flag");
	CreateConVar("sm_etf2l_test_plain", "cp_sunshine", "a plain cvar");
}

// ---------------------------------------------------------------- helpers

// The text of the newest report file in logs/; false when there is none.
bool ReadReportFile(char[] text, int maxlength) {
	char directory[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, directory, sizeof(directory), "logs");
	DirectoryListing files = OpenDirectory(directory);
	if (files == null) {
		return false;
	}
	char newest[PLATFORM_MAX_PATH];
	char name[PLATFORM_MAX_PATH];
	FileType type;
	while (files.GetNext(name, sizeof(name), type)) {
		if (type == FileType_File && StrContains(name, "etf2l_feedback_") == 0 && strcmp(name, newest) > 0) {
			strcopy(newest, sizeof(newest), name);
		}
	}
	delete files;
	if (newest[0] == '\0') {
		return false;
	}
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "%s/%s", directory, newest);
	File file = OpenFile(path, "r");
	int length = file.ReadString(text, maxlength, -1);
	delete file;
	text[length < 0 ? 0 : length] = '\0';
	return true;
}

// Appends lines to today's shared ETF2L log.
void AppendToSharedLog(int count) {
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "logs/etf2l_%s.log", date);
	File file = OpenFile(path, "a");
	for (int i = 1; i <= count; i++) {
		file.WriteLine("test entry %03d", i);
	}
	delete file;
}

// A client with the flags, given after its connect.
int ConnectAdmin(const char[] name, int flags) {
	int client = Runner.ConnectClient(name);
	SetUserFlagBits(client, flags);
	return client;
}

#include "test_etf2l_feedback/report.inc"
#include "test_etf2l_feedback/commands.inc"
