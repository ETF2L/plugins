/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The tests' shared helpers: admins and their eyes, commands, panels, the
 * map file, the medals' entities in the fake world and the error log.
 */

// ---------------------------------------------------------------- plugin

Handle BrandingPlugin() {
	Handle plugin = FindPluginByFile(PLUGIN_FILE);
	if (plugin == null) {
		SetFailState("%s is not loaded", PLUGIN_FILE);
	}
	return plugin;
}

/**
 * The round restart as the game fires it: the plugin's handler of
 * teamplay_round_start.
 */
void FireRoundStart() {
	Handle plugin = BrandingPlugin();
	Call_StartFunction(plugin, GetFunctionByName(plugin, "Event_RoundStart"));
	Call_PushCell(0);
	Call_PushString("teamplay_round_start");
	Call_PushCell(false);
	Call_Finish();
}

// ---------------------------------------------------------------- admins

/**
 * An admin with the config flag, standing at the world's origin and looking
 * along +x.
 */
int ConnectEditor(const char[] name) {
	int client = Runner.ConnectClient(name);
	SetUserFlagBits(client, ADMFLAG_CONFIG);
	float eyes[3] = {0.0, 0.0, 64.0};
	SetEyes(client, eyes, NULL_VECTOR);
	return client;
}

/**
 * Opens the medals panel the way an admin does: the command, then Medals.
 */
void OpenMedals(int client) {
	Runner.ClientCommand(client, "sm_etf2l_branding");
	Runner.SelectMenuItem(client, "Medals");
}

/**
 * Selects a medal for editing through the list and opens its edit panel.
 */
void OpenEdit(int client, int id) {
	OpenMedals(client);
	Runner.SelectMenuItem(client, "List medals");
	char label[16];
	FormatEx(label, sizeof(label), "#%d ", id);
	Runner.SelectMenuItem(client, label);
}

bool HasMenu(int client, const char[] text) {
	char menu[MENU_LENGTH];
	Runner.GetClientMenu(client, menu, sizeof(menu));
	return StrContains(menu, text) != -1;
}

/**
 * Runs a command in the server console and returns what it printed.
 */
void ServerOutput(char[] output, int maxlength, const char[] format, any ...) {
	char command[512];
	VFormat(command, sizeof(command), format, 4);
	Runner.CommandOutput(output, maxlength, "%s", command);
}

/**
 * Runs a command in the server console and checks that its output contains
 * the text.
 */
void AssertCommandSays(const char[] command, const char[] text) {
	char output[CONSOLE_LENGTH];
	ServerOutput(output, sizeof(output), "%s", command);
	Assert.StrContains(output, text, "the output of %s", command);
}

/**
 * Places a medal with sm_etf2l_branding medal add in the server console.
 */
void AddMedal(const char[] arguments) {
	AssertCommandSays2("sm_etf2l_branding medal add", arguments, "Added medal #");
}

static void AssertCommandSays2(const char[] command, const char[] arguments, const char[] text) {
	char line[512];
	FormatEx(line, sizeof(line), "%s %s", command, arguments);
	AssertCommandSays(line, text);
}

// -------------------------------------------------------------- map file

void WriteMapFile(const char[] content) {
	if (!DirExists(MAP_DIRECTORY)) {
		CreateDirectory("addons/sourcemod/configs/etf2l-branding", 511);
	}
	File file = OpenFile(MAP_FILE, "w");
	file.WriteString(content, false);
	delete file;
}

/**
 * A map file with one medal section of the keys given, as "key" "value"
 * lines.
 */
void WriteMedalFile(const char[] keys) {
	char content[FILE_LENGTH];
	FormatEx(content, sizeof(content), "\"Branding\"\n{\n\t\"medals\"\n\t{\n\t\t\"1\"\n\t\t{\n%s\n\t\t}\n\t}\n}\n",
	         keys);
	WriteMapFile(content);
}

void ReadMapFile(char[] content, int maxlength) {
	content[0] = '\0';
	File file = OpenFile(MAP_FILE, "r");
	if (file == null) {
		return;
	}
	file.ReadString(content, maxlength);
	delete file;
}

