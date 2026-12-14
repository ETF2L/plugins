/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * sm-runner tests of the stocks of common/scripting/include/etf2l-common/,
 * compiled into this test plugin as into every plugin that uses them. The
 * etf2l plugin runs, for the logs and console messages of the stocks.
 *
 * Not tested: addresses.inc, whose natives smrunner mocks only in the
 * plugins under test, so etf2l-connect's tests cover it; detours.inc, which
 * needs the DHooks extension smrunner cannot load; game.inc's teams switched and objective resource, which need the
 * game's rules and entities; serverinfo.inc's lists, which
 * etf2l-feedback's tests cover.
 *
 * This file sets the tests up; the tests are in test_etf2l_common/, one
 * Test_ function each, a file per include.
 */

#include <sourcemod>
#include <smrunner>
// game.inc needs SDKTools, which smrunner cannot load; its tested stocks
// call none of its natives.
#undef REQUIRE_EXTENSIONS
#include <sdktools>
#define REQUIRE_EXTENSIONS
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN
#include <etf2l-common/clientinfo>
#include <etf2l-common/cvarlock>
#include <etf2l-common/dates>
#include <etf2l-common/directories>
#include <etf2l-common/duration>
#include <etf2l-common/game>
#include <etf2l-common/math>
#include <etf2l-common/secrets>
#include <etf2l-common/serverinfo>
#include <etf2l-common/strings>
#include <etf2l-common/tempfiles>

#pragma semicolon 1
#pragma newdecls required

public void OnPluginStart() {
	LoadTranslations("etf2l-common.phrases");
	ETF2L_SetTag("Common");
}

#include "test_etf2l_common/clientinfo.inc"
#include "test_etf2l_common/cvarlock.inc"
#include "test_etf2l_common/dates.inc"
#include "test_etf2l_common/files.inc"
#include "test_etf2l_common/numbers.inc"
#include "test_etf2l_common/secrets.inc"
#include "test_etf2l_common/strings.inc"
