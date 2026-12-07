/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the etf2l plugin: sm_etf2l with its help, --version,
 * errors and subcommands (also read with getopt), the registrations with
 * their name rules, owners, admin flags and overrides and their end with
 * their plugin or a reload, a plugin that requires etf2l, the menu with its
 * entries, labels per player and Back to SourceMod's admin menu, the panels of the include (pages, Back,
 * Exit, child panels, fixed keys, redraw, close reasons), the messages with
 * prefix, tags, roles, emotes and colors.cfg, the answers after a command,
 * branding.cfg with its names, prefix and commands, the logs by level, and
 * the phrases in English and German.
 *
 * Nothing is faked: smrunner runs the real etf2l plugin, the real getopt
 * extension and SourceMod's adminmenu and basecommands. This test plugin is
 * a registrant like every ETF2L plugin (tag "Test", the subcommands hello,
 * secret, greet and leave, the menu entries admin, beta, alpha, gamma and
 * again), and the include's messages, panels and logs it uses are its own
 * copy, as in every ETF2L plugin. tests/fixtures/etf2l-test-other.sp is a
 * second registrant (tag "Other", subcommand and entry "other") for what
 * takes two plugins; tests/fixtures/etf2l-test-required.sp requires the
 * etf2l plugin and is loaded only by the tests of that dependency. smrunner
 * has no chat triggers ("say" is no command), so a command typed in chat is
 * run with SourceMod's reply source set to chat: a !etf2l trigger runs the
 * same sm_etf2l, which is SourceMod's job, not the plugin's.
 * The tests named "German" run only in the second pass of test.sh, on a
 * server whose language is German; in the English pass they skip.
 *
 * This file holds what the tests share: the registrations, callbacks,
 * panels and helpers. The tests are in test_etf2l/, one file per topic.
 */
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - tests the message stocks with literal text

#include <sourcemod>
#include <getopt>
#include <smrunner>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif
#define OUTPUT_LENGTH 4096
#define MENU_LENGTH 1024
#define EVENTS_LENGTH 4096
#define PREFIX "[ETF2L|Test] "
#define OTHER_PLUGIN "etf2l-test-other"
// Not loaded at the start: test.sh puts it into plugins/disabled/.
#define REQUIRED_PLUGIN "disabled/etf2l-test-required"
// The menu a player without admin flags sees, the entries sorted by order.
#define PLAYER_MENU "ETF2L\n->1. Beta\n->2. Other\n->3. Alpha for kaiser\n->4. Gamma\n->5. Again\n"
#define ROLE_COUNT 11
#define EMOTE_COUNT 46

GetoptSpec g_GreetSpec;
// One "...;" per thing the callbacks of this plugin saw, for the tests to find.
char g_Events[EVENTS_LENGTH];
// The command line test_chat runs as typed in chat.
char g_ChatLine[256];
// The client test_error uses.
int g_ErrorClient;
// Whether the display callback of "shifty" changed the entries already.
bool g_ShiftyDone;
// Whether the close callback closes every panel when the child goes back.
bool g_ClosePanelsOnChildBack;
// Whether the close callback shows the child panel when Gamma is
// interrupted.
bool g_ShowChildOnGammaInterrupted;
// 120 bytes of text.
char g_LongText[121];

public void OnPluginStart() {
	for (int i = 0; i < sizeof(g_LongText) - 1; i++) {
		g_LongText[i] = 'x';
	}
	ETF2L_SetTag("Test");
	LoadTranslations("etf2l.phrases");
	// ETF2L_AnswerLines points to the console with a phrase of common/.
	LoadTranslations("etf2l-common.phrases");
	RecordEarlyNatives();

	g_GreetSpec = ETF2L_CreateCommandSpec("greet");
	g_GreetSpec.Description("Greets the names it is given");
	g_GreetSpec.Option("loud|l").Help("Greet in capitals");
	g_GreetSpec.Option("times|t", "int").Default("1").Min(1).Max(3).Help("How often to greet");
	g_GreetSpec.Arg("names").Required().Multiple().Help("Who to greet");
	g_GreetSpec.Validate();

	RegConsoleCmd("test_chat", Command_Chat, "Runs g_ChatLine as typed in chat");
	RegConsoleCmd("test_gamma", Command_Gamma, "Shows the Gamma panel, with \"menu\" with Back to the ETF2L menu");
	RegServerCmd("test_register", Command_Register, "Registers what the etf2l plugin refuses");
	RegServerCmd("test_error", Command_Error, "Calls what throws an error");
	RegServerCmd("test_panel_error", Command_PanelError, "Builds a panel that throws an error");
	RegServerCmd("sm_taken", Command_Taken, "A command branding.cfg names, which it may not take");
}

