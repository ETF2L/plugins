/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What the command, the menu and the natives do: start and stop a manual
 * recording, upload a demo, set demos as uploaded or not uploaded without
 * demos.tf and end the map change wait. Each checks
 * whether it can, does it with its announcements and returns what it did or
 * why it refused; the caller tells its user. None checks admin rights.
 */

#if defined _etf2l_sourcetv_actions_included
#endinput
#endif
#define _etf2l_sourcetv_actions_included

/**
 * Starts a manual recording for caller (0: the server console or another
 * plugin). Recording_Start tells the admins and the log when SourceTV is
 * inactive.
 */
ETF2LSourceTVResult Actions_Start(int caller) {
	if (g_Recording.kind == ETF2LSourceTVKind_Match) {
		return ETF2LSourceTVResult_MatchRecording;
	}
	if (g_Recording.kind == ETF2LSourceTVKind_Manual) {
		return ETF2LSourceTVResult_AlreadyRecording;
	}
	Recording_Start(ETF2LSourceTVKind_Manual, caller);
	if (g_Recording.kind == ETF2LSourceTVKind_None) {
		return ETF2LSourceTVResult_SourceTVInactive;
	}
	return ETF2LSourceTVResult_Done;
}

/**
 * Stops the manual recording, with its upload hint.
 */
ETF2LSourceTVResult Actions_Stop() {
	if (g_Recording.kind == ETF2LSourceTVKind_Match) {
		return ETF2LSourceTVResult_MatchRecording;
	}
	if (g_Recording.kind == ETF2LSourceTVKind_None) {
		return ETF2LSourceTVResult_NotRecording;
	}
	Recording_Finish(false);
	return ETF2LSourceTVResult_Done;
}

/**
 * Uploads a listed demo, by its number or name (Demos_FindListed), unless it
 * is uploaded, being uploaded, being recorded or compressed without smarchive.
 * demo gets the demo found with its upload state, an empty path when none.
 */
ETF2LSourceTVResult Actions_Upload(const char[] argument, ListedDemo demo) {
	if (!Demos_FindListed(argument, demo)) {
		return ETF2LSourceTVResult_UnknownDemo;
	}

	ETF2LSourceTVResult refusal = Actions_UploadRefusal(demo.state);
	if (refusal != ETF2LSourceTVResult_Done) {
		return refusal;
	}
	Uploads_Queue(demo.file.path, 0.0, false);
	return ETF2LSourceTVResult_Done;
}

/**
 * Why a demo in this state cannot be uploaded; Done when it can.
 */
ETF2LSourceTVResult Actions_UploadRefusal(ETF2LSourceTVDemoState state) {
	switch (state) {
		case ETF2LSourceTVDemo_Uploaded: {
			return ETF2LSourceTVResult_AlreadyUploaded;
		}
		case ETF2LSourceTVDemo_Uploading: {
			return ETF2LSourceTVResult_UploadBusy;
		}
		case ETF2LSourceTVDemo_Recording: {
			return ETF2LSourceTVResult_DemoRecording;
		}
		case ETF2LSourceTVDemo_Compressed: {
			return ETF2LSourceTVResult_DemoCompressed;
		}
	}
	return ETF2LSourceTVResult_Done;
}

/**
 * Sets a listed demo as uploaded without uploading it, so it leaves the
 * upload menu, unless it is uploaded, being uploaded or being recorded. A
 * compressed demo can be set too. demo gets the demo found with its upload
 * state, an empty path when none.
 */
ETF2LSourceTVResult Actions_SetUploaded(const char[] argument, ListedDemo demo) {
	if (!Demos_FindListed(argument, demo)) {
		return ETF2LSourceTVResult_UnknownDemo;
	}

	ETF2LSourceTVResult refusal = Actions_SetUploadedRefusal(demo.state);
	if (refusal != ETF2LSourceTVResult_Done) {
		return refusal;
	}
	UploadState_Store(demo.file.path, "");
	return ETF2LSourceTVResult_Done;
}

/**
 * Sets every demo that can be uploaded or is compressed as uploaded, also
 * those beyond sm_etf2l_sourcetv_list_max. Returns how many.
 */
int Actions_SetAllUploaded() {
	ArrayList demos = Demos_List();
	ArrayList settable = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	ListedDemo demo;
	for (int i = 0; i < demos.Length; i++) {
		demos.GetArray(i, demo);
		if (Actions_SetUploadedRefusal(demo.state) == ETF2LSourceTVResult_Done) {
			settable.PushString(demo.file.path);
		}
	}
	delete demos;

	int count = settable.Length;
	if (count > 0) {
		UploadState_StoreWithoutUrl(settable);
	}
	delete settable;
	return count;
}

/**
 * Why a demo in this state cannot be set as uploaded; Done when it can.
 */
ETF2LSourceTVResult Actions_SetUploadedRefusal(ETF2LSourceTVDemoState state) {
	if (state == ETF2LSourceTVDemo_Compressed) {
		return ETF2LSourceTVResult_Done;
	}
	return Actions_UploadRefusal(state);
}

/**
 * Forgets a listed demo's upload, so it can be uploaded again. demo gets
 * the demo found with its upload state, an empty path when none.
 */
