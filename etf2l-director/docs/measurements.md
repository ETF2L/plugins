# etf2l-director: what was seen and measured

What SourceTV, SourceTV Manager and the TF2 client were seen to do, and how the camera rigs'
entities behaved on the server. These are observations and measurements from test servers, a bot
match and recorded matches, with the game and extension builds of the time. They explain the
plugin's design; they are not guarantees, and the numbers depend on the server and the match. What
the director's cut and its rigs showed in recorded matches is in
[sm-tf2-director](https://github.com/etf2l/sm-tf2-director).

## Contents

- [SourceTV and SourceTV Manager](#sourcetv-and-sourcetv-manager)
- [Camera rigs on the server](#camera-rigs-on-the-server)
- [In a real client](#in-a-real-client)

## SourceTV and SourceTV Manager

- SourceTV Manager built against the hl2sdk and SourceMod 1.12 of the time after two small build
  script fixes (the `LINUX` define, and no `-Werror`), and loaded on the TF2 server of the time
  with its shipped gamedata.
- Forced shots go out through the SourceTV server's direct broadcast. The engine confirms them with
  `tv_debug 1`, and a connected spectator with `spec_autodirector 1` follows them: the view switches
  to the killer's first person before the kill.
- Holding the engine director off works by the same native: it pushes the engine's next shot tick
  past ours, so as long as the director sends shots again before that tick the engine stays quiet.
  The hold has to outlast the director's own schedule by more than its timer interval, or the
  engine cuts in at the exact expiry; hence `sm_etf2l_director_hold_margin`.
- `hltv_chase` fired through the normal game event manager never reaches the frame stream. The
  direct broadcast is the only route.
- The SourceTV demo contains no director events, neither the engine's nor ours. Director commands
  are only sent to connected spectators, so the events are put into the demo afterwards (see
  [the director's cut in the demo](demo-cut.md)).
- Console lines written with SourceTV Manager's demo console native do land in the demo, but at the
  live tick: in a recorded match with 90 seconds of `tv_delay`, the kills of 54 kill shots came a
  median of 2 seconds after the demo tick each shot framed, while its line landed 90 seconds later.

## Camera rigs on the server

- In a live SourceTV recording the rig entities were in the demo and their moves were recorded (the
  wide rig's camera and look entity were checked at the rig's logged pose). The server kept its 66
  ticks a second with all rigs running in a bot match.
- The planned rigs, in the bot match on cp_badlands with a 10 second delay: in the recorded demo
  their entities stood at the timeline log's planned poses, and a headless SourceTV spectator saw
  them at the demo's places in every frame it was sent while a planned shot was on air.
- The plugin's replays of eight recorded 6v6 matches with the planned rigs, on their maps, took 3
  to 6 seconds each, during which the server stood still.

## In a real client

In a real TF2 client on SourceTV (an entity moved like a rig's, and a chase shot at distance 0 on
it), a moved entity stepped at the snapshot rate for a spectator whose interpolation delay was
shorter than SourceTV's snapshot interval. This is why the plugin sets `tv_snapshotrate` to 66
while the planned rigs run. The interpolation delay is the larger of `cl_interp` and
`cl_interp_ratio / cl_updaterate`.

| Spectator settings | Interpolation delay | At `tv_snapshotrate 16` (62 ms) | At `tv_snapshotrate 66` |
|---|---|---|---|
| Competitive: `cl_interp 0`, `cl_interp_ratio 1`, `cl_updaterate 66` | 15 ms | the rigs step | smooth |
| `cl_interp 0.1` | 100 ms | smooth | smooth |

The server cannot set a spectator's interpolation; `tv_maxrate` was not the cause.
