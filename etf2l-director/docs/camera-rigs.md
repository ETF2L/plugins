# etf2l-director: camera rigs

The tf2director extension decides where a rig's camera goes: the wide, follow and point rigs, the
planned rigs' paths and which shots use them are documented in
[sm-tf2-director](https://github.com/etf2l/sm-tf2-director). This page covers what the plugin does
with the rigs: their entities, how it moves them and how the planned rigs' poses reach SourceTV
and the demo. The causal rigs follow the game as it happens; the planned rigs fly paths planned
from the known future (see
[Causal and planned camera rigs](../README.md#causal-and-planned-camera-rigs)).

## Contents

- [Why rigs](#why-rigs)
- [How a rig works](#how-a-rig-works)
- [Moving without stutter](#moving-without-stutter)
- [The planned rigs](#the-planned-rigs)

## Why rigs

SourceTV clients do not interpolate between director events: a fixed shot sent again every tick
moves the camera in steps at the snapshot rate, and from one fixed shot to the next the client
turns slowly from the old angles. They do interpolate networked entities, and the SourceTV
client's chase camera accepts any entity as its targets. A moving camera is therefore built from
entities.

Other ways were ruled out:

- Parenting a camera entity to a player: the client composes the offset with its own render angles
  of the player, which are not the server's, so the offset would point elsewhere.
- A camera man player (`hltv_cameraman`): needs a client slot and shows on the scoreboard.
- A single camera entity without a look entity: the chase camera takes the entity's yaw but zeroes
  its pitch, so the pitch could only change per shot.

## How a rig works

A rig is a camera entity and a look entity, invisible and sent only to SourceTV, moved every server
tick. A rig shot is a chase shot on the camera entity with the look entity as second target and
distance 0: the client puts its camera on the first, looking at the second, and interpolates both
every frame. The client adds its view height to both, which the rig takes off; the camera's
turning gets the client's own angle smoothing on top.

The entities need a model and must count as drawn on the client, or it does not interpolate them,
so they use a small stock model with alpha 0. A causal rig's entities are spawned when the rig
starts running, the planned rigs' all together at the first director step that runs the planned
rigs. They stay for the map, also while their rig does not run, and are removed when the plugin is
unloaded. They are never spawned for a shot: an entity spawned for a shot would reach the
spectators only `tv_delay` later, and the camera would freeze until then.

Without `tv_transmitall 1` a rig outside the director's PVS reaches the client one snapshot late
after a cut.

## Moving without stutter

The causal rigs' entities are moved with the game's `CBaseEntity::SetAbsOrigin`, found by the
gamedata `gamedata/etf2l-director.games.txt` (Linux only). Teleporting them instead marks them as
teleported, after which a client stops interpolating them and the camera jumps from snapshot to
snapshot (16 a second at TF2's default `tv_snapshotrate`). Only a rig's jump teleports them.
Without the gamedata, which the plugin logs as an error when it loads, the causal rigs are always
teleported, and stutter.

A client interpolates an entity by its simulation time, and the players' runs ahead of the game's.
A follow rig's entities therefore take their player's simulation time, the wide and the point
rig's the newest of all players', so the camera moves on the players' clock instead of trailing
them by a snapshot.

Spectators with competitive interpolation settings still see the rigs step at the default
`tv_snapshotrate`; see [what was seen in a real client](measurements.md#in-a-real-client).

## The planned rigs

The planned rigs' camera paths are planned by the extension from the `tv_delay` seconds of known
future. Within a shot the camera flies around walls within its speed and turn limits; it jumps
only when the flight would take longer than `sm_etf2l_director_rig_max_flight` seconds.

Their entities are never moved live, since the frames that show them were captured `tv_delay`
seconds before the path was known. Every director step writes the planned shot's camera and look
point for every tick from the tick it decided for to three quarters of a second after it, into the
frames SourceTV still holds, through the stvcameras extension, and into the demo being recorded,
through demoadddata (1.2.0 or later); everything later is planned anew before it airs. Between the
planned poses, four ticks apart, the entities move on the line from one to the next, except across
a jump.

There are six planned rigs, one per type: follow, wide, point, rollout, jump and push. Each has two
pairs of entities, and a new scene takes the pair the last scene of its kind did not, so a cut from
one planned shot to another of the same kind never moves a pair that is on air.

The director decides a quarter of a second ahead of the broadcast (`sm_etf2l_director_preroll`)
and holds each shot until spectators reach it. The new scene's pair stands at its first pose from
the moment of the decision, so the cut finds it in place instead of gliding it there over the
client's interpolation delay.

A round restart removes every entity the game does not keep. The plugin detours the game's test of
which ones it keeps (`CTFGameRules::RoundCleanupShouldIgnore`, Linux gamedata) to keep the rigs'
entities, so the rollout at the round's start has them. Should they be removed anyway (without the
gamedata, or by another plugin), the frames SourceTV still holds of the removed ones cannot be
rewritten any more and the new ones are in no frame before their spawn. The director then spawns
them again and runs the causal rigs until spectators reach the tick they were spawned at,
`tv_delay` seconds later. The same holds at the start of every map, when the planned rigs'
entities are spawned for the first time; `sm_etf2l_director status` shows
`causal (rigs respawned)` meanwhile.

The director runs the causal rigs for the rest of the map when stvcameras fails to rewrite a frame,
and logs that as an error once.

While the planned rigs run, and while they wait for spawned entities, `tv_snapshotrate` is 66 (see
[Causal and planned camera rigs](../README.md#causal-and-planned-camera-rigs)).
