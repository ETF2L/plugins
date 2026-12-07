/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The demos.tf adapter: sends a finished .dem to demos.tf and answers once,
 * through the caller's DemosTFAnswered, with the demo's URL or what went
 * wrong. Everything it sends comes from its DemosTFRequest: a POST of a
 * multipart form to <url>/upload with the file as "demo", its name as
 * "name", the team names as "red" and "blu" and the API key as "key".
 * demos.tf answers in plain text; an answer starting with
 * "STV available at: " is a success and holds the demo's URL.
 */

#if defined _etf2l_sourcetv_demostf_included
#endinput
#endif
#define _etf2l_sourcetv_demostf_included

#define UPLOAD_SUCCESS_PREFIX "STV available at: "
#define UPLOAD_ACTIVITY_TIMEOUT_SECONDS 30
#define UPLOAD_COPY_CHUNK_BYTES 262144
#define UPLOAD_BOUNDARY_LENGTH 64
#define DEMOSTF_URL_LENGTH 256
// What went wrong with an upload, demos.tf's answer included.
#define DEMOSTF_PROBLEM_LENGTH 640

// The answer to one DemosTF_Upload: succeeded with the uploaded demo's URL,
// or not with what went wrong.
typedef DemosTFAnswered = function void (bool succeeded, const char[] urlOrProblem, any data);

// What one upload sends to demos.tf.
enum struct DemosTFRequest {
	// The base URL of demos.tf; the form goes to <url>/upload.
	char url[DEMOSTF_URL_LENGTH];
	// Seconds the request may take in total.
	int timeoutSeconds;
	// The .dem sent as "demo".
	char file[PLATFORM_MAX_PATH];
	// Its name on demos.tf, sent as "name" and as the file's name.
	char name[PLATFORM_MAX_PATH];
	// Sent as "key".
	char apiKey[128];
	// The team names, sent as "red" and "blu".
	char red[128];
	char blu[128];
	// An existing or creatable directory below the game directory for the
	// form and the answer, each deleted once read.
	char workDirectory[PLATFORM_MAX_PATH];
	// The demo the file is the upload of and the number of its attempt, for
	// the log lines only.
	char demo[PLATFORM_MAX_PATH];
	int attempt;
}

// One request on its way: what it sends, whom it answers and, while the form
// is written, its files.
enum struct DemosTFSending {
	DemosTFRequest request;
	DemosTFAnswered answered;
	any data;
	char formPath[PLATFORM_MAX_PATH];
	char boundary[UPLOAD_BOUNDARY_LENGTH];
	File source;
	File form;
	int size;
}

int g_DemosTFFileSequence = 0;
// One chunk of the demo on its way into the form, four bytes per cell.
int g_UploadCopyBuffer[UPLOAD_COPY_CHUNK_BYTES / 4];

/**
 * Sends the request's file to demos.tf; answered is called once, on this or
 * a later frame.
 */
void DemosTF_Upload(const DemosTFRequest request, DemosTFAnswered answered, any data) {
	DemosTFSending sending;
	sending.request = request;
	sending.answered = answered;
	sending.data = data;

	sending.source = OpenFile(request.file, "rb");
	if (sending.source == null) {
		Answer(sending, false, "could not open the demo file");
		return;
	}
	sending.form = CreateForm(request.workDirectory, sending.formPath, sizeof(sending.formPath));
	if (sending.form == null) {
		delete sending.source;
		Answer(sending, false, "could not create the upload form file");
		return;
	}

	NewBoundary(sending.boundary, sizeof(sending.boundary));
	WriteField(sending.form, sending.boundary, "name", request.name);
	WriteField(sending.form, sending.boundary, "red", request.red);
	WriteField(sending.form, sending.boundary, "blu", request.blu);
	WriteField(sending.form, sending.boundary, "key", request.apiKey);
	WriteFileHeader(sending.form, sending.boundary, "demo", request.name);

	sending.size = FileSize(request.file);
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(request.demo, shownDemo, sizeof(shownDemo));
	char shownFile[SHOWN_PATH_LENGTH];
	ETF2L_Escape(request.file, shownFile, sizeof(shownFile));
	ETF2L_LogInfo("Preparing the upload of %s (%s), attempt %d", shownDemo, shownFile, request.attempt);
	RequestFrame(Frame_CopyChunk, Pack(sending));
}

// The one way out of a request: calls its answered.
static void Answer(const DemosTFSending sending, bool succeeded, const char[] urlOrProblem) {
	Call_StartFunction(null, sending.answered);
	Call_PushCell(succeeded);
	Call_PushString(urlOrProblem);
	Call_PushCell(sending.data);
	Call_Finish();
}

