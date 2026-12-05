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

// Starts a manual recording for caller (0: the server console or another
// plugin). StartRecording tells the admins and the log when SourceTV is
// inactive.
ETF2LSourceTVResult Action_Start(int caller) {
	if (g_recording.kind == ETF2LSourceTVKind_Match) {
		return ETF2LSourceTVResult_MatchRecording;
	}
	if (g_recording.kind == ETF2LSourceTVKind_Manual) {
		return ETF2LSourceTVResult_AlreadyRecording;
	}
	StartRecording(ETF2LSourceTVKind_Manual, caller);
	if (g_recording.kind == ETF2LSourceTVKind_None) {
		return ETF2LSourceTVResult_SourceTVInactive;
	}
	return ETF2LSourceTVResult_Done;
}

// Stops the manual recording, with its upload hint.
ETF2LSourceTVResult Action_Stop() {
	if (g_recording.kind == ETF2LSourceTVKind_Match) {
		return ETF2LSourceTVResult_MatchRecording;
	}
	if (g_recording.kind == ETF2LSourceTVKind_None) {
		return ETF2LSourceTVResult_NotRecording;
	}
	FinishRecording(false);
	return ETF2LSourceTVResult_Done;
}

// Uploads a listed demo, by its number or name (FindListedDemo), unless it
// is uploaded, being uploaded, being recorded or compressed without smarchive.
// demo gets the demo found with its upload state, an empty path when none.
ETF2LSourceTVResult Action_Upload(const char[] argument, ListedDemo demo) {
	if (!FindListedDemo(argument, demo)) {
		return ETF2LSourceTVResult_UnknownDemo;
	}

	ETF2LSourceTVResult refusal = UploadRefusal(demo.state);
	if (refusal != ETF2LSourceTVResult_Done) {
		return refusal;
	}
	QueueUpload(demo.file.path, 0.0, false);
	return ETF2LSourceTVResult_Done;
}

