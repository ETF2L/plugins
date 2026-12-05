/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The natives the test plugin provides in place of the git extension,
 * etf2l-tournament-state and SDKTools (see test_etf2l_configs.sp).
 */

// ---------------------------------------------------------------- natives

any Native_IsInMatch(Handle plugin, int numParams) {
	return g_InMatch;
}

any Native_Open(Handle plugin, int numParams) {
	g_OpenCount++;
	char url[256];
	GetNativeString(1, url, sizeof(url));
	DataPack job = QueueJob(Job_Open, plugin, GetNativeFunction(2), GetNativeCell(3));
	job.WriteString(url);
	return 0;
}

any Native_Fetch(Handle plugin, int numParams) {
	g_FetchCount++;
	QueueJob(Job_Fetch, plugin, GetNativeFunction(2), GetNativeCell(3));
	return 0;
}

any Native_Resolve(Handle plugin, int numParams) {
	char rev[SHA_LENGTH];
	GetNativeString(2, rev, sizeof(rev));
	DataPack job = QueueJob(Job_Resolve, plugin, GetNativeFunction(3), GetNativeCell(4));
	job.WriteString(rev);
	return 0;
}

any Native_ListRefs(Handle plugin, int numParams) {
	QueueJob(Job_ListRefs, plugin, GetNativeFunction(2), GetNativeCell(3));
	return 0;
}

any Native_Log(Handle plugin, int numParams) {
	char rev[SHA_LENGTH];
	GetNativeString(2, rev, sizeof(rev));
	char path[PLATFORM_MAX_PATH];
	GetNativeString(5, path, sizeof(path));
	DataPack job = QueueJob(Job_Log, plugin, GetNativeFunction(3), GetNativeCell(4));
	job.WriteString(rev);
	job.WriteString(path);
	job.WriteCell(GetNativeCell(6));
	return 0;
}

any Native_ListTree(Handle plugin, int numParams) {
	char rev[SHA_LENGTH];
	GetNativeString(2, rev, sizeof(rev));
	DataPack job = QueueJob(Job_ListTree, plugin, GetNativeFunction(3), GetNativeCell(4));
	job.WriteString(rev);
	return 0;
}

any Native_WriteFile(Handle plugin, int numParams) {
	char rev[SHA_LENGTH];
	GetNativeString(2, rev, sizeof(rev));
	char path[PLATFORM_MAX_PATH];
	GetNativeString(3, path, sizeof(path));
	char dest[PLATFORM_MAX_PATH];
	GetNativeString(4, dest, sizeof(dest));
	DataPack job = QueueJob(Job_WriteFile, plugin, GetNativeFunction(5), GetNativeCell(6));
	job.WriteString(rev);
	job.WriteString(path);
	job.WriteString(dest);
	return 0;
}

any Native_CompareFile(Handle plugin, int numParams) {
	char rev[SHA_LENGTH];
	GetNativeString(2, rev, sizeof(rev));
	char path[PLATFORM_MAX_PATH];
	GetNativeString(3, path, sizeof(path));
	char file[PLATFORM_MAX_PATH];
	GetNativeString(4, file, sizeof(file));
	DataPack job = QueueJob(Job_CompareFile, plugin, GetNativeFunction(5), GetNativeCell(6));
	job.WriteString(rev);
	job.WriteString(path);
	job.WriteString(file);
	return 0;
}

any Native_ListLength(Handle plugin, int numParams) {
	return view_as<ArrayList>(GetNativeCell(1)).Length;
}

any Native_RefGetName(Handle plugin, int numParams) {
	Ref ref;
	view_as<ArrayList>(GetNativeCell(1)).GetArray(GetNativeCell(2), ref);
	SetNativeString(3, ref.name, GetNativeCell(4));
	return strlen(ref.name);
}

any Native_RefGetSha(Handle plugin, int numParams) {
	Ref ref;
	view_as<ArrayList>(GetNativeCell(1)).GetArray(GetNativeCell(2), ref);
	char sha[SHA_LENGTH];
	GetSha(ref.commit, sha, sizeof(sha));
	SetNativeString(3, sha, GetNativeCell(4));
	return strlen(sha);
}

any Native_RefIsTag(Handle plugin, int numParams) {
	Ref ref;
	view_as<ArrayList>(GetNativeCell(1)).GetArray(GetNativeCell(2), ref);
	return ref.isTag;
}

void GetListedCommit(Commit commit) {
	int number = view_as<ArrayList>(GetNativeCell(1)).Get(GetNativeCell(2));
	g_Commits.GetArray(number - 1, commit);
}

any Native_CommitGetSha(Handle plugin, int numParams) {
	Commit commit;
	GetListedCommit(commit);
	SetNativeString(3, commit.sha, GetNativeCell(4));
	return strlen(commit.sha);
}

any Native_CommitGetTime(Handle plugin, int numParams) {
	Commit commit;
	GetListedCommit(commit);
	return commit.time;
}

any Native_CommitGetSummary(Handle plugin, int numParams) {
	Commit commit;
	GetListedCommit(commit);
	SetNativeString(3, commit.summary, GetNativeCell(4));
	return strlen(commit.summary);
}

any Native_TreeGetPath(Handle plugin, int numParams) {
	TreeEntry entry;
	view_as<ArrayList>(GetNativeCell(1)).GetArray(GetNativeCell(2), entry);
	SetNativeString(3, entry.path, GetNativeCell(4));
	return strlen(entry.path);
}

any Native_TreeGetType(Handle plugin, int numParams) {
	TreeEntry entry;
	view_as<ArrayList>(GetNativeCell(1)).GetArray(GetNativeCell(2), entry);
	return entry.type;
}

/** The fake entities by classname; entity n is index n - 1 of g_Entities. */
any Native_FindEntityByClassname(Handle plugin, int numParams) {
	int start = GetNativeCell(1);
	char classname[64];
	GetNativeString(2, classname, sizeof(classname));
	for (int i = start < 0 ? 0 : start; i < g_Entities.Length; i++) {
		char name[64];
		g_Entities.GetString(i, name, sizeof(name));
		if (StrEqual(name, classname)) {
			return i + 1;
		}
	}
	return -1;
}

any Mock_GetEntProp(RunnerCall call) {
	return g_CpOwners.Get(call.Arg(1) - 1);
}

void AddEntity(const char[] classname, int owner = 0) {
	g_Entities.PushString(classname);
	g_CpOwners.Push(owner);
}