// A new DataPack holding sending, for a frame or SteamWorks' callback.
static DataPack Pack(const DemosTFSending sending) {
	DataPack pack = new DataPack();
	pack.WriteCellArray(sending, sizeof(sending));
	return pack;
}

static void Unpack(DataPack pack, DemosTFSending sending) {
	pack.Reset();
	pack.ReadCellArray(sending, sizeof(sending));
}

// A new, empty form file in directory, which is created when missing; null
// when it cannot be created. path gets its path below the game directory.
static File CreateForm(const char[] directory, char[] path, int maxlength) {
	if (!DirExists(directory) && !CreateDirectory(directory, FPERM_U_READ | FPERM_U_WRITE | FPERM_U_EXEC)) {
		return null;
	}
	char mark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark(TEMP_OWNER, mark, sizeof(mark));
	FormatEx(path, maxlength, "%s/%s%d.form", directory, mark, ++g_DemosTFFileSequence);
	return OpenFile(path, "wb");
}

// A boundary no demo is expected to hold: a fixed prefix and 128 random bits.
static void NewBoundary(char[] boundary, int maxlength) {
	FormatEx(boundary, maxlength, "etf2l-sourcetv-%08x%08x%08x%08x", GetURandomInt(), GetURandomInt(), GetURandomInt(),
	         GetURandomInt());
}

static void WriteField(File form, const char[] boundary, const char[] field, const char[] value) {
	form.WriteString("--", false);
	form.WriteString(boundary, false);
	form.WriteString("\r\nContent-Disposition: form-data; name=\"", false);
	form.WriteString(field, false);
	form.WriteString("\"\r\n\r\n", false);
	form.WriteString(value, false);
	form.WriteString("\r\n", false);
}

static void WriteFileHeader(File form, const char[] boundary, const char[] field, const char[] fileName) {
	form.WriteString("--", false);
	form.WriteString(boundary, false);
	form.WriteString("\r\nContent-Disposition: form-data; name=\"", false);
	form.WriteString(field, false);
	form.WriteString("\"; filename=\"", false);
	char quotedName[PLATFORM_MAX_PATH * 3];
	EscapeFileName(fileName, quotedName, sizeof(quotedName));
	form.WriteString(quotedName, false);
	form.WriteString("\"\r\nContent-Type: application/octet-stream\r\n\r\n", false);
}

// The file name as a quoted header value takes it, as browsers send it: a
// quote and the line breaks, which would end the value or the header, are
// percent-encoded.
static void EscapeFileName(const char[] fileName, char[] escaped, int maxlength) {
	strcopy(escaped, maxlength, fileName);
	ReplaceString(escaped, maxlength, "\"", "%22");
	ReplaceString(escaped, maxlength, "\r", "%0D");
	ReplaceString(escaped, maxlength, "\n", "%0A");
}

// Copies the next chunk of the demo into the form; after the last one
// closes the form and sends it.
static void Frame_CopyChunk(DataPack pack) {
	DemosTFSending sending;
	Unpack(pack, sending);

	int remaining = sending.size - sending.source.Position;
	int chunk = remaining < UPLOAD_COPY_CHUNK_BYTES ? remaining : UPLOAD_COPY_CHUNK_BYTES;
	if (!CopyChunk(sending.source, sending.form, chunk)) {
		delete sending.source;
		delete sending.form;
		delete pack;
		DeleteFile(sending.formPath);
		Answer(sending, false, "could not copy the demo into the upload form");
		return;
	}

	if (remaining > chunk) {
		RequestFrame(Frame_CopyChunk, pack);
		return;
	}

	delete sending.source;
	delete pack;
	sending.form.WriteString("\r\n--", false);
	sending.form.WriteString(sending.boundary, false);
	sending.form.WriteString("--\r\n", false);
	delete sending.form;
	DemosTF_Send(sending);
}

// Copies bytes from source to form: whole cells while four bytes are left,
// single bytes for the rest. False when the source ends early or a write
// fails.
static bool CopyChunk(File source, File form, int bytes) {
	int cells = bytes / 4;
	if (cells > 0) {
		if (source.Read(g_UploadCopyBuffer, cells, 4) != cells || !form.Write(g_UploadCopyBuffer, cells, 4)) {
			return false;
		}
	}
	int tail = bytes % 4;
	if (tail > 0) {
		if (source.Read(g_UploadCopyBuffer, tail, 1) != tail || !form.Write(g_UploadCopyBuffer, tail, 1)) {
			return false;
		}
	}
	return true;
}