// Why a demo in this state cannot be uploaded; Done when it can.
ETF2LSourceTVResult UploadRefusal(ETF2LSourceTVDemoState state) {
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

// Sets a listed demo as uploaded without uploading it, so it leaves the
// upload menu, unless it is uploaded, being uploaded or being recorded. A
// compressed demo can be set too. demo gets the demo found with its upload
// state, an empty path when none.
ETF2LSourceTVResult Action_SetUploaded(const char[] argument, ListedDemo demo) {
	if (!FindListedDemo(argument, demo)) {
		return ETF2LSourceTVResult_UnknownDemo;
	}

	ETF2LSourceTVResult refusal = SetUploadedRefusal(demo.state);
	if (refusal != ETF2LSourceTVResult_Done) {
		return refusal;
	}
	StoreUpload(demo.file.path, "");
	return ETF2LSourceTVResult_Done;
}

// Sets every demo that can be uploaded or is compressed as uploaded, also
// those beyond sm_etf2l_sourcetv_list_max. Returns how many.
int Action_SetAllUploaded() {
	ArrayList demos = ListDemos();
	ArrayList settable = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	ListedDemo demo;
	for (int i = 0; i < demos.Length; i++) {
		demos.GetArray(i, demo);
		if (SetUploadedRefusal(demo.state) == ETF2LSourceTVResult_Done) {
			settable.PushString(demo.file.path);
		}
	}
	delete demos;

	int count = settable.Length;
	if (count > 0) {
		StoreUploadsWithoutUrl(settable);
	}
	delete settable;
	return count;
}

// Why a demo in this state cannot be set as uploaded; Done when it can.
ETF2LSourceTVResult SetUploadedRefusal(ETF2LSourceTVDemoState state) {
	if (state == ETF2LSourceTVDemo_Compressed) {
		return ETF2LSourceTVResult_Done;
	}
	return UploadRefusal(state);
}

// Forgets a listed demo's upload, so it can be uploaded again. demo gets
// the demo found with its upload state, an empty path when none.
ETF2LSourceTVResult Action_SetNotUploaded(const char[] argument, ListedDemo demo) {
	if (!FindListedDemo(argument, demo)) {
		return ETF2LSourceTVResult_UnknownDemo;
	}
	if (!RemoveUpload(demo.file.path)) {
		return ETF2LSourceTVResult_NotUploaded;
	}
	return ETF2LSourceTVResult_Done;
}

// Changes the map now, or cancels the change.
ETF2LSourceTVResult Action_EndMapChangeWait(bool now) {
	if (!IsMapChangeWaiting()) {
		return ETF2LSourceTVResult_NoMapChange;
	}
	EndMapChangeWait(now);
	return ETF2LSourceTVResult_Done;
}

// TellResult for an action without a demo: start, stop, the map change.
void TellActionResult(int client, ETF2LSourceTVResult result, bool inMenu) {
	ListedDemo none;
	TellResult(client, result, "", none, inMenu);
}

// Tells a client (0: the server console) why an action refused, in chat or
// the console; inMenu for a menu's callback, where no command reply goes.
// demo is the one the action found, with the upload state it read. Done and
// SourceTVInactive say nothing: the action announced itself.
void TellResult(int client, ETF2LSourceTVResult result, const char[] argument, const ListedDemo demo, bool inMenu) {
	SetGlobalTransTarget(client == 0 ? LANG_SERVER : client);
	char message[512];
	if (!FormatRefusal(result, argument, demo, message, sizeof(message))) {
		return;
	}
	if (inMenu) {
		ReplyOrPrint(client, "%s", message);
	} else {
		Reply(client, "%s", message);
	}
}

// The message of a refusal in the global translation target's language, its
// paths, argument and URL escaped; false for a result that says nothing.
static bool FormatRefusal(ETF2LSourceTVResult result, const char[] argument, const ListedDemo demo, char[] message,
                          int maxlen) {
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo.file.path, shownDemo, sizeof(shownDemo));
	switch (result) {
		case ETF2LSourceTVResult_MatchRecording: {
			Format(message, maxlen, "{warning}%t", "Match being recorded");
		}
		case ETF2LSourceTVResult_AlreadyRecording: {
			char shownRecording[SHOWN_PATH_LENGTH];
			ETF2L_Escape(g_recording.path, shownRecording, sizeof(shownRecording));
			Format(message, maxlen, "{warning}%t", "Already recording", shownRecording);
		}
		case ETF2LSourceTVResult_NotRecording: {
			Format(message, maxlen, "{warning}%t", "Not recording");
		}
		case ETF2LSourceTVResult_UnknownDemo: {
			char shownArgument[SHOWN_PATH_LENGTH];
			ETF2L_Escape(argument, shownArgument, sizeof(shownArgument));
			Format(message, maxlen, "{error}%t", "Upload not found", shownArgument);
		}
		case ETF2LSourceTVResult_AlreadyUploaded: {
			FormatAlreadyUploaded(shownDemo, demo.url, message, maxlen);
		}
		case ETF2LSourceTVResult_NotUploaded: {
			Format(message, maxlen, "{warning}%t", "Not uploaded", shownDemo);
		}
		case ETF2LSourceTVResult_UploadBusy: {
			Format(message, maxlen, "{warning}%t", "Upload busy", shownDemo);
		}
		case ETF2LSourceTVResult_DemoRecording: {
			Format(message, maxlen, "{warning}%t", "Upload recording", shownDemo);
		}
		case ETF2LSourceTVResult_DemoCompressed: {
			Format(message, maxlen, "{warning}%t", "Upload compressed", shownDemo);
		}
		case ETF2LSourceTVResult_NoMapChange: {
			Format(message, maxlen, "{warning}%t", "No map change pending");
		}
		default: {
			return false;
		}
	}
	return true;
}

// An uploaded demo, with its URL when demos.tf gave one.
static void FormatAlreadyUploaded(const char[] shownDemo, const char[] url, char[] message, int maxlen) {
	if (url[0] == '\0') {
		Format(message, maxlen, "{warning}%t", "Upload already without url", shownDemo);
		return;
	}
	char shownUrl[SHOWN_PATH_LENGTH];
	ETF2L_Escape(url, shownUrl, sizeof(shownUrl));
	Format(message, maxlen, "{warning}%t", "Upload already", shownDemo, shownUrl);
}

// Tells a client the outcome of setting a demo as uploaded or not uploaded:
// done, or why not.
void TellSetResult(int client, ETF2LSourceTVResult result, const char[] argument, const ListedDemo demo,
                   bool uploaded, bool inMenu) {
	if (result != ETF2LSourceTVResult_Done) {
		TellResult(client, result, argument, demo, inMenu);
		return;
	}
	char phrase[32];
	strcopy(phrase, sizeof(phrase), uploaded ? "Set uploaded" : "Set not uploaded");
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo.file.path, shownDemo, sizeof(shownDemo));
	if (inMenu) {
		ReplyOrPrint(client, "{success}%t", phrase, shownDemo);
	} else {
		Reply(client, "{success}%t", phrase, shownDemo);
	}
}
