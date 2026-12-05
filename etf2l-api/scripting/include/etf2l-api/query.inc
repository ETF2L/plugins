/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The queries of list requests: an ETF2LQuery is an ArrayList of this
 * plugin holding the query parameters as "name=value", both URL encoded.
 * The request it is given to turns it into a query string with the
 * parameters sorted, so that the same filters always give the same string
 * (the string is part of the key an answer is stored under), and deletes
 * it. A query never given to a request is deleted when the plugin that
 * created it unloads: it is a handle of this plugin, which SourceMod would
 * not free with that one's own handles.
 */

#if defined _etf2l_api_query_included
#endinput
#endif
#define _etf2l_api_query_included

#include <etf2l-api/util>

#define QUERY_NAME_LENGTH 32
#define QUERY_VALUE_LENGTH 128
// A name, "[]" and a value, each character encoded as three, "=" and the
// end.
#define QUERY_PARAM_LENGTH ((QUERY_NAME_LENGTH + 2 + QUERY_VALUE_LENGTH) * 3 + 2)

// The queries that were created and not yet used up, each with the plugin
// that created it.
static IntMap s_Owners;

stock void Query_Init() {
	s_Owners = new IntMap();
}

stock void Query_CreateNatives() {
	CreateNative("ETF2LQuery.ETF2LQuery", Query_Native_Create);
	CreateNative("ETF2LQuery.SetString", Query_Native_SetString);
	CreateNative("ETF2LQuery.SetInt", Query_Native_SetInt);
	CreateNative("ETF2LQuery.AddString", Query_Native_AddString);
	CreateNative("ETF2LQuery.AddInt", Query_Native_AddInt);
}

// Whether the cell is null or a query that can still be used. Check before
// Query_Consume, which trusts it.
stock bool Query_IsUsable(any query) {
	if (query == 0) {
		return true;
	}
	return s_Owners.ContainsKey(query);
}

// Deletes the queries the plugin created and never gave to a request.
stock void Query_DeleteOwnedBy(Handle plugin) {
	ArrayList queries = s_Owners.Keys();
	for (int i = 0; i < queries.Length; i++) {
		ArrayList params = queries.Get(i);
		Handle owner;
		s_Owners.GetValue(view_as<int>(params), owner);
		if (owner != plugin) {
			continue;
		}
		s_Owners.Remove(view_as<int>(params));
		delete params;
	}
	delete queries;
}

// Writes the query string ("limit=3&page=2", empty for null or no
// parameters) and deletes the query. False when the string does not fit;
// the query is deleted all the same.
stock bool Query_Consume(any query, char[] output, int maxlength) {
	output[0] = '\0';
	if (query == 0) {
		return true;
	}
	ArrayList params = view_as<ArrayList>(query);
	s_Owners.Remove(query);

	params.Sort(Sort_Ascending, Sort_String);
	bool fits = true;
	for (int i = 0; i < params.Length && fits; i++) {
		char param[QUERY_PARAM_LENGTH];
		params.GetString(i, param, sizeof(param));
		int length = strlen(output);
		fits = length + strlen(param) + 1 < maxlength;
		if (fits) {
			FormatEx(output[length], maxlength - length, "%s%s", i > 0 ? "&" : "", param);
		}
	}
	delete params;
	return fits;
}

static any Query_Native_Create(Handle plugin, int numParams) {
	ArrayList params = new ArrayList(ByteCountToCells(QUERY_PARAM_LENGTH));
	s_Owners.SetValue(view_as<int>(params), plugin);
	return params;
}

static any Query_Native_SetString(Handle plugin, int numParams) {
	char value[QUERY_VALUE_LENGTH];
	return Query_ReadValue(value, sizeof(value)) && Query_Put(value, false);
}

static any Query_Native_SetInt(Handle plugin, int numParams) {
	char value[QUERY_VALUE_LENGTH];
	IntToString(GetNativeCell(3), value, sizeof(value));
	return Query_Put(value, false);
}

static any Query_Native_AddString(Handle plugin, int numParams) {
	char value[QUERY_VALUE_LENGTH];
	return Query_ReadValue(value, sizeof(value)) && Query_Put(value, true);
}

static any Query_Native_AddInt(Handle plugin, int numParams) {
	char value[QUERY_VALUE_LENGTH];
	IntToString(GetNativeCell(3), value, sizeof(value));
	return Query_Put(value, true);
}

// The value parameter of a native. False after throwing when it is too
// long.
static bool Query_ReadValue(char[] value, int maxlength) {
	int length;
	GetNativeStringLength(3, length);
	if (length >= maxlength) {
		ThrowNativeError(SP_ERROR_PARAM, "Query value of %d characters is too long (at most %d)", length,
		                 maxlength - 1);
		return false;
	}
	GetNativeString(3, value, maxlength);
	return true;
}

// Puts name=value into the query of the running native: as the only value
// of the name, or as one more value of the list parameter "name[]". False
// after throwing for an unusable query or an invalid name.
static bool Query_Put(const char[] value, bool isListValue) {
	any query = GetNativeCell(1);
	if (query == 0 || !Query_IsUsable(query)) {
		ThrowNativeError(SP_ERROR_PARAM, "ETF2L query %x is null or was already used by a request", query);
		return false;
	}
	int nameLength;
	GetNativeStringLength(2, nameLength);
	char name[QUERY_NAME_LENGTH];
	GetNativeString(2, name, sizeof(name));
	if (nameLength >= sizeof(name)) {
		ThrowNativeError(SP_ERROR_PARAM, "Query parameter name of %d characters is too long (at most %d)", nameLength,
		                 sizeof(name) - 1);
		return false;
	}
	if (!Query_IsParamName(name)) {
		ThrowNativeError(SP_ERROR_PARAM,
		                 "\"%s\" is no query parameter name "
		                 ... "(a lower case letter, then lower case letters, digits and \"_\")",
		                 name);
		return false;
	}

	char prefix[QUERY_PARAM_LENGTH];
	Util_AppendUrlEncoded(prefix, sizeof(prefix), name);
	StrCat(prefix, sizeof(prefix), isListValue ? "%5B%5D=" : "=");
	char param[QUERY_PARAM_LENGTH];
	strcopy(param, sizeof(param), prefix);
	Util_AppendUrlEncoded(param, sizeof(param), value);

	ArrayList params = view_as<ArrayList>(query);
	if (!isListValue) {
		Query_RemovePrefixed(params, prefix);
	}
	if (params.FindString(param) == -1) {
		params.PushString(param);
	}
	return true;
}

// A name starts with a lower case letter and goes on with lower case
// letters, digits and "_", as the API's names do (clan1, clan2).
static bool Query_IsParamName(const char[] name) {
	if (name[0] < 'a' || name[0] > 'z') {
		return false;
	}
	for (int i = 1; name[i] != '\0'; i++) {
		bool isLetter = name[i] >= 'a' && name[i] <= 'z';
		bool isDigit = name[i] >= '0' && name[i] <= '9';
		if (!isLetter && !isDigit && name[i] != '_') {
			return false;
		}
	}
	return true;
}

static void Query_RemovePrefixed(ArrayList params, const char[] prefix) {
	int prefixLength = strlen(prefix);
	for (int i = params.Length - 1; i >= 0; i--) {
		char param[QUERY_PARAM_LENGTH];
		params.GetString(i, param, sizeof(param));
		if (strncmp(param, prefix, prefixLength) == 0) {
			params.Erase(i);
		}
	}
}
