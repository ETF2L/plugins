# etf2l-director: the director's cut in the demo

## Contents

- [Why the cut goes into the demo](#why-the-cut-goes-into-the-demo)
- [How the shots go in](#how-the-shots-go-in)
- [The recording's last seconds](#the-recordings-last-seconds)
- [Without demoadddata](#without-demoadddata)
- [Checking it](#checking-it)

## Why the cut goes into the demo

A demo of the match should replay the director's cut by itself, in a TF2 client with
`spec_autodirector 1`, without a file next to it. SourceTV's demo has no director events: they are
only sent to connected spectators, and SourceTV Manager's forced shots never reach the demo
either.

SourceTV records the demo live, while the director decides each shot when the broadcast,
`tv_delay` behind, reaches it: the tick a shot frames was written to the demo long before. The
shots therefore go into the demo afterwards, through the `DemoAddEvent` native of
tf2-demo-add-data's demoadddata extension, which rewrites the demo after the recording stopped.

The timeline log next to the demo was not enough: nobody keeps or uploads that file, and a game
client cannot read it.

## How the shots go in

The director gives every broadcast to `DemoAddEvent`, also the ones that only hold a shot on air,
as the same `hltv_chase` or `hltv_fixed` event, with the fields SourceTV Manager fills, at the demo
tick it frames.

- A rig shot is a chase on the rig's camera entity looking at its look entity. Both entities are in
  the demo, so a player of the demo moves along the rig's real path.
- A planned rig's entities get their poses in the demo the same way, through `DemoSetEntityOrigin`,
  at every tick of the planned path, and go in with the same rewrite. This needs demoadddata 1.2.0
  or later; with an older version only the shots go in.
- The director decides `sm_etf2l_director_preroll` seconds (0.25 by default) ahead of the broadcast
  tick; the event goes in at the tick it was decided for, which is when it reaches the spectators
  too.
- The shot on air when the recording starts, or the last one decided for a tick before the
  recording's start, goes in at demo tick 0.
- The demo is final once demoadddata reports its rewrite. [etf2l-sourcetv](../../etf2l-sourcetv/)
  waits for that before it compresses, uploads or deletes the demo (see
  [Waiting for demoadddata's rewrite](../../etf2l-sourcetv/docs/uploads.md#waiting-for-demoadddatas-rewrite)).

## The recording's last seconds

The last `tv_delay` seconds of a recording reach the spectators only after its stop, when the demo
is already being rewritten. When the recording stops, the director therefore decides all the shots
of those seconds in one go, from the whole recorded future, and puts them into the demo. They are
sent live when the broadcast reaches them, and the director decides nothing else until then, so the
demo and the spectators get the same cut.

On a stopped match this hitches the server once, briefly. The timeline log closes after these
shots are written. With `sm_etf2l_log_level debug`, the ETF2L log tells how many broadcasts wait
and until which broadcast tick they run; their cuts are not logged one by one:

```
L 11/28/2026 - 03:22:41: [etf2l-director.smx] [DEBUG] [ETF2L|Director] Decided the recording's last 9.7s: 1 broadcasts until broadcast tick 5923
```

This happens only while the director directs (`sm_etf2l_director_enabled 1` and SourceTV
broadcasting) and the recording takes demo events.

## Without demoadddata

Without demoadddata, or when the extension was loaded after the recording started, the director
directs live only and the demo has no director events. An event demoadddata refuses is logged as
an error, once per recording.

## Checking it

`sm_etf2l_director status` tells whether the running recording takes demo events and how many
decided broadcasts are still queued:

```
[ETF2L|Director] demo_events=1 queued_broadcasts=0 tail_until=0
```

`demo_events=1` means the shots go into the demo. `queued_broadcasts` counts the decided
broadcasts still to be sent: those of the last step, held for the pre-roll, and after a
recording's stop those of its last seconds. `tail_until` is the broadcast tick the decided last
seconds run until, `0` without them. The line `Planned shot: ... poses_written live=51 demo=51`
tells how many ticks of the planned shot's poses the last step wrote into SourceTV's frames and
into the demo.
