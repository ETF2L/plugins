/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The samples of "networking/samples": one record per player in game with
 * their latency, loss, choke, data and packets, both ways, and their rates,
 * keyed by user id. Players connected through Steam Datagram Relay are
 * sampled while g_CvarIncludeSdr is 1.
 */

#if defined _etf2l_demo_additions_networking_samples_included
#endinput
#endif
#define _etf2l_demo_additions_networking_samples_included

#include <demo-add-data>
#include <demo-add-stocks>
#include <etf2l-common/clientinfo>

/* A record of "networking/samples", little endian: version, flags, six
 * pairs of floats (incoming and outgoing) and the client's rates. */
#define SAMPLE_VERSION 1

#define FLAG_SDR        (1 << 0)
#define FLAG_TIMING_OUT (1 << 1)

static DemoTable s_Samples;
static DemoRecord s_Record;
static float s_NextSampleTime;

/**
 * Declares the table.
 */
void Samples_Init() {
	s_Samples = DemoTable.Declare("networking/samples", DEMOADD_MAX_USERS);
	s_Record = new DemoRecord();
}

/**
 * Whether the next sample is due.
 */
bool Samples_IsDue() {
	return GetEngineTime() >= s_NextSampleTime;
}

/**
 * Makes the next sample due one interval from now.
 */
void Samples_ScheduleNext() {
	s_NextSampleTime = GetEngineTime() + g_CvarInterval.FloatValue;
}

/**
 * Writes a sample of every player in game, while the table is in a demo.
 */
void Samples_WriteAll() {
	if (!s_Samples.InDemo) {
		return;
	}
	bool includeSdr = g_CvarIncludeSdr.BoolValue;
	for (int client = 1; client <= MaxClients; client++) {
		if (!ClientInfo_IsHuman(client, ClientPresence_InGame)) {
			continue;
		}
		bool sdr = ClientInfo_IsSdr(client);
		if (sdr && !includeSdr) {
			continue;
		}
		WriteSample(client, sdr);
	}
}

static void WriteSample(int client, bool sdr) {
	s_Record.Reset();
	s_Record.PutU8(SAMPLE_VERSION);
	s_Record.PutU8((sdr ? FLAG_SDR : 0) | (IsClientTimingOut(client) ? FLAG_TIMING_OUT : 0));
	PutFlows(GetClientLatency(client, NetFlow_Incoming), GetClientLatency(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgLatency(client, NetFlow_Incoming), GetClientAvgLatency(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgLoss(client, NetFlow_Incoming), GetClientAvgLoss(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgChoke(client, NetFlow_Incoming), GetClientAvgChoke(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgData(client, NetFlow_Incoming), GetClientAvgData(client, NetFlow_Outgoing));
	PutFlows(GetClientAvgPackets(client, NetFlow_Incoming), GetClientAvgPackets(client, NetFlow_Outgoing));
	s_Record.PutU32(GetClientDataRate(client));
	s_Record.PutU32(ClientSettingInt(client, "cl_cmdrate"));
	s_Record.PutU32(ClientSettingInt(client, "cl_updaterate"));
	s_Record.PutF32(ClientSettingFloat(client, "cl_interp"));
	s_Record.PutU32(ClientSettingInt(client, "rate"));
	s_Samples.WriteForClient(client, s_Record);
}

// A setting the client told the server about itself; 0 when it did not.
static int ClientSettingInt(int client, const char[] name) {
	char value[32];
	return GetClientInfo(client, name, value, sizeof(value)) ? StringToInt(value) : 0;
}

static float ClientSettingFloat(int client, const char[] name) {
	char value[32];
	return GetClientInfo(client, name, value, sizeof(value)) ? StringToFloat(value) : 0.0;
}

static void PutFlows(float incoming, float outgoing) {
	s_Record.PutF32(incoming);
	s_Record.PutF32(outgoing);
}
