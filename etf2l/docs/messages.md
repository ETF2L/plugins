# etf2l: messages, colors, emotes and logs

Every ETF2L plugin prints its chat and console messages and writes its logs through the stocks of
`etf2l.inc`. They put the shared prefix in front, turn color roles and emotes into what the TF2
client draws, and translate each message for each recipient.

The stocks are compiled into your plugin. They work without the `etf2l` plugin; it only
configures them while it runs (see [Running without this plugin](../README.md#running-without-this-plugin)).

## Contents

- [Quick example](#quick-example)
- [The tag and the prefix](#the-tag-and-the-prefix)
- [Printing functions](#printing-functions)
- [Color codes](#color-codes)
- [Emotes](#emotes)
- [Outside text](#outside-text)
- [Long messages](#long-messages)
- [Admin activity](#admin-activity)
- [Messages for your own output](#messages-for-your-own-output)
- [Answers after the command](#answers-after-the-command)
- [Logs](#logs)
- [Other stocks and constants](#other-stocks-and-constants)

## Quick example

```sourcepawn
#include <sourcemod>
#undef REQUIRE_PLUGIN
#include <etf2l>
#define REQUIRE_PLUGIN

public void OnPluginStart()
{
	LoadTranslations("mypause.phrases");
	ETF2L_SetTag("Pause");
}

void AnnouncePause(int client)
{
	// mypause.phrases.txt:
	//   "Paused" { "#format" "{1:s}"  "en" "{team}{1}{default} paused the game :stop:" }
	char name[ETF2L_ESCAPED_NAME_LENGTH];
	ETF2L_GetEscapedName(client, name, sizeof(name));
	ETF2L_PrintToChatAllEx(client, "%t", "Paused", name);
}
```

Every player reads, in their own language and with the pausing player's name in their team color:

```
[ETF2L|Pause] kaiser paused the game ■
```

## The tag and the prefix

`ETF2L_SetTag("Pause")` sets your plugin's tag. It appears in the prefix:

| | Prefix |
|---|---|
| With the `etf2l` plugin | the prefix of `configs/etf2l/branding.cfg`, by default `[ETF2L\|Pause]`, or `[ETF2L]` without a tag |
| Without it | `[Pause]` in the built-in `{etf2l}` color |
| Without it, and without a tag | no prefix at all |

A tag is cut at 31 characters; keep it to one short word. `ETF2L_SetTag("")` removes it.

## Printing functions

They are named after SourceMod's own. Each recipient's message is formatted in their language, so
`%t` works as in `PrintToChat`.

| Stock | Sends to |
|---|---|
| `ETF2L_PrintToChat(client, format, ...)` | one player's chat |
| `ETF2L_PrintToChatAll(format, ...)` | everyone's chat |
| `ETF2L_PrintToTeam(team, format, ...)` | the chat of a team's players (team 2 RED, 3 BLU, 1 spectators) |
| `ETF2L_PrintToAdmins(flags, format, ...)` | the chat of admins with any of the flags (any admin for 0; root admins always) |
| `ETF2L_PrintToConsole(client, format, ...)` | a player's console, or the server console for 0 |
| `ETF2L_PrintToServer(format, ...)` | the server console, in the server's language |
| `ETF2L_Reply(client, format, ...)` | where the running command was typed: chat or console |

Each chat function has an `...Ex` variant that takes the player the message is about. That
player's team color is `{team}`:

```sourcepawn
ETF2L_PrintToChatEx(client, subject, format, ...);
ETF2L_PrintToChatAllEx(subject, format, ...);
ETF2L_PrintToTeamEx(team, subject, format, ...);
ETF2L_PrintToAdminsEx(flags, subject, format, ...);
ETF2L_ReplyEx(client, subject, format, ...);
```

Bots get no chat messages. SourceTV and Replay do, so the messages are in their demos and
broadcasts, as SourceMod's own are. `ETF2L_IsChatRecipient(client)` is that test. Consoles get the
message without colors, with the emote symbols.

A recipient (`client` of `ETF2L_PrintToChat`, `ETF2L_PrintToChatEx` and `ETF2L_PrintToConsole`)
must be in game, and so must the subject of an `...Ex` stock; the stocks throw an error otherwise.
`ETF2L_PrintToConsole` also takes 0 for the server console. `ETF2L_PrintToChatEx` takes 0 as the
subject for a message about nobody.

`ETF2L_IsAdminWith(client, flags)` is the test `ETF2L_PrintToAdmins` uses: true for a root admin,
for an admin with any of the flags, and for any admin when `flags` is 0.

## Color codes

| Code | Becomes |
|---|---|
| `{etf2l}`, `{value}`, `{highlight}`, `{success}`, `{warning}`, `{error}`, `{muted}`, `{admin}`, `{red}`, `{blu}`, `{spectator}` | the color of that role (see the [table in the README](../README.md#color-roles)) |
| `{default}` | the game's normal chat color |
| `{team}` | the team color of the `...Ex` subject; `{default}` without one |
| `{#RRGGBB}` | any color, such as `{#FF8800}` |

An unknown code, such as `{foo}`, stays in the text as it is. Raw control characters except the
tab are dropped, including SourceMod's color bytes `\x01` to `\x08` (with the hex digits after
`\x07` and `\x08`): use the codes instead. Codes are expanded after formatting, so they work in
phrases and in the arguments a message formats, except in [outside text](#outside-text) escaped
for it.

```sourcepawn
// "Upload done" { "#format" "{1:s}"  "en" "{success}Upload done:{default} {highlight}{1}" }
char shownUrl[256 + ETF2L_ESCAPE_BYTES];
ETF2L_Escape(url, shownUrl, sizeof(shownUrl)); // a URL is outside text
ETF2L_PrintToChat(client, "%t", "Upload done", shownUrl);
ETF2L_PrintToChat(client, "{warning}%t", "Disk almost full");
ETF2L_PrintToChat(client, "Score {red}%d{default}:{blu}%d", red, blu);
```

## Emotes

An emote is a `:code:` that becomes a symbol. These are the symbols the TF2 chat font draws
legibly at chat size; [chat-glyphs.md](chat-glyphs.md) explains why there are no more.

| Group | Codes |
|---|---|
| Arrows | `:arrow_left:` ←, `:arrow_up:` ↑, `:arrow_right:` →, `:arrow_down:` ↓, `:arrow_both:` ↔, `:arrow:` ➜, `:reload:` ↻ |
| Marks | `:star:` ★, `:star_empty:` ☆, `:sparkle:` ✦, `:box:` ☐, `:box_check:` ☑, `:box_x:` ☒, `:check:` ✓, `:check_heavy:` ✔, `:cross:` ✗, `:cross_heavy:` ✘, `:plus:` ✚, `:bullet:` •, `:degree:` ° |
| Cards and hearts | `:heart:` ♥, `:heart_empty:` ♡, `:heart_heavy:` ❤, `:spades:` ♠, `:clubs:` ♣, `:diamond:` ♦ |
| Other | `:smile:` ☺, `:sun:` ☼, `:note:` ♪, `:notes:` ♫, `:flag:` ⚑, `:home:` ⌂, `:pencil:` ✎, `:play:` ▶, `:stop:` ■, `:record:` ● |
| Digits | `:one:` ➀, `:two:` ➁, `:three:` ➂, `:four:` ➃, `:five:` ➄, `:six:` ➅, `:seven:` ➆, `:eight:` ➇, `:nine:` ➈, `:ten:` ➉ |

```sourcepawn
ETF2L_PrintToChatAll("{success}:check:{default} %t", "Demo uploaded");
ETF2L_PrintToChatAll(":record: {highlight}%t", "Recording started");
```

A `:code:` that names no emote stays as it is, so `12:30:45` is safe.

`ETF2L_GetEmote(code, glyph, maxlength)` looks one up; `ETF2L_GetEmoteCount()` and
`ETF2L_GetEmoteAt(index, ...)` list them all.

## Outside text

Codes and emotes are expanded in the whole formatted message, the arguments and phrase parameters
included: a message is formatted first, then expanded, so the stocks cannot tell the phrase's own
text from what was put into it. A part of a message you build yourself, such as
`"{team}%s{default}"`, keeps its codes that way.

Text from outside your plugin must not be read as codes: a player named `{admin}ADMIN` would get the
admin color, `:smile:` in a team name would become a symbol. Escape such text before you format it
into a message:

| Stock | Returns |
|---|---|
| `ETF2L_Escape(text, out, maxlength)` | the text marked so that its codes and emotes stay text; control characters except the tab are dropped. `out` may be the same buffer as `text`. |
| `ETF2L_GetEscapedName(client, name, maxlength)` | the player's name escaped, `Console` for 0 as `%N` has it; the buffer is `ETF2L_ESCAPED_NAME_LENGTH`. A client that is not connected is an error. |

Escape everything you did not write: player names, ETF2L's team, player and competition names, map
names, file names, values of cvars and of ETF2L's config repository, command arguments, URLs and
messages of other servers. A name goes in with `%s`, or as a phrase's `{1:s}`; never with `%N` or
`{1:N}`. Text that your plugin has already checked to hold only letters, digits, `_`, `-` and `.`,
such as a validated map or config name, cannot form a code or an emote and needs no escape.

```sourcepawn
// "Team joined" { "#format" "{1:s},{2:s}"  "en" "{team}{1}{default} joined {highlight}{2}" }
// teamName is a team name from etf2l-api (ETF2L_NAME_LENGTH comes from <etf2l-api>)
char name[ETF2L_ESCAPED_NAME_LENGTH];
ETF2L_GetEscapedName(client, name, sizeof(name));
char team[ETF2L_NAME_LENGTH + ETF2L_ESCAPE_BYTES];
ETF2L_Escape(teamName, team, sizeof(team));
ETF2L_PrintToChatAllEx(client, "%t", "Team joined", name, team);
```

The escaped text holds two control bytes that only the message and log stocks remove, so use it in
these alone, not in panels, menus or files. It takes `ETF2L_ESCAPE_BYTES` (2) more than the text.
A buffer that is too small cuts the text between characters, never the mark; a buffer of fewer
than 3 bytes is an error. Text longer than 1023 bytes is cut as well. Do not cut the result with a
precision such as `%.10s`: the rest of the message would not be expanded.

The pawncritic policy `ETF2L::ProhibitPlayerNamesInMessages` reports `%N` in messages and logs.

## Long messages

A chat line holds about 250 bytes. A longer message is split between words over several lines.
Each line gets the prefix again and starts in the color the line before ended in. A word too long
for a line is split, but never inside a color or a character.

A message is formatted into 1024 bytes, so it is cut at 1023 bytes before its codes are expanded.

## Admin activity

`ETF2L_ShowActivity(client, format, ...)` tells everyone what an admin did, like SourceMod's
`ShowActivity2`, and follows `sm_show_activity` in the same way:

```sourcepawn
char shownMap[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
ETF2L_Escape(map, shownMap, sizeof(shownMap)); // or skip this for a map name you validated
ETF2L_ShowActivity(client, "%t", "Changing map", shownMap);
```

`client` is the admin, or 0 for the server console, which reads the message in the console. The
admin reads the message itself. Everyone else reads it after the admin's name, or after
`ADMIN` when `sm_show_activity` hides names. An actor without the generic admin flag is shown as
`PLAYER`, the server console as `Console`. The admin's name is escaped and shown in their team
color: codes in it stay text, so no name can pass for `ADMIN`:

```
[ETF2L|Maps] ADMIN: Changing the map to koth_product_final.
```

## Messages for your own output

Two stocks give you a message as chat or a console would receive it, for output of your own (a
MOTD page, a file, a menu text), and a third sends a message you formatted yourself:

| Stock | Does |
|---|---|
| `ETF2L_ExpandMessage(text, out, maxlength, forChat, hasSubject)` | Returns the message with codes and emotes expanded, for chat (`forChat = true`) or a console, escaped text left as it is and its marks removed. No prefix. `hasSubject` makes `{team}` the team color (`\x03`); without it `{team}` is `{default}`. |
| `ETF2L_FormatPlain(text, line, maxlength)` | Returns the prefix and the message without colors, as a console or log line. |
| `ETF2L_SendChat(client, subject, text)` | Sends an already formatted message to one player's chat, with the prefix, colors, emotes and line splitting of the other chat stocks; `subject` is 0 for none. |

`ETF2L_GetTag` returns your tag, `ETF2L_GetPrefixTemplate` the unexpanded prefix with `{tag}`
filled in.

## Answers after the command

Some answers arrive frames after their command returned, after an HTTP request or a worker
thread. An `ETF2LAsker` remembers who gave the command and where it came from, so the answer
still goes there: to chat for a command typed in chat, else to the client's or the server's
console, in the asker's language. An answer to a client who left is dropped.

```sourcepawn
public Action Command_Status(int client, int args) {
	ETF2LAsker asker;
	ETF2L_AskerOfCommand(client, asker);
	DataPack pack = new DataPack();
	ETF2L_WriteAsker(asker, pack);
	StartRequest(OnAnswered, pack);
	return Plugin_Handled;
}

void OnAnswered(bool isUp, DataPack pack) {
	pack.Reset();
	ETF2LAsker asker;
	ETF2L_ReadAsker(pack, asker);
	delete pack;
	ETF2L_Answer(asker, "{success}%t", isUp ? "Status up" : "Status down");
}
```

| Stock | What it does |
|---|---|
| `ETF2L_AskerOfCommand(client, asker)` | The asker of the command running now; client 0 is the server console. |
| `ETF2L_AskerInChat(userid, asker)` | A client whose answers go to chat, as for a panel's key or a notice. |
| `ETF2L_WriteAsker(asker, pack)`, `ETF2L_ReadAsker(pack, asker)` | Carry an asker through a `DataPack`. |
| `ETF2L_GetAskerClient(asker)` | The client, 0 for the server console and for a client who left or is not in game. |
| `ETF2L_IsAskerGone(asker)` | Whether a client asked and left. |
| `ETF2L_GetAskerLanguage(asker)` | The client, or `LANG_SERVER` for the console, for `%T`. |
| `ETF2L_BeginAnswer(asker)` | Makes the asker's language the one of the next `Format`; false when they left. |
| `ETF2L_PrintToAsker(asker, text)` | Prints a text formatted after `ETF2L_BeginAnswer`. |
| `ETF2L_Answer(asker, format, ...)` | Formats in the asker's language and prints; nothing when they left. |
| `ETF2L_AnswerLines(asker, heading, lines)` | A heading and an `ArrayList` of lines: in chat at most `ETF2L_ASKER_CHAT_LINES` (5) of them and a pointer to the console, which gets all of them. |

`ETF2L_AnswerLines` points to the console with the phrase `ETF2L common: More in console` of
`etf2l-common.phrases.txt` (in `common/translations/`): a plugin that uses it ships that file and
loads it with `LoadTranslations("etf2l-common.phrases")`.

## Logs

```sourcepawn
// demo, url, map and reason come from outside: escape them first, as in a message
char shownDemo[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
char shownUrl[256 + ETF2L_ESCAPE_BYTES];
ETF2L_Escape(url, shownUrl, sizeof(shownUrl));
char shownMap[PLATFORM_MAX_PATH + ETF2L_ESCAPE_BYTES];
ETF2L_Escape(map, shownMap, sizeof(shownMap));
char shownReason[256 + ETF2L_ESCAPE_BYTES];
ETF2L_Escape(reason, shownReason, sizeof(shownReason));

ETF2L_LogDebug("Asked the API for team %d", teamId);
ETF2L_LogInfo("Uploaded %s to %s", shownDemo, shownUrl);
ETF2L_LogWarning("Competition %d lists \"%s\", which is not a valid map name", id, shownMap);
ETF2L_LogError("The upload of %s failed: %s", shownDemo, shownReason);
```

Each line is formatted in the server's language, gets your plugin's prefix and is expanded as for a
console: colors are dropped and emotes become symbols. Escape outside text in a log line as in a
message. The line is written:

- into SourceMod's log with the level, `[INFO] [ETF2L|SourceTV] ...` (`ETF2L_LogError` into its
  error log, without the level),
- and into the shared `addons/sourcemod/logs/etf2l_<date>.log` with your plugin's file name and the
  level:

```
L 12/04/2026 - 21:03:52: [etf2l-sourcetv.smx] [INFO] [ETF2L|SourceTV] Changing map to koth_product_final now, the last SourceTV viewer left
```

A line is written only when its level is not below `sm_etf2l_log_level` (`info` without the
`etf2l` plugin). `ETF2L_GetCurrentLogLevel()` returns the active level, for skipping expensive
debug output:

```sourcepawn
if (ETF2L_GetCurrentLogLevel() <= ETF2LLog_Debug)
{
	DumpStateToLog();
}
```

The levels are `ETF2LLog_Debug`, `ETF2LLog_Info`, `ETF2LLog_Warning` and `ETF2LLog_Error`.

The pawncritic policy `ETF2L::ProhibitRawOutput` reports SourceMod's own printing and logging
functions in plugins of this repository, and `ETF2L::RequireTranslatedMessages` reports player
messages without `%t` or `%T` (see [CONTRIBUTING.md](../../CONTRIBUTING.md)).

## Other stocks and constants

The stocks above use these; your plugin may too.

| Stock | Does |
|---|---|
| `ETF2L_GetRoleColor(role, color, maxlength)` | The color of a role as `RRGGBB`, from the `etf2l` plugin while it runs, else the built-in one; false for an unknown role. |
| `ETF2L_GetDefaultRoleColor(role, color, maxlength)` | The built-in color of a role; false for an unknown role. |
| `ETF2L_GetRoleCount()`, `ETF2L_GetRoleAt(index, role, maxlength)` | List the role names; an index out of range is an error. |
| `ETF2L_IsHexColor(text)` | Whether the text is six hexadecimal digits. |
| `ETF2L_GetEmoteAt(index, code, codeLength, glyph, glyphLength)` | The code and symbol of an emote; an index out of range is an error. |
| `ETF2L_LogText(level, text)` | Logs a message that is already formatted, at a level. |
| `ETF2L_ParseLogLevel(name, level)` | The level of a name (`debug`, `info`, `warning`, `error`, in any case); false for any other name. |
| `ETF2L_GetSharedLogPath(path, maxlength)` | The path of today's shared log file. |

| Constant | Value | Is |
|---|---:|---|
| `ETF2L_MESSAGE_LENGTH` | 1024 | The buffer a message is formatted into. |
| `ETF2L_ESCAPE_BYTES` | 2 | What `ETF2L_Escape` adds to a text. |
| `ETF2L_ESCAPED_NAME_LENGTH` | `MAX_NAME_LENGTH` + 2 | The buffer for `ETF2L_GetEscapedName`. |
| `ETF2L_TAG_LENGTH` | 32 | The buffer of a tag. |
| `ETF2L_PREFIX_LENGTH` | 128 | The buffer of a prefix. |
| `ETF2L_COLOR_LENGTH` | 7 | The buffer of a color as `RRGGBB`. |
| `ETF2L_ROLE_LENGTH` | 16 | The buffer of a role name. |
| `ETF2L_EMOTE_CODE_LENGTH`, `ETF2L_EMOTE_GLYPH_LENGTH` | 16, 5 | The buffers of an emote's code and symbol. |