public void OnAllPluginsLoaded() {
	if (LibraryExists("etf2l")) {
		RegisterWithEtf2l();
	}
}

public void OnLibraryAdded(const char[] name) {
	if (StrEqual(name, "etf2l")) {
		RegisterWithEtf2l();
	}
}

void RegisterWithEtf2l() {
	ETF2L_RegisterCommand("hello", Subcommand_Hello, "Says hello with its arguments");
	ETF2L_RegisterCommand("secret", Subcommand_Secret, "Only for admins with the config flag", ADMFLAG_CONFIG);
	ETF2L_RegisterCommand("greet", Subcommand_Greet, "Greets the names it is given");
	ETF2L_RegisterCommand("leave", Subcommand_Leave, "Unregisters itself");
	ETF2L_AddMenuEntry("admin", "Admin only", Menu_OnSelect, 5, ADMFLAG_CONFIG);
	ETF2L_AddMenuEntry("beta", "Beta", Menu_OnSelect, 10);
	ETF2L_AddMenuEntry("alpha", "Alpha", Menu_OnSelect, 30, 0, Menu_OnDisplayAlpha);
	ETF2L_AddMenuEntry("gamma", "Gamma", Menu_OnSelectGamma, 40);
	ETF2L_AddMenuEntry("again", "Again", Menu_OnSelectAgain, 50);
	Record("registered");
}

// smrunner starts this plugin before the etf2l plugin, as SourceMod may
// start any ETF2L plugin before it: the natives answer already.
void RecordEarlyNatives() {
	char color[ETF2L_COLOR_LENGTH];
	ETF2L_GetRoleColor("success", color, sizeof(color));
	char prefix[ETF2L_PREFIX_LENGTH];
	ETF2L_GetPrefixTemplate(prefix, sizeof(prefix));
	char next[16];
	ETF2L_GetPanelLabelText(0, ETF2LPanelLabel_Next, next, sizeof(next));
	Record("early level=%d color=%s prefix=%s next=%s unregistered=%d", ETF2L_GetCurrentLogLevel(), color, prefix,
	       next, ETF2L_UnregisterCommand("hello"));
}

// ------------------------------------------------------------- callbacks

void Record(const char[] format, any ...) {
	char event[256];
	VFormat(event, sizeof(event), format, 2);
	StrCat(g_Events, sizeof(g_Events), event);
	StrCat(g_Events, sizeof(g_Events), ";");
}

void Subcommand_Hello(int client, int args) {
	char first[64];
	ETF2L_GetCmdArg(1, first, sizeof(first));
	char all[256];
	ETF2L_GetCmdArgString(all, sizeof(all));
	ETF2L_Reply(client, "hello args=%d first=[%s] all=[%s]", args, first, all);
}

void Subcommand_Secret(int client, int args) {
	Record("secret client=%d", client);
	ETF2L_Reply(client, "the secret subcommand ran");
}

void Subcommand_Greet(int client, int args) {
	GetoptResult opt = ETF2L_ParseCommand(g_GreetSpec, client);
	if (opt == null) {
		return;
	}
	bool loud = opt.GetBool("loud");
	char names[256];
	for (int i = 0; i < opt.Count("names"); i++) {
		char name[64];
		opt.GetStringAt("names", i, name, sizeof(name));
		if (loud) {
			StringToUpper(name);
		}
		Format(names, sizeof(names), "%s%s%s", names, i > 0 ? "," : "", name);
	}
	ETF2L_Reply(client, "greet times=%d names=[%s]", opt.GetInt("times"), names);
	delete opt;
}

void StringToUpper(char[] text) {
	for (int i = 0; text[i] != '\0'; i++) {
		text[i] = CharToUpper(text[i]);
	}
}

void Subcommand_Leave(int client, int args) {
	ETF2L_Reply(client, "leave removed=%d", ETF2L_UnregisterCommand("leave"));
}

void Menu_OnSelect(int client, const char[] id) {
	Record("selected %s by %N came-from-menu=%d", id, client, ETF2L_CameFromMenu(client));
}

void Menu_OnDisplayAlpha(int client, const char[] id, char[] label, int maxlength) {
	Format(label, maxlength, "%s for %N", label, client);
}

void Menu_OnSelectGamma(int client, const char[] id) {
	bool fromMenu = ETF2L_CameFromMenu(client);
	Record("gamma from-menu=%d shown=%d", fromMenu, ShowGamma(client));
}

