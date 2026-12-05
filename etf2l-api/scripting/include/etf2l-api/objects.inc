/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The objects handed to other plugins: SMJansson handles this plugin owns,
 * valid while the callback they were given to runs. A delivery opens a
 * scope, every handle given out during it is tracked, and the end of the
 * scope deletes them all, so a plugin never deletes one and cannot leak one.
 * The natives of ETF2LObject read fields by path and refuse any handle that
 * is not tracked and any path with a part longer than a key may be.
 */

#if defined _etf2l_api_objects_included
#endinput
#endif
#define _etf2l_api_objects_included

#include <etf2l-api/json>
#include <etf2l-api/util>

#define OBJECT_KEY_LENGTH 64
// The longest text, with its end, a getter copies; a longer one is cut.
#define OBJECT_TEXT_LENGTH 65536

// The tracked handles in the order they were given out, and the same
// handles as keys for the lookup.
static ArrayList s_Tracked;
static IntMap s_IsTracked;
// What a getter copies a text through: a buffer sized by the caller would
// have to fit the plugin's heap, which a large one does not.
static char s_Text[OBJECT_TEXT_LENGTH];

stock void Objects_Init() {
	s_Tracked = new ArrayList();
	s_IsTracked = new IntMap();
}

stock void Objects_CreateNatives() {
	CreateNative("ETF2LObject.Has", Objects_Native_Has);
	CreateNative("ETF2LObject.GetInt", Objects_Native_GetInt);
	CreateNative("ETF2LObject.GetBool", Objects_Native_GetBool);
	CreateNative("ETF2LObject.GetString", Objects_Native_GetString);
	CreateNative("ETF2LObject.GetLength", Objects_Native_GetLength);
	CreateNative("ETF2LObject.GetObject", Objects_Native_GetObject);
	CreateNative("ETF2LObject.GetItem", Objects_Native_GetItem);
	CreateNative("ETF2LObject.GetItemString", Objects_Native_GetItemString);
}

// Opens a scope; give the result to Objects_EndScope.
stock int Objects_BeginScope() {
	return s_Tracked.Length;
}

// Deletes every handle tracked since the scope was opened.
stock void Objects_EndScope(int scope) {
	for (int i = s_Tracked.Length - 1; i >= scope; i--) {
		JsonValue json = s_Tracked.Get(i);
		s_IsTracked.Remove(view_as<int>(json));
		delete json;
	}
	s_Tracked.Resize(scope);
}

// Takes over a handle: it is valid for other plugins until the innermost
// open scope ends, which deletes it.
stock ETF2LObject Objects_Track(JsonValue json) {
	s_Tracked.Push(json);
	s_IsTracked.SetValue(view_as<int>(json), true);
	return view_as<ETF2LObject>(json);
}

// The object a native was called on, null after throwing the native's
// error when it is none a running callback was given.
static JsonObject Objects_FromNative() {
	int handle = GetNativeCell(1);
	if (handle == 0 || !s_IsTracked.ContainsKey(handle)) {
		ThrowNativeError(SP_ERROR_PARAM,
		                 "ETF2L object %x is null or no longer valid: "
		                 ... "objects only live until the callback they were given to returns",
		                 handle);
		return null;
	}
	return view_as<JsonObject>(handle);
}

// The object holding the last segment of the path, which goes into key;
// null when the path leads through something missing or no object. The
// result is root itself or a new handle: release it with Objects_Release.
static JsonObject Objects_Descend(JsonObject root, const char[] path, char[] key, int keyLength) {
	JsonObject current = root;
	int start = 0;
	int dot;
	while ((dot = FindCharInString(path[start], '.')) != -1) {
		char segment[OBJECT_KEY_LENGTH];
		strcopy(segment, dot + 1 < sizeof(segment) ? dot + 1 : sizeof(segment), path[start]);
		JsonObject next = current.GetObject(segment);
		Objects_Release(current, root);
		if (next == null) {
			return null;
		}
		current = next;
		start += dot + 1;
	}
	strcopy(key, keyLength, path[start]);
	return current;
}

// Whether every part of the path between the dots fits a key of this
// length, which Objects_Descend would cut off otherwise.
static bool Objects_HasShortSegments(const char[] path, int keyLength) {
	int segmentLength = 0;
	for (int i = 0; path[i] != '\0'; i++) {
		segmentLength = path[i] == '.' ? 0 : segmentLength + 1;
		if (segmentLength >= keyLength) {
			return false;
		}
	}
	return true;
}

static void Objects_Release(JsonObject holder, JsonObject root) {
	if (holder != root) {
		delete holder;
	}
}

