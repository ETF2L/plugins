/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The answers of an endpoint's requests as the callbacks get them: read
 * from disk (cache.inc) and normalized (normalize.inc), or taken from the
 * API, stored as it sent them and normalized. Everything api.inc and
 * players.inc know of stored answers goes through here:
 *
 *   - A request asks for what is stored young enough, which with a max age
 *     of 0 is nothing, without reading the file; when the API fails, for
 *     what is stored however old.
 *   - A stored answer that does not normalize is logged and counts as not
 *     stored, so the API is asked and its answer replaces it.
 *   - A fresh answer is stored only when it normalizes, so an answer that is
 *     not what the API sends never replaces a stored one. Normalizing changes
 *     the tree, so a copy is normalized and the answer is stored as the API
 *     sent it.
 *
 * Every normalized answer returned is a tree of its own, which nothing here
 * changes again: callers may hand it to several callbacks.
 */

#if defined _etf2l_api_answers_included
#endinput
#endif
#define _etf2l_api_answers_included

#include <etf2l-api/json>
#include <etf2l-api>
#include <etf2l-api/cache>
#include <etf2l-api/endpoints>
#include <etf2l-api/normalize>

#define ANSWERS_PAYLOAD_KEY_LENGTH 32
// The max age of a stored answer that stands in for a failed request.
#define ANSWERS_ANY_AGE -1

/**
 * What is stored for the endpoint's request and younger than maxAge
 * seconds: Stored_Answer with the normalized answer, which the caller
 * deletes, Stored_NotFound for a 404, else Stored_None.
 */
StoredAnswer Answers_FindYoung(ETF2LEndpoint endpoint, const char[] key, int maxAge, JsonObject &normalized) {
	normalized = null;
	if (maxAge <= 0) {
		return Stored_None;
	}
	return Answers_Find(endpoint, key, maxAge, normalized);
}

/**
 * What is stored for the endpoint's request however old, as
 * Answers_FindYoung tells it.
 */
StoredAnswer Answers_FindAny(ETF2LEndpoint endpoint, const char[] key, JsonObject &normalized) {
	return Answers_Find(endpoint, key, ANSWERS_ANY_AGE, normalized);
}

/**
 * Takes the API's answer to the endpoint's request: stores it and returns
 * it normalized, which the caller deletes. Null, with nothing stored, when it
 * is not what the API sends for the endpoint. The answer stays the caller's.
 */
JsonObject Answers_Store(ETF2LEndpoint endpoint, const char[] key, JsonObject answer) {
	JsonObject copy = answer.DeepCopy();
	JsonObject normalized = Normalize_Answer(endpoint, copy);
	delete copy;
	if (normalized == null) {
		ETF2L_LogError("The ETF2L API's answer to %s is not what it sends for it, ignoring it", key);
		return null;
	}
	Cache_StoreAnswer(key, answer);
	return normalized;
}

/**
 * Answers_Store for what the API sent elsewhere, such as a player of POST
 * /players: it is stored as the answer of the endpoint's request, under the
 * field its answers hold it in.
 */
JsonObject Answers_StorePayload(ETF2LEndpoint endpoint, const char[] key, JsonObject payload) {
	char payloadKey[ANSWERS_PAYLOAD_KEY_LENGTH];
	Endpoints_GetPayloadKey(endpoint, payloadKey, sizeof(payloadKey));
	JsonObject answer = new JsonObject();
	answer.Set(payloadKey, payload);
	JsonObject normalized = Answers_Store(endpoint, key, answer);
	delete answer;
	return normalized;
}

/**
 * Stores that the API knows nothing of the request.
 */
void Answers_StoreNotFound(const char[] key) {
	Cache_StoreNotFound(key);
}

static StoredAnswer Answers_Find(ETF2LEndpoint endpoint, const char[] key, int maxAge, JsonObject &normalized) {
	normalized = null;
	JsonObject body;
	int age;
	StoredAnswer found = Cache_Find(key, body, age);
	bool isTooOld = found != Stored_None && maxAge != ANSWERS_ANY_AGE && age > maxAge;
	if (found == Stored_None || isTooOld) {
		delete body;
		return Stored_None;
	}
	if (found == Stored_NotFound) {
		return Stored_NotFound;
	}
	normalized = Normalize_Answer(endpoint, body);
	delete body;
	if (normalized == null) {
		ETF2L_LogError("The stored answer to %s is not what the ETF2L API sends for it, ignoring it", key);
		return Stored_None;
	}
	return Stored_Answer;
}
