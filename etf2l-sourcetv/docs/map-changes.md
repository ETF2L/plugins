# etf2l-sourcetv: map changes and the SourceTV slot

## Contents

- [Waiting for SourceTV on map changes](#waiting-for-sourcetv-on-map-changes)
  - [Only while someone watches](#only-while-someone-watches)
  - [Together with etf2l-maps](#together-with-etf2l-maps)
- [Ending the wait early](#ending-the-wait-early)
- [The SourceTV slot](#the-sourcetv-slot)

## Waiting for SourceTV on map changes

SourceTV viewers see the game `tv_delay` seconds late. A map change right at game over cuts off
the end of the match for them, often the very moment casters wait for.

During a match, or after one ended or was reset on the current map, the plugin holds back
`changelevel` server commands, whoever runs them: an admin or RCON, `sm_map` and SourceMod's
`ForceChangeLevel`, a passed map vote, and other plugins such as etf2l-maps. How long, and when a
change goes through anyway:

| When | Held back for |
|---|---|
| during a match | `tv_delay` seconds from the command |
| after a match ended or was reset | until `tv_delay` plus 2 seconds after its end; less than a second left changes immediately |
| no match on this map, `tv_delay 0`, SourceTV off or without its bot | not held back |
| a map the server does not have | not held back; the engine refuses it |
| nobody watches SourceTV (needs SourceTV Manager, see [below](#only-while-someone-watches)) | not held back |
| `sm_etf2l_sourcetv_wait_mapchange 0` | not held back |

The `map` console command is not held back, only `changelevel`.

Everyone reads one chat line with the map and the seconds, and the last 5 seconds count down in
the hint box of every player (`Changing map in 5 seconds...`):

```
[ETF2L|SourceTV] Changing map to koth_product_final in 89 seconds, waiting for SourceTV
```

- A second `changelevel` while one waits changes the target and keeps the time: "Changing map to
  cp_sunshine instead, in 41 seconds".
- `!record status` and the SourceTV menu show the waiting map change to everyone.
- While `sm_etf2l_sourcetv_wait_mapchange` is 1, `tv_delaymapchange_protect` is kept at 0. With
  `tv_delaymapchange 1` the engine would otherwise refuse every `changelevel` and `map` until
  `tv_delay` plus 3 seconds after the last round win, the plugin's own delayed change included.
  Turning `sm_etf2l_sourcetv_wait_mapchange` off leaves `tv_delaymapchange_protect` at 0; for the
  engine's protection instead, set it to 1 together with `tv_delaymapchange 1`.

### Only while someone watches

With the [SourceTV Manager](https://github.com/peace-maker/sourcetvmanager) extension loaded and
`sm_etf2l_sourcetv_count_viewers` at 1 (the default), the plugin counts the spectators connected to
SourceTV. A relay counts as a viewer, so a server with a relay attached always waits.

- A `changelevel` without viewers goes through immediately, with "Nobody is watching SourceTV,
  changing map to cp_sunshine now" in chat.
- The wait is checked every second: when the last viewer left, the map changes immediately, with
  "The last SourceTV viewer left, changing map to cp_sunshine now" in chat.
- Without the extension, or with `sm_etf2l_sourcetv_count_viewers 0`, the viewers are unknown and
  every change is held back as above.

### Together with etf2l-maps

[etf2l-maps](../../etf2l-maps/) changes the map with `changelevel`, so its changes are held back
like any other. A `changelevel` or `sm_map` to a map the server does not have yet is held by
etf2l-maps for its download before etf2l-sourcetv sees it; etf2l-sourcetv only holds back maps the
server has, so the two never hold the same command. The command etf2l-maps runs again after the
download is held back here as usual. See
[Together with etf2l-sourcetv](../../etf2l-maps/docs/downloads.md#together-with-etf2l-sourcetv).

## Ending the wait early

Admins (access to the override `sm_etf2l_sourcetv_admin`, the change map flag `g` by default) end
the wait:

| Command | Menu item | Does |
|---|---|---|
| `!record mapchange now` | Change the map now | changes the map now: "Changing map to koth_product_final now" |
| `!record mapchange cancel` | Cancel the map change | cancels the change; the server stays on its map: "Map change to koth_product_final cancelled" |

Both are announced to everyone. Without a waiting map change, the command answers "No map change
is waiting for SourceTV".

## The SourceTV slot

The SourceTV bot only joins when a map starts. Turning on `tv_enable` mid-map does nothing until
the next map change, which is easy to forget before a match.

When `tv_enable` goes from 0 to 1 without the bot on the server **and no human player is
connected** (bots do not count), the plugin says so in chat and the log and reloads the current map
a second later:

```
[ETF2L|SourceTV] SourceTV was enabled, reloading the map so it can join
```

- With human players on the server, also while they are still connecting, it does nothing.
- The reload is skipped when, within that second, a player connected, the bot joined or
  `tv_enable` went back to 0.
- `sm_etf2l_sourcetv_fix_slot 0` turns this off.
