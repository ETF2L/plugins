/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of secrets.inc and of serverinfo.inc's hashing check.
 */

public void Test_SecretByNameOrProtectedFlag() {
	Assert.True(Secrets_IsSecretCvar("sv_password"));
	Assert.True(Secrets_IsSecretCvar("sm_etf2l_sourcetv_demostf_apikey"));
	Assert.True(Secrets_IsSecretCvar("SM_SOME_TOKEN"));
	CreateConVar("sm_etf2l_common_test_hidden", "x", "a protected cvar", FCVAR_PROTECTED);
	Assert.True(Secrets_IsSecretCvar("sm_etf2l_common_test_hidden"));
	CreateConVar("sm_etf2l_common_test_plain", "x");
	Assert.False(Secrets_IsSecretCvar("sm_etf2l_common_test_plain"));
	Assert.False(Secrets_IsSecretCvar("mp_timelimit"));
}

public void Test_NoHashingWithoutSmcrypto() {
	Assert.False(ServerInfo_CanHash());
}
