/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The state file, data/etf2l-configs.cfg: what was deployed (the plugin's
 * globals g_deployed, g_announced, g_mapsDeployed, g_deployedAt,
 * g_repairedAt and g_repairedFiles, which only this part writes), and what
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

static KeyValues s_file;

/** Reads the state file; one that exists and cannot be read stops the plugin. */
void State_Load() {
	delete s_file;
	s_file = new KeyValues("etf2l-configs");
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), STATE_FILE);
	if (FileExists(path) && !s_file.ImportFromFile(path)) {
		SetFailState("Cannot read %s; fix or delete it", path);
	}

	s_file.GetString("deployed", g_deployed, sizeof(g_deployed));
	s_file.GetString("announced", g_announced, sizeof(g_announced));
	g_mapsDeployed = s_file.GetNum("maps") != 0;
	g_deployedAt = s_file.GetNum("deployed_at");
	g_repairedAt = s_file.GetNum("repaired_at");
	s_file.GetString("repaired_files", g_repairedFiles, sizeof(g_repairedFiles));
}

/**
 * Records a finished deployment of a target, with what admins are to be
 * told: an announced update (one that changed a file), a repair with the
 * files it wrote; a first deployment is noted as announced, so that nobody
 * is told about it.
 */
void State_RecordDeployment(const char[] target, bool withMaps, DeploymentOutcome outcome, bool isAnnounced,
                            ArrayList written) {
	strcopy(g_deployed, sizeof(g_deployed), target);
	g_mapsDeployed = withMaps;
	if (outcome == DeploymentOutcome_First || isAnnounced) {
		strcopy(g_announced, sizeof(g_announced), target);
	}
	if (isAnnounced) {
		g_deployedAt = GetTime();
	}
	if (outcome == DeploymentOutcome_Repair) {
		g_repairedAt = GetTime();
		Names_Join(written, MAX_LISTED_FILES, g_repairedFiles, sizeof(g_repairedFiles));
	}
	Save();
}

/**
 * What an admin, by their Steam2 ID, was not told yet.
 *
 * @return          Whether there is anything: news, or a first sight.
 */
bool State_NewsFor(const char[] steamId, AdminNews news) {
	s_file.Rewind();
	bool isKnown = s_file.JumpToKey("admins") && s_file.JumpToKey(steamId);
	news.isFirstSeen = !isKnown;
	news.toldRevision[0] = '\0';
	int toldRepair = 0;
	if (isKnown) {
		s_file.GetString("revision", news.toldRevision, sizeof(news.toldRevision));
		toldRepair = s_file.GetNum("repair");
	}
	news.isUpdate = !StrEqual(news.toldRevision, g_announced);
	news.isRepair = toldRepair < g_repairedAt;
	return news.isUpdate || news.isRepair;
}

/** Notes that an admin, by their Steam2 ID, was told everything so far. */
void State_MarkTold(const char[] steamId) {
	s_file.Rewind();
	s_file.JumpToKey("admins", true);
	s_file.JumpToKey(steamId, true);
	s_file.SetString("revision", g_announced);
	s_file.SetNum("repair", g_repairedAt);
	Save();
}

static void Save() {
	s_file.Rewind();
	s_file.SetString("deployed", g_deployed);
	s_file.SetString("announced", g_announced);
	s_file.SetNum("maps", g_mapsDeployed);
	s_file.SetNum("deployed_at", g_deployedAt);
	s_file.SetNum("repaired_at", g_repairedAt);
	s_file.SetString("repaired_files", g_repairedFiles);

	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), STATE_FILE);
	if (!s_file.ExportToFile(path)) {
		char escapedPath[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
		ETF2L_Escape(path, escapedPath, sizeof(escapedPath));
		ETF2L_LogError("Cannot write %s; admins will be told about updates again", escapedPath);
	}
}
