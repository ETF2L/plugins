# etf2l-branding

Leagues want their branding visible when their matches are broadcast. This plugin puts it into the
map itself: by default only SourceTV sees it, so it shows in broadcasts and demos while players play
the map as it is.

Medals are the first kind of branding: the tournament medals of ETF2L and every other league, placed
anywhere on a map at any size. TF2 already has them as models, so nobody downloads anything. Each
map's medals are saved and come back at every map start.

## Contents

- [Requirements](#requirements)
- [Who sees the medals](#who-sees-the-medals)

## Requirements

| Dependency | Required | Why |
|---|---|---|
| SourceMod 1.12 | yes | |
| SDKTools and SDKHooks (ship with SourceMod) | yes | Create the medals and decide who is sent them. |
| [getopt extension](https://github.com/ETF2L/sm-getopt) | yes | Reads the command lines. |
| [etf2l](../etf2l/) plugin | no | Adds `!etf2l branding`, the ETF2L menu entry and the shared message prefix. |

The plugin reads `translations/etf2l-branding.phrases.txt` and `translations/etf2l-common.phrases.txt`, shared with
other ETF2L plugins. Both have every language of the ETF2L plugins (see
[Common behaviour](../README.md#common-behaviour)), and so do the paint names of the medal table.

## Who sees the medals

| `sm_etf2l_branding_medals_visibility` | Who is sent the medals |
|---|---|
| `0` (default) | SourceTV and Replay only |
| `1` | also spectators |
| `2` | everyone |

The value applies to every medal at once and takes effect immediately. Players who may not see the
medals are never sent them, so no client setting can show them. An admin with a branding panel open
always sees them.

Medals have no collision and cast no shadows; players and projectiles pass through them.
