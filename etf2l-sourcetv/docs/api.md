# etf2l-sourcetv: API for other plugins

`scripting/include/etf2l-sourcetv.inc` (library `etf2l-sourcetv`) gives other plugins the
recording, the demos with their upload states and the map change wait. It can also start, stop,
upload and end the map change wait, as the commands do from the server console.

- Demo paths are relative to the game directory, with their extension (`.dem`, or `.dem.bz2` and
  the like once compressed), as `sm_record list` shows them.
- The actions run the plugin's own checks and chat announcements, but **check no admin rights**:
  the calling plugin decides who may. They return why they refused instead of replying.
- The plugin has no forwards.

## Contents

- [Require the plugin](#require-the-plugin)
- [Depend on the plugin optionally](#depend-on-the-plugin-optionally)
- [Examples](#examples)
  - [Show the recording on a scoreboard or web page](#show-the-recording-on-a-scoreboard-or-web-page)
  - [Post the demos.tf link of the last match](#post-the-demostf-link-of-the-last-match)
  - [Upload from your own admin tool](#upload-from-your-own-admin-tool)
  - [List the demos on disk](#list-the-demos-on-disk)
- [Reference](#reference)
  - [Natives that read](#natives-that-read)
  - [Natives that act](#natives-that-act)

## Require the plugin

```sourcepawn
#include <etf2l-sourcetv>
```

Your plugin then does not load without etf2l-sourcetv.

## Depend on the plugin optionally

```sourcepawn
#undef REQUIRE_PLUGIN
#include <etf2l-sourcetv>
#define REQUIRE_PLUGIN
```

The natives are then marked optional. Check `LibraryExists("etf2l-sourcetv")` before calling a
native: a missing native throws an error.

## Examples

### Show the recording on a scoreboard or web page

```sourcepawn
void DescribeRecording(char[] text, int maxlength)
{
	char path[PLATFORM_MAX_PATH];
	float seconds;
	int rounds;
	bool stopping;
	ETF2LSourceTVKind kind = ETF2LSourceTV_GetRecording(path, sizeof(path), seconds, rounds, stopping);
	switch (kind)
	{
		case ETF2LSourceTVKind_None:   strcopy(text, maxlength, "not recording");
		case ETF2LSourceTVKind_Match:  FormatEx(text, maxlength, "match, %d rounds, %.0f s", rounds, seconds);
		case ETF2LSourceTVKind_Manual: FormatEx(text, maxlength, "manual, %.0f s", seconds);
	}
}
```

### Post the demos.tf link of the last match

The plugin has no forward for a finished upload, so call this from a command or a repeating timer.

```sourcepawn
void PostLastDemo()
{
	char demo[PLATFORM_MAX_PATH], url[256];
	if (!ETF2LSourceTV_GetLastDemo(demo, sizeof(demo)))
	{
		return; // nothing recorded since etf2l-sourcetv loaded
	}
	if (ETF2LSourceTV_GetDemoState(demo, url, sizeof(url)) == ETF2LSourceTVDemo_Uploaded && url[0] != '\0')
	{
		SendToDiscord(url); // your own function
	}
}
```

### Upload from your own admin tool

```sourcepawn
void UploadFromMyMenu(int admin, const char[] demoName)
{
	char found[PLATFORM_MAX_PATH];
	switch (ETF2LSourceTV_Upload(demoName, found, sizeof(found)))
	{
		case ETF2LSourceTVResult_Done:
		{
			// etf2l-sourcetv announces the upload to everyone, and its result once it is done
		}
		case ETF2LSourceTVResult_UnknownDemo:
		{
			// "Demo not found" is your plugin's phrase: "There is no demo {1}."
			PrintToChat(admin, "%t", "Demo not found", demoName);
		}
		case ETF2LSourceTVResult_AlreadyUploaded:
		{
			// "Demo on demos.tf" is your plugin's phrase: "{1} is on demos.tf already."
			PrintToChat(admin, "%t", "Demo on demos.tf", found);
		}
		default:
		{
			// "Demo busy" is your plugin's phrase: "{1} cannot be uploaded now."
			PrintToChat(admin, "%t", "Demo busy", found);
		}
	}
}
```

### List the demos on disk

```sourcepawn
void PrintDemos()
{
	ArrayList demos = ETF2LSourceTV_ListDemos();
	for (int i = 0; i < demos.Length; i++)
	{
		ETF2LSourceTVDemo demo;
		demos.GetArray(i, demo);
		PrintToServer("%s, %d bytes", demo.path, demo.size);
	}
	delete demos;
}
```

## Reference

### Natives that read

| Native | Returns |
|---|---|
| `ETF2LSourceTVKind ETF2LSourceTV_GetRecording(char[] path, int maxlength, float &seconds, int &rounds, bool &stopping)` | the kind of the plugin's running recording (`ETF2LSourceTVKind_None`, `_Match`, `_Manual`), its demo, the seconds since its start, its rounds, and whether the match is over and the recording goes on only for `sm_etf2l_sourcetv_stop_delay`; with `None`, an empty path and 0 or false for the rest |
| `bool ETF2LSourceTV_GetForeignDemo(char[] path, int maxlength)` | the demo a `tv_record` from outside the plugin records, its directory written as the demo list writes it (`./demos//x` as `demos/x.dem`); false, with an empty path, when there is none |
| `bool ETF2LSourceTV_GetLastDemo(char[] path, int maxlength)` | the demo of the plugin's last finished recording, match or manual (its compressed demo once compressed without keeping the `.dem`); false when none finished since the plugin loaded. A reset match's deleted demo is never the last demo. |
| `ETF2LSourceTVDemoState ETF2LSourceTV_GetDemoState(const char[] demo, char[] url, int maxlength)` | the state of the demo at that path and, when uploaded, its URL (empty for a demo marked as uploaded). Give the path exactly as `ETF2LSourceTV_ListDemos` gives it. The file itself is not checked: a path that is no demo, or does not exist, gets `ETF2LSourceTVDemo_None` too (`_Compressed` for a name with a compression suffix while smarchive is not loaded) |
| `ArrayList ETF2LSourceTV_ListDemos()` | every demo, newest first, also beyond `sm_etf2l_sourcetv_list_max`, as `ETF2LSourceTVDemo` (`path`, `modified` as Unix time, `size` in bytes); delete it |
| `bool ETF2LSourceTV_IsUploading()` | whether any upload is queued, runs or waits for its next attempt |
| `bool ETF2LSourceTV_GetMapChange(char[] map, int maxlength, int &seconds)` | the held-back map change and the seconds left; false, with an empty map and 0, when none waits |

The rounds of a match recording are the full rounds the match played; those of a manual recording
are the round ends since it started, stages and stalemates included.

`ETF2LSourceTVDemoState`. A demo has one state; when several fit, the first in this table wins
(an uploaded demo is `Uploaded` even when it is compressed and smarchive is missing):

| Value | Meaning |
|---|---|
| `ETF2LSourceTVDemo_Uploaded` | uploaded, or marked as uploaded |
| `ETF2LSourceTVDemo_Compressed` | compressed, while smarchive is not loaded to decompress it for the upload |
| `ETF2LSourceTVDemo_Recording` | being recorded, by the plugin or by a foreign recording |
| `ETF2LSourceTVDemo_Uploading` | being uploaded, or queued for its upload |
| `ETF2LSourceTVDemo_None` | none of these: can be uploaded |

### Natives that act

| Native | Does | Returns |
|---|---|---|
| `ETF2LSourceTV_StartRecording()` | starts a manual recording, announced once the demo file exists; when `tv_record` creates no file, the admins and the log are told a second later. Its upload hint goes to the admins in game. | `Done`, `MatchRecording`, `AlreadyRecording`, `SourceTVInactive` |
| `ETF2LSourceTV_StopRecording()` | stops the manual recording, with its upload hint to its starter, or to the admins when the starter left or it was started by a native or the server console | `Done`, `MatchRecording`, `NotRecording` |
| `ETF2LSourceTV_Upload(const char[] demo, char[] path, int maxlength)` | uploads a demo given by its list number (1 is the newest, up to `sm_etf2l_sourcetv_list_max`) or name, as `!record upload` takes it; `path` receives the demo it found, empty for `UnknownDemo`. `Done` means the upload started; like `!record upload` it starts immediately, also during a match, and whether it succeeds is announced later. | `Done`, `UnknownDemo`, `AlreadyUploaded`, `UploadBusy`, `DemoRecording`, `DemoCompressed` |
| `ETF2LSourceTV_EndMapChangeWait(bool now)` | changes the map now (`true`) or cancels the change (`false`), announced to everyone | `Done`, `NoMapChange` |

The return values are `ETF2LSourceTVResult_*`. `SourceTVInactive` means the SourceTV bot is not on
the server; the admins and the log are told. Marking demos as uploaded or not uploaded has no
native; `ETF2LSourceTVResult_NotUploaded` exists for `!record setnotuploaded` and no native returns
it.