// Hands the finished form to SteamWorks, which reads it at once, deletes it
// and sends the request.
static void DemosTF_Send(const DemosTFSending sending) {
	char url[DEMOSTF_URL_LENGTH + 8];
	FormatEx(url, sizeof(url), "%s/upload", sending.request.url);
	SteamWorksHTTPRequest request = new SteamWorksHTTPRequest(k_EHTTPMethodPOST, url);
	if (request == null) {
		DeleteFile(sending.formPath);
		Answer(sending, false, "could not create the request (is the server connected to Steam?)");
		return;
	}

	char contentType[UPLOAD_BOUNDARY_LENGTH + 32];
	FormatEx(contentType, sizeof(contentType), "multipart/form-data; boundary=%s", sending.boundary);
	bool hasBody = request.SetRawPostBodyFromFile(contentType, sending.formPath);
	DeleteFile(sending.formPath);
	if (!hasBody) {
		delete request;
		Answer(sending, false, "could not hand the upload form to SteamWorks");
		return;
	}

	request.SetNetworkActivityTimeout(UPLOAD_ACTIVITY_TIMEOUT_SECONDS);
	request.SetAbsoluteTimeoutMS(sending.request.timeoutSeconds * 1000);
	DataPack pack = Pack(sending);
	request.SetContextValue(pack);
	request.SetCallbacks(OnUploadComplete);
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(sending.request.demo, shownDemo, sizeof(shownDemo));
	char shownFile[SHOWN_PATH_LENGTH];
	ETF2L_Escape(sending.request.file, shownFile, sizeof(shownFile));
	char shownUrl[SHOWN_PATH_LENGTH];
	ETF2L_Escape(url, shownUrl, sizeof(shownUrl));
	ETF2L_LogInfo("Uploading %s (%s) to %s (attempt %d)", shownDemo, shownFile, shownUrl, sending.request.attempt);
	if (request.Send()) {
		return;
	}
	delete request;
	delete pack;
	Answer(sending, false, "could not send the request");
}

public void OnUploadComplete(Handle requestHandle, bool isFailure, bool isAnswered, EHTTPStatusCode status,
                             DataPack pack) {
	SteamWorksHTTPRequest request = view_as<SteamWorksHTTPRequest>(requestHandle);
	DemosTFSending sending;
	Unpack(pack, sending);
	delete pack;

	if (isFailure || !isAnswered) {
		bool isTimedOut = false;
		request.GetWasTimedOut(isTimedOut);
		delete request;
		Answer(sending, false, isTimedOut ? "no answer from demos.tf in time" : "no answer from demos.tf");
		return;
	}

	char response[512];
	ReadResponse(request, sending.request.workDirectory, response, sizeof(response));
	delete request;

	if (StrContains(response, UPLOAD_SUCCESS_PREFIX) != 0) {
		char problem[DEMOSTF_PROBLEM_LENGTH];
		FormatEx(problem, sizeof(problem), "demos.tf answered (HTTP %d): %s", status, response);
		Answer(sending, false, problem);
		return;
	}

	char demoUrl[256];
	strcopy(demoUrl, sizeof(demoUrl), response[strlen(UPLOAD_SUCCESS_PREFIX)]);
	TrimString(demoUrl);
	Answer(sending, true, demoUrl);
}

// The answer's non-empty lines, trimmed and joined with spaces; empty when
// the answer has no body. Read through a file in directory, deleted after.
static void ReadResponse(SteamWorksHTTPRequest request, const char[] directory, char[] response, int maxlength) {
	response[0] = '\0';
	char mark[TEMPFILES_MARK_LENGTH];
	TempFiles_FormatMark(TEMP_OWNER, mark, sizeof(mark));
	char path[PLATFORM_MAX_PATH];
	FormatEx(path, sizeof(path), "%s/%s%d.response", directory, mark, ++g_DemosTFFileSequence);
	if (!request.WriteResponseBodyToFile(path)) {
		DeleteFile(path);
		return;
	}
	File file = OpenFile(path, "r");
	if (file == null) {
		DeleteFile(path);
		return;
	}
	char line[256];
	while (file.ReadLine(line, sizeof(line))) {
		TrimString(line);
		if (line[0] == '\0') {
			continue;
		}
		if (response[0] != '\0') {
			StrCat(response, maxlength, " ");
		}
		StrCat(response, maxlength, line);
	}
	delete file;
	DeleteFile(path);
}
