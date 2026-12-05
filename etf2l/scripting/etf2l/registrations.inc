/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The registrations of other plugins, subcommands and menu entries alike:
 * a name with admin flags and callbacks that a plugin gives the ETF2L
 * plugin. A registration belongs to its owner, the plugin that made it, and
 * ends with it: SourceMod takes the functions of an unloaded plugin out of
 * every forward, so a registration whose callback has no function left is
 * dropped the next time its registry is looked at. While its owner is
 * paused or failed, SourceMod keeps its functions but never calls them: the
 * registration keeps its name then, but is neither listed nor run.
 *
 * Each kind keeps a Registry of its own, with its own names, nouns for the
 * native errors and admin overrides "<prefix><name>". A kind's enum struct
 * starts with a Registration, followed by what is its own; the registry
 * reads that first block of every element and never the rest.
 */

#if defined _etf2l_registrations_included
#endinput
#endif
#define _etf2l_registrations_included

// The buffer of a registered name, its terminator included.
#define REGISTERED_NAME_LENGTH 32
#define REGISTRY_TEXT_LENGTH 32

enum struct Registration {
	char name[REGISTERED_NAME_LENGTH];
	// Registrations are sorted by it, then by name.
	int sortKey;
	int adminFlags;
	Handle owner;
	// The callback that uses the registration; whether it still has a
	// function tells whether the owner is loaded.
	PrivateForward callback;
	// The callback that changes how the registration is shown to a client,
	// null when it has none.
	PrivateForward displayCallback;
}

enum struct Registry {
	// The kind's enum structs, each starting with its Registration, sorted.
	ArrayList elements;
	// The words of the native errors, such as "subcommand", "name",
	// "callback" and "is already registered".
	char noun[REGISTRY_TEXT_LENGTH];
	char nameNoun[REGISTRY_TEXT_LENGTH];
	char callbackNoun[REGISTRY_TEXT_LENGTH];
	char takenPhrase[REGISTRY_TEXT_LENGTH];
	char overridePrefix[REGISTRY_TEXT_LENGTH];

	void Init(int elementSize, const char[] noun, const char[] nameNoun, const char[] callbackNoun,
	          const char[] takenPhrase, const char[] overridePrefix) {
		if (elementSize < sizeof(Registration)) {
			SetFailState("A registry of %ss needs elements that start with a Registration", noun);
		}
		this.elements = new ArrayList(elementSize);
		strcopy(this.noun, sizeof(this.noun), noun);
		strcopy(this.nameNoun, sizeof(this.nameNoun), nameNoun);
		strcopy(this.callbackNoun, sizeof(this.callbackNoun), callbackNoun);
		strcopy(this.takenPhrase, sizeof(this.takenPhrase), takenPhrase);
		strcopy(this.overridePrefix, sizeof(this.overridePrefix), overridePrefix);
	}

	// Reads a registered name from a native parameter. False when it is none;
	// the native's error is thrown then and the native must return.
	bool ReadName(int param, char[] name, int maxlength) {
		if (Registry_ReadNameParam(param, name, maxlength)) {
			return true;
		}
		ThrowNativeError(SP_ERROR_PARAM,
		                 "\"%s\" is no %s %s (a lower case letter, then lower case letters, digits, \"_\" and \"-\", at most %d characters)",
		                 name, this.noun, this.nameNoun, REGISTERED_NAME_LENGTH - 1);
		return false;
	}

	// Reads the callback of the registration name from a native parameter.
	// INVALID_FUNCTION when there is none; the native's error is thrown then
	// and the native must return.
	Function ReadCallback(int param, const char[] name) {
		Function callback = GetNativeFunction(param);
		if (callback == INVALID_FUNCTION) {
			ThrowNativeError(SP_ERROR_PARAM, "The %s \"%s\" needs a %s", this.noun, name, this.callbackNoun);
		}
		return callback;
	}

	// Frees the name for the plugin: its own registration of that name is
	// removed, since registering again replaces it. False when another
	// plugin has the name; the native's error is thrown then and the native
	// must return.
	bool Claim(Handle plugin, const char[] name) {
		int index = this.IndexOf(name);
		if (index == -1) {
			return true;
		}
		Registration registered;
		this.elements.GetArray(index, registered, sizeof(registered));
		if (registered.owner != plugin) {
			char owner[PLATFORM_MAX_PATH];
			GetPluginFilename(registered.owner, owner, sizeof(owner));
			ThrowNativeError(SP_ERROR_PARAM, "The %s \"%s\" %s by %s", this.noun, name, this.takenPhrase, owner);
			return false;
		}
		this.RemoveAt(index);
		return true;
	}

	// Adds an element whose name was claimed, in its sorted place. Its
	// callbacks are the registry's from now on.
	void Insert(const any[] element) {
		this.elements.PushArray(element);
		this.elements.SortCustom(Registry_CompareElements);
	}

