/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The director's cvars and the settings they give the director.
 */

#if defined _etf2l_director_settings_included
#endinput
#endif
#define _etf2l_director_settings_included

/**
 * Creates the director's cvars, given to the director whenever one changes.
 */
void Settings_Init() {
	g_CvarEnabled = CreateConVar("sm_etf2l_director_enabled", "1", "Direct SourceTV spectators", _, true, 0.0, true,
	                             1.0);
	g_CvarLeadTime = CreateConVar("sm_etf2l_director_lead_time", "2.0",
	                              "Seconds a shot is cut before the event it frames reaches spectators", _, true, 0.0,
	                              true, 10.0);
	g_CvarMinShot = CreateConVar("sm_etf2l_director_min_shot", "4.0",
	                             "Shortest shot in seconds unless an event forces a cut", _, true, 0.5, true, 30.0);
	g_CvarMaxShot = CreateConVar("sm_etf2l_director_max_shot", "10.0",
	                             "Longest shot in seconds before the director reconsiders", _, true, 1.0, true, 60.0);
	g_CvarHoldMargin = CreateConVar("sm_etf2l_director_hold_margin", "1.0",
	                                "Seconds beyond a shot's end the engine director is held off; " ...
	                                "must exceed the director interval",
	                                _, true, 0.5, true, 5.0);
	g_CvarMapCameras = CreateConVar("sm_etf2l_director_map_cameras", "1",
	                                "Use the map's observer point cameras for fixed shots; " ...
	                                "0 computes every fixed camera",
	                                _, true, 0.0, true, 1.0);
	g_CvarCaptureRadius = CreateConVar("sm_etf2l_director_capture_radius", "700",
	                                   "Units from a control point within which defenders and attackers " ...
	                                   "count for a capture shot",
	                                   _, true, 0.0, true, 10000.0);
	g_CvarCapturePush = CreateConVar("sm_etf2l_director_capture_push", "4",
	                                 "Attackers near the point that make an uncontested capture a forced shot; " ...
	                                 "0 forces every capture",
	                                 _, true, 0.0, true, 12.0);
	g_CvarPlannedRigs = CreateConVar("sm_etf2l_director_planned_rigs", "1",
	                                 "Put rig shots on camera paths planned from the known future " ...
	                                 "(needs stvcameras); 0 keeps the causal rigs",
	                                 _, true, 0.0, true, 1.0);
	g_CvarRigMaxFlight = CreateConVar("sm_etf2l_director_rig_max_flight", "4.0",
	                                  "Seconds a planned camera may fly within its shot before it jumps instead", _,
	                                  true, 0.5,
	                                  true, 30.0);
	g_CvarPreroll = CreateConVar("sm_etf2l_director_preroll", "0.25",
	                             "Seconds the director decides ahead of the broadcast, " ...
	                             "so the planned rigs are in place before a cut",
	                             _, true, 0.1, true, 1.0);
	AutoExecConfig(true, "etf2l-director");
	g_CvarEnabled.AddChangeHook(OnEnabledChanged);
	g_CvarLeadTime.AddChangeHook(OnSettingChanged);
	g_CvarMinShot.AddChangeHook(OnSettingChanged);
	g_CvarMaxShot.AddChangeHook(OnSettingChanged);
	g_CvarMapCameras.AddChangeHook(OnSettingChanged);
	g_CvarCaptureRadius.AddChangeHook(OnSettingChanged);
	g_CvarCapturePush.AddChangeHook(OnSettingChanged);
	g_CvarRigMaxFlight.AddChangeHook(OnSettingChanged);
}

static void OnSettingChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	Settings_Apply();
}

// A disabled director lets go of SourceTV: the engine director takes over
// once the last hold runs out, and an enabled one starts afresh.
static void OnEnabledChanged(ConVar convar, const char[] oldValue, const char[] newValue) {
	if (convar.BoolValue) {
		return;
	}
	Broadcasts_Reset();
	TF2Director_ForgetCurrentShot();
	Planned_Stop();
	g_LastDirectedTick = 0;
	g_LastRigTick = 0;
}

/**
 * The cvars into the live director, with the planned rigs while the live rig
 * mode runs them.
 */
void Settings_Apply() {
	Settings_SetDirector(Planned_IsOn());
}

/**
 * The cvars into the director, with or without the planned rigs. A
 * shortest shot longer than the longest, which the cvars' ranges allow, is
 * an error of the extension: it takes the longest shot for both instead.
 */
void Settings_SetDirector(bool plannedRigs) {
	float minShot = g_CvarMinShot.FloatValue;
	float maxShot = g_CvarMaxShot.FloatValue;
	if (minShot > maxShot) {
		ETF2L_LogError("sm_etf2l_director_min_shot %.1f is longer than sm_etf2l_director_max_shot %.1f: "
		               ... "the director takes %.1f for both",
		               minShot, maxShot, maxShot);
		minShot = maxShot;
	}
	TF2Director_SetSettings(g_CvarLeadTime.FloatValue, minShot, maxShot,
	                        g_CvarMapCameras.BoolValue, g_CvarCaptureRadius.FloatValue, g_CvarCapturePush.IntValue,
	                        plannedRigs, g_CvarRigMaxFlight.FloatValue);
}
