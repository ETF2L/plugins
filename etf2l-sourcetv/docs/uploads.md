# etf2l-sourcetv: uploads and compression

## Contents

- [Uploading to demos.tf](#uploading-to-demostf)
  - [The request](#the-request)
- [When an upload fails](#when-an-upload-fails)
- [The upload state file](#the-upload-state-file)
- [Marking demos as uploaded](#marking-demos-as-uploaded)
- [Compression](#compression)
- [Uploading compressed demos](#uploading-compressed-demos)
- [Waiting for demoadddata's rewrite](#waiting-for-demoadddatas-rewrite)

## Uploading to demos.tf

A match demo is uploaded `sm_etf2l_sourcetv_upload_delay` seconds (3) after its recording ended.
Admins upload any other demo with `!record upload` or the upload menu, and other plugins with
`ETF2LSourceTV_Upload`.

Automatic uploads never disturb a match: a match demo's upload, and the second attempt of any
upload (see [below](#when-an-upload-fails)), wait until no match runs. That matters when the next
match's first round starts while the last match's recording is still in its stop delay: its upload
starts once that next match is over. An upload an admin starts with `!record upload`, the upload
menu or `ETF2LSourceTV_Upload` starts immediately, also during a match; the admin decides.

Everyone reads when the upload starts and when it succeeded; a failure goes to the admins only.
The URL is stored in the [upload state file](#the-upload-state-file):

```
[ETF2L|SourceTV] Uploading demo match-20261127-201512-cp_process_f12.dem
[ETF2L|SourceTV] Demo uploaded: https://demos.tf/1234567
```

Several uploads can run at the same time. A demo already uploaded, or being uploaded, is not
uploaded again.

### The request

The upload is a `POST` of a `multipart/form-data` form to `sm_etf2l_sourcetv_demostf_url` +
`/upload` (`https://demos.tf/upload` by default), through SteamWorks. The form's fields, in this
order:

| Field | Value |
|---|---|
| `name` | the demo's file name, without its directory and without a compression suffix |
| `red`, `blu` | `mp_tournament_redteamname` and `mp_tournament_blueteamname` at the time of the attempt, as they are |
| `key` | `sm_etf2l_sourcetv_demostf_apikey` |
| `demo` | the demo file (`application/octet-stream`), with `name` as its file name; a quote or line break in it is percent-encoded, as browsers do |

SteamWorks can only send a request body as a whole, so the plugin first writes the form into a
file below `addons/sourcemod/data/etf2l-sourcetv-upload/`. It copies the demo into it 256 KB per
frame, about five seconds for an 80 MB demo, so the server does not stutter. The file is deleted
once SteamWorks has read it.

demos.tf answers in plain text. An answer that starts with `STV available at: ` is a success; the
rest of it is the demo's URL.

## When an upload fails

- An attempt fails after 30 seconds without data moving, or after
  `sm_etf2l_sourcetv_upload_timeout` seconds (300), the time its HTTP request may take in total.
- It also fails when SteamWorks cannot create the request, for example while the server is not
  connected to Steam.
- A failed attempt (no answer, any answer other than `STV available at: `, a failed decompression
  or form) is tried once more after 30 seconds, or once no match runs any more, whichever is
  later. The first failure goes into the log only.
- An upload without an API key, or without the demo file, fails immediately, without a second
  attempt.
- When an upload has failed for good, every admin in game reads "Unable to upload demo, see console
  for details", with the details in their console. The log gets them as an error. An answer other
  than a success is quoted after `demos.tf answered (HTTP <status>): `.

```
L 11/27/2026 - 20:43:09: [etf2l-sourcetv.smx] [ERROR] [ETF2L|SourceTV] Upload of demos/match-20261127-201512-cp_process_f12.dem failed: no answer from demos.tf in time
```

The demo stays on the server and can be uploaded again with `!record upload`.

## The upload state file

`addons/sourcemod/data/etf2l-sourcetv-uploads.txt` holds, for every uploaded demo, its demos.tf
URL, id and upload time (Unix time):

```
"Uploads"
{
	"demos\match-20261127-201512-cp_process_f12.dem.bz2"
	{
		"url"		"https://demos.tf/1234567"
		"id"		"1234567"
		"uploaded"		"1795808490"
	}
}
```

- The key is the demo's path with `\` instead of `/`.
- The file is read anew for every command and menu, so hand edits count from the next one on.
- It is written to a temporary file and renamed onto the real one, so a crash midway keeps the old
  state.
- Deleting an entry makes the demo uploadable again.
- A file that cannot be read, such as one a hand edit broke, counts as empty, with an error in the
  log on every read. The next write moves it to `etf2l-sourcetv-uploads.txt.unreadable-<time>`
  and starts a new file, so its entries can be repaired from there.

## Marking demos as uploaded

Old demos uploaded elsewhere, or demos nobody wants on demos.tf, can be marked as uploaded without
uploading them:

```
!record setuploaded 3
!record setuploaded manual-20261124-190210-cp_sunshine
sm_record setuploaded --all
```

```
[ETF2L|SourceTV] demos/manual-20261124-190210-cp_sunshine.dem is now uploaded
[ETF2L|SourceTV] 14 demos are now uploaded
```

- The demo gets an entry in the upload state file with an empty URL and id. It counts as uploaded
  everywhere: `[up]` in the list menu, `[uploaded]` in the console list and its menu, left out of
  the upload menu, never uploaded.
- It is neither compressed nor otherwise touched.
- A demo being uploaded or recorded cannot be marked. A compressed demo can, also while smarchive
  is not loaded.
- `--all` (`-a`) marks every demo except those uploaded, being uploaded or being recorded, also
  those beyond the list's length. It does not go with a demo: "Name a demo or use --all, not
  both". Without either, the answer is "Name a demo or use --all".
- `!record setnotuploaded <number|name>` removes a demo's entry, from an upload or set by hand, so
  it can be uploaded again: "demos/manual-20261124-190210-cp_sunshine.dem is no longer uploaded".
  A demo without an entry is answered with "demos/manual-20261124-190210-cp_sunshine.dem is not
  uploaded".

## Compression

While `sm_etf2l_sourcetv_compress` is 1 and the smarchive extension is loaded, every successfully
uploaded `.dem` is compressed next to it, in the background:

| `sm_etf2l_sourcetv_compress_format` | File | Levels |
|---|---|---|
| `bzip2` (default) | `<demo>.dem.bz2` | 1 to 9 |
| `gzip` | `<demo>.dem.gz` | 1 to 9 |
| `xz` | `<demo>.dem.xz` | 0 to 9 (its preset) |
| `zstd` | `<demo>.dem.zst` | 1 to 22 |
| `lz4` | `<demo>.dem.lz4` | 1 to 12 |
| `brotli` | `<demo>.dem.br` | 0 to 11 (its quality) |

- `sm_etf2l_sourcetv_compress_level` (0 to 22, default 9) is clamped to the format's range.
- The format name is read in any case. An unknown format is put back to the previous value, with a
  warning in the log. One set while the plugin was not loaded goes back to `bzip2` at its start.
- Once the compressed demo is written, the `.dem` is deleted unless
  `sm_etf2l_sourcetv_compress_keep` is 1.
- The upload state moves to the compressed demo, so the list shows the compressed demo as
  uploaded. With keep, or when the `.dem` cannot be deleted (logged as an error), it is copied, so
  the `.dem` is not uploaded again.
- An existing compressed demo of the same name, such as one compressed by hand, is overwritten.
  The plugin's own recordings never take the name of one.
- A compressed demo is never compressed again.
- Admins are told the result: "Compressed the demo to demos/match-20261127-201512-cp_process_f12.dem.bz2
  (7.0 MB)". On a failure they read "Unable to compress demo, see console for details", with the
  details in their consoles and the log.

Without smarchive, the plugin writes "The smarchive extension is not loaded, demos are not
compressed after their upload" to the server console once after it loaded (when compression is on)
and leaves the demos as they are.

## Uploading compressed demos

Compressed demos of every format above are listed and can be uploaded, whatever the format is set
to now. demos.tf only takes `.dem` files, so:

1. smarchive decompresses the demo, by its suffix, to a temporary `.dem` in
   `addons/sourcemod/data/etf2l-sourcetv-upload/`; demos.tf gets it under the demo's `.dem` name;
2. the copy is uploaded and deleted after the attempt;
3. the upload state is stored on the compressed demo.

The files in that directory (decompressed copies, forms, answers) carry the mark
`.etf2l-sourcetv-<port>-` of the server that wrote them. The plugin deletes its own server's leftovers
when it starts, and those of another server sharing the directory once they are a day old. Without smarchive a compressed demo is listed as `[compressed, smarchive not loaded]` in
the console list and the demo's menu, and with its suffix tag, such as `[bz2]`, in the demo list
menu; it cannot be uploaded: "... is compressed, and the smarchive extension, which decompresses it
for demos.tf, is not loaded".

smarchive refuses paths that are absolute or have a `.` or `..` part. A `sm_etf2l_sourcetv_path`
that is absolute (`/srv/demos`), has a `..` part anywhere (`../demos`, `demos/../x`) or a `.` part
in its middle (`demos/./x`) makes every compression, and every upload of a compressed demo, fail.
`\`, doubled `/`, a leading `./` and a trailing `/` are normalized first (see
[Which demos are listed](recording.md#which-demos-are-listed)).

## Waiting for demoadddata's rewrite

The demoadddata extension (tf2-demo-add-data) lets plugins put events into a demo, such as
[etf2l-director](../../etf2l-director/), which puts its director's cut in. It rewrites the demo
after its recording stopped.

Such a demo is final only once the extension reported its rewrite. So the upload, and with it the
compression, waits for that report. The deletion of a reset match's demo waits too, because the
rewrite would otherwise bring the file back.

After `sm_etf2l_sourcetv_rewrite_timeout` seconds (30) without a report, the plugin goes on with the
demo as it is and logs an error. `0` does not wait. Without demoadddata, or for a demo it does not
rewrite, nothing waits.
