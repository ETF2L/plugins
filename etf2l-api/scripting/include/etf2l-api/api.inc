/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The API client: every request of every plugin goes through here to the
 * ETF2L API v2, over SteamWorks, with SMJansson for the JSON.
 *
 *   - A request is named by its key, the path and query of its URL
 *     ("team/8081/matches?limit=5"). Plugins asking for the same key while
 *     it is on its way share one request.
 *   - An answer (200 or 404) is stored, a 200 only when it is what the API
 *     sends (answers.inc). A request whose stored answer is younger than its
 *     maxAge is answered from it; when the API fails, the stored answer
 *     stands in as ETF2LStatus_Stale.
 *   - The API allows 60 requests a minute for everyone behind the same
 *     address. http.inc paces the requests by what the API says is left; on
 *     a 429 every request waits until the limit resets, which the API
 *     announces in a header; the refused request is then sent once more and
 *     given up on a second 429.
 *
 * Callbacks always run on a later frame than the request was made on, with
 * the answer in the form answers.inc gives it, inside an object scope
 * (objects.inc). Sending, the queue and the rate limit are in http.inc, which
 * sends the requests in the order they were made here; what each endpoint
 * is in endpoints.inc; several players at once in players.inc.
 */

#if defined _etf2l_api_api_included
#endinput
#endif
#define _etf2l_api_api_included

#include <etf2l-api/json>
#include <etf2l-api>
#include <etf2l-api/query>
#include <etf2l-api/cache>
#include <etf2l-api/answers>
#include <etf2l-api/objects>
#include <etf2l-api/http>
#include <etf2l-api/endpoints>

#define API_KEY_LENGTH CACHE_REQUEST_LENGTH

#if API_KEY_LENGTH > HTTP_PATH_LENGTH
#error "A request's key must fit the path of an HTTP request"
#endif

// A plugin waiting for an answer. The forward holds its one callback, which
// SourceMod takes out when the plugin is unloaded.
enum struct Waiter {
	PrivateForward callback;
	any data;
}

// A request on its way, in s_Requests under its key. Its order is its
// place among the requests sent to the API.
enum struct Request {
	ETF2LEndpoint endpoint;
	int maxAge;
	int order;
	ArrayList waiters;
}

static ConVar s_CvarMaxAge;

static StringMap s_Requests;
static int s_LastOrder;

/**
 * Sets up the requests with the cvars of the URL, the timeout and the
 * default age of stored answers.
 */
void Api_Init(ConVar url, ConVar timeout, ConVar maxAge) {
	Http_Init(url, timeout);
	s_CvarMaxAge = maxAge;
	s_Requests = new StringMap();
}

/**
 * Creates the natives ETF2L_Request and ETF2L_GetApiStatus.
 */
void Api_CreateNatives() {
	CreateNative("ETF2L_Request", Native_Request);
	CreateNative("ETF2L_GetApiStatus", Native_GetApiStatus);
}

// ----------------------------------------------------------------- natives

static any Native_Request(Handle plugin, int numParams) {
	// The query is used up whatever else is wrong with the call.
	any query = GetNativeCell(3);
	if (!Query_IsUsable(query)) {
		return ThrowNativeError(SP_ERROR_PARAM, "ETF2L query %x was already used by a request", query);
	}
	char queryString[API_KEY_LENGTH];
	bool queryFits = Query_Consume(query, queryString, sizeof(queryString));

	ETF2LEndpoint endpoint = GetNativeCell(1);
	if (endpoint < ETF2LEndpoint_Bans || endpoint >= ETF2LEndpoint_Count) {
		return ThrowNativeError(SP_ERROR_PARAM, "Invalid ETF2L endpoint %d", endpoint);
	}
	int idLength;
	GetNativeStringLength(2, idLength);
	char id[ENDPOINTS_ID_LENGTH];
	GetNativeString(2, id, sizeof(id));
	if (idLength >= sizeof(id) || !Endpoints_IsValidId(endpoint, id)) {
		return ThrowNativeError(SP_ERROR_PARAM, "Invalid id \"%s\" for ETF2L endpoint %d", id, endpoint);
	}
	Function callback = GetNativeFunction(4);
	if (callback == INVALID_FUNCTION) {
		return ThrowNativeError(SP_ERROR_PARAM, "A request needs a callback");
	}
	int maxAge;
	if (!Api_ReadMaxAge(6, maxAge)) {
		return 0;
	}

	char key[API_KEY_LENGTH];
	if (!queryFits || !Endpoints_FormatKey(endpoint, id, queryString, key, sizeof(key))) {
		return ThrowNativeError(SP_ERROR_PARAM, "The query of the request is too long");
	}

	Waiter waiter;
	waiter.callback = Api_NewCallback(plugin, callback);
	waiter.data = GetNativeCell(5);
	Join(key, endpoint, maxAge, waiter);
	return 0;
}

static any Native_GetApiStatus(Handle plugin, int numParams) {
	int size = GetNativeCell(2);
	if (size < 1) {
		return ThrowNativeError(SP_ERROR_PARAM, "Invalid size %d of an ETF2LApiStatus", size);
	}
	ETF2LApiStatus status;
	Http_FillStatus(status);
	status.storedAnswers = Cache_CountStored();
	SetNativeArray(1, status, size < sizeof(status) ? size : sizeof(status));
	return 0;
}

/**
 * The maxAge parameter of a native with the default resolved. False after
 * throwing for an invalid one.
 */
bool Api_ReadMaxAge(int param, int &maxAge) {
	maxAge = GetNativeCell(param);
	if (maxAge < ETF2L_MAXAGE_DEFAULT) {
		ThrowNativeError(SP_ERROR_PARAM, "Invalid maxAge %d", maxAge);
		return false;
	}
	if (maxAge == ETF2L_MAXAGE_DEFAULT) {
		maxAge = s_CvarMaxAge.IntValue;
	}
	return true;
}

