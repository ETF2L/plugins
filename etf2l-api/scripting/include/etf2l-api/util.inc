/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * What several modules share: URL encoding for the paths and queries of
 * requests, the directory below SourceMod's where the plugin keeps the
 * stored answers (cache.inc) and the bodies of answers (http.inc), and maps
 * keyed by numbers, such as the numbers of tickets or handles.
 */

#if defined _etf2l_api_util_included
#endinput
#endif
#define _etf2l_api_util_included

#define DATA_DIRECTORY "data/etf2l-api"
#define INT_KEY_LENGTH 12
#define DATA_DIRECTORY_MODE \
	(FPERM_U_READ | FPERM_U_WRITE | FPERM_U_EXEC | FPERM_G_READ | FPERM_G_EXEC | FPERM_O_READ | FPERM_O_EXEC)

// The path of a subdirectory of the data directory, which is created with
// it when it is missing. False when it cannot be created.
stock bool Util_PrepareDataDirectory(const char[] subdirectory, char[] path, int maxlength) {
	char parent[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, parent, sizeof(parent), DATA_DIRECTORY);
	FormatEx(path, maxlength, "%s/%s", parent, subdirectory);
	return Util_EnsureDirectory(parent) && Util_EnsureDirectory(path);
}

static stock bool Util_EnsureDirectory(const char[] path) {
	return DirExists(path) || CreateDirectory(path, DATA_DIRECTORY_MODE);
}

// Appends text to output with everything but unreserved characters
// percent-encoded. False when output is too small; it is then cut off.
stock bool Util_AppendUrlEncoded(char[] output, int maxlength, const char[] text) {
	int write = strlen(output);
	static const char hex[] = "0123456789ABCDEF";
	for (int read = 0; text[read] != '\0'; read++) {
		int character = text[read] & 0xFF;
		bool isUnreserved = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
			(character >= '0' && character <= '9')
			|| character == '-' || character == '_' || character == '.' || character == '~';
		int needed = isUnreserved ? 1 : 3;
		if (write + needed >= maxlength) {
			output[write] = '\0';
			return false;
		}
		if (isUnreserved) {
			output[write++] = character;
			continue;
		}
		output[write++] = '%';
		output[write++] = hex[character >> 4];
		output[write++] = hex[character & 0xF];
	}
	output[write] = '\0';
	return true;
}

// A map keyed by numbers: a StringMap whose keys are the numbers written
// out, which no caller has to write.
methodmap IntMap < Handle {
	public IntMap() {
		return view_as<IntMap>(new StringMap());
	}

	public bool ContainsKey(int key) {
		char name[INT_KEY_LENGTH];
		IntToString(key, name, sizeof(name));
		return view_as<StringMap>(this).ContainsKey(name);
	}

	public bool GetValue(int key, any &value) {
		char name[INT_KEY_LENGTH];
		IntToString(key, name, sizeof(name));
		return view_as<StringMap>(this).GetValue(name, value);
	}

	public void SetValue(int key, any value) {
		char name[INT_KEY_LENGTH];
		IntToString(key, name, sizeof(name));
		view_as<StringMap>(this).SetValue(name, value);
	}

	public bool GetArray(int key, any[] array, int size) {
		char name[INT_KEY_LENGTH];
		IntToString(key, name, sizeof(name));
		return view_as<StringMap>(this).GetArray(name, array, size);
	}

	public void SetArray(int key, const any[] array, int size) {
		char name[INT_KEY_LENGTH];
		IntToString(key, name, sizeof(name));
		view_as<StringMap>(this).SetArray(name, array, size);
	}

	public void Remove(int key) {
		char name[INT_KEY_LENGTH];
		IntToString(key, name, sizeof(name));
		view_as<StringMap>(this).Remove(name);
	}

	// The keys, in no particular order. The caller deletes the list.
	public ArrayList Keys() {
		StringMapSnapshot snapshot = view_as<StringMap>(this).Snapshot();
		ArrayList keys = new ArrayList();
		for (int i = 0; i < snapshot.Length; i++) {
			char name[INT_KEY_LENGTH];
			snapshot.GetKey(i, name, sizeof(name));
			keys.Push(StringToInt(name));
		}
		delete snapshot;
		return keys;
	}
}
