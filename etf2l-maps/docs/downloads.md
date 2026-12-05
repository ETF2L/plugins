# etf2l-maps: map downloads in detail

This page describes how etf2l-maps downloads a map, how `sm_map` and `changelevel` to a missing
map are handled, and how to put downloaded maps onto a fast download server on the same host.

This page explains the how. In short, the why: maps can be hundreds of megabytes, SteamWorks holds
a whole HTTP response in memory, and the server must not stutter or pick up half a map. So maps
come in 8 MB ranges, are written in small slices per frame, and appear only when complete. See
[Why downloads work this way](#why-downloads-work-this-way) for the details.

## Contents

- [The steps of a download](#the-steps-of-a-download)
- [Where maps are saved](#where-maps-are-saved)
- [Forced downloads](#forced-downloads)
- [sm_map and changelevel to a missing map](#sm_map-and-changelevel-to-a-missing-map)
- [Local fast download](#local-fast-download)
- [File permissions](#file-permissions)
- [Together with etf2l-sourcetv](#together-with-etf2l-sourcetv)
- [Why downloads work this way](#why-downloads-work-this-way)

## The steps of a download

Where a step shows in the [progress panel](../README.md#the-progress-panel), its third line is
given.

1. **Choose the target.** When the download starts, not when it is queued, the map is looked up
   again. A normal download goes to `download/maps/<map>.bsp` and ends as "on the server already"
   when the map arrived meanwhile. A forced download is described in
   [Forced downloads](#forced-downloads).
2. **Choose the file.** With the smarchive extension loaded, `<url>/<map>.bsp.bz2` is asked for
   first, and `<url>/<map>.bsp` when the server answers the `.bz2` with 404 or 403. Without
   smarchive, only `<url>/<map>.bsp`.
3. **Check.** `download/maps/` is created when missing, and a temporary file next to the target
   must be writable, or the download fails at once. A request for the first byte tells the file's
   size; a map larger than `sm_etf2l_maps_download_maxsize` megabytes is refused. Panel:
   `Connecting...`
4. **Download in ranges of 8 MB**, so Steam's HTTP client never holds more than one range in
   memory. Each range is saved to a file of its own and then appended to the temporary file 1 MB
   per server frame (about 0.3 ms), so the server does not stutter. Panel:
   `12.0 of 31.4 MB at 4.0 MB/s`
5. **Decompress.** A `.bz2` is decompressed by smarchive, which stops at the size limit. Panel:
   `Decompressing...`
6. **Verify.** The file must stay within the size limit ("cp_process_f12 is larger than 512 MB and
   was not downloaded." otherwise) and start with the BSP header ("The download of cp_process_f12
   is no map file and was deleted." otherwise).
7. **Install.** The file is renamed onto its target, so the server never sees half a map.
8. **Local fast download.** When one is configured, the map is put there too, before the download
   counts as done. Panel: `Copying to the fast download...`

If the download server does not support range requests, it sends the whole file in the first
answer. That answer is held in memory as a whole, and progress is shown as a percentage only
(panel: `In one piece: 40%`). The timeout of this one request allows for a map of the size limit
at 256 KB/s: 34 minutes for 512 MB.

- Every request fails after 30 seconds without data, and a range request after 5 minutes in all.
- Any answer but 206 to a range request, a range of the wrong size, or a range that cannot be
  written ends the download as failed; the queue goes on with the next map.
- Temporary files carry `.etf2l-maps-` and the server's port (`hostport`) in their names, so
  several servers can share one game directory. When the plugin starts, a server deletes the
  temporary files it left behind in `maps/` and `download/maps/`, and those of other servers once
  they are a day old.
- A download keeps the settings it started with, even if a cvar changes meanwhile.
- `sm_etf2l_maps_download 0` cancels the running and the queued downloads, as
  `sm_etf2l_maps cancel` does. A cancel stops a running transfer at once; a running decompression
  ends in the background and its files are deleted then. A copy onto the local fast download is
  [not cancelled](../README.md#the-progress-panel).
- Downloads go through Steam's HTTP client: they fail while the server is not connected to Steam,
  and HTTPS certificates are checked against Steam's own CA store.

Results are told to the admin who asked, and to an admin whose held `sm_map` waits for the
download (see [below](#sm_map-and-changelevel-to-a-missing-map)). A cancelled download has no
result of its own; the cancel is announced instead.

| Message | Meaning |
|---|---|
| `cp_process_f12 has been downloaded.` | Installed. |
| `cp_process_f12 has been downloaded and put on the fast download.` | Installed and copied to the local fast download. |
| `The download server has no cp_process_f12.` | The download server answers 404 or 403 for the `.bsp` (with smarchive, for the `.bsp.bz2` first as well). |
| `cp_process_f12 is larger than 512 MB and was not downloaded.` | Over `sm_etf2l_maps_download_maxsize`. |
| `cp_process_f12 has been downloaded (the fast download has it already).` | Installed; the local fast download kept its file. |
| `cp_process_f12 is on the server already.` | Nothing to do (a queued map that arrived meanwhile). |
| `cp_process_f12 is on the server in a workshop, VPK or custom/ file, which is not replaced.` | A forced download of a packed map. |
| `cp_process_f12 is the current map; its file is not replaced while it runs.` | A forced download of the current map. |
| `The download of cp_process_f12 is no map file and was deleted.` | The file has no BSP header. |
| `Putting cp_process_f12 on the fast download failed; the error log tells why.` | A second line after `cp_process_f12 has been downloaded.`: the map is installed, the local fast download step failed. |
| `The download of cp_process_f12 failed; the error log tells why.` | A network, HTTP, decompression or disk error, or no download URL. |

## Where maps are saved

Maps go to `tf/download/maps/`, the directory where a TF2 client saves the maps it downloads from
servers. The game searches it last (`game+download` in `gameinfo.txt`), so:

- the server finds the new map at once, without a restart;
- the server owner's own files in `maps/` and `custom/` always win over a downloaded one.

Players need the map too. They get it from the server's `sv_downloadurl`, like any other map.

## Forced downloads

**Download again** in a map's panel, or `sm_etf2l_maps download <map> --force`, replaces a map the
server already has. It replaces the file in `maps/` or `download/maps/`, and the file on the
[local fast download](#local-fast-download). A map the server has only inside a workshop, VPK or
`custom/` file is never replaced, and neither is the current map. A forced download of a map the
server does not have goes to `download/maps/` like a normal one.

## sm_map and changelevel to a missing map

When an admin runs `sm_map` to a map the server does not have (not even under another name), the
plugin holds the command, downloads the map and runs the command again:

```
] sm_map cp_granary_pro_rc17a3
[ETF2L|Maps] cp_granary_pro_rc17a3 is not on the server; it is downloaded first.
[ETF2L|Maps] cp_granary_pro_rc17a3 is queued for download.
... the download runs ...
[ETF2L|Maps] cp_granary_pro_rc17a3 has been downloaded.
[SM] Changing map to cp_granary_pro_rc17a3...
```

- Nothing is held while `sm_etf2l_maps_download` is 0. `sm_map` is held for an admin who may use
  it and has access to the admin override `sm_etf2l_maps_download`, and for the server console.
- `changelevel` is only held when it comes from the server console (or RCON).
- A name that is not a valid map name (see
  [Which maps are listed](../README.md#which-maps-are-listed)) is left alone.
- A fuzzy match counts as "there", because both commands find fuzzy matches themselves.
- The command is not run again when the map changed in between, or when the admin who ran
  `sm_map` left.
- When the map is already downloading or queued, that download gets the command as its follow-up:
  "cp_granary_pro_rc17a3 is being downloaded already; the map changes to it once it is there." The
  newest command replaces an older one, and whoever gave it is told the result as well.
- An admin in game gets the progress panel; its **0** is Exit.
- A failed or cancelled download runs nothing again; a cancel drops every held command, except
  the one of a download whose copy onto the local fast download is
  [left to finish](../README.md#the-progress-panel).
- A command run again after its download is never held a second time. If the server still does
  not find the map (a `gameinfo.txt` that does not search `download/`), the error is logged, the
  admin reads "cp_granary_pro_rc17a3 was downloaded, but the server does not find it; the command
  is given once without holding it again.", and the command runs once as it is.

## Local fast download

A server whose host also serves the fast download (`sv_downloadurl`) can put every downloaded map
there. Set `sm_etf2l_maps_fastdl_path` to the absolute path of the fast download's maps directory:

```
sm_etf2l_maps_fastdl_path "/srv/fastdl/maps"
```

- A relative path, and one longer than 144 characters, is refused with a warning in SourceMod's
  log. A missing directory is not created; that is logged as a warning too.
- With smarchive loaded, only `<map>.bsp.bz2` is put there: the `.bz2` the download server sent,
  or the installed map compressed by smarchive (bzip2 level 9) when the download server had only
  the `.bsp`. Without smarchive it is `<map>.bsp`. Once the file is in place, the other of the two
  is deleted when the directory has it.
- A normal download keeps a file the directory has already. A forced download replaces it.
- The file is copied 1 MB per server frame into a temporary file in the directory, given mode
  `0664` and renamed onto its name, so the web server never serves a half-written map.
- The temporary file's name carries `.etf2l-maps-` and the server's port (`hostport`), so several
  servers can share one directory. Once per load of the plugin, after the configs ran and while no
  download runs, a server deletes the temporary files it left behind, and those of other servers
  once they are a day old.
- This step runs before the result is told and the follow-up command given. A cancel
  [lets it finish](../README.md#the-progress-panel): "cp_process_f12 is installed already; its
  copy onto the local fast download finishes."
- When it fails, the map stays installed. The reason is logged and the admin who asked is told.
  The admin's message says "the error log tells why"; a missing directory is a warning in
  SourceMod's normal log, not in the error log.

## File permissions

For the user srcds runs as, and the user of the web server:

| Who | Needs |
|---|---|
| srcds | write and execute permission on the directory (temporary file, rename, deleting the other file) and read permission on it (removing temporary files) |
| the web server | execute permission on the directory and every directory above it, read permission on the files |

With the sticky bit on the directory, srcds can replace and delete only the files it owns.

A file gets mode `0664` and belongs to srcds and its primary group, or to the directory's group
when the directory has the setgid bit. The web server reads it as "other" or through that group.
Replacing a file needs no write permission on the file itself, only on the directory.

A typical setup with a shared group:

```sh
groupadd fastdl
usermod -aG fastdl steam      # the user srcds runs as
usermod -aG fastdl www-data   # the web server
chgrp fastdl /srv/fastdl/maps
chmod 2775 /srv/fastdl/maps   # setgid: new files get the group fastdl
```

## Together with etf2l-sourcetv

[etf2l-sourcetv](../../etf2l-sourcetv/) holds back `changelevel` during and after a match until
SourceTV's viewers have seen the end.

- A `changelevel` (also from `sm_map`) to a missing map is held by this plugin before
  etf2l-sourcetv sees it. etf2l-sourcetv only ever holds back maps the server has, so the two
  never hold the same command.
- The command run again after the download is an ordinary one, which etf2l-sourcetv holds back
  during or after a match as usual.

Neither plugin needs the other.

## Why downloads work this way

- **Ranges of 8 MB** keep memory low: SteamWorks' HTTP client holds a whole response in memory, and
  a map can be hundreds of megabytes.
- **Steam's HTTP client** (through SteamWorks) because it is already there for etf2l-api; no other
  HTTP extension is needed.
- **`download/maps/`** because the game searches it by default, finds new files without a restart,
  and never shadows the owner's own maps.
