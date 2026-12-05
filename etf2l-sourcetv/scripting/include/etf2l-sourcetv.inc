/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The API of the etf2l-sourcetv plugin for other plugins (library
 * "etf2l-sourcetv"): the recording, the demos with their upload states and
 * the map change wait, and the actions of sm_etf2l_sourcetv (start, stop,
 * upload, mapchange), which run the plugin's own
 * checks and announcements as from the server console, without its replies:
 * the natives return why they refused instead. There is no admin check;
 * the calling plugin decides who may.
 *
 * Demo paths are relative to the game directory, with their extension
 * (".dem", or ".dem.<suffix>" such as ".dem.bz2" once compressed), as
 * sm_etf2l_sourcetv list shows them.
 */

#if defined _etf2l_sourcetv_included
#endinput
#endif
#define _etf2l_sourcetv_included

enum ETF2LSourceTVKind {
	ETF2LSourceTVKind_None = 0,
	ETF2LSourceTVKind_Match, // a match recording, from the first round to the match end
	ETF2LSourceTVKind_Manual // started with sm_etf2l_sourcetv start or ETF2LSourceTV_StartRecording
};

// The upload state of a demo, as sm_etf2l_sourcetv list shows it; the first that
// applies.
enum ETF2LSourceTVDemoState {
	ETF2LSourceTVDemo_None = 0, // can be uploaded
	ETF2LSourceTVDemo_Uploaded,
	// A compressed demo while the smarchive extension, which decompresses it for
	// the upload, is not loaded.
	ETF2LSourceTVDemo_Compressed,
	ETF2LSourceTVDemo_Recording,
	ETF2LSourceTVDemo_Uploading
};

// What an action did, or why it refused.
enum ETF2LSourceTVResult {
	ETF2LSourceTVResult_Done = 0,
	ETF2LSourceTVResult_MatchRecording,   // a match recording runs, which only the match stops
	ETF2LSourceTVResult_AlreadyRecording, // a manual recording runs
	ETF2LSourceTVResult_NotRecording,
	ETF2LSourceTVResult_SourceTVInactive, // no SourceTV bot to record with
	ETF2LSourceTVResult_UnknownDemo,
	ETF2LSourceTVResult_AlreadyUploaded,
	ETF2LSourceTVResult_UploadBusy,
	ETF2LSourceTVResult_DemoRecording, // the demo is being recorded
	ETF2LSourceTVResult_DemoCompressed,
	ETF2LSourceTVResult_NoMapChange, // no map change waits for SourceTV
	ETF2LSourceTVResult_NotUploaded  // the demo has no upload to forget
};

// A demo of ETF2LSourceTV_ListDemos.
enum struct ETF2LSourceTVDemo {
	char path[PLATFORM_MAX_PATH];
	int modified; // Unix time of its last change
	int size;     // bytes
}

/**
 * The recording the plugin makes.
 *
 * @param path		The demo being recorded; empty when none.
 * @param seconds	Seconds since it started.
 * @param rounds	Rounds it holds: the match's, or the rounds won since a
 *					manual recording started.
 * @param stopping	Whether the match is over and the recording goes on for
 *					sm_etf2l_sourcetv_stop_delay seconds only.
 * @return			Its kind, ETF2LSourceTVKind_None when nothing is recorded
 *					(the other values are 0 or empty then).
 */
native ETF2LSourceTVKind ETF2LSourceTV_GetRecording(char[] path, int maxlength, float &seconds, int &rounds,
                                                    bool &stopping);

/**
 * @param path		The demo a tv_record from outside the plugin records.
 * @return			False when there is none.
 */
native bool ETF2LSourceTV_GetForeignDemo(char[] path, int maxlength);

/**
 * @param path		The demo of the plugin's last finished recording (its
 *					compressed demo once compressed without keeping the .dem).
 * @return			False when it finished none since it loaded.
 */
native bool ETF2LSourceTV_GetLastDemo(char[] path, int maxlength);

