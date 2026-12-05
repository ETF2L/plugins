/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Methodmaps over SMJansson's natives for the JSON this plugin reads and
 * builds. Every handle a method returns is a new one the caller deletes;
 * it shares its value with the tree it came from. A missing key, a key
 * holding JSON null and an index out of range all read as not there, so
 * no reader has to tell them apart.
 */

#if defined _etf2l_api_json_included
#endinput
#endif
#define _etf2l_api_json_included

#include <smjansson>

#define JSON_ERROR_LENGTH 160

methodmap JsonValue < Handle {
	property bool IsObject {
		public get() {
			return json_typeof(this) == JSON_OBJECT;
		}
	}
	property bool IsArray {
		public get() {
			return json_typeof(this) == JSON_ARRAY;
		}
	}
}

// A value that is missing or JSON null is no value: null, with any handle
// to JSON null deleted.
static stock JsonValue Json_ValueOrNull(Handle value) {
	if (value != null && json_typeof(value) == JSON_NULL) {
		delete value;
	}
	return view_as<JsonValue>(value);
}

static stock int Json_IntOf(Handle value) {
	return value != null && json_typeof(value) == JSON_INTEGER ? json_integer_value(value) : 0;
}

// True for JSON true and for an integer other than 0, which the API sends
// for some truth values.
static stock bool Json_BoolOf(Handle value) {
	if (value == null) {
		return false;
	}
	json_type type = json_typeof(value);
	return type == JSON_TRUE || (type == JSON_INTEGER && json_integer_value(value) != 0);
}

static stock bool Json_StringOf(Handle value, char[] buffer, int maxlength) {
	if (value == null || json_typeof(value) != JSON_STRING) {
		return false;
	}
	json_string_value(value, buffer, maxlength);
	return true;
}

methodmap JsonObject < JsonValue {
	public JsonObject() {
		return view_as<JsonObject>(json_object());
	}

	// The object in a file, null when the file is missing or holds no JSON
	// object. Logs nothing: the caller tells what the file was.
	public static JsonObject FromFile(const char[] path) {
		char file[PLATFORM_MAX_PATH];
		strcopy(file, sizeof(file), path);
		char error[JSON_ERROR_LENGTH];
		int line, column;
		Handle value = json_load_file_ex(file, error, sizeof(error), line, column);
		if (value != null && json_typeof(value) != JSON_OBJECT) {
			delete value;
		}
		return view_as<JsonObject>(value);
	}

	// A tree of its own with the same content, which changing leaves this one
	// as it is.
	public JsonObject DeepCopy() {
		return view_as<JsonObject>(json_deep_copy(this));
	}

	public bool ToFile(const char[] path) {
		return json_dump_file_ex(this, path, JSON_COMPACT);
	}

	// The object as compact JSON text; false when it does not fit.
	public bool ToString(char[] buffer, int maxlength) {
		int length = json_dump_ex(this, buffer, maxlength, JSON_COMPACT);
		return length >= 0 && length < maxlength;
	}

	// True when the key holds a value that is not JSON null.
	public bool Has(const char[] key) {
		JsonValue value = Json_ValueOrNull(json_object_get(this, key));
		bool has = value != null;
		delete value;
		return has;
	}

	// The value of the key, null when it is missing or JSON null.
	public JsonValue Get(const char[] key) {
		return Json_ValueOrNull(json_object_get(this, key));
	}

	// The value of the key when it is an object, else null.
	public JsonObject GetObject(const char[] key) {
		JsonValue value = this.Get(key);
		if (value != null && !value.IsObject) {
			delete value;
		}
		return view_as<JsonObject>(value);
	}

	// The value of the key when it is an array, else null.
	public JsonArray GetArray(const char[] key) {
		JsonValue value = this.Get(key);
		if (value != null && !value.IsArray) {
			delete value;
		}
		return view_as<JsonArray>(value);
	}

	// The integer of the key, defaultValue when the key is missing or JSON
	// null, 0 when it holds something else.
	public int GetInt(const char[] key, int defaultValue = 0) {
		JsonValue value = this.Get(key);
		if (value == null) {
			return defaultValue;
		}
		int result = Json_IntOf(value);
		delete value;
		return result;
	}

	public bool GetBool(const char[] key) {
		JsonValue value = this.Get(key);
		bool result = Json_BoolOf(value);
		delete value;
		return result;
	}

	// False when the key holds no string; the buffer is then unchanged.
	public bool GetString(const char[] key, char[] buffer, int maxlength) {
		JsonValue value = this.Get(key);
		bool isText = Json_StringOf(value, buffer, maxlength);
		delete value;
		return isText;
	}

	// The keys that fit into keyLength, in the object's order; none for a
	// value that is no object. The caller deletes the list.
	public ArrayList Keys(int keyLength) {
		ArrayList keys = new ArrayList(ByteCountToCells(keyLength));
		if (!this.IsObject) {
			return keys;
		}
		char[] key = new char[keyLength];
		for (Handle iterator = json_object_iter(this); iterator != null;
		     iterator = json_object_iter_next(this, iterator)) {
			int length = json_object_iter_key(iterator, key, keyLength);
			if (length >= 0 && length < keyLength) {
				keys.PushString(key);
			}
		}
		return keys;
	}

	// Stores the value itself, not a copy; the caller keeps its handle.
	public void Set(const char[] key, Handle value) {
		json_object_set(this, key, value);
	}

	public void SetInt(const char[] key, int value) {
		json_object_set_new(this, key, json_integer(value));
	}

	public void SetString(const char[] key, const char[] value) {
		json_object_set_new(this, key, json_string(value));
	}

	public void Remove(const char[] key) {
		json_object_del(this, key);
	}
}

methodmap JsonArray < JsonValue {
	public JsonArray() {
		return view_as<JsonArray>(json_array());
	}

	property int Length {
		public get() {
			return json_array_size(this);
		}
	}

	// The item at the index, null when there is none or it is JSON null.
	public JsonValue Get(int index) {
		return Json_ValueOrNull(json_array_get(this, index));
	}

	// The item at the index when it is an object, else null.
	public JsonObject GetObject(int index) {
		JsonValue value = this.Get(index);
		if (value != null && !value.IsObject) {
			delete value;
		}
		return view_as<JsonObject>(value);
	}

	// False when the item is no string; the buffer is then unchanged.
	public bool GetString(int index, char[] buffer, int maxlength) {
		JsonValue value = this.Get(index);
		bool isText = Json_StringOf(value, buffer, maxlength);
		delete value;
		return isText;
	}

	// Appends the value itself, not a copy; the caller keeps its handle.
	public void Push(Handle value) {
		json_array_append(this, value);
	}
}
