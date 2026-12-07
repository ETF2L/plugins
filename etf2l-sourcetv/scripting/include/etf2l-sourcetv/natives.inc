/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The natives of etf2l-sourcetv.inc for other plugins: the state, and the
 * actions of actions.inc as the server console runs them.
 */

#if defined _etf2l_sourcetv_natives_included
#endinput
#endif
#define _etf2l_sourcetv_natives_included

/**
 * Creates the natives of etf2l-sourcetv.inc.
 */
void Natives_Register() {
	CreateNative("ETF2LSourceTV_GetRecording", Native_GetRecording);
	CreateNative("ETF2LSourceTV_GetForeignDemo", Native_GetForeignDemo);
	CreateNative("ETF2LSourceTV_GetLastDemo", Native_GetLastDemo);
	CreateNative("ETF2LSourceTV_GetDemoState", Native_GetDemoState);
	CreateNative("ETF2LSourceTV_ListDemos", Native_ListDemos);
	CreateNative("ETF2LSourceTV_IsUploading", Native_IsUploading);
	CreateNative("ETF2LSourceTV_GetMapChange", Native_GetMapChange);
	CreateNative("ETF2LSourceTV_StartRecording", Native_StartRecording);
	CreateNative("ETF2LSourceTV_StopRecording", Native_StopRecording);
	CreateNative("ETF2LSourceTV_Upload", Native_Upload);
	CreateNative("ETF2LSourceTV_EndMapChangeWait", Native_EndMapChangeWait);
}

public any Native_GetRecording(Handle plugin, int numParams) {
	SetNativeString(1, g_Recording.path, GetNativeCell(2));
	bool isRecording = g_Recording.kind != ETF2LSourceTVKind_None;
	SetNativeCellRef(3, isRecording ? GetEngineTime() - g_Recording.startEngineTime : 0.0);
	SetNativeCellRef(4, isRecording ? Recording_CurrentRounds() : 0);
	SetNativeCellRef(5, g_Recording.isStopping);
	return g_Recording.kind;
}

public any Native_GetForeignDemo(Handle plugin, int numParams) {
	SetNativeString(1, g_ForeignDemo, GetNativeCell(2));
	return g_ForeignDemo[0] != '\0';
}

public any Native_GetLastDemo(Handle plugin, int numParams) {
	char demo[PLATFORM_MAX_PATH];
	bool hasLastDemo = Recording_GetLastDemo(demo, sizeof(demo));
	SetNativeString(1, demo, GetNativeCell(2));
	return hasLastDemo;
}

public any Native_GetDemoState(Handle plugin, int numParams) {
	char demo[PLATFORM_MAX_PATH];
	GetNativeString(1, demo, sizeof(demo));
	char url[256];
	ETF2LSourceTVDemoState state = Demos_GetState(demo, url, sizeof(url));
	SetNativeString(2, url, GetNativeCell(3));
	return state;
}

public any Native_ListDemos(Handle plugin, int numParams) {
	ArrayList demos = Demos_Collect();
	Handle callers = CloneHandle(demos, plugin);
	delete demos;
	return callers;
}

public any Native_IsUploading(Handle plugin, int numParams) {
	return Uploads_IsAnyRunning();
}

public any Native_GetMapChange(Handle plugin, int numParams) {
	bool isWaiting = MapChange_IsWaiting();
	SetNativeString(1, isWaiting ? g_PendingMap : "", GetNativeCell(2));
	SetNativeCellRef(3, isWaiting ? g_MapChangeSecondsLeft : 0);
	return isWaiting;
}

public any Native_StartRecording(Handle plugin, int numParams) {
	return Actions_Start(0);
}

public any Native_StopRecording(Handle plugin, int numParams) {
	return Actions_Stop();
}

public any Native_Upload(Handle plugin, int numParams) {
	char argument[PLATFORM_MAX_PATH];
	GetNativeString(1, argument, sizeof(argument));
	ListedDemo demo;
	ETF2LSourceTVResult result = Actions_Upload(argument, demo);
	SetNativeString(2, demo.file.path, GetNativeCell(3));
	return result;
}

public any Native_EndMapChangeWait(Handle plugin, int numParams) {
	return Actions_EndMapChangeWait(GetNativeCell(1));
}
