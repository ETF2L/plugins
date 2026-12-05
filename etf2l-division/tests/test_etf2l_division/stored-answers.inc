/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the stored answers of etf2l-api: reused while young, asked again
 * when old, standing in when the API fails.
 */

// -------------------------------------------------------------- stored answers

public void Test_ReconnectUsesTheStoredAnswer() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.Disconnect(kaiser);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.Equal(RunnerHttp.CountRequests(KAISER_URL), 1);
}

public void Test_StoredAnswerOlderThanMaxAgeIsAskedAgain() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.Disconnect(kaiser);
	AgeStoredAnswers(8);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.Equal(RunnerHttp.CountRequests(KAISER_URL), 2);
}

public void Test_LongerMaxAgeKeepsUsingStoredAnswer() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.Disconnect(kaiser);
	AgeStoredAnswers(8);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.Equal(RunnerHttp.CountRequests(KAISER_URL), 1);
}

public void Test_StoredUnregisteredAnswerSavesTheRequest() {
	int stranger = ConnectPlayer("stranger", STRANGER_ID);
	Runner.Disconnect(stranger);
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("stranger", STRANGER_ID);
	Assert.Equal(RunnerHttp.CountRequests(PLAYER_URL ... STRANGER_ID), 1);
	Assert.ClientReceived(watcher, RunnerMessage_Chat, STRANGER_LINE);
}

public void Test_StaleAnswerStandsInWhenTheApiFails() {
	int kaiser = ConnectPlayer("kaiser", KAISER_ID);
	Runner.Disconnect(kaiser);
	AgeStoredAnswers(8);
	FailEveryRequest();
	int watcher = ConnectPlayer("watcher", WATCHER_ID);
	ConnectPlayer("kaiser", KAISER_ID);
	Assert.Equal(RunnerHttp.CountRequests(KAISER_URL), 2, "the API was asked");
	Assert.ClientReceived(watcher, RunnerMessage_Chat, KAISER_LINE);
}