void Menu_OnSelectAgain(int client, const char[] id) {
	Record("again shown=%d", ETF2L_ShowMenu(client));
}

// Removes "beta" and adds "late" the first time the menu is built.
void Menu_OnDisplayShifty(int client, const char[] id, char[] label, int maxlength) {
	if (g_ShiftyDone) {
		return;
	}
	g_ShiftyDone = true;
	Record("shifty removed=%d", ETF2L_RemoveMenuEntry("beta"));
	ETF2L_AddMenuEntry("late", "Late", Menu_OnSelect, 45);
}

// Runs g_ChatLine as a command typed in chat: SourceMod answers in chat then.
Action Command_Chat(int client, int args) {
	ReplySource previous = SetCmdReplySource(SM_REPLY_TO_CHAT);
	FakeClientCommand(client, "%s", g_ChatLine);
	SetCmdReplySource(previous);
	return Plugin_Handled;
}

// "test_gamma menu" shows Gamma with Back to the ETF2L menu.
Action Command_Gamma(int client, int args) {
	char option[8];
	GetCmdArg(1, option, sizeof(option));
	if (!StrEqual(option, "menu")) {
		Record("gamma by command shown=%d", ShowGamma(client));
		return Plugin_Handled;
	}
	ETF2LPanel panel = BuildGamma("Gamma");
	panel.BackToMenu();
	Record("gamma back to menu shown=%d", panel.Show(client));
	return Plugin_Handled;
}

// The registrations the etf2l plugin refuses; "unreached" is never an event.
Action Command_Taken(int args) {
	return Plugin_Handled;
}

Action Command_Register(int args) {
	char what[32];
	GetCmdArg(1, what, sizeof(what));
	if (StrEqual(what, "long")) {
		ETF2L_RegisterCommand("abcdefghijklmnopqrstuvwxyz012345", Subcommand_Hello);
	} else if (StrEqual(what, "longest")) {
		ETF2L_RegisterCommand("abcdefghijklmnopqrstuvwxyz01234", Subcommand_Hello, "The longest name");
	} else if (StrEqual(what, "upper")) {
		ETF2L_RegisterCommand("Hello", Subcommand_Hello);
	} else if (StrEqual(what, "symbols")) {
		ETF2L_RegisterCommand("a-b_c9", Subcommand_Hello, "Letters, digits, dash and underscore");
	} else if (StrEqual(what, "reserved")) {
		ETF2L_RegisterCommand("menu_maps", Subcommand_Hello);
	} else if (StrEqual(what, "nocallback")) {
		ETF2L_RegisterCommand("nocallback", INVALID_FUNCTION);
	} else if (StrEqual(what, "longid")) {
		ETF2L_AddMenuEntry("abcdefghijklmnopqrstuvwxyz012345", "Too long", Menu_OnSelect);
	} else if (StrEqual(what, "badid")) {
		ETF2L_AddMenuEntry("9lives", "Nine lives", Menu_OnSelect);
	} else if (StrEqual(what, "noselect")) {
		ETF2L_AddMenuEntry("noselect", "No select", INVALID_FUNCTION);
	} else if (StrEqual(what, "replace")) {
		ETF2L_RegisterCommand("hello", Subcommand_Hello, "Replaced hello");
	}
	Record("unreached %s", what);
	return Plugin_Handled;
}

// What throws an error, each in a command of its own so that the error ends
// only that command.
Action Command_Error(int args) {
	char what[32];
	GetCmdArg(1, what, sizeof(what));
	int client = g_ErrorClient;
	if (StrEqual(what, "showmenu")) {
		ETF2L_ShowMenu(client);
	} else if (StrEqual(what, "camefrommenu")) {
		ETF2L_CameFromMenu(client);
	} else if (StrEqual(what, "panellabel")) {
		char text[16];
		ETF2L_GetPanelLabel(client, view_as<ETF2LPanelLabel>(7), text, sizeof(text));
	} else if (StrEqual(what, "panellabelclient")) {
		char text[16];
		ETF2L_GetPanelLabel(client, ETF2LPanelLabel_Back, text, sizeof(text));
	} else if (StrEqual(what, "chatsubject")) {
		ETF2L_PrintToChatEx(client, MaxClients, "about nobody");
	} else if (StrEqual(what, "replysubject")) {
		ETF2L_ReplyEx(0, MaxClients, "about nobody");
	} else if (StrEqual(what, "chatrecipient")) {
		ETF2L_PrintToChat(MaxClients, "to nobody");
	}
	Record("unreached %s", what);
	return Plugin_Handled;
}

