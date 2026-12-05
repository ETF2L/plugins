/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The fake repository of the tests: its history of commits and tags, and
 * the queue of git calls answered on a later frame (see test_etf2l_configs.sp).
 */

/**
 * The history every test starts from:
 * 1 "6v6 season 54 configs" (20 Sep), tagged 1.0.9, with every file;
 * 2 "whitelists" (27 Sep) changes etf2l_whitelist_6v6.txt;
 * 3 "readme" (2 Oct) changes only README.md, outside configs/;
 * 4 "koth: tournament mode timer" (4 Oct) changes etf2l_6v6_koth.cfg and drops etf2l_old.cfg;
 * 5 "fixed issue with bumper cart spells" (30 Oct) changes etf2l.cfg; HEAD, tagged v1.0.30.
 */
void BuildHistory() {
	StringMap files = new StringMap();
	static const char names[][] = {
		"etf2l.cfg", "etf2l_6v6.cfg", "etf2l_6v6_5cp.cfg", "etf2l_6v6_koth.cfg", "etf2l_6v6_stopwatch.cfg",
		"etf2l_9v9.cfg", "etf2l_9v9_5cp.cfg", "etf2l_ultiduo.cfg", "etf2l_old.cfg", "etf2l_whitelist_6v6.txt",
		"etf2l_custom.cfg", "cp_badlands.cfg"
	};
	for (int i = 0; i < sizeof(names); i++) {
		char content[CONTENT_LENGTH];
		FormatEx(content, sizeof(content), "// %s, version 1\n", names[i]);
		files.SetString(names[i], content);
	}
	AddCommit("6v6 season 54 configs", TIME_SEP_20, files, true);
	Tag("1.0.9", 1);

	files = CloneFiles(1);
	files.SetString("etf2l_whitelist_6v6.txt", "// etf2l_whitelist_6v6.txt, version 2\n");
	AddCommit("whitelists", TIME_SEP_27, files, true);

	AddCommit("readme", TIME_OCT_02, CloneFiles(2), false);

	files = CloneFiles(3);
	files.SetString("etf2l_6v6_koth.cfg", "// etf2l_6v6_koth.cfg, version 4\n");
	files.Remove("etf2l_old.cfg");
	AddCommit("koth: tournament mode timer", TIME_OCT_04, files, true);

	files = CloneFiles(4);
	files.SetString("etf2l.cfg", "// etf2l.cfg, version 5\n");
	AddCommit("fixed issue with bumper cart spells", TIME_OCT_30, files, true);
	Tag("v1.0.30", 5);
}

/** Adds a commit on top of HEAD, which moves to it; commits count from 1. */
int AddCommit(const char[] summary, int time, StringMap files, bool changesConfigs) {
	Commit commit;
	FormatEx(commit.sha, sizeof(commit.sha), "c0ffee%034d", g_Commits.Length + 1);
	commit.time = time;
	strcopy(commit.summary, sizeof(commit.summary), summary);
	commit.files = files;
	commit.changesConfigs = changesConfigs;
	g_Commits.PushArray(commit);
	g_Head = g_Commits.Length;
	return g_Head;
}

/** A commit that changes one file of configs/ on top of HEAD. */
int AddFileCommit(const char[] summary, int time, const char[] name, const char[] content) {
	StringMap files = CloneFiles(g_Head);
	files.SetString(name, content);
	return AddCommit(summary, time, files, true);
}

/** A merge commit on top of HEAD that brings the change of configs/ of the commit before it from its branch. */
void AddMergeCommit(const char[] summary, int time) {
	int merge = AddCommit(summary, time, CloneFiles(g_Head), true);
	Commit commit;
	g_Commits.GetArray(merge - 1, commit);
	commit.isMerge = true;
	g_Commits.SetArray(merge - 1, commit);
}

StringMap CloneFiles(int commitNumber) {
	Commit commit;
	g_Commits.GetArray(commitNumber - 1, commit);
	return commit.files.Clone();
}

void Tag(const char[] name, int commitNumber) {
	Ref ref;
	strcopy(ref.name, sizeof(ref.name), name);
	ref.commit = commitNumber;
	ref.isTag = true;
	g_Refs.PushArray(ref);
}

void GetSha(int commitNumber, char[] sha, int maxlength) {
	Commit commit;
	g_Commits.GetArray(commitNumber - 1, commit);
	strcopy(sha, maxlength, commit.sha);
}

/** The commit number of a revision: a SHA, a tag or HEAD; 0 when unknown. */
int ResolveRev(const char[] rev) {
	if (StrEqual(rev, "HEAD")) {
		return g_Head;
	}
	Commit commit;
	for (int i = 0; i < g_Commits.Length; i++) {
		g_Commits.GetArray(i, commit);
		if (StrEqual(commit.sha, rev)) {
			return i + 1;
		}
	}
	Ref ref;
	for (int i = 0; i < g_Refs.Length; i++) {
		g_Refs.GetArray(i, ref);
		if (StrEqual(ref.name, rev)) {
			return ref.commit;
		}
	}
	return 0;
}

