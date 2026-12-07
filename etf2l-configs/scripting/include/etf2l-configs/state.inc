/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The state file, data/etf2l-configs.cfg: what was deployed (the plugin's
 * globals g_Deployed, g_Announced, g_MapsDeployed, g_DeployedAt,
 * g_RepairedAt and g_RepairedFiles, which only this part writes), and what
 * each admin was last told, the notice ledger. An admin seen for the first
 * time is noted as told about everything so far, and is told nothing.
 *
 * Part of etf2l-configs.sp, included at its end: it uses the plugin's
 * defines and globals and deployment.inc's DeploymentOutcome.
 */

#if defined _etf2l_configs_state_included
#endinput
#endif
#define _etf2l_configs_state_included

#define STATE_FILE "data/etf2l-configs.cfg"

/** What an admin was not told yet. */
enum struct AdminNews {
	bool isFirstSeen;              /**< the admin has no record: noted as told, and told nothing */
	bool isUpdate;                 /**< an update since toldRevision */
	bool isRepair;                 /**< a repair since the admin was last told */
	char toldRevision[SHA_LENGTH]; /**< the revision the admin was last told of */
}

static KeyValues s_File;

/** Reads the state file; one that exists and cannot be read stops the plugin. */
void State_Load() {
	delete s_File;
	s_File = new KeyValues("etf2l-configs");
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), STATE_FILE);
	if (FileExists(path) && !s_File.ImportFromFile(path)) {
		SetFailState("Cannot read %s; fix or delete it", path);
	}

	s_File.GetString("deployed", g_Deployed, sizeof(g_Deployed));
	s_File.GetString("announced", g_Announced, sizeof(g_Announced));
	g_MapsDeployed = s_File.GetNum("maps") != 0;
	g_DeployedAt = s_File.GetNum("deployed_at");
	g_RepairedAt = s_File.GetNum("repaired_at");
	s_File.GetString("repaired_files", g_RepairedFiles, sizeof(g_RepairedFiles));
}

/**
 * Records a finished deployment of a target, with what admins are to be
 * told: an announced update (one that changed a file), a repair with the
 * files it wrote; a first deployment is noted as announced, so that nobody
 * is told about it.
 */
void State_RecordDeployment(const char[] target, bool withMaps, DeploymentOutcome outcome, bool isAnnounced,
                            ArrayList written) {
	strcopy(g_Deployed, sizeof(g_Deployed), target);
	g_MapsDeployed = withMaps;
	if (outcome == DeploymentOutcome_First || isAnnounced) {
		strcopy(g_Announced, sizeof(g_Announced), target);
	}
	if (isAnnounced) {
		g_DeployedAt = GetTime();
	}
	if (outcome == DeploymentOutcome_Repair) {
		g_RepairedAt = GetTime();
		Names_Join(written, MAX_LISTED_FILES, g_RepairedFiles, sizeof(g_RepairedFiles));
	}
	Save();
}

/**
 * What an admin, by their Steam2 ID, was not told yet.
 *
 * @return          Whether there is anything: news, or a first sight.
 */
bool State_NewsFor(const char[] steamId, AdminNews news) {
	s_File.Rewind();
	bool isKnown = s_File.JumpToKey("admins") && s_File.JumpToKey(steamId);
	news.isFirstSeen = !isKnown;
	news.toldRevision[0] = '\0';
	int toldRepair = 0;
	if (isKnown) {
		s_File.GetString("revision", news.toldRevision, sizeof(news.toldRevision));
		toldRepair = s_File.GetNum("repair");
	}
	news.isUpdate = !StrEqual(news.toldRevision, g_Announced);
	news.isRepair = toldRepair < g_RepairedAt;
	return news.isUpdate || news.isRepair;
}

/** Notes that an admin, by their Steam2 ID, was told everything so far. */
void State_MarkTold(const char[] steamId) {
	s_File.Rewind();
	s_File.JumpToKey("admins", true);
	s_File.JumpToKey(steamId, true);
	s_File.SetString("revision", g_Announced);
	s_File.SetNum("repair", g_RepairedAt);
	Save();
}

static void Save() {
	s_File.Rewind();
	s_File.SetString("deployed", g_Deployed);
	s_File.SetString("announced", g_Announced);
	s_File.SetNum("maps", g_MapsDeployed);
	s_File.SetNum("deployed_at", g_DeployedAt);
	s_File.SetNum("repaired_at", g_RepairedAt);
	s_File.SetString("repaired_files", g_RepairedFiles);

	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), STATE_FILE);
	if (!s_File.ExportToFile(path)) {
		char escapedPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(path, escapedPath, sizeof(escapedPath));
		ETF2L_LogError("Cannot write %s; admins will be told about updates again", escapedPath);
	}
}