/**
 * A forward for one callback of a request: status, object, data.
 */
PrivateForward Api_NewCallback(Handle plugin, Function callback) {
	PrivateForward forwarded = new PrivateForward(ET_Ignore, Param_Cell, Param_Cell, Param_Cell);
	forwarded.AddFunction(plugin, callback);
	return forwarded;
}

/**
 * The place of a new request among the requests sent to the API.
 */
int Api_NextOrder() {
	return ++s_LastOrder;
}

// ----------------------------------------------------------- one request

// Adds the waiter to the request with this key, starting it when it is not
// on its way.
static void Join(const char[] key, ETF2LEndpoint endpoint, int maxAge, Waiter waiter) {
	Request request;
	if (s_Requests.GetArray(key, request, sizeof(request))) {
		// The shared request must be fresh enough for every waiter.
		request.waiters.PushArray(waiter);
		if (maxAge < request.maxAge) {
			request.maxAge = maxAge;
			s_Requests.SetArray(key, request, sizeof(request));
		}
		return;
	}
	request.endpoint = endpoint;
	request.maxAge = maxAge;
	request.order = Api_NextOrder();
	request.waiters = new ArrayList(sizeof(Waiter));
	request.waiters.PushArray(waiter);
	s_Requests.SetArray(key, request, sizeof(request));
	RequestFrame(Frame_BeginRequest, NewKeyPack(key));
}

// The key of a request through a frame or an answer of http.inc.
static DataPack NewKeyPack(const char[] key) {
	DataPack pack = new DataPack();
	pack.WriteString(key);
	return pack;
}

static void TakeKeyPack(DataPack pack, char[] key, int maxlength) {
	pack.Reset();
	pack.ReadString(key, maxlength);
	delete pack;
}

// The frame after a request was made: it is answered from disk or goes to
// the API.
static void Frame_BeginRequest(DataPack pack) {
	char key[API_KEY_LENGTH];
	TakeKeyPack(pack, key, sizeof(key));
	Request request;
	s_Requests.GetArray(key, request, sizeof(request));
	JsonObject stored;
	switch (Answers_FindYoung(request.endpoint, key, request.maxAge, stored)) {
		case Stored_Answer: {
			Deliver(key, ETF2LStatus_OK, stored);
			return;
		}
		case Stored_NotFound: {
			Deliver(key, ETF2LStatus_NotFound, null);
			return;
		}
	}
	Http_Get(key, request.order, OnRequestAnswered, NewKeyPack(key));
}

static void OnRequestAnswered(ETF2LStatus status, JsonObject answer, DataPack pack) {
	char key[API_KEY_LENGTH];
	TakeKeyPack(pack, key, sizeof(key));
	switch (status) {
		case ETF2LStatus_OK: {
			TakeAnswer(key, answer);
		}
		case ETF2LStatus_NotFound: {
			Answers_StoreNotFound(key);
			Deliver(key, ETF2LStatus_NotFound, null);
		}
		default: {
			AnswerFromStoredOr(key, status);
		}
	}
}

// A 200 is stored and handed out when it is what the API sends; else the
// request failed, and what is stored stays.
static void TakeAnswer(const char[] key, JsonObject answer) {
	Request request;
	s_Requests.GetArray(key, request, sizeof(request));
	JsonObject normalized = Answers_Store(request.endpoint, key, answer);
	if (normalized == null) {
		AnswerFromStoredOr(key, ETF2LStatus_Failed);
		return;
	}
	Deliver(key, ETF2LStatus_OK, normalized);
}

// Ends a request whose answer was not usable: with the stored answer
// however old as ETF2LStatus_Stale, a stored 404 as ETF2LStatus_NotFound,
// or with the status when nothing is stored.
static void AnswerFromStoredOr(const char[] key, ETF2LStatus status) {
	Request request;
	s_Requests.GetArray(key, request, sizeof(request));
	JsonObject stored;
	switch (Answers_FindAny(request.endpoint, key, stored)) {
		case Stored_Answer: {
			Deliver(key, ETF2LStatus_Stale, stored);
		}
		case Stored_NotFound: {
			Deliver(key, ETF2LStatus_NotFound, null);
		}
		default: {
			Deliver(key, status, null);
		}
	}
}

// Ends the request with this key: every waiter's callback runs with the
// status and the normalized answer, which is deleted afterwards; null for
// a status without one.
static void Deliver(const char[] key, ETF2LStatus status, JsonObject normalized) {
	Request request;
	s_Requests.GetArray(key, request, sizeof(request));
	// A callback may ask for the same key again, which is then a new request.
	s_Requests.Remove(key);

	int scope = Objects_BeginScope();
	ETF2LObject tracked = normalized == null ? view_as<ETF2LObject>(0) : Objects_Track(normalized);
	for (int i = 0; i < request.waiters.Length; i++) {
		Waiter waiter;
		request.waiters.GetArray(i, waiter);
		Api_Call(waiter.callback, waiter.data, status, tracked);
	}
	Objects_EndScope(scope);
	delete request.waiters;
}

/**
 * Runs a callback in a scope of its own and deletes its forward.
 */
void Api_Call(PrivateForward callback, any data, ETF2LStatus status, ETF2LObject answer) {
	int scope = Objects_BeginScope();
	Call_StartForward(callback);
	Call_PushCell(status);
	Call_PushCell(answer);
	Call_PushCell(data);
	Call_Finish();
	Objects_EndScope(scope);
	delete callback;
}