/**
 * @param demo		A demo path.
 * @param url		Its demos.tf URL when it is uploaded, else empty (also for a
 *					demo an admin set as uploaded).
 * @return			Its upload state.
 */
native ETF2LSourceTVDemoState ETF2LSourceTV_GetDemoState(const char[] demo, char[] url, int maxlength);

/**
 * Every demo below the part of sm_etf2l_sourcetv_path before its first placeholder,
 * newest first, as sm_etf2l_sourcetv list finds them (it shows sm_etf2l_sourcetv_list_max).
 *
 * @return			A new ArrayList of ETF2LSourceTVDemo; close it.
 */
native ArrayList ETF2LSourceTV_ListDemos();

/**
 * @return			Whether an upload to demos.tf runs or waits for its
 *					(next) attempt.
 */
native bool ETF2LSourceTV_IsUploading();

/**
 * The changelevel held back until SourceTV's viewers saw the end of the
 * match.
 *
 * @param map		The map it goes to.
 * @param seconds	Seconds left until it happens.
 * @return			False when no map change waits.
 */
native bool ETF2LSourceTV_GetMapChange(char[] map, int maxlength, int &seconds);

/**
 * Starts a manual recording, as sm_etf2l_sourcetv start does. Announced once the
 * demo file exists; when tv_record fails to create it, the admins and the
 * log are told a moment later.
 *
 * @return			ETF2LSourceTVResult_Done, _MatchRecording,
 *					_AlreadyRecording or _SourceTVInactive.
 */
native ETF2LSourceTVResult ETF2LSourceTV_StartRecording();

/**
 * Stops the manual recording, as sm_etf2l_sourcetv stop does, with its upload
 * hint to its starter, or to the admins when the starter left.
 *
 * @return			ETF2LSourceTVResult_Done, _MatchRecording or _NotRecording.
 */
native ETF2LSourceTVResult ETF2LSourceTV_StopRecording();

/**
 * Uploads a demo to demos.tf, as sm_etf2l_sourcetv upload does; whether the upload
 * succeeds is announced later.
 *
 * @param demo		Its number in the list (1 is the newest, up to
 *					sm_etf2l_sourcetv_list_max) or its name, with or without
 *					directory and .dem.
 * @param path		The demo it found.
 * @return			ETF2LSourceTVResult_Done, _UnknownDemo, _AlreadyUploaded,
 *					_UploadBusy, _DemoRecording or _DemoCompressed (a
 *					compressed demo while smarchive is not loaded).
 */
native ETF2LSourceTVResult ETF2LSourceTV_Upload(const char[] demo, char[] path, int maxlength);

/**
 * Ends the map change wait, as sm_etf2l_sourcetv mapchange does.
 *
 * @param now		Change the map now; false cancels the map change.
 * @return			ETF2LSourceTVResult_Done or _NoMapChange.
 */
native ETF2LSourceTVResult ETF2LSourceTV_EndMapChangeWait(bool now);

public SharedPlugin __pl_etf2l_sourcetv = {
	name = "etf2l-sourcetv",
	file = "etf2l-sourcetv.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public void __pl_etf2l_sourcetv_SetNTVOptional() {
	MarkNativeAsOptional("ETF2LSourceTV_GetRecording");
	MarkNativeAsOptional("ETF2LSourceTV_GetForeignDemo");
	MarkNativeAsOptional("ETF2LSourceTV_GetLastDemo");
	MarkNativeAsOptional("ETF2LSourceTV_GetDemoState");
	MarkNativeAsOptional("ETF2LSourceTV_ListDemos");
	MarkNativeAsOptional("ETF2LSourceTV_IsUploading");
	MarkNativeAsOptional("ETF2LSourceTV_GetMapChange");
	MarkNativeAsOptional("ETF2LSourceTV_StartRecording");
	MarkNativeAsOptional("ETF2LSourceTV_StopRecording");
	MarkNativeAsOptional("ETF2LSourceTV_Upload");
	MarkNativeAsOptional("ETF2LSourceTV_EndMapChangeWait");
}
#endif
