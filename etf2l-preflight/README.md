# etf2l-preflight

The `etf2l-preflight` plugin checks a match server and its players when a team readies up, and
announces the checks that fail or, if you want it, blocks the ready-up while a check fails.

## Why it exists

A match played on a badly prepared server is hard to repair afterwards. A player without a demo
cannot answer an anti-cheat request, a server with an old config or no whitelist played under the
wrong rules, and a match without a SourceTV demo cannot be reviewed.

All of this can be checked before the match, and every match starts with a ready-up. So the plugin
checks at that moment, while there is still time to fix what is missing.

## Requirements

| Needs | For |
|---|---|
| The [getopt extension](https://github.com/ETF2L/sm-getopt), [etf2l-tournament-state](../etf2l-tournament-state/) | the plugin to load |
| [etf2l-configs](../etf2l-configs/) | the configs check |
| [etf2l-sourcetv](../etf2l-sourcetv/) | the SourceTV check |
| [afk](https://github.com/F2/F2s-sourcemod-plugins) by F2 | the AFK check |

A check that lacks what it needs fails and says so, for example
`the plugin afk is not running on this server`. Turn such a check off with its cvar.

## The checks

| Check | Passes when | Turn off with |
|---|---|---|
| Player demos | every player has `ds_enable` 2 or 3 and their demo recording was seen to start on this map | `sm_etf2l_preflight_check_demo 0` |
| ETF2L configs | etf2l-configs has ETF2L's current configs, an ETF2L config was executed on this map and none of its values was changed since | `sm_etf2l_preflight_check_configs 0` |
| AFK players | F2's afk plugin marks nobody as AFK | `sm_etf2l_preflight_check_afk 0` |
| SourceTV | SourceTV is on the server, so etf2l-sourcetv records the match | `sm_etf2l_preflight_check_sourcetv 0` |
| Required plugins | every plugin of `cfg/etf2l_plugins.txt` runs in a version the list allows (see [required plugins](docs/required-plugins.md)) | `sm_etf2l_preflight_check_plugins 0` |
| Item whitelist | the game has loaded the file `mp_tournament_whitelist` names, in tournament mode | `sm_etf2l_preflight_check_whitelist 0` |

The demo and AFK checks look at the human players of the team that readies up. The other four are
about the server and block both teams.

A failed check names its reason and usually the fix, such as
`SourceTV is not on the server (tv_enable 1 and a map change)`. What the messages do not say:

- **Player demos.** After `ds_enable 3` the client starts recording at once; a player without a
  class picks one first. A player whose recording the plugin did not see start reconnects with
  `retry`. The check does not notice `ds_stop`. With `sm_etf2l_preflight_demo_full_update 0` it
  asks only for `ds_enable`.
- **ETF2L configs and item whitelist.** Executing the match's config, such as
  `exec etf2l_6v6_5cp`, fixes both: it sets the values, turns on tournament mode and loads the
  whitelist.
- **AFK players.** F2's afk plugin marks nobody while fewer than `afk_minplayers` (default 8)
  players are on the server.


## Console variables

In `cfg/sourcemod/etf2l-preflight.cfg`. A value set over RCON lasts until the next map change.

| Cvar | Default | Description |
|---|---|---|
| `sm_etf2l_preflight_enforce` | `0` | `1`: a failed check blocks the ready-up. `0`: warn-only. |
| `sm_etf2l_preflight_check_demo` | `1` | `0` turns the demo check off. |
| `sm_etf2l_preflight_check_configs` | `1` | `0` turns the configs check off. |
| `sm_etf2l_preflight_check_afk` | `1` | `0` turns the AFK check off. |
| `sm_etf2l_preflight_check_sourcetv` | `1` | `0` turns the SourceTV check off. |
| `sm_etf2l_preflight_check_plugins` | `1` | `0` turns the required plugins check off. |
| `sm_etf2l_preflight_check_whitelist` | `1` | `0` turns the whitelist check off. |
| `sm_etf2l_preflight_demo_window` | `30` | Seconds a player's demo recording may take to start. |
| `sm_etf2l_preflight_demo_full_update` | `1` | `0`: the demo check asks only for `ds_enable` 2 or 3, not for a recording that was seen to start; it then also works where the plugin cannot see recordings start. |
