# etf2l-sourcetv: recordings and demo files

## Contents

- [Match recordings](#match-recordings)
- [Manual recordings](#manual-recordings)
  - [The upload hint](#the-upload-hint)
- [Foreign recordings](#foreign-recordings)
- [Without SourceTV](#without-sourcetv)
- [Where demos go and how they are named](#where-demos-go-and-how-they-are-named)
- [Team names in file names](#team-names-in-file-names)
- [Which demos are listed](#which-demos-are-listed)

## Match recordings

The [etf2l-tournament-state](../../etf2l-tournament-state/) plugin tells etf2l-sourcetv when a
tournament match starts and ends (see its
[README](../../etf2l-tournament-state/README.md#matches)).

- The recording starts when the first round of the match starts, after the countdown.
- At **game over** it stops `sm_etf2l_sourcetv_stop_delay` seconds later and is uploaded
  `sm_etf2l_sourcetv_upload_delay` seconds after that, once no match runs.
- At a **midgame end** (the match was stopped more than a minute after its start) it stops
  immediately, and is uploaded when at least `sm_etf2l_sourcetv_min_rounds` rounds were played.
- At a **reset** (the match was stopped within a minute of its start) it stops, and the demo is
  deleted when it has less than `sm_etf2l_sourcetv_min_footage` seconds of footage. A longer one
  is kept, but not uploaded. The next match starts a new recording.
- A map change stops a running match: etf2l-tournament-state ends it midgame or resets it, as
  above. A match recording that reaches the next map without either (etf2l-tournament-state was
  unloaded) is finished and not uploaded, with an error in the log.
- A match's first round ends a manual recording and starts a match recording.
- A recording in its stop delay belongs to the match that ended. A reset of the next match during
  that delay does not touch it. The next match's first round stops it early; its upload waits
  until that match is over (see [Uploading to demos.tf](uploads.md#uploading-to-demostf)).

The minute of a reset counts from the match's start, which is never later than its first round,
and the footage from the first round. So with the default of 60 seconds every reset match's demo
is deleted; a lower value keeps the longer ones.

The rounds in `Recording stopped: ... (5 rounds, 64.1 MB)` and in `!record status` are the full
rounds the match played; stages of multi-stage maps do not count.

Before every `tv_record` of its own, the plugin runs `tv_stoprecord`, so a demo the engine's
`tv_autorecord` was writing ends there.

## Manual recordings

`!record start` and `!record stop`, or the SourceTV menu, record by hand.

- A manual recording is never uploaded on its own; its starter gets a [hint](#the-upload-hint)
  instead.
- A map change ends a manual recording, and so does the first round of a match.
- `!record stop` does not stop a match recording: "A match is being recorded, the recording stops
  with the match".
- The rounds of a manual recording count every round end since its start (each
  `teamplay_round_win`), stages of multi-stage maps and stalemates included.

### The upload hint

When a manual recording stops, its starter reads in chat:

```
[ETF2L|SourceTV] Upload demos/manual-20261127-190210-cp_sunshine.dem with !record upload
```

- When the starter has left, or the recording was started from the server console or by another
  plugin, every admin in game gets the hint. With no admin in game, nobody does; the log notes it.
- When a map change ended the recording, the hint waits for the new map. The starter gets it once
  they are back on the server. After 60 seconds without them, every admin in game gets it, or,
  with no admin in game, the first admin who joins on that map.
- A recording from the server console or another plugin has no starter: on the new map its hint
  goes to the first admin who joins, or after 60 seconds to every admin in game.
- A hint nobody got ends with the new map.

## Foreign recordings

A recording that someone else starts with `tv_record`, an admin or another plugin, is a **foreign
recording**.

- It is only noted: `!record status` names it (`Not recording (foreign recording: ...)`), and its
  start and stop are announced like the plugin's own, the stop without rounds:
  `Recording stopped: demos/stv-backup.dem (12.4 MB)`.
- It is noticed only while the plugin records nothing itself, and only once the demo file exists a
  second after the `tv_record`.
- Its demo counts as being recorded while it runs: it cannot be uploaded or marked as uploaded.
- When etf2l-sourcetv starts a recording of its own, it stops the foreign one first. A map change
  ends it too: the engine stops SourceTV's demo at every level change.
- While the plugin records, a `tv_stoprecord` from outside is blocked, so nobody stops a match
  recording by accident. The server console reads "A match is being recorded, the recording stops
  with the match" during a match recording, and "A manual recording is running, stop it with
  sm_etf2l_sourcetv stop" during a manual one.

## Without SourceTV

The plugin records only with the SourceTV bot on the server. Without it, a recording does not
start; the log gets an error and every admin in game reads
"SourceTV is not active, nothing is recorded". To get the bot on the server without a map change
of your own, see [The SourceTV slot](map-changes.md#the-sourcetv-slot).

When `tv_record` creates no file within a second, admins read "Unable to start recording, see
console for details", with the details in their console and the log.

## Where demos go and how they are named

A demo goes to `sm_etf2l_sourcetv_path`, relative to the game directory, under the name of
`sm_etf2l_sourcetv_filename` (match demos) or `sm_etf2l_sourcetv_manual_filename` (manual demos).
Missing directories are created.

| Placeholder | Becomes | Example |
|---|---|---|
| `#Y`, `#m`, `#d` | year, month, day | `20261127` for `#Y#m#d` |
| `#H`, `#M`, `#S` | hour, minute, second | `201512` for `#H#M#S` |
| `#map` | the map's name | `cp_process_f12`, also for `workshop/cp_process_f12.ugc123` |
| `#red`, `#blue` (or `#blu`) | the tournament team names, cleaned | `eight_bit_heroes` |

All time placeholders show the same moment, the recording's start. `#map`, `#red` and `#blue` are
found in any case; the time placeholders only as shown, since `#m` and `#M` differ.

Examples:

| Setting | Demo |
|---|---|
| defaults | `demos/match-20261127-201512-cp_process_f12.dem` |
| `sm_etf2l_sourcetv_filename "#Y#m#d-#red-vs-#blue-#map"` | `demos/20261127-eight_bit_heroes-vs-pocket_rockets-cp_process_f12.dem` |
| `sm_etf2l_sourcetv_path "demos/#Y-#m"` | `demos/2026-11/match-20261127-201512-cp_process_f12.dem` |

Rules:

- The file name, not the path, is lowercased (ASCII letters only) and gets `.dem`.
- When the `.dem`, or a compressed demo of the same name in any format, exists already, the name
  gets `-2`, `-3` and so on.
- The file name templates must not contain `/`, `\`, quotes, semicolons or control characters,
  and the path no quotes, semicolons or control characters, because they go into the `tv_record`
  command.
- The file name templates must not be empty or start with a dot: the demo list skips hidden files,
  so such a demo would not be listed.
- The path must not have a placeholder in its **first** directory (such as `#map`, `demos-#Y/#m`
  or `./#map`): the demo list would have to search the whole game directory.
- A value that breaks a rule is refused and the old value kept, with a warning in the log. A bad
  value found at the plugin's start (set while it was not loaded) is put back to its default.
- Compression needs a path smarchive takes; see
  [Uploading compressed demos](uploads.md#uploading-compressed-demos).

## Team names in file names

`#red` and `#blue` are cleaned before they go into a file name:

- ASCII letters, digits, `_`, `-` and `.` stay, and so do visible non-ASCII characters (UTF-8).
- Spaces and tabs, also Unicode spaces, become `_`.
- Other ASCII punctuation and control characters are removed, and so are invisible,
  direction-changing, combining and private use characters.
- Runs of `_` and of `.` collapse into one (the engine refuses paths with `..`).
- `_`, `-` and `.` are trimmed off both ends.
- The result is cut at 32 bytes without splitting a character.
- An empty result becomes `red` or `blu`.

| Team name | After cleaning | In the file name (lowercased) |
|---|---|---|
| `Eight Bit Heroes` | `Eight_Bit_Heroes` | `eight_bit_heroes` |
| `..::Crit Happens::..` | `Crit_Happens` | `crit_happens` |
| `Überalles` | `Überalles` | `Überalles` (only ASCII letters are lowercased) |
| `   ` (spaces only) | empty, so `red` | `red` |

demos.tf gets the team names as they are, not cleaned (see
[Uploading to demos.tf](uploads.md#uploading-to-demostf)).

## Which demos are listed

The list and the menus show every `.dem` and compressed demo below the part of
`sm_etf2l_sourcetv_path` before its first placeholder, with subdirectories up to 8 levels deep.
Files and directories whose name starts with a dot are skipped.

- `demos/#Y-#m` lists everything below `demos/`.
- An empty path (or `.`) records into the game directory itself. Then only its own demos are
  listed, none of its subdirectories.
- A leading `./`, a trailing `/` and doubled `/` are ignored and `\` is read as `/`, by the
  recording as by the list, so a demo has the same path in both.

Demos are sorted newest first, by the time of their last change. A demo compressed after its upload
is therefore as new as its compression.