ETF2LSourceTVResult Actions_SetNotUploaded(const char[] argument, ListedDemo demo) {
	if (!Demos_FindListed(argument, demo)) {
		return ETF2LSourceTVResult_UnknownDemo;
	}
	if (!UploadState_Remove(demo.file.path)) {
		return ETF2LSourceTVResult_NotUploaded;
	}
	return ETF2LSourceTVResult_Done;
}

/**
 * Changes the map now, or cancels the change.
 */
ETF2LSourceTVResult Actions_EndMapChangeWait(bool now) {
	if (!MapChange_IsWaiting()) {
		return ETF2LSourceTVResult_NoMapChange;
	}
	MapChange_EndWait(now);
	return ETF2LSourceTVResult_Done;
}

/**
 * Actions_TellResult for an action without a demo: start, stop, the map change.
 */
void Actions_TellActionResult(int client, ETF2LSourceTVResult result, bool inMenu) {
	ListedDemo none;
	Actions_TellResult(client, result, "", none, inMenu);
}

/**
 * Tells a client (0: the server console) why an action refused, in chat or
 * the console; inMenu for a menu's callback, where no command reply goes.
 * demo is the one the action found, with the upload state it read. Done and
 * SourceTVInactive say nothing: the action announced itself.
 */
void Actions_TellResult(int client, ETF2LSourceTVResult result, const char[] argument, const ListedDemo demo,
                        bool inMenu) {
	SetGlobalTransTarget(client == 0 ? LANG_SERVER : client);
	char message[512];
	if (!FormatRefusal(result, argument, demo, message, sizeof(message))) {
		return;
	}
	if (inMenu) {
		Messages_ReplyOrPrint(client, "%s", message);
	} else {
		Messages_Reply(client, "%s", message);
	}
}

// The message of a refusal in the global translation target's language, its
// paths, argument and URL escaped; false for a result that says nothing.
static bool FormatRefusal(ETF2LSourceTVResult result, const char[] argument, const ListedDemo demo, char[] message,
                          int maxlength) {
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo.file.path, shownDemo, sizeof(shownDemo));
	switch (result) {
		case ETF2LSourceTVResult_MatchRecording: {
			FormatEx(message, maxlength, "{warning}%t", "Match being recorded");
		}
		case ETF2LSourceTVResult_AlreadyRecording: {
			char shownRecording[SHOWN_PATH_LENGTH];
			ETF2L_Escape(g_Recording.path, shownRecording, sizeof(shownRecording));
			FormatEx(message, maxlength, "{warning}%t", "Already recording", shownRecording);
		}
		case ETF2LSourceTVResult_NotRecording: {
			FormatEx(message, maxlength, "{warning}%t", "Not recording");
		}
		case ETF2LSourceTVResult_UnknownDemo: {
			char shownArgument[SHOWN_PATH_LENGTH];
			ETF2L_Escape(argument, shownArgument, sizeof(shownArgument));
			FormatEx(message, maxlength, "{error}%t", "Upload not found", shownArgument);
		}
		case ETF2LSourceTVResult_AlreadyUploaded: {
			FormatAlreadyUploaded(shownDemo, demo.url, message, maxlength);
		}
		case ETF2LSourceTVResult_NotUploaded: {
			FormatEx(message, maxlength, "{warning}%t", "Not uploaded", shownDemo);
		}
		case ETF2LSourceTVResult_UploadBusy: {
			FormatEx(message, maxlength, "{warning}%t", "Upload busy", shownDemo);
		}
		case ETF2LSourceTVResult_DemoRecording: {
			FormatEx(message, maxlength, "{warning}%t", "Upload recording", shownDemo);
		}
		case ETF2LSourceTVResult_DemoCompressed: {
			FormatEx(message, maxlength, "{warning}%t", "Upload compressed", shownDemo);
		}
		case ETF2LSourceTVResult_NoMapChange: {
			FormatEx(message, maxlength, "{warning}%t", "No map change pending");
		}
		default: {
			return false;
		}
	}
	return true;
}

// An uploaded demo, with its URL when demos.tf gave one.
static void FormatAlreadyUploaded(const char[] shownDemo, const char[] url, char[] message, int maxlength) {
	if (url[0] == '\0') {
		FormatEx(message, maxlength, "{warning}%t", "Upload already without url", shownDemo);
		return;
	}
	char shownUrl[SHOWN_PATH_LENGTH];
	ETF2L_Escape(url, shownUrl, sizeof(shownUrl));
	FormatEx(message, maxlength, "{warning}%t", "Upload already", shownDemo, shownUrl);
}

/**
 * Tells a client the outcome of setting a demo as uploaded or not uploaded:
 * done, or why not.
 */
void Actions_TellSetResult(int client, ETF2LSourceTVResult result, const char[] argument, const ListedDemo demo,
                           bool uploaded, bool inMenu) {
	if (result != ETF2LSourceTVResult_Done) {
		Actions_TellResult(client, result, argument, demo, inMenu);
		return;
	}
	char phrase[32];
	strcopy(phrase, sizeof(phrase), uploaded ? "Set uploaded" : "Set not uploaded");
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo.file.path, shownDemo, sizeof(shownDemo));
	if (inMenu) {
		Messages_ReplyOrPrint(client, "{success}%t", phrase, shownDemo);
	} else {
		Messages_Reply(client, "{success}%t", phrase, shownDemo);
	}
}