// The panels that throw an error, as Command_Error.
Action Command_PanelError(int args) {
	char what[32];
	GetCmdArg(1, what, sizeof(what));
	if (StrEqual(what, "panelid")) {
		ETF2LPanel panel = new ETF2LPanel("abcdefghijklmnopqrstuvwxyz012345");
		delete panel;
	} else if (StrEqual(what, "fixedkey")) {
		ETF2LPanel panel = new ETF2LPanel("fixed", Panel_OnSelect);
		panel.AddItemOnKey(9, "x", "X");
	} else if (StrEqual(what, "itemid")) {
		ETF2LPanel panel = new ETF2LPanel("items", Panel_OnSelect);
		panel.AddItem("abcdefghijklmnopqrstuvwxyz012345", "Too long");
	} else {
		BuildPanelWithAMistake(what).Show(g_ErrorClient);
	}
	Record("unreached %s", what);
	return Plugin_Handled;
}

// A panel that Show refuses.
ETF2LPanel BuildPanelWithAMistake(const char[] what) {
	if (StrEqual(what, "noselect")) {
		ETF2LPanel panel = new ETF2LPanel("bare");
		panel.AddItem("x", "X");
		return panel;
	}
	if (StrEqual(what, "fixedmixed")) {
		ETF2LPanel panel = new ETF2LPanel("mixed", Panel_OnSelect);
		panel.AddItem("a", "A");
		panel.AddItemOnKey(5, "b", "B");
		return panel;
	}
	if (StrEqual(what, "fixedorder")) {
		ETF2LPanel panel = new ETF2LPanel("fixed", Panel_OnSelect);
		panel.AddItemOnKey(6, "a", "A");
		panel.AddItemOnKey(3, "b", "B");
		return panel;
	}
	ETF2LPanel panel = new ETF2LPanel("toolong", Panel_OnSelect);
	panel.SetTitle("Too long");
	for (int i = 0; i < 4; i++) {
		panel.AddText("%s", g_LongText);
	}
	panel.AddItem("x", "X");
	return panel;
}

// --------------------------------------------------------------- panels

// Gamma: a text above the items, ten items on two pages, the third
// disabled, a text between the eighth and ninth, the first with a callback
// of its own that opens a child panel.
ETF2LPanel BuildGamma(const char[] title) {
	ETF2LPanel panel = new ETF2LPanel("gamma", Panel_OnSelect);
	panel.SetTitle("%s", title);
	panel.AddText("Above");
	panel.AddItem("child", "Child", false, Panel_OnSelectChild);
	panel.AddItem("g2", "Item 2");
	panel.AddItem("g3", "Item 3", true);
	for (int i = 4; i <= 8; i++) {
		char id[8];
		FormatEx(id, sizeof(id), "g%d", i);
		char label[16];
		FormatEx(label, sizeof(label), "Item %d", i);
		panel.AddItem(id, label);
	}
	panel.AddText("Between");
	panel.AddItem("g9", "Item 9");
	panel.AddItem("g10", "Item 10");
	panel.OnClose(Panel_OnClose);
	return panel;
}

bool ShowGamma(int client) {
	return BuildGamma("Gamma").Show(client);
}

void Panel_OnSelect(int client, const char[] panelId, const char[] itemId) {
	Record("panel %s item %s by %N", panelId, itemId, client);
}

void Panel_OnSelectChild(int client, const char[] panelId, const char[] itemId) {
	ETF2LPanel child = new ETF2LPanel("child", Panel_OnSelect);
	child.SetTitle("Child panel");
	child.AddItem("c1", "Child item");
	child.OnClose(Panel_OnClose);
	Record("child of %s shown=%d", panelId, child.Show(client));
}

void Panel_OnClose(int client, const char[] panelId, ETF2LPanelCloseReason reason) {
	Record("closed %s reason=%d", panelId, reason);
	if (g_ClosePanelsOnChildBack && StrEqual(panelId, "child") && reason == ETF2LPanelClose_Back) {
		ETF2L_ClosePanels(client);
	}
	if (g_ShowChildOnGammaInterrupted && StrEqual(panelId, "gamma") && reason == ETF2LPanelClose_Interrupted) {
		Panel_OnSelectChild(client, panelId, "");
	}
}

void Panel_OnBack(int client, const char[] panelId) {
	Record("back callback of %s", panelId);
}

// ---------------------------------------------------------------- helpers

void AssertEvent(const char[] event) {
	Assert.True(StrContains(g_Events, event) != -1, "the event \"%s\" happened: %s", event, g_Events);
}