	// Removes the plugin's registration of that name. False when the plugin
	// has none.
	bool RemoveOwned(Handle plugin, const char[] name) {
		int index = this.IndexOf(name);
		if (index == -1) {
			return false;
		}
		Registration registered;
		this.elements.GetArray(index, registered, sizeof(registered));
		if (registered.owner != plugin) {
			return false;
		}
		this.RemoveAt(index);
		return true;
	}

	// The element of a running plugin with this name; false when there is
	// none.
	bool Find(const char[] name, any[] element) {
		int index = this.IndexOf(name);
		if (index == -1) {
			return false;
		}
		this.elements.GetArray(index, element);
		return Registry_IsOwnerRunning(index, this.elements);
	}

	// A copy of the elements of running plugins, in their order, for the
	// caller to read and delete. Callbacks run while reading it may change
	// the registry, never the copy.
	ArrayList Snapshot() {
		this.RemoveDead();
		ArrayList running = this.elements.Clone();
		for (int i = running.Length - 1; i >= 0; i--) {
			if (!Registry_IsOwnerRunning(i, running)) {
				running.Erase(i);
			}
		}
		return running;
	}

	// A client may use a registration with its flags unless the override
	// "<prefix><name>" says otherwise.
	bool HasAccess(int client, Registration registration) {
		char override[REGISTRY_TEXT_LENGTH + REGISTERED_NAME_LENGTH];
		FormatEx(override, sizeof(override), "%s%s", this.overridePrefix, registration.name);
		return CheckCommandAccess(client, override, registration.adminFlags, true);
	}

	// The index of the registration of a loaded plugin with this name, -1
	// when there is none.
	int IndexOf(const char[] name) {
		this.RemoveDead();
		for (int i = 0; i < this.elements.Length; i++) {
			Registration registration;
			this.elements.GetArray(i, registration, sizeof(registration));
			if (StrEqual(registration.name, name)) {
				return i;
			}
		}
		return -1;
	}

	// Drops the registrations whose owner was unloaded.
	void RemoveDead() {
		for (int i = this.elements.Length - 1; i >= 0; i--) {
			Registration registration;
			this.elements.GetArray(i, registration, sizeof(registration));
			if (!Registry_IsCallbackAlive(registration.callback)) {
				this.RemoveAt(i);
			}
		}
	}

	void RemoveAt(int index) {
		Registration registration;
		this.elements.GetArray(index, registration, sizeof(registration));
		Registry_DeleteCallbackLater(registration.callback);
		Registry_DeleteCallbackLater(registration.displayCallback);
		this.elements.Erase(index);
	}
}

// Reads a native parameter into name; false when it is no registered name,
// such as one too long for name, which is then cut off and names nothing.
stock bool Registry_ReadNameParam(int param, char[] name, int maxlength) {
	GetNativeString(param, name, maxlength);
	int length;
	GetNativeStringLength(param, length);
	return length < maxlength && Registry_IsName(name);
}

// Whether name is a registered name, a subcommand name or menu entry id: a
// lower case letter, then lower case letters, digits, "_" and "-", at most
// REGISTERED_NAME_LENGTH - 1 characters. A subcommand is a command of the
// getopt spec of sm_etf2l, whose names start with a letter.
static bool Registry_IsName(const char[] name) {
	int length = strlen(name);
	if (length == 0 || length >= REGISTERED_NAME_LENGTH) {
		return false;
	}
	if (name[0] < 'a' || name[0] > 'z') {
		return false;
	}
	for (int i = 1; i < length; i++) {
		bool isAllowed = (name[i] >= 'a' && name[i] <= 'z') || IsCharNumeric(name[i]) || name[i] == '_' ||
			name[i] == '-';
		if (!isAllowed) {
			return false;
		}
	}
	return true;
}

// Whether the plugin a callback belongs to is still loaded: SourceMod takes
// the functions of an unloaded plugin out of every forward.
stock bool Registry_IsCallbackAlive(PrivateForward callback) {
	return callback != null && callback.FunctionCount > 0;
}

// Whether the owner of the registration at an index runs: a paused or
// failed plugin is not called by SourceMod.
static bool Registry_IsOwnerRunning(int index, ArrayList elements) {
	Registration registration;
	elements.GetArray(index, registration, sizeof(registration));
	return GetPluginStatus(registration.owner) == Plugin_Running;
}

// Deletes a callback on the next frame. A registration can be removed from
// inside its own callback, and a forward must outlive the call it is
// running.
static void Registry_DeleteCallbackLater(PrivateForward callback) {
	if (callback != null) {
		RequestFrame(Registry_Frame_DeleteCallback, callback);
	}
}

static void Registry_Frame_DeleteCallback(PrivateForward callback) {
	delete callback;
}

static int Registry_CompareElements(int index1, int index2, Handle array, Handle hndl) {
	ArrayList elements = view_as<ArrayList>(array);
	Registration first;
	elements.GetArray(index1, first, sizeof(first));
	Registration second;
	elements.GetArray(index2, second, sizeof(second));
	if (first.sortKey != second.sortKey) {
		return first.sortKey < second.sortKey ? -1 : 1;
	}
	return strcmp(first.name, second.name);
}
