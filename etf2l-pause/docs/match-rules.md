# etf2l-pause: match rules

The rules on this page apply in a **live match** only: in tournament mode (`mp_tournament 1`), from
the restart that follows both teams' ready-up until the game is over, and not while the game waits
for players. Outside a live match every pause works as described in the
[README](../README.md#what-changes-in-every-pause).

All rules except the automatic pause are off by default.

## Contents

- [Whose pause it is](#whose-pause-it-is)
- [Limits](#limits)
- [Length](#length)
- [The extra pause](#the-extra-pause)
- [The agreement vote](#the-agreement-vote)
- [The automatic pause](#the-automatic-pause)
- [The ready vote](#the-ready-vote)
- [Referees](#referees)
- [The reset](#the-reset)
- [Example settings for a league match](#example-settings-for-a-league-match)

## Whose pause it is

A pause in a live match belongs to the team it was started for. The plugin counts each team's
pauses and the time they last, per map:

- It follows the teams when they switch sides.
- It starts anew with the next map, or when a referee runs `sm_etf2l_pause_reset`.
- A pause's time counts from its start until the game is unpaused. A cancelled countdown does not
  stop it.

Any player of either team can unpause, whichever team the pause belongs to.

A player who tries to pause while their team has none left is refused, with the reason in their
chat: "Your team has no pause left on this map." The [extra pause](#the-extra-pause) and the
[agreement vote](#the-agreement-vote) change that when they are on.

Spectators who are not referees can use none of the pause commands in a live match, whatever the
rules are set to: "Only the players of the two teams and admins pause and unpause this match."

Messages and the pause panel call the teams by the game's names for them, Red and Blue.

## Limits

| Cvar | Limits |
|---|---|
| `sm_etf2l_pause_manual_limit` | the pauses a team's players start with a pause command or the pause panel |
| `sm_etf2l_pause_auto_limit` | the automatic pauses for a team |
| `sm_etf2l_pause_limit` | the pauses of both kinds together |

`-1` is no limit; `0` allows none. Example: `sm_etf2l_pause_manual_limit 1`,
`sm_etf2l_pause_auto_limit 2` and `sm_etf2l_pause_limit 3` let a team pause once by hand and be
paused automatically up to twice per map.

When a team's pause starts while a limit applies to its kind, chat tells how many of that kind the
team has left:

```
[ETF2L|Pause] kaiser paused the game.
[ETF2L|Pause] Red has 1 more pause(s) on this map.
```

```
[ETF2L|Pause] Game paused automatically: Blue is missing a player.
[ETF2L|Pause] Blue has 0 more automatic pause(s) on this map.
```

## Length

| Cvar | Limits |
|---|---|
| `sm_etf2l_pause_length` | seconds a single pause of a team may last |
| `sm_etf2l_pause_length_total` | seconds all pauses of a team may last together, per map |

`0` is no limit. A pause's length is fixed when it starts, so a change of either cvar applies from
the next pause.

- A pause ends at whichever limit comes first: the single pause's or the team's total. A team
  whose total time is used up has no pause left.
- Chat says at the start when the pause ends at the latest: "This pause ends after 02:00 at the
  latest."
- The countdown starts early enough for the unpause to come on time, and chat says: "The time of
  this pause is up." No pause command cancels this countdown; a player who tries is told: "The
  time of this pause is up, the unpause cannot be cancelled."
- Every countdown that starts within the last `sm_etf2l_pause_countdown` seconds of the pause, also
  one a player or the ready vote starts, is shortened to end with the pause's time and cannot be
  cancelled either. A pause therefore never runs past its limit, even when less time is left than
  a full countdown.

## The extra pause

With `sm_etf2l_pause_extra 1`, a match that runs long gets **one extra pause per map**, shared by
both teams: whichever team needs it first takes it, and then it is gone for both.

| Cvar | Default | Sets |
|---|---|---|
| `sm_etf2l_pause_extra` | `0` | whether there is an extra pause |
| `sm_etf2l_pause_extra_after` | `2700` | seconds the match must have been played on the map first |
| `sm_etf2l_pause_extra_length` | `300` | seconds the extra pause may last |

- **Playtime** counts from the start of the live match on the map, while the game is not paused.
  Setup, the time between rounds and the humiliation count; pauses and the time before the
  teams' ready-up do not. It starts at 0 with each map and with the [reset](#the-reset). It
  counts even while the rule is off, so turning it on in the middle of a map works.
- Once the playtime is reached, chat says so once:

  ```
  [ETF2L|Pause] 45:00 played: one extra 05:00 pause is available to either team.
  ```

- A team takes the extra pause **only when it has no pause of its own left**, by number or by
  pause time. Its next pause then takes the extra pause instead of being refused or starting the
  agreement vote. That goes for a player's pause and for the automatic pause alike:

  ```
  [ETF2L|Pause] kaiser paused the game.
  [ETF2L|Pause] Red takes the extra pause. It is gone for both teams.
  [ETF2L|Pause] This pause ends after 05:00 at the latest.
  ```

- It lasts `sm_etf2l_pause_extra_length` seconds, whatever `sm_etf2l_pause_length` says, and costs
  the team neither a pause nor pause time. It ends as described under [length](#length).
- After it, a team without a pause left is refused or asks its opponents, as before.
- An automatic pause that took the extra pause starts the
  [automatic pause's cooldown](#the-automatic-pause) at its unpause.
- The pause panel shows `Paused for 00:35 - Red, extra` as its title during the extra pause, and a
  line below the teams' budgets: `Extra pause: after 45:00 (12:30 to go)`,
  `Extra pause: available` or `Extra pause: used by Red`. The team named is the one the roster
  that took it plays as now.
- The [reset](#the-reset) gives the extra pause back and starts the playtime anew. An extra pause
  that runs during the reset goes on with its full length from the reset.

## The agreement vote

With `sm_etf2l_pause_agree 1`, a team that has no pause left **asks its opponents** instead of
being refused.

1. A RED player pauses. Chat tells everyone:

   ```
   [ETF2L|Pause] Red has no pause left and asks Blue for one: 3 of their players must say !agree within 20 seconds.
   ```

2. BLU's players agree with `!agree`, or in the pause panel, which they must open themselves with
   `!pause`. No panel is forced on them, because it would take the number keys from their weapons
   while the game runs.
   Chat announces each agreement: "zed agrees to the pause (1 of 3)."
3. As soon as `sm_etf2l_pause_agree_min` of them agreed, the game is paused:

   ```
   [ETF2L|Pause] Blue agreed to a pause for Red. Game paused.
   ```

4. After 20 seconds without enough agreements the vote has failed: "Blue did not agree to a pause
   for Red."

How many must agree is fixed when the vote starts: `sm_etf2l_pause_agree_min`, or every human
player of the other team when it has fewer. Bots do not vote, and the agreement of a player who
left the team no longer counts.

An agreed pause costs the asking team neither a pause nor pause time. Only `sm_etf2l_pause_length`
ends it.

A request is refused, with the reason in the asking player's chat:

| Reason | Message |
|---|---|
| Another vote runs. | `A pause is being voted on already.` |
| The team asked less than 60 seconds ago. The wait counts from the start of its last request and follows the team when it switches sides. | `Your team has no pause left and can ask the other team again in 41 seconds.` |
| The other team has no human player. | `Your team has no pause left and there is nobody on the other team to ask.` |

The vote ends without a message when the game gets paused otherwise, when the match is no longer
live, or when `sm_etf2l_pause_agree` is set to `0`.

## The automatic pause

With `sm_etf2l_pause_auto 1` (the default), the game is paused for a team immediately when one of
its players goes **missing**:

- by disconnecting, or
- by timing out: the plugin notices it about four seconds after the server last heard from the
  client, long before the server drops the client.

A player who moves to the spectators is not missing, and bots never are.

```
[ETF2L|Pause] Game paused automatically: Red is missing a player.
```

- **Opt-out:** a player who unticked "Automatic pause if I disconnect" in the pause panel pauses
  nothing by going missing. The choice is kept in a clientprefs cookie, ticked by default. It also
  works when made before the player's cookies are loaded. A player without a SteamID, as on a LAN
  server, has no cookie of their own: the choice lasts until they disconnect.
- A player going missing while the game is paused does not trigger an automatic pause, neither
  then nor at the unpause.
- An automatic pause is taken from the team's automatic pauses. Without one left, the opponents
  are asked when the agreement vote is on; otherwise nothing happens.
- **Cooldown:** after the unpause of a team's automatic pause, or of the agreed pause its opponents
  agreed to instead, its missing players pause nothing for `sm_etf2l_pause_auto_cooldown` seconds
  (60). Chat tells it once per cooldown: "No automatic pause for Red: cooldown, 00:41 left." The
  cooldown follows the team when it switches sides, as does the wait between two requests of the
  agreement vote.
- With `sv_pausable 0` nothing is paused automatically either.

Set `sm_etf2l_pause_auto_limit` or `sm_etf2l_pause_limit` together with the automatic pause.
Otherwise a player who leaves and comes back gets the team a pause after every cooldown.

## The ready vote

With `sm_etf2l_pause_ready 1`, a match is unpaused only once every player of both teams is ready.

- A player's `pause` or `unpause` in a paused game does not start the countdown; it says that this
  player is ready. So do `!ready` and the pause panel's **Ready to continue**. Only the panel can
  take the ready back.

  ```
  [ETF2L|Pause] kaiser is ready to unpause. Everyone else: say !ready when you are.
  [ETF2L|Pause] mirai is ready (2 of 12).
  [ETF2L|Pause] mirai is no longer ready (1 of 12).
  ```

- The countdown starts once every player of both teams is ready:

  ```
  [ETF2L|Pause] Everyone is ready.
  [ETF2L|Pause] Unpausing in 5...
  ```

- Bots, players who left and players who are timing out do not count; while every player is
  timing out, the vote waits.
- The vote has no time limit of its own: the pause's length ends it, or a referee.
- `sm_etf2l_pause_ready 0` ends a running vote without a message; a player's unpause then starts
  the countdown.
- After a cancelled countdown, everyone has to be ready again.

## Referees

**Referees** are the server console, RCON, and admins who are on **neither team** with access to
the override `sm_etf2l_pause_referee` (the generic flag `b` by default; a configured override
replaces that flag).

- They pause and unpause as outside a match.
- Their pauses belong to no team, count for nobody and have no time limit. The panel's title calls
  such a pause `referee`.
- Their unpause starts the countdown without a ready vote, also with `!ready`.
- Admins on a team are players like the others.

## The reset

`sm_etf2l_pause_reset`, or the pause panel's **Reset budgets** (key 7, pressed twice within 5
seconds), gives both teams all their pauses and their pause time back, for another match on the
same map. It also gives the [extra pause](#the-extra-pause) back and starts its playtime anew:

```
[ETF2L|Pause] tobi gave both teams all their pauses back.
```

Only the console, RCON and referees with access to `sm_etf2l_pause_reset` can reset. A referee
needs both overrides, `sm_etf2l_pause_referee` and `sm_etf2l_pause_reset`; both default to the
generic flag. An admin on a team is refused: "Only the console and admins on neither team give the
teams their pauses back."

A team's pause that runs during the reset starts again from the reset: its time counts from then,
and it may last as long as a pause started at that moment, with the restored pause time. The
panel's "Paused for" still counts from the pause's real start.

The command also works outside a live match; the panel's key 7 is shown only in one.

## Example settings for a league match

A league match with two pauses per team and map, five minutes in all, automatic pauses limited to
two, one extra five-minute pause after 45 minutes of play, the agreement vote and the ready vote:

```
sv_pausable 1
sm_etf2l_pause_manual_limit 2
sm_etf2l_pause_auto_limit 2
sm_etf2l_pause_length 0
sm_etf2l_pause_length_total 300
sm_etf2l_pause_extra 1
sm_etf2l_pause_extra_after 2700
sm_etf2l_pause_extra_length 300
sm_etf2l_pause_agree 1
sm_etf2l_pause_agree_min 3
sm_etf2l_pause_auto 1
sm_etf2l_pause_auto_cooldown 60
sm_etf2l_pause_ready 1
```

Check your league's rules for the actual numbers; the plugin only enforces what you set.
