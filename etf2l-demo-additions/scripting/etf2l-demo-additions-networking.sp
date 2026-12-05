/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * etf2l-demo-additions-networking: writes the network values of the players
 * into the SourceTV demo being recorded, through the demoadddata extension of
 * tf2-demo-add-data.
 *
 * Table "networking/samples": one sample per recorded player, keyed by user
 * id, every sm_etf2l_demoadd_networking_interval seconds and when a recording
 * starts. Players connected through Steam Datagram Relay are sampled as long
 * as sm_etf2l_demoadd_networking_include_sdr is 1, the default.
 * docs/networking.md documents the record layout.
 */

#include <sourcemod>
#include <demo-add-data>
#include <demo-add-stocks>

#pragma semicolon 1
#pragma newdecls required

// The release version: CI passes ETF2L_VERSION to spcomp from the VERSION file.
#if !defined ETF2L_VERSION
#define ETF2L_VERSION "dev"
#endif

public Plugin myinfo = {
	name = "ETF2L Demo Additions Networking",
	author = "ETF2L Contributors, davenonymous",
	description = "Writes the players' network values into SourceTV demos",
	version = ETF2L_VERSION,
	url = "https://github.com/ETF2L/plugins"
};

/* Steam gives every client that comes through the relay an address in this range. */
#define SDR_ADDRESS_PREFIX "169.254."

/* A record of "networking/samples", little endian: version, flags, six
 * pairs of floats (incoming and outgoing) and the client's rates. */
#define SAMPLE_VERSION 1

#define FLAG_SDR        (1 << 0)
#define FLAG_TIMING_OUT (1 << 1)

DemoTable g_Samples;
DemoRecord g_Record;
ConVar g_cvarIncludeSdr;
ConVar g_cvarInterval;
float g_NextSampleTime;

public void OnPluginStart() {
	g_Samples = DemoTable.Declare("networking/samples", DEMOADD_MAX_USERS);
	g_Record = new DemoRecord();

	g_cvarIncludeSdr = CreateConVar("sm_etf2l_demoadd_networking_include_sdr", "1",
	                                "1 also writes the network values of players connected through Steam Datagram Relay, not only of those connected directly.",
	                                _, true, 0.0, true, 1.0);
	g_cvarInterval = CreateConVar("sm_etf2l_demoadd_networking_interval", "1.0",
	                              "Seconds between two samples of a player's network values.", _, true, 0.1, true,
	                              60.0);
	g_cvarInterval.AddChangeHook(OnIntervalChanged);
	AutoExecConfig(true, "etf2l-demo-additions-networking");
}

/* A changed interval counts from now, not from the sample scheduled before. */
void OnIntervalChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	ScheduleNextSample();
}

/* A demo starts with a sample of everyone; the next one follows an interval later. */
public void OnDemoRecordingStarted() {
	WriteSamples();
	ScheduleNextSample();
}

public void OnGameFrame() {
	if (GetEngineTime() < g_NextSampleTime) {
		return;
	}
	ScheduleNextSample();
	WriteSamples();
}

void ScheduleNextSample() {
	g_NextSampleTime = GetEngineTime() + g_cvarInterval.FloatValue;
}

void WriteSamples() {
	if (!g_Samples.InDemo) {
		return;
	}
	bool includeSdr = g_cvarIncludeSdr.BoolValue;
	for (int client = 1; client <= MaxClients; client++) {
		if (!IsClientInGame(client) || IsFakeClient(client)) {
			continue;
		}
		bool sdr = IsSdrClient(client);
		if (sdr && !includeSdr) {
			continue;
		}
		WriteSample(client, sdr);
	}
}

bool IsSdrClient(int client) {
	char address[32];
	return GetClientIP(client, address, sizeof(address)) && IsSdrAddress(address);
}

bool IsSdrAddress(const char[] address) {
	return strncmp(address, SDR_ADDRESS_PREFIX, strlen(SDR_ADDRESS_PREFIX)) == 0;
}

void WriteSample(int client, bool sdr) {
	g_Record.Reset();
	g_Record.PutU8(SAMPLE_VERSION);
	g_Record.PutU8((sdr ? FLAG_SDR : 0) | (IsClientTimingOut(client) ? FLAG_TIMING_OUT : 0));
	PutFlows(GetClientLatency(client, NetFlow_Incoming), GetClientLatency(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgLatency(client, NetFlow_Incoming), GetClientAvgLatency(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgLoss(client, NetFlow_Incoming), GetClientAvgLoss(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgChoke(client, NetFlow_Incoming), GetClientAvgChoke(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgData(client, NetFlow_Incoming), GetClientAvgData(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgPackets(client, NetFlow_Incoming), GetClientAvgPackets(client, NetFlow_Outgoing));
	g_Record.PutU32(GetClientDataRate(client));
	g_Record.PutU32(ClientSettingInt(client, "cl_cmdrate"));
	g_Record.PutU32(ClientSettingInt(client, "cl_updaterate"));
	g_Record.PutF32(ClientSettingFloat(client, "cl_interp"));
	g_Record.PutU32(ClientSettingInt(client, "rate"));
	g_Samples.WriteForClient(client, g_Record);
}

/* A setting the client told the server about itself; 0 when it did not. */
int ClientSettingInt(int client, const char[] name) {
	char value[32];
	return GetClientInfo(client, name, value, sizeof(value)) ? StringToInt(value) : 0;
}

float ClientSettingFloat(int client, const char[] name) {
	char value[32];
	return GetClientInfo(client, name, value, sizeof(value)) ? StringToFloat(value) : 0.0;
}

void PutFlows(float incoming, float outgoing) {
	g_Record.PutF32(incoming);
	g_Record.PutF32(outgoing);
}
