/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Sending requests to the API over SteamWorks: a caller hands over a GET or
 * a POST with its path, its place in the order of requests and a callback,
 * and gets back on a later frame what the answer is, an ETF2LStatus, and
 * for ETF2LStatus_OK the answer's JSON. Everything between is here: the
 * tickets that stand for the requests, the queue they wait in, pacing them
 * by the API's rate limit, sending a refused request once more, and what an
 * answer is. Failures are logged when they start and when they are over,
 * not one by one.
 *
 * The queue is kept in the order the callers gave, also when a refused
 * request goes back into it. At most HTTP_MAX_IN_FLIGHT requests are on their
 * way at once, fewer when the API's last answer said fewer requests are left
 * in its rate limit, and one when it said none are: that one's 429 tells when
 * the limit resets, and every request waits until then. The wait is the
 * 429's Retry-After, in seconds; only without it the reset time the API
 * names, which depends on both clocks agreeing.
 *
 * The body of each answer with status 200 is written into a file of its own
 * under data/etf2l-api/tmp/, which is read and deleted right away.
 */

#if defined _etf2l_api_http_included
#endinput
#endif
#define _etf2l_api_http_included

#include <SteamWorks>
#include <etf2l-api>
#include <etf2l-api/json>
#include <etf2l-api/util>

#if !defined PLUGIN_VERSION
#error "PLUGIN_VERSION must be defined before including etf2l-api/http"
#endif

// The longest path, with its query, of a request.
#define HTTP_PATH_LENGTH 512
#define HTTP_TRANSFER_SUBDIRECTORY "tmp"
#define HTTP_BODY_LENGTH 1024
#define HTTP_HEADER_NAME_LENGTH 64
#define HTTP_HEADER_VALUE_LENGTH 32
// The API (Laravel) writes them so; Steam's HTTP client may look them up by
// case, so they are also asked for in lower case.
#define HTTP_RETRY_AFTER_HEADER "Retry-After"
#define HTTP_RATE_LIMIT_RESET_HEADER "X-RateLimit-Reset"
#define HTTP_RATE_LIMIT_REMAINING_HEADER "X-RateLimit-Remaining"
#define HTTP_MAX_ATTEMPTS 2
#define HTTP_MAX_IN_FLIGHT 4
#define HTTP_RETRY_FALLBACK_DELAY 5.0
#define HTTP_RETRY_MAX_DELAY 120.0
#define HTTP_USER_AGENT "tf2-etf2l-api/" ... PLUGIN_VERSION

// The statuses of the API's answers this module tells apart.
enum HttpStatus {
	HttpStatus_OK = 200,
	HttpStatus_NotFound = 404,
	HttpStatus_TooManyRequests = 429
}

// How a request ended. answer is the API's JSON for ETF2LStatus_OK and null
// for every other status; it is deleted when the callback returns.
typedef HttpAnswerCallback = function void (ETF2LStatus status, JsonObject answer, any context);

// A request from the moment it is handed over until its callback ran, in
// s_Tickets under its number.
enum struct Ticket {
	int order;
	int attempts;
	char path[HTTP_PATH_LENGTH];
	// The body of a POST, null for a GET.
	JsonObject body;
	Function onAnswer;
	any context;
}

// The blocks of the queue: a ticket's order, then its number.
enum {
	Queued_Order = 0,
	Queued_Ticket,
	Queued_Size
}

static ConVar s_CvarUrl;
static ConVar s_CvarTimeout;
static IntMap s_Tickets;
static int s_LastTicket;
// The tickets waiting to be sent, by their order, and whether sending waits
// for the rate limit to reset.
static ArrayList s_Queue;
static bool s_IsBlocked;
// The requests on their way, and how many the API's last answer said are
// left in its rate limit (HTTP_MAX_IN_FLIGHT when it did not say).
static int s_InFlight;
static int s_Remaining = HTTP_MAX_IN_FLIGHT;
// What the API's last answer said is left, -1 when none said, and the Unix
// time sending goes on after a used-up rate limit: for Http_FillStatus.
static int s_ReportedRemaining = -1;
static int s_BlockedUntil;
// Whether the last answer was a failure: failures are logged when they
// start and when they are over, not one by one.
static bool s_IsFailing;
// Where the bodies of the answers are written, and the number of the last
// transfer, which names its file.
static char s_TransferDirectory[PLATFORM_MAX_PATH];
static int s_LastTransfer;

stock void Http_Init(ConVar url, ConVar timeout) {
	s_CvarUrl = url;
	s_CvarTimeout = timeout;
	s_Tickets = new IntMap();
	s_Queue = new ArrayList(Queued_Size);
	Http_PrepareTransferDirectory();
}

