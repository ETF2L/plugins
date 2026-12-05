# etf2l-pause: joining a paused game

Without this plugin, a player who connects while the game is paused waits on the loading screen
until the unpause. With `sm_etf2l_pause_join 1` (the default), they get into the paused game and
can chat. Once on a team, they get the pause panel like the players who were there at the start of
the pause (see [when the pause panel opens](../README.md#when-it-opens)).

## How it works

A joining client waits on the loading screen for its first entity snapshot, and a paused engine
sends none. The plugin makes the engine send snapshots from the moment the joining
player is in game until that player's first snapshot is sent. Then it tells all clients again that
the game is paused, because the new client missed that message.

## Why only one snapshot

It is one snapshot, and only for the joining player. The tick of a paused game does not advance,
and a client drops a second snapshot of the same tick with "Update self-referencing, connection
dropped".

So in the frames in which the engine sends snapshots, nobody else is sent anything, chat included.
That lasts until the snapshot went out, at most 3 seconds per joining player.

## Limits

- A player whose one snapshot gets lost waits for the unpause, as without the plugin.
- Only the plugin's own pauses let players join: those started with `pause` or `setpause` (also
  from the console or RCON), the pause panel, an automatic pause or an agreed pause. Telling the
  clients again that the game is paused makes the pause last until someone unpauses, which would
  take away the end of a pause that something else started for a time, such as the game's pause
  vote.
- A join while other game clients are connected was not tried with real game clients yet, only
  with headless test players.
- `sm_etf2l_pause_join 0` turns this off: players then get in at the unpause.
