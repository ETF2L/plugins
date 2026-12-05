/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The lifetime of objects and reading fields by path.
 */

// ---------------------------------------------------------------- objects

void OnKeepTeam(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	g_Kept = team;
}

public void Test_ObjectIsInvalidAfterItsCallback() {
	ETF2LTeam.Fetch(4242, OnKeepTeam);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Runner.ExpectError("objects only live until the callback they were given to returns");
	g_Kept.GetInt("id");
}

void OnKeepMember(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	g_Kept = team.GetMember(0);
	Assert.Equal(g_Kept.GetInt("id"), 5001, "valid inside the callback");
}

public void Test_ObjectReadFromAnObjectIsInvalidAfterTheCallback() {
	ETF2LTeam.Fetch(4242, OnKeepMember);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Runner.ExpectError("no longer valid");
	g_Kept.GetInt("id");
}

public void Test_PlayerListIsInvalidAfterItsCallback() {
	FetchPlayers(NewSteamIds(KAISER));
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
	Runner.ExpectError("no longer valid");
	Assert.Equal(view_as<ETF2LPlayerList>(g_Kept).Length, 0, "never reached");
}

void OnMissingFields(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	Assert.False(team.Has("nope"));
	Assert.False(team.Has("homepage.nope"), "a path through a text");
	Assert.Equal(team.GetInt("nope"), 0);
	Assert.Equal(team.GetInt("nope", 7), 7);
	Assert.False(team.GetBool("nope"));
	Assert.False(team.GetString("nope", TEXT));
	Assert.StrEqual(g_Text, "", "the buffer is emptied");
	Assert.Equal(team.GetLength("nope"), 0);
	Assert.True(team.GetObject("nope") == null);
	Assert.True(team.GetItem("players", 99) == null);
	Assert.True(team.GetItem("players", -1) == null);
	Assert.False(team.GetItemString("players", 0, TEXT), "an object is no text");
	Assert.False(team.GetString("id", TEXT), "a number is no text");
}

public void Test_MissingFieldsReadAsEmpty() {
	ETF2LTeam.Fetch(4242, OnMissingFields);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

void OnFieldsByPath(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	Assert.True(team.Has("urls.self"));
	ExpectText(team.GetString("urls.self", TEXT), "http://api.etf2l.org/team/4242");
	Assert.Equal(team.GetInt("players.0"), 0, "lists are not walked by a path");
	ETF2LObject member = team.GetItem("players", 1);
	ExpectText(member.GetString("steam.id3", TEXT), "[U:1:2]");
}

void OnObjectsOnly(ETF2LStatus status, ETF2LPlayer player, any data) {
	Answered(status, data);
	Assert.True(player.GetObject("steam") != null, "an object is one");
	Assert.True(player.GetObject("name") == null, "a text is no object");
	Assert.True(player.GetObject("classes") == null, "a list is no object");
	Assert.True(player.GetItem("classes", 0) == null, "an item that is a text is no object");
}

public void Test_OnlyObjectsAreReadAsObjects() {
	ETF2LPlayer.Fetch("5001", OnObjectsOnly);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

public void Test_FieldWithoutPropertyIsReadByPath() {
	ETF2LTeam.Fetch(4242, OnFieldsByPath);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}

void OnLongPath(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	team.Has("urls.aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
}

public void Test_PathPartLongerThan63CharactersIsAnError() {
	Runner.ExpectError("has a part longer than 63 characters");
	ETF2LTeam.Fetch(4242, OnLongPath);
	Runner.Frames(ANSWER_FRAMES);
	Assert.Equal(g_Calls, 1);
}

// A buffer larger than the longest text etf2l-api copies.
#define LARGE_BUFFER_LENGTH 100000

char g_LargeBuffer[LARGE_BUFFER_LENGTH];

void OnLargeBuffer(ETF2LStatus status, ETF2LTeam team, any data) {
	Answered(status, data);
	Assert.True(team.GetName(g_LargeBuffer, sizeof(g_LargeBuffer)));
	Assert.StrEqual(g_LargeBuffer, "Eight Bit Heroes");
}

public void Test_LargeBufferReadsAText() {
	ETF2LTeam.Fetch(4242, OnLargeBuffer);
	Runner.Frames(ANSWER_FRAMES);
	AssertAnsweredOnce(ETF2LStatus_OK);
}