bool GetCommitContent(int commitNumber, const char[] path, char[] content, int maxlength) {
	if (strncmp(path, "configs/", 8) != 0) {
		return false;
	}
	Commit commit;
	g_Commits.GetArray(commitNumber - 1, commit);
	return commit.files.GetString(path[8], content, maxlength);
}

// --------------------------------------------------------------- the jobs

DataPack QueueJob(JobKind kind, Handle plugin, Function callback, any data) {
	DataPack job = new DataPack();
	job.WriteCell(kind);
	job.WriteCell(plugin);
	job.WriteFunction(callback);
	job.WriteCell(data);
	g_Jobs.Push(job);
	return job;
}

/** Answers every call queued before this frame, as the extension would on a later frame. */
public void OnGameFrame() {
	int count = g_Jobs.Length;
	for (int i = 0; i < count; i++) {
		RunJob(g_Jobs.Get(i));
	}
	for (int i = 0; i < count; i++) {
		g_Jobs.Erase(0);
	}
}

/** Runs frames until the fake repository has nothing queued, then two for buffered commands. */
void Settle() {
	for (int i = 0; i < SETTLE_FRAMES && g_Jobs.Length > 0; i++) {
		Runner.Frames(1);
	}
	Assert.Equal(g_Jobs.Length, 0, "the plugin settles");
	Runner.Frames(2);
}

void RunJob(DataPack job) {
	job.Reset();
	JobKind kind = job.ReadCell();
	Handle plugin = job.ReadCell();
	Function callback = job.ReadFunction();
	any data = job.ReadCell();
	switch (kind) {
		case Job_Open: {
			RunOpen(job, plugin, callback, data);
		}
		case Job_Fetch: {
			RunFetch(plugin, callback, data);
		}
		case Job_Resolve: {
			RunResolve(job, plugin, callback, data);
		}
		case Job_ListRefs: {
			RunListRefs(plugin, callback, data);
		}
		case Job_Log: {
			RunLog(job, plugin, callback, data);
		}
		case Job_ListTree: {
			RunListTree(job, plugin, callback, data);
		}
		case Job_WriteFile: {
			RunWriteFile(job, plugin, callback, data);
		}
		case Job_CompareFile: {
			RunCompareFile(job, plugin, callback, data);
		}
	}
	delete job;
}

/** Gives a list of the test plugin to the plugin, which deletes it. */
Handle GiveList(ArrayList list, Handle plugin) {
	Handle clone = CloneHandle(list, plugin);
	delete list;
	return clone;
}

void FinishCall(GitStatus status, Handle result, const char[] error, any data) {
	Call_PushCell(status);
	Call_PushCell(result);
	Call_PushString(error);
	Call_PushCell(data);
	Call_Finish();
}

void RunOpen(DataPack job, Handle plugin, Function callback, any data) {
	job.ReadString(g_OpenedUrl, sizeof(g_OpenedUrl));
	Call_StartFunction(plugin, callback);
	if (g_OpenFails) {
		Call_PushCell(Git_Network);
		Call_PushCell(INVALID_HANDLE);
		Call_PushCell(false);
		Call_PushString("fake: the remote cannot be reached");
	} else {
		Call_PushCell(Git_OK);
		Call_PushCell(CloneHandle(g_RepoObject, plugin));
		Call_PushCell(true);
		Call_PushString("");
	}
	Call_PushCell(data);
	Call_Finish();
}

void RunFetch(Handle plugin, Function callback, any data) {
	Call_StartFunction(plugin, callback);
	Call_PushCell(g_FetchFails ? Git_Network : Git_OK);
	Call_PushCell(!g_FetchFails);
	Call_PushString(g_FetchFails ? "fake: the remote cannot be reached" : "");
	Call_PushCell(data);
	Call_Finish();
}

void RunResolve(DataPack job, Handle plugin, Function callback, any data) {
	char rev[SHA_LENGTH];
	job.ReadString(rev, sizeof(rev));
	int commitNumber = ResolveRev(rev);
	char sha[SHA_LENGTH];
	if (commitNumber != 0) {
		GetSha(commitNumber, sha, sizeof(sha));
	}
	Call_StartFunction(plugin, callback);
	Call_PushCell(commitNumber != 0 ? Git_OK : Git_NotFound);
	Call_PushString(sha);
	Call_PushString(commitNumber != 0 ? "" : "fake: no such revision");
	Call_PushCell(data);
	Call_Finish();
}

void RunListRefs(Handle plugin, Function callback, any data) {
	ArrayList refs = g_Refs.Clone();
	Ref branch;
	strcopy(branch.name, sizeof(branch.name), "main");
	branch.commit = g_Head;
	refs.PushArray(branch);
	Call_StartFunction(plugin, callback);
	FinishCall(Git_OK, GiveList(refs, plugin), "", data);
}

/**
 * The commits from rev down, newest first; with path "configs" only those that changed it. A merge counts
 * then only when it changed the path against every parent, as the git extension says; the fake's merges never do.
 */