void AssertNoEvent(const char[] event) {
	Assert.True(StrContains(g_Events, event) == -1, "the event \"%s\" did not happen: %s", event, g_Events);
}

void ChatCommand(int client, const char[] line) {
	strcopy(g_ChatLine, sizeof(g_ChatLine), line);
	Runner.ClientCommand(client, "test_chat");
}

void UnloadPlugin(const char[] name) {
	Runner.Command("sm plugins unload %s", name);
	Runner.Frames(1);
}

void LoadPlugin(const char[] name) {
	Runner.Command("sm plugins load %s", name);
	Runner.Frames(1);
}

// The menu a client has open, empty when none.
void GetMenu(int client, char[] menu, int maxlength) {
	Runner.GetClientMenu(client, menu, maxlength);
}

bool HasMenu(int client) {
	char menu[MENU_LENGTH];
	return Runner.GetClientMenu(client, menu, sizeof(menu));
}

// Removes every registration of this plugin and unloads the other plugin.
void RemoveEveryEntry() {
	static const char entries[][] = {"admin", "beta", "alpha", "gamma", "again"};
	for (int i = 0; i < sizeof(entries); i++) {
		Assert.True(ETF2L_RemoveMenuEntry(entries[i]), "the entry %s was ours", entries[i]);
	}
	UnloadPlugin(OTHER_PLUGIN);
}

void RemoveEverySubcommand() {
	static const char names[][] = {"hello", "secret", "greet", "leave"};
	for (int i = 0; i < sizeof(names); i++) {
		Assert.True(ETF2L_UnregisterCommand(names[i]), "the subcommand %s was ours", names[i]);
	}
}

// The last chat message of a client as sent, with its colors.
void GetLastChat(int client, char[] text, int maxlength) {
	text[0] = '\0';
	for (int i = Runner.ClientMessageCount(client) - 1; i >= 0; i--) {
		if (Runner.GetClientMessage(client, i, text, maxlength) == RunnerMessage_Chat) {
			return;
		}
	}
	text[0] = '\0';
}

void ReadSharedLog(char[] text, int maxlength) {
	char path[PLATFORM_MAX_PATH];
	ETF2L_GetSharedLogPath(path, sizeof(path));
	text[0] = '\0';
	File file = OpenFile(path, "r");
	if (file == null) {
		return;
	}
	char line[512];
	while (file.ReadLine(line, sizeof(line))) {
		StrCat(text, maxlength, line);
	}
	delete file;
}

void WriteColors(const char[] content) {
	CreateDirectory("addons/sourcemod/configs/etf2l", 0o755);
	File file = OpenFile("addons/sourcemod/configs/etf2l/colors.cfg", "w");
	file.WriteString(content, false);
	delete file;
}

// Writes branding.cfg and reloads the etf2l plugin, which reads it when it
// loads.
void LoadBranding(const char[] content) {
	CreateDirectory("addons/sourcemod/configs/etf2l", 0o755);
	File file = OpenFile("addons/sourcemod/configs/etf2l/branding.cfg", "w");
	file.WriteString(content, false);
	delete file;
	UnloadPlugin("etf2l");
	LoadPlugin("etf2l");
}

void LogAtEveryLevel() {
	ETF2L_LogDebug("log debug");
	ETF2L_LogInfo("log info :check:");
	ETF2L_LogWarning("log warning");
	ETF2L_LogError("log error");
}

bool IsGermanServer() {
	char code[8], name[32];
	GetLanguageInfo(GetServerLanguage(), code, sizeof(code), name, sizeof(name));
	return StrEqual(code, "de");
}

void SkipUnlessGerman() {
	if (!IsGermanServer()) {
		Runner.Skip("runs in the German pass of test.sh");
	}
}

void SkipIfGerman() {
	if (IsGermanServer()) {
		Runner.Skip("runs in the English pass of test.sh");
	}
}

public void OnTestBoot(const char[] test) {
	if (StrEqual(test, "Test_ColorsCfgIsReadWhenThePluginStarts")) {
		WriteColors("\"Colors\"\n{\n\t\"success\"\t\"#00FF7F\"\n}\n");
	}
}

#include "test_etf2l/commands.inc"
#include "test_etf2l/registrations.inc"
#include "test_etf2l/menu.inc"
#include "test_etf2l/panels.inc"
#include "test_etf2l/messages.inc"
#include "test_etf2l/style.inc"
#include "test_etf2l/branding.inc"
#include "test_etf2l/asker.inc"
