# etf2l-tournament-state: API for other plugins

`scripting/include/etf2l-tournament-state.inc` (library `etf2l-tournament-state`) gives other
plugins the tournament match: forwards for its transitions and rounds, and the static methods of
`ETF2LTournament` for its state, its teams, its score and its stopwatch pair. Like most plugin
includes, it makes etf2l-tournament-state a required plugin unless you include it with
`REQUIRE_PLUGIN` undefined.

What a match is, when it starts, stops and ends, is described in the
[README](../README.md#matches).

## Contents

- [Require the plugin](#require-the-plugin)
- [Depend on the plugin optionally](#depend-on-the-plugin-optionally)
- [Forwards](#forwards)
- [Teams](#teams)
- [Methods](#methods)
- [Examples](#examples)
  - [Record from the first round to the end](#record-from-the-first-round-to-the-end)
  - [Ready up only with a full team](#ready-up-only-with-a-full-team)
  - [Wait with a change until the match is over](#wait-with-a-change-until-the-match-is-over)
  - [Warn before the match ends](#warn-before-the-match-ends)
  - [How long the match has run](#how-long-the-match-has-run)

## Require the plugin

```sourcepawn
#include <etf2l-tournament-state>
```

Your plugin then does not load without etf2l-tournament-state. etf2l-sourcetv and etf2l-configs
do this.

## Depend on the plugin optionally

```sourcepawn
#undef REQUIRE_PLUGIN
#include <etf2l-tournament-state>
#define REQUIRE_PLUGIN

bool IsInMatch()
{
	return LibraryExists("etf2l-tournament-state") && ETF2LTournament.IsInMatch();
}
```

The natives are then marked optional, and the forwards simply do not fire while the plugin is
missing. Call a method only while the library exists: a missing native throws an error.

## Forwards

| Forward | Called when |
|---|---|
| `ETF2LTournament_OnStart()` | a match starts; in `mp_tournament_readymode 1`, whose countdown fires no event, with the restart right before the first round |
| `ETF2LTournament_OnReset()` | a match was stopped within a minute of its start; no `ETF2LTournament_OnEnd` follows |
| `ETF2LTournament_OnEnd(bool endedMidgame)` | a match ended, at game over (`false`) or stopped more than a minute after its start (`true`) |
| `ETF2LTournament_OnRoundStart(int round, bool isFirst)` | a round of the match started, the stages of multi-stage maps included; `round` is the full round (rounds played + 1), shared by all stages of one full round; `isFirst` is true only for the match's very first round start, after the countdown |
| `ETF2LTournament_OnRoundWon(ETF2LTournamentTeam team, bool fullRound, ETF2LWinReason reason, float duration)` | a round of the match was won; `fullRound` is false for a stage of a multi-stage map |
| `ETF2LTournament_OnRoundStalemate(bool fullRound, ETF2LWinReason reason, float duration)` | a round of the match ended without a winner; the start of sudden death calls nothing |
| `Action ETF2LTournament_OnReadyUp(int client, int team, bool isPlayerReady)` | before the match, `client` readies up their team (`mp_tournament_readymode 0`) or, with `isPlayerReady`, only themselves (readymode 1); `team` is the client's color. Return `Plugin_Handled` or higher to block it |
| `ETF2LTournament_OnAboutToEnd()` | once per match: the time limit has 5 seconds or less left, or a win condition is met at the end of a round (a win or a stalemate, a stage too) |

`duration` is the round's game time in seconds (the event's `round_time`): setup included,
server pauses left out. `ETF2LWinReason` mirrors TF2's `WINREASON_*`
(`ETF2LWinReason_AllPointsCaptured`, `ETF2LWinReason_Stalemate`, ...).

At the end of a round (a win or a stalemate), the state is updated first (rounds played, score,
the stopwatch captures and the end of a stopwatch pair), then `ETF2LTournament_OnRoundWon` or
`ETF2LTournament_OnRoundStalemate` is called, then `ETF2LTournament_OnAboutToEnd` when a win
condition is met. The colors are still the round's then: TF2 swaps them when the next round
starts. The stopwatch half changes only with the next round start.

`ETF2LTournament_OnReadyUp` is called only when TF2 would act on the ready-up
(`tournament_readystate 1` or `tournament_player_readystate 1`): in tournament mode while the game
waits for the teams to ready up, for a player on RED or BLU, in the ready mode the command belongs
to, and not when the team or player is ready already (or, in readymode 1, in the countdown's last
10 seconds or without enough players). Unreadying is never asked. Ready-ups that other plugins
send with `FakeClientCommand` are asked like a player's own. The highest return value of all
plugins counts, and `Plugin_Stop` also stops asking the plugins after yours. A plugin that
blocks must tell the player why itself; etf2l-tournament-state only logs the block.

During `ETF2LTournament_OnReset` and `ETF2LTournament_OnEnd` the methods still show the match as
running (`IsInMatch` is true), but `IsBonusRoundTime` and `IsCountdownRunning` are already false
and the score is already frozen. A match taken over on a late load calls no forward for what
already happened; its first round start still comes, with `isFirst`, when the countdown it was
taken over in is over.

## Teams

The two teams of a match are `ETF2LTeam_A` and `ETF2LTeam_B` (enum `ETF2LTournamentTeam`, with
`ETF2LTeam_None` for no team). Team A is the team that played RED at the match's start; it stays
Team A through every swap of the colors (`mp_switchteams`, stopwatch halves). On a late load,
Team A is the team playing RED at the takeover.

Colors are plain team indexes as `GetClientTeam` gives them (2 RED, 3 BLU), so the include needs
neither tf2.inc nor the TF2 extension. `GetTeamColor` and `GetTeamOfColor` translate between
the two. Both work only while a match runs (`GetTeamColor` returns 0, `GetTeamOfColor`
`ETF2LTeam_None` otherwise): after the match the game may have reset its record of swapped teams,
so the score is kept per team only, without colors.

## Methods

Times are engine times (`GetEngineTime`), durations of rounds and captures game times
(`GetGameTime`: setup included, server pauses left out); -1.0 means unknown or never. The
methods that take an `ETF2LTournamentTeam` throw a native error for anything but `ETF2LTeam_A`
and `ETF2LTeam_B`.

| Method | Returns |
|---|---|
| `ETF2LTournament.IsInMatch()` | whether a match is running |
| `ETF2LTournament.IsBonusRoundTime()` | whether the match is between the end of a round (a win or a stalemate, a stage too) and the next round start |
| `ETF2LTournament.HasFirstRoundStarted()` | whether the first round started |
| `ETF2LTournament.IsCountdownRunning()` | whether the ready-up countdown is running; in `mp_tournament_readymode 1` only after a late load in it |
| `ETF2LTournament.GetRoundsPlayed()` | the full rounds played; after a late load in a round, the game's count |
| `ETF2LTournament.GetStartTime()` | when the match started, -1.0 when none started on this map since the plugin loaded; for a match taken over on a late load in a round, when its first round started (in the countdown, the takeover) |
| `ETF2LTournament.GetEndTime()` | when the time limit runs out, -1.0 when `GetTimeLeft` is -1 |
| `ETF2LTournament.GetLastRoundStart()` | when the last round (or stage) started, -1.0 when none started yet or since a late load |
| `ETF2LTournament.GetLastRoundEnd()` | when the last round (or stage) ended, won or in a stalemate; -1.0 when none ended yet |
| `ETF2LTournament.GetTimeLeft()` | seconds left on the time limit, 0 when it ran out, -1 without a time limit, match or first round |
| `ETF2LTournament.IsWinConditionMet(bool ish = true)` | whether the time limit (with `ish`, 10 seconds or less left), win limit, win difference or max rounds is met; false when no match runs |
| `ETF2LTournament.GetTeamColor(ETF2LTournamentTeam team)` | the color the team plays now, 0 when no match runs |
| `ETF2LTournament.GetTeamOfColor(int team)` | the team playing the color, `ETF2LTeam_None` for another index or when no match runs |
| `ETF2LTournament.IsScoreKnown()` | whether the score is known: false before the first match since the plugin loaded and for a match taken over on a late load |
| `ETF2LTournament.GetScore(ETF2LTournamentTeam team)` | the team's score in the match, -1 while unknown |
| `ETF2LTournament.GetWinner()` | the team with the higher score, `ETF2LTeam_None` on a tie, before any score or while unknown |
| `ETF2LTournament.IsStopwatch()` | whether the match is (or was) played in stopwatch mode |
| `ETF2LTournament.GetStopwatchHalf()` | 1 or 2, the half of the running (or last) stopwatch pair; 0 outside stopwatch, before the first round, and after a late load until the next pair |
| `ETF2LTournament.GetStopwatchCaptures(ETF2LTournamentTeam team)` | the points the team captured as attackers in the running (or last) pair, known at the end of its half; -1 while it has not attacked yet in the pair, outside stopwatch and before any match |
| `ETF2LTournament.GetStopwatchCaptureSeconds(ETF2LTournamentTeam team)` | the seconds from the end of setup to the team's last capture in the pair, as TF2's stopwatch counts them, known at the end of its half; -1.0 when it captured nothing or has not attacked yet, outside stopwatch and before any match |

The times, rounds played and first round flag of a match stay readable after it ended, until the
next match starts or the map changes. The score, the winner, the stopwatch mode, half and
captures stay readable after it ended until the next match starts, across map changes.

A new match clears the times, rounds played, first round flag, score and stopwatch pair of the
last one.

What the score counts depends on the game mode and its cvar, both fixed at the match's start
(see the [README](../README.md#score)): the game's score or the won full rounds, in stopwatch the
pairs won.

Unlike SourceMod's `GetMapTimeLeft`, `GetTimeLeft` tells a disabled time limit (-1) from one that
ran out (0).

## Examples

### Record from the first round to the end

```sourcepawn
public void ETF2LTournament_OnRoundStart(int round, bool isFirst)
{
	if (isFirst)
	{
		ServerCommand("tv_record match");
	}
}

public void ETF2LTournament_OnEnd(bool endedMidgame)
{
	ServerCommand("tv_stoprecord");
	LogMessage("Recorded %d rounds%s", ETF2LTournament.GetRoundsPlayed(), endedMidgame ? ", ended midgame" : "");
}

public void ETF2LTournament_OnReset()
{
	// The match never got going; a recording started only if its first round did.
	ServerCommand("tv_stoprecord");
}
```

### Ready up only with a full team

```sourcepawn
#include <sdktools> // GetTeamClientCount

public Action ETF2LTournament_OnReadyUp(int client, int team, bool isPlayerReady)
{
	if (isPlayerReady || GetTeamClientCount(team) >= 6)
	{
		return Plugin_Continue;
	}
	// "Team not full" is your plugin's phrase: "Your team needs {1} players to ready up."
	PrintToChat(client, "%t", "Team not full", 6);
	return Plugin_Handled;
}
```

### Wait with a change until the match is over

```sourcepawn
// Apply() is your change, such as writing a config file.
bool g_Pending;

void ApplyWhenSafe()
{
	if (ETF2LTournament.IsInMatch())
	{
		g_Pending = true;
		return;
	}
	Apply();
}

public void ETF2LTournament_OnEnd(bool endedMidgame)
{
	if (g_Pending)
	{
		g_Pending = false;
		// The match is still running during the forward; apply on the next frame.
		RequestFrame(Frame_Apply);
	}
}

void Frame_Apply(any data)
{
	Apply();
}
```

`ETF2LTournament_OnReset` needs the same, when a reset match should not hold the change back
either.

### Warn before the match ends

`ETF2LTournament_OnAboutToEnd` comes either in a round, with 5 seconds or less left on the time
limit, or in the bonus time after the end of a round (a win or a stalemate) that met a win
condition:

```sourcepawn
public void ETF2LTournament_OnAboutToEnd()
{
	if (ETF2LTournament.IsBonusRoundTime())
	{
		// "Match over after bonus" is your plugin's phrase: "The match is over after this bonus round."
		PrintToChatAll("%t", "Match over after bonus");
		return;
	}
	// "Seconds left" is your plugin's phrase: "{1} seconds left in the match."
	PrintToChatAll("%t", "Seconds left", ETF2LTournament.GetTimeLeft());
}
```

### How long the match has run

```sourcepawn
float MatchSeconds()
{
	float start = ETF2LTournament.GetStartTime();
	if (!ETF2LTournament.IsInMatch() || start < 0.0)
	{
		return 0.0;
	}
	return GetEngineTime() - start;
}
```
