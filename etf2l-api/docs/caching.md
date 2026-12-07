# etf2l-api: caching and the rate limit

This page explains what happens between a plugin's `Fetch` call and its callback. You do not need
it to use the API, but it helps to choose a good `maxAge` and to read the logs.

## Contents

- [The rate limit](#the-rate-limit)
- [What happens to a request](#what-happens-to-a-request)
- [Stored answers](#stored-answers)
- [Shared requests](#shared-requests)
- [Pacing and the queue](#pacing-and-the-queue)
- [Failures and logging](#failures-and-logging)
- [Choosing a maxAge](#choosing-a-maxage)

## The rate limit

The ETF2L API allows 60 requests per minute. The limit applies per IP address, so every server and
every other program on the same host shares it. A refused request gets `429 Too Many Requests`
and a header that tells when the limit resets.

## What happens to a request

```mermaid
flowchart TD
    A[Plugin calls Fetch] --> C{Same request already on its way?}
    C -- yes --> D[Wait for that request]
    C -- no --> B{Stored answer younger than maxAge?}
    B -- "yes, 200" --> OK1[Callback: OK with the stored answer]
    B -- "yes, 404" --> NF0[Callback: NotFound]
    B -- no --> E[Queue the request]
    E --> F[Send when the rate limit allows]
    F --> G{Answer}
    D --> G
    G -- 200 --> H[Store it] --> OK2[Callback: OK]
    G -- "200, but not what the API sends" --> K
    G -- 404 --> I[Store it] --> NF[Callback: NotFound]
    G -- 429 --> J[Wait for the reset, send once more]
    J -- "200, 404, timeout, error" --> G
    J -- second 429 --> K2{Stored answer?}
    K2 -- "yes, 200" --> ST
    K2 -- "yes, 404" --> NF2
    K2 -- no --> RL[Callback: RateLimited]
    G -- timeout, error --> K{Stored answer?}
    K -- "yes, 200" --> ST[Callback: Stale with the stored answer]
    K -- "yes, 404" --> NF2[Callback: NotFound]
    K -- no --> FL[Callback: Failed]
```

The callback always runs on a later frame, even when the answer comes from disk. "Timeout,
error" covers every other failure too: no network, no Steam, a status other than 200, 404 and
429, and an answer that is no JSON.

Several players at once (`ETF2LPlayerList.Fetch`) take a path of their own, described under
[Shared requests](#shared-requests).

## Stored answers

- Every answer, a 404 included, is stored as a file in `addons/sourcemod/data/etf2l-api/cache/`,
  one file per request (path and query), with the request and the time it was fetched.
- A request with a `maxAge` uses a stored answer younger than that and sends nothing.
- When the API fails, a stored answer stands in however old it is, with `ETF2LStatus_Stale`; a
  stored 404 stands in as `ETF2LStatus_NotFound`.
- An answer that lacks what was asked for counts as a failure and is not stored. A broken answer
  never replaces a good one.
- A stored answer that is not what the API sends, such as a file edited by hand, is logged and
  counts as not stored: the API is asked again.
- At every map start, files that were not fetched again for `sm_etf2l_api_cache_days` days (30)
  are deleted. `0` keeps them forever.
- Deleting a file forces the next request for it.

A file is named after its request: every character other than letters, digits, `-`, `.` and `=`
becomes `_`, the name is cut after 199 characters, and `.json` is added. `GET
/team/8081/matches?limit=5` is stored in `team_8081_matches_limit=5.json`. Two requests that end
up with the same name share the file: each finds the other's answer, sees that it was stored for
a different request, and asks the API.

A query's parameters are sorted before the request is made, so the same filters set in any order
make the same request and use the same file.

The answer bodies pass through `addons/sourcemod/data/etf2l-api/tmp/`, where they are read and
deleted at once. Their names carry the mark `.etf2l-api-<port>-` of the server that wrote them: at
every start the plugin deletes what its own server left there, and the files of another server
sharing the directory once they are a day old.

## Shared requests

Plugins that ask for the same request while it is on its way share it: one request, every
callback gets the answer. The shared request uses the smallest `maxAge` of the plugins that wait
for it, so it is fresh enough for each. A request is on its way from the `Fetch` call until it is
answered, also while it waits in the queue; a plugin that joins it then waits too, even
when a stored answer would have been young enough for it.

For several players (`ETF2LPlayerList.Fetch`):

- Only the players that are not stored young enough are asked for, sorted by SteamID64 and sent
  in batches of 25, one `POST /players` each. The batches take the place of the `Fetch` call in
  the queue.
- A batch for exactly the same players as one on its way is not sent again: both lists share it.
  Two lists of the same players in any order make the same batches.
- Each player the API sends is stored as the answer of `GET /player/<steamid64>`, and each player
  it does not send as a 404 of it, so single requests for these players use them too.
- When a batch fails, its players come from what is stored, however old, and the callback gets
  `ETF2LStatus_Stale`.

A player asked for alone and in a list at the same time costs two requests.

## Pacing and the queue

- Requests go out in the order they were made.
- At most four requests are on their way at once.
- Fewer go out when the API's last answer said fewer requests are left in its window
  (`X-RateLimit-Remaining`), and only one when it said none are left. That one request then
  learns the reset time from the API's `429`.
- After a `429`, every request waits until the limit resets, as the 429's `Retry-After` says
  (else its `X-RateLimit-Reset`, against the server's clock), plus one second, and at least one
  second and at most two minutes. A `429` that tells neither makes the requests wait 5 seconds.
- After the wait one request goes first, since others behind the same address may have used up
  the limit again. The refused requests go back to their place in the queue, before the requests
  made after them.
- A request refused a second time gives up: `Stale` when something is stored, else `RateLimited`.

The plugin does not space requests at a fixed rate, such as one per second: that would slow every
burst even when the window has room, and it would still know nothing about other servers behind
the same address.

## Failures and logging

Failures to reach the API (a request that cannot be sent, no answer, a timeout, a server error,
an answer that is no JSON or cannot be written to disk) are logged when they start and when the
API answers again, not one by one. A two-hour outage produces two log lines, not hundreds.

Two things are logged for every request they happen to, because each one is worth a look on its
own: an answer, sent or stored, that is not what the API sends for the request (an error), and a
request given up after its second `429` (an info line). Each wait for the rate limit to reset is
logged once.

The lines go through the ETF2L log stocks into SourceMod's logs (errors into its error log) and
the shared `logs/etf2l_<date>.log`, at the log level of the `etf2l` plugin while it runs, else at
`info`.

Requests also fail while the server is not connected to Steam, because they go through Steam's
HTTP client.

### Every log line

`<request>` is the request's path and query, such as `team/8081/matches?limit=5`, or `players`
for several players at once.

Failures to reach the API. Such a line is logged only for the first failure after an answer, and
ends with ". Further failures are not logged until the API answers again.":

| Level | Line |
|---|---|
| error | `The request <request> to the ETF2L API could not be created (is the server connected to Steam?)` |
| error | `The request <request> to the ETF2L API could not be sent` |
| error | `The request <request> to the ETF2L API failed: no answer in time` (or `no answer`) |
| error | `The ETF2L API answered <request> with status <code>` |
| error | `The ETF2L API answered <request> with something that is no JSON object` |
| error | `The answer of the ETF2L API to <request> cannot be written into <directory>` |
| info | `The ETF2L API answers again`, at the first answer (200 or 404) after a failure |

Logged each time:

| Level | Line |
|---|---|
| info | `The ETF2L API's rate limit is used up, requests wait <seconds> seconds` |
| info | `The ETF2L API's rate limit was hit twice for <request>, giving up` |
| error | `The ETF2L API's answer to <request> is not what it sends for it, ignoring it` (for several players at once, `<request>` is `players:` and their SteamID64s) |
| error | `The stored answer to <request> is not what the ETF2L API sends for it, ignoring it` |
| error | `The stored answer <file> cannot be read, ignoring it` |
| error | `Cannot store the answer of the ETF2L API in <file>` |
| error | `The body of the request <request> does not fit into <bytes> bytes` (a `POST /players`; the request fails) |
| info | `Deleted <count> stored answers of the ETF2L API that were older than <days> days`, at a map start |

At the plugin's start, when a directory cannot be created:

| Level | Line |
|---|---|
| error | `Cannot create <directory>: answers of the ETF2L API are not stored, every request goes to the API` (`cache/`) |
| error | `Cannot create <directory>: answers of the ETF2L API cannot be read, requests get stored answers only` (`tmp/`; every answer with status 200 fails, while 404s still arrive as `NotFound` and stored answers still stand in) |

The locked API URL logs `Refused to change sm_etf2l_api_url to "<value>": it is locked to
"<value>" until the plugin is reloaded or the server restarts` as an error (see the
[README](../README.md#the-locked-api-url)).

## Choosing a maxAge

Pick the longest age that still fits what you show:

| Data | Changes | A sensible maxAge |
|---|---|---|
| A player's divisions and teams | rarely, weekly at most | days (etf2l-division uses 7 days) |
| Competition map pools | at season start | hours (etf2l-maps uses 6 hours) |
| A team's results and fixtures | after each match | an hour |
| A roster that grants admin rights | any time | `ETF2L_MAXAGE_NONE`, with the stale fallback (etf2l-team) |

Because a stored answer stands in on failure, even `ETF2L_MAXAGE_NONE` keeps working through an
outage, as long as the request was answered once.