// The parameters every field native starts with: the object and the path.
// False after an error was thrown or when the field is missing or null;
// else holder and key name the field, and holder must be released.
static bool Objects_FindField(JsonObject &root, JsonObject &holder, char[] key, int keyLength) {
	root = Objects_FromNative();
	if (root == null) {
		return false;
	}
	int pathLength;
	GetNativeStringLength(2, pathLength);
	char[] path = new char[pathLength + 1];
	GetNativeString(2, path, pathLength + 1);
	if (!Objects_HasShortSegments(path, keyLength)) {
		ThrowNativeError(SP_ERROR_PARAM, "The path \"%s\" has a part longer than %d characters", path, keyLength - 1);
		return false;
	}

	holder = Objects_Descend(root, path, key, keyLength);
	if (holder == null) {
		return false;
	}
	if (!holder.Has(key)) {
		Objects_Release(holder, root);
		return false;
	}
	return true;
}

static any Objects_Native_Has(Handle plugin, int numParams) {
	JsonObject root, holder;
	char key[OBJECT_KEY_LENGTH];
	if (!Objects_FindField(root, holder, key, sizeof(key))) {
		return false;
	}
	Objects_Release(holder, root);
	return true;
}

static any Objects_Native_GetInt(Handle plugin, int numParams) {
	JsonObject root, holder;
	char key[OBJECT_KEY_LENGTH];
	if (!Objects_FindField(root, holder, key, sizeof(key))) {
		return GetNativeCell(3);
	}
	int value = holder.GetInt(key);
	Objects_Release(holder, root);
	return value;
}

// The API sends most truth values as true and false, some as 1 and 0.
static any Objects_Native_GetBool(Handle plugin, int numParams) {
	JsonObject root, holder;
	char key[OBJECT_KEY_LENGTH];
	if (!Objects_FindField(root, holder, key, sizeof(key))) {
		return false;
	}
	bool value = holder.GetBool(key);
	Objects_Release(holder, root);
	return value;
}

// How much of s_Text a getter fills for a caller's buffer of maxlength: as
// much, but at most all of it.
static int Objects_TextLength(int maxlength) {
	return maxlength < OBJECT_TEXT_LENGTH ? maxlength : OBJECT_TEXT_LENGTH;
}

static any Objects_Native_GetString(Handle plugin, int numParams) {
	int maxlength = GetNativeCell(4);
	if (maxlength < 1) {
		return ThrowNativeError(SP_ERROR_PARAM, "Buffer size %d is too small", maxlength);
	}
	SetNativeString(3, "", maxlength);

	JsonObject root, holder;
	char key[OBJECT_KEY_LENGTH];
	if (!Objects_FindField(root, holder, key, sizeof(key))) {
		return false;
	}
	bool isText = holder.GetString(key, s_Text, Objects_TextLength(maxlength));
	Objects_Release(holder, root);
	if (isText) {
		SetNativeString(3, s_Text, maxlength);
	}
	return isText;
}

// The list field of the native's object and path, null (after an error
// was thrown or) when it is missing. The caller deletes it.
static JsonArray Objects_FindList() {
	JsonObject root, holder;
	char key[OBJECT_KEY_LENGTH];
	if (!Objects_FindField(root, holder, key, sizeof(key))) {
		return null;
	}
	JsonArray list = holder.GetArray(key);
	Objects_Release(holder, root);
	return list;
}

static any Objects_Native_GetLength(Handle plugin, int numParams) {
	JsonArray list = Objects_FindList();
	if (list == null) {
		return 0;
	}
	int length = list.Length;
	delete list;
	return length;
}

static any Objects_Native_GetObject(Handle plugin, int numParams) {
	JsonObject root, holder;
	char key[OBJECT_KEY_LENGTH];
	if (!Objects_FindField(root, holder, key, sizeof(key))) {
		return 0;
	}
	JsonObject value = holder.GetObject(key);
	Objects_Release(holder, root);
	return value == null ? view_as<ETF2LObject>(0) : Objects_Track(value);
}

static any Objects_Native_GetItem(Handle plugin, int numParams) {
	JsonArray list = Objects_FindList();
	if (list == null) {
		return 0;
	}
	int index = GetNativeCell(3);
	JsonObject item = index >= 0 ? list.GetObject(index) : null;
	delete list;
	return item == null ? view_as<ETF2LObject>(0) : Objects_Track(item);
}

static any Objects_Native_GetItemString(Handle plugin, int numParams) {
	int maxlength = GetNativeCell(5);
	if (maxlength < 1) {
		return ThrowNativeError(SP_ERROR_PARAM, "Buffer size %d is too small", maxlength);
	}
	SetNativeString(4, "", maxlength);

	JsonArray list = Objects_FindList();
	if (list == null) {
		return false;
	}
	int index = GetNativeCell(3);
	bool isText = index >= 0 && index < list.Length && list.GetString(index, s_Text, Objects_TextLength(maxlength));
	delete list;
	if (isText) {
		SetNativeString(4, s_Text, maxlength);
	}
	return isText;
}