void AssertMapFileContains(const char[] text) {
	char content[FILE_LENGTH];
	ReadMapFile(content, sizeof(content));
	Assert.StrContains(content, text, "the map file");
}

// -------------------------------------------------------------- entities

/**
 * The live entity of a class with the name, -1 when there is none.
 */
int FindNamed(const char[] className, const char[] name) {
	for (int entity = FIRST_FAKE_ENTITY; entity < g_NextEntity; entity++) {
		if (g_Removed[entity] || !StrEqual(g_ClassName[entity], className)) {
			continue;
		}
		char entityName[64];
		g_KeyValues[entity].GetString("targetname", entityName, sizeof(entityName));
		if (StrEqual(entityName, name)) {
			return entity;
		}
	}
	return -1;
}

/**
 * The prop of a medal, -1 when it has none.
 */
int FindMedalProp(int id) {
	char name[64];
	FormatEx(name, sizeof(name), "etf2l_branding_medal_%d", id);
	return FindNamed("prop_dynamic", name);
}

/**
 * The paint wearable of a medal, -1 when it has none.
 */
int FindPaint(int id) {
	char name[64];
	FormatEx(name, sizeof(name), "etf2l_branding_paint_%d", id);
	return FindNamed("tf_wearable", name);
}

int CountLive(const char[] className) {
	int count = 0;
	for (int entity = FIRST_FAKE_ENTITY; entity < g_NextEntity; entity++) {
		if (!g_Removed[entity] && StrEqual(g_ClassName[entity], className)) {
			count++;
		}
	}
	return count;
}

void KeyValueOf(int entity, const char[] key, char[] value, int maxlength) {
	value[0] = '\0';
	g_KeyValues[entity].GetString(key, value, maxlength);
}

/**
 * The prop of a medal, failing the test when it has none.
 */
int RequireMedalProp(int id) {
	int prop = FindMedalProp(id);
	Assert.True(prop != -1, "medal %d has an entity", id);
	return prop;
}

void AssertModel(int prop, const char[] model) {
	char value[PLATFORM_MAX_PATH];
	KeyValueOf(prop, "model", value, sizeof(value));
	Assert.StrEqual(value, model, "the model");
}

void AssertVector(const float actual[3], float x, float y, float z, const char[] what) {
	Assert.FloatEqual(actual[0], x, TOLERANCE, "%s x", what);
	Assert.FloatEqual(actual[1], y, TOLERANCE, "%s y", what);
	Assert.FloatEqual(actual[2], z, TOLERANCE, "%s z", what);
}

void AssertOrigin(int prop, float x, float y, float z) {
	AssertVector(g_TeleportOrigin[prop], x, y, z, "origin");
}

void AssertAngles(int prop, float pitch, float yaw, float roll) {
	AssertAngle(g_TeleportAngles[prop][0], pitch, "pitch");
	AssertAngle(g_TeleportAngles[prop][1], yaw, "yaw");
	AssertAngle(g_TeleportAngles[prop][2], roll, "roll");
}

// Angles are equal when they turn the same way: 180 is -180.
static void AssertAngle(float actual, float expected, const char[] what) {
	float difference = actual - expected;
	while (difference > 180.0) {
		difference -= 360.0;
	}
	while (difference <= -180.0) {
		difference += 360.0;
	}
	Assert.FloatEqual(difference, 0.0, TOLERANCE, "%s %.3f, expected %.3f", what, actual, expected);
}

void AssertScale(int prop, float scale) {
	Assert.FloatEqual(view_as<float>(GetProp(prop, "m_flModelScale")), scale, 0.001, "model scale");
}

// -------------------------------------------------------------- error log

/**
 * Whether SourceMod's error log of today has a line containing the text.
 */
bool ErrorLogContains(const char[] text) {
	char date[16];
	FormatTime(date, sizeof(date), "%Y%m%d");
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "logs/errors_%s.log", date);
	File file = OpenFile(path, "r");
	if (file == null) {
		return false;
	}
	char line[1024];
	bool found = false;
	while (!found && file.ReadLine(line, sizeof(line))) {
		found = StrContains(line, text) != -1;
	}
	delete file;
	return found;
}