void RunLog(DataPack job, Handle plugin, Function callback, any data) {
	char rev[SHA_LENGTH];
	job.ReadString(rev, sizeof(rev));
	char path[PLATFORM_MAX_PATH];
	job.ReadString(path, sizeof(path));
	int max = job.ReadCell();
	int commitNumber = ResolveRev(rev);
	Call_StartFunction(plugin, callback);
	if (commitNumber == 0 || g_LogFails) {
		FinishCall(Git_NotFound, INVALID_HANDLE, "fake: no such revision", data);
		return;
	}
	ArrayList commits = new ArrayList();
	Commit commit;
	for (int number = g_LogEmpty ? 0 : commitNumber; number >= 1 && commits.Length < max; number--) {
		g_Commits.GetArray(number - 1, commit);
		if (path[0] == '\0' || (commit.changesConfigs && !commit.isMerge)) {
			commits.Push(number);
		}
	}
	FinishCall(Git_OK, GiveList(commits, plugin), "", data);
}

void RunListTree(DataPack job, Handle plugin, Function callback, any data) {
	char rev[SHA_LENGTH];
	job.ReadString(rev, sizeof(rev));
	int commitNumber = ResolveRev(rev);
	Call_StartFunction(plugin, callback);
	if (commitNumber == 0) {
		FinishCall(Git_NotFound, INVALID_HANDLE, "fake: no such revision", data);
		return;
	}
	ArrayList tree = new ArrayList(sizeof(TreeEntry));
	TreeEntry entry;
	if (g_WithSubdir) {
		strcopy(entry.path, sizeof(entry.path), "configs/etf2l_maps");
		entry.type = GitEntry_Directory;
		tree.PushArray(entry);
	}
	Commit commit;
	g_Commits.GetArray(commitNumber - 1, commit);
	StringMapSnapshot names = commit.files.Snapshot();
	for (int i = 0; i < names.Length; i++) {
		char name[PLATFORM_MAX_PATH];
		names.GetKey(i, name, sizeof(name));
		FormatEx(entry.path, sizeof(entry.path), "configs/%s", name);
		entry.type = GitEntry_File;
		tree.PushArray(entry);
	}
	delete names;
	tree.SortCustom(SortTree);
	FinishCall(Git_OK, GiveList(tree, plugin), "", data);
}

int SortTree(int index1, int index2, Handle array, Handle hndl) {
	ArrayList tree = view_as<ArrayList>(array);
	TreeEntry first;
	tree.GetArray(index1, first);
	TreeEntry second;
	tree.GetArray(index2, second);
	return strcmp(first.path, second.path);
}

void RunWriteFile(DataPack job, Handle plugin, Function callback, any data) {
	char rev[SHA_LENGTH];
	job.ReadString(rev, sizeof(rev));
	char path[PLATFORM_MAX_PATH];
	job.ReadString(path, sizeof(path));
	char dest[PLATFORM_MAX_PATH];
	job.ReadString(dest, sizeof(dest));

	g_WriteCount++;
	if (g_MatchStartsAfterWrites > 0 && g_WriteCount == g_MatchStartsAfterWrites) {
		g_InMatch = true;
	}
	ArrayList changes = new ArrayList();
	Call_StartFunction(plugin, callback);
	char content[CONTENT_LENGTH];
	if (!GetCommitContent(ResolveRev(rev), path, content, sizeof(content))) {
		FinishCall(Git_NotFound, GiveList(changes, plugin), "fake: no such file", data);
		return;
	}
	if (g_FailingWrites.ContainsKey(path[8])) {
		FinishCall(Git_Failed, GiveList(changes, plugin), "fake: permission denied", data);
		return;
	}
	char onDisk[CONTENT_LENGTH];
	if (!ReadTextFile(dest, onDisk, sizeof(onDisk)) || !StrEqual(onDisk, content)) {
		WriteTextFile(dest, content);
		changes.Push(0);
	}
	FinishCall(Git_OK, GiveList(changes, plugin), "", data);
}

/** How a file on disk compares with a file of a revision, as CompareFile tells it. */
GitFileState CompareWithCommit(const char[] rev, const char[] path, const char[] file) {
	char content[CONTENT_LENGTH];
	if (!GetCommitContent(ResolveRev(rev), path, content, sizeof(content))) {
		return GitFile_Different;
	}
	char onDisk[CONTENT_LENGTH];
	if (!ReadTextFile(file, onDisk, sizeof(onDisk))) {
		return GitFile_Missing;
	}
	return StrEqual(onDisk, content) ? GitFile_Same : GitFile_Different;
}

void RunCompareFile(DataPack job, Handle plugin, Function callback, any data) {
	char rev[SHA_LENGTH];
	job.ReadString(rev, sizeof(rev));
	char path[PLATFORM_MAX_PATH];
	job.ReadString(path, sizeof(path));
	char file[PLATFORM_MAX_PATH];
	job.ReadString(file, sizeof(file));

	Call_StartFunction(plugin, callback);
	Call_PushCell(Git_OK);
	Call_PushCell(CompareWithCommit(rev, path, file));
	Call_PushString("");
	Call_PushCell(data);
	Call_Finish();
}