// The queue, the rate limit and whether the API fails, for
// ETF2L_GetApiStatus; storedAnswers is the cache's.
stock void Http_FillStatus(ETF2LApiStatus status) {
	status.queued = s_Queue.Length;
	status.inFlight = s_InFlight;
	status.rateLimitLeft = s_ReportedRemaining;
	int wait = s_BlockedUntil - GetTime();
	status.waitSeconds = s_IsBlocked && wait > 0 ? wait : 0;
	status.isFailing = s_IsFailing;
}

// Sends a GET of the path after every request with a lower order. The
// callback gets the context with the answer.
stock void Http_Get(const char[] path, int order, HttpAnswerCallback onAnswer, any context) {
	Http_Enqueue(path, null, order, onAnswer, context);
}

// Sends a POST of the path with the body, which it takes over, after every
// request with a lower order. The callback gets the context with the
// answer.
stock void Http_Post(const char[] path, JsonObject body, int order, HttpAnswerCallback onAnswer, any context) {
	Http_Enqueue(path, body, order, onAnswer, context);
}

static void Http_Enqueue(const char[] path, JsonObject body, int order, Function onAnswer, any context) {
	Ticket ticket;
	ticket.order = order;
	strcopy(ticket.path, sizeof(ticket.path), path);
	ticket.body = body;
	ticket.onAnswer = onAnswer;
	ticket.context = context;
	int number = ++s_LastTicket;
	s_Tickets.SetArray(number, ticket, sizeof(ticket));
	Http_InsertInOrder(number, order);
	Http_SendQueued();
}

// Creates the directory of the transfer files and deletes what earlier runs
// left in it.
static void Http_PrepareTransferDirectory() {
	if (!Util_PrepareDataDirectory(HTTP_TRANSFER_SUBDIRECTORY, s_TransferDirectory, sizeof(s_TransferDirectory))) {
		char directory[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(s_TransferDirectory, directory, sizeof(directory));
		ETF2L_LogError("Cannot create %s: answers of the ETF2L API cannot be read, requests get stored answers only",
		               directory);
		return;
	}

	DirectoryListing directory = OpenDirectory(s_TransferDirectory);
	if (directory == null) {
		return;
	}
	char name[PLATFORM_MAX_PATH];
	FileType type;
	while (directory.GetNext(name, sizeof(name), type)) {
		if (type != FileType_File) {
			continue;
		}
		char path[PLATFORM_MAX_PATH];
		FormatEx(path, sizeof(path), "%s/%s", s_TransferDirectory, name);
		DeleteFile(path);
	}
	delete directory;
}

// Puts the ticket into the queue after every ticket with a lower or the
// same order, so that a refused request goes back to where it was, before
// the ones made later.
static void Http_InsertInOrder(int number, int order) {
	int index = s_Queue.Length;
	while (index > 0 && s_Queue.Get(index - 1, Queued_Order) > order) {
		index--;
	}
	if (index == s_Queue.Length) {
		index = s_Queue.Push(order);
	} else {
		s_Queue.ShiftUp(index);
		s_Queue.Set(index, order, Queued_Order);
	}
	s_Queue.Set(index, number, Queued_Ticket);
}

static void Http_SendQueued() {
	while (!s_IsBlocked && s_Queue.Length > 0 && s_InFlight < Http_Capacity()) {
		int number = s_Queue.Get(0, Queued_Ticket);
		s_Queue.Erase(0);
		Http_Send(number);
	}
}

// How many requests may be on their way at once: HTTP_MAX_IN_FLIGHT, fewer
// when the API's rate limit has fewer left, and one when it has none, whose
// answer tells when the limit resets.
static int Http_Capacity() {
	if (s_Remaining >= HTTP_MAX_IN_FLIGHT) {
		return HTTP_MAX_IN_FLIGHT;
	}
	return s_Remaining > 1 ? s_Remaining : 1;
}

static void Http_Send(int number) {
	Ticket ticket;
	s_Tickets.GetArray(number, ticket, sizeof(ticket));
	char url[HTTP_PATH_LENGTH + 256];
	Http_GetBaseUrl(url, sizeof(url));
	Format(url, sizeof(url), "%s/%s", url, ticket.path);
	bool isPost = ticket.body != null;
	char body[HTTP_BODY_LENGTH];
	if (isPost && !ticket.body.ToString(body, sizeof(body))) {
		ETF2L_LogError("The body of the request %s does not fit into %d bytes", ticket.path, sizeof(body));
		RequestFrame(Http_Frame_Fail, number);
		return;
	}

	SteamWorksHTTPRequest request = new SteamWorksHTTPRequest(isPost ? k_EHTTPMethodPOST : k_EHTTPMethodGET, url);
	if (request == null) {
		Http_NoteFailure("The request %s to the ETF2L API could not be created (is the server connected to Steam?)",
		                 ticket.path);
		RequestFrame(Http_Frame_Fail, number);
		return;
	}

	request.SetHeaderValue("Accept", "application/json");
	request.SetUserAgentInfo(HTTP_USER_AGENT);
	request.SetAbsoluteTimeoutMS(s_CvarTimeout.IntValue * 1000);
	if (isPost) {
		request.SetRawPostBody("application/json", body, strlen(body));
	}
	request.SetContextValue(number);
	request.SetCallbacks(Http_OnTransferDone);
	if (!request.Send()) {
		delete request;
		Http_NoteFailure("The request %s to the ETF2L API could not be sent", ticket.path);
		RequestFrame(Http_Frame_Fail, number);
		return;
	}
	s_InFlight++;
}

// The base URL requests go to, without a trailing slash.
static void Http_GetBaseUrl(char[] url, int maxlength) {
	s_CvarUrl.GetString(url, maxlength);
	int length = strlen(url);
	if (length > 0 && url[length - 1] == '/') {
		url[length - 1] = '\0';
	}
}

// A request that could not be sent fails on a later frame, as callers of
// Http_Get and Http_Post expect no answer while they run.
static void Http_Frame_Fail(int number) {
	Http_Finish(number, ETF2LStatus_Failed, null);
}

static void Http_OnTransferDone(Handle requestHandle, bool isFailure, bool isAnswered, EHTTPStatusCode status,
                                int number) {
	SteamWorksHTTPRequest request = view_as<SteamWorksHTTPRequest>(requestHandle);
	Ticket ticket;
	s_Tickets.GetArray(number, ticket, sizeof(ticket));
	ticket.attempts++;
	s_Tickets.SetArray(number, ticket, sizeof(ticket));
	s_InFlight--;
	bool hasAnswer = !isFailure && isAnswered;
	if (hasAnswer) {
		Http_NoteRemaining(request);
	}
	bool isRateLimited = hasAnswer && status == view_as<EHTTPStatusCode>(HttpStatus_TooManyRequests);
	if (isRateLimited) {
		Http_Block(Http_ReadRateLimitWait(request));
	}
	if (isRateLimited && ticket.attempts < HTTP_MAX_ATTEMPTS) {
		delete request;
		Http_InsertInOrder(number, ticket.order);
		return;
	}

	JsonObject answer;
	ETF2LStatus result = Http_Classify(request, hasAnswer, status, ticket.path, answer);
	delete request;
	Http_Finish(number, result, answer);
	Http_SendQueued();
}

// Ends a ticket: its callback runs with the status and the answer, which is
// deleted afterwards like the ticket and its body.
static void Http_Finish(int number, ETF2LStatus status, JsonObject answer) {
	Ticket ticket;
	s_Tickets.GetArray(number, ticket, sizeof(ticket));
	s_Tickets.Remove(number);
	delete ticket.body;
	Call_StartFunction(null, ticket.onAnswer);
	Call_PushCell(status);
	Call_PushCell(answer);
	Call_PushCell(ticket.context);
	Call_Finish();
	delete answer;
}

// What an answer of the API is; request names what was asked, for the log.
// Only ETF2LStatus_OK comes with the answer's JSON, which the caller
// deletes.
static ETF2LStatus Http_Classify(SteamWorksHTTPRequest request, bool hasAnswer, EHTTPStatusCode status,
                                 const char[] requestName, JsonObject &answer) {
	answer = null;
	if (!hasAnswer) {
		bool isTimedOut = false;
		request.GetWasTimedOut(isTimedOut);
		Http_NoteFailure("The request %s to the ETF2L API failed: %s", requestName,
		                 isTimedOut ? "no answer in time" : "no answer");
		return ETF2LStatus_Failed;
	}
	switch (view_as<HttpStatus>(status)) {
		case HttpStatus_OK: {
			if (!Http_ReadBody(request, answer)) {
				char directory[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
				ETF2L_Escape(s_TransferDirectory, directory, sizeof(directory));
				Http_NoteFailure("The answer of the ETF2L API to %s cannot be written into %s", requestName,
				                 directory);
				return ETF2LStatus_Failed;
			}
			if (answer == null) {
				Http_NoteFailure("The ETF2L API answered %s with something that is no JSON object", requestName);
				return ETF2LStatus_Failed;
			}
			Http_NoteSuccess();
			return ETF2LStatus_OK;
		}
		case HttpStatus_NotFound: {
			Http_NoteSuccess();
			return ETF2LStatus_NotFound;
		}
		case HttpStatus_TooManyRequests: {
			ETF2L_LogInfo("The ETF2L API's rate limit was hit twice for %s, giving up", requestName);
			return ETF2LStatus_RateLimited;
		}
	}
	Http_NoteFailure("The ETF2L API answered %s with status %d", requestName, status);
	return ETF2LStatus_Failed;
}

// The body of an answer as a JSON object, through a file of its own in the
// transfer directory, so no answer has to fit a buffer. False when the file
// cannot be written; else body is the object, null when it is no JSON
// object.
static bool Http_ReadBody(SteamWorksHTTPRequest request, JsonObject &body) {
	body = null;
	char bodyPath[PLATFORM_MAX_PATH];
	FormatEx(bodyPath, sizeof(bodyPath), "%s/%d.body", s_TransferDirectory, ++s_LastTransfer);
	// SteamWorks throws when it cannot open the file, which would leave the
	// request unfinished for good; a file that opens here opens there too.
	File probe = OpenFile(bodyPath, "wb");
	if (probe == null) {
		return false;
	}
	delete probe;
	if (!request.WriteResponseBodyToFile(bodyPath)) {
		DeleteFile(bodyPath);
		return false;
	}
	body = JsonObject.FromFile(bodyPath);
	DeleteFile(bodyPath);
	return true;
}

// The seconds until the API's rate limit resets, from the headers of its
// 429: Retry-After, else the reset time against this server's clock; -1
// when the answer tells neither.
static int Http_ReadRateLimitWait(SteamWorksHTTPRequest request) {
	int seconds;
	if (Http_ReadHeaderInt(request, HTTP_RETRY_AFTER_HEADER, seconds)) {
		return seconds;
	}
	int reset;
	if (Http_ReadHeaderInt(request, HTTP_RATE_LIMIT_RESET_HEADER, reset) && reset > 0) {
		return reset - GetTime();
	}
	return -1;
}

// Notes how many requests the API's rate limit has left after this answer;
// an answer that does not say leaves no limit known.
static void Http_NoteRemaining(SteamWorksHTTPRequest request) {
	int remaining;
	bool isTold = Http_ReadHeaderInt(request, HTTP_RATE_LIMIT_REMAINING_HEADER, remaining);
	s_Remaining = isTold ? remaining : HTTP_MAX_IN_FLIGHT;
	s_ReportedRemaining = isTold ? remaining : -1;
}

// The number in a header of the answer, asked for as written and in lower
// case. False when the answer has no such header.
static bool Http_ReadHeaderInt(SteamWorksHTTPRequest request, const char[] name, int &number) {
	char value[HTTP_HEADER_VALUE_LENGTH];
	bool hasHeader = request.GetResponseHeaderValue(name, value, sizeof(value));
	if (!hasHeader) {
		char lowerName[HTTP_HEADER_NAME_LENGTH];
		strcopy(lowerName, sizeof(lowerName), name);
		for (int i = 0; lowerName[i] != '\0'; i++) {
			lowerName[i] = CharToLower(lowerName[i]);
		}
		hasHeader = request.GetResponseHeaderValue(lowerName, value, sizeof(value));
	}
	if (!hasHeader) {
		return false;
	}
	TrimString(value);
	number = StringToInt(value);
	return true;
}

// Logs the first failure after a success; the ones that follow are told by
// their callbacks' status only.
static void Http_NoteFailure(const char[] format, any ...) {
	if (s_IsFailing) {
		return;
	}
	s_IsFailing = true;
	// Room for a request's path and an escaped directory whole, as a cut
	// would leave the directory's mark open.
	char message[HTTP_PATH_LENGTH + PLATFORM_MAX_PATH + 256];
	VFormat(message, sizeof(message), format, 2);
	ETF2L_LogError("%s. Further failures are not logged until the API answers again.", message);
}

static void Http_NoteSuccess() {
	if (!s_IsFailing) {
		return;
	}
	s_IsFailing = false;
	ETF2L_LogInfo("The ETF2L API answers again");
}

// Stops sending until the rate limit resets in the given seconds, or for the
// fallback delay when the API did not tell (-1).
static void Http_Block(int seconds) {
	if (s_IsBlocked) {
		return;
	}
	float delay = seconds >= 0 ? float(seconds + 1) : HTTP_RETRY_FALLBACK_DELAY;
	if (delay < 1.0) {
		delay = 1.0;
	}
	if (delay > HTTP_RETRY_MAX_DELAY) {
		delay = HTTP_RETRY_MAX_DELAY;
	}
	s_IsBlocked = true;
	s_BlockedUntil = GetTime() + RoundToCeil(delay);
	ETF2L_LogInfo("The ETF2L API's rate limit is used up, requests wait %.0f seconds", delay);
	CreateTimer(delay, Http_Timer_Unblock);
}

// After the wait one request goes first: the limit may have been used up
// again by others behind the same address.
static Action Http_Timer_Unblock(Handle timer) {
	s_IsBlocked = false;
	s_Remaining = 1;
	Http_SendQueued();
	return Plugin_Stop;
}
