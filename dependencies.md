# Installation

This page lists every dependency of every plugin, where to get it, and what you lose without the
optional ones.

## Contents

- [Server requirements](#server-requirements)
- [Dependencies by plugin](#dependencies-by-plugin)
- [Where to get the dependencies](#where-to-get-the-dependencies)

## Server requirements

- A Team Fortress 2 dedicated server. etf2l-pause and etf2l-director need **Linux**, and so do
  etf2l-connect's SDR features and two checks of etf2l-preflight (see [Platform](README.md#platform)). The plugins were tested on
  32-bit Linux servers.
- [Metamod:Source](https://www.metamodsource.net/) and [SourceMod](https://www.sourcemod.net/)
  **1.12**.

## Dependencies by plugin

Legend: **R** required (the plugin does not load without it), **o** optional, blank not used.

|                                           | etf2l | api | team | division | maps | configs | sourcetv | pause | connect | tournament-state | preflight | director | feedback | branding |
|-------------------------------------------|:-----:|:---:|:----:|:--------:|:----:|:-------:|:--------:|:-----:|:-------:|:----------------:|:---------:|:--------:|:--------:|:--------:|
| etf2l plugin                              |       |  o  |  o   |    o     |  o   |    o    |    o     |   o   |    o    |        o         |     o     |    o     |    o     |    o     |
| etf2l-api plugin                          |       |     |  R   |    R     |  R   |         |          |       |         |                  |           |          |    o     |          |
| etf2l-team plugin                         |       |     |      |    o     |  o   |         |          |       |         |                  |           |          |          |          |
| etf2l-tournament-state plugin             |       |     |      |          |      |    R    |    R     |       |         |                  |     R     |          |    o     |          |
| etf2l-configs plugin                      |       |     |      |          |      |         |          |       |         |                  |     o     |          |          |          |
| etf2l-sourcetv plugin                     |       |     |      |          |      |         |          |       |         |                  |     o     |          |          |          |
| afk plugin (F2)                           |       |     |      |          |      |         |          |       |         |                  |     o     |          |          |          |
| demoadddata extension (tf2-demo-add-data) |       |     |      |          |      |         |    o     |       |         |                  |           |    o     |          |          |
| DHooks (ships with SourceMod)             |       |     |      |          |      |         |          |   R   |    R    |                  |     R     |    R     |          |          |
| getopt extension (sm-getopt)              |   R   |     |  R   |    R     |  R   |    R    |    R     |       |    R    |        R         |     R     |    R     |    R     |    R     |
| git extension (sm-git)                    |       |     |      |          |      |    R    |          |       |         |                  |           |          |          |          |
| smarchive extension (sm-archive)          |       |     |      |          |  o   |         |    o     |       |         |                  |           |          |          |          |
| SMJansson extension                       |       |  R  |      |          |      |         |          |       |         |                  |           |          |          |          |
| SourceTV Manager extension                |       |     |      |          |      |         |    o     |       |         |                  |           |    R     |          |          |
| SteamWorks extension                      |       |  R  |      |          |  R   |         |    R     |       |    R    |                  |           |          |          |          |
| stvcameras extension (sm-stv-cameras)     |       |     |      |          |      |         |          |       |         |                  |           |    o     |          |          |
| tf2director extension (sm-tf2-director)   |       |     |      |          |      |         |          |       |         |                  |           |    R     |          |          |

Of the other extensions that ship with SourceMod, etf2l-pause also requires clientprefs and
etf2l-division RegEx; SDKTools, SDKHooks and TF2 Tools are used too (etf2l-branding requires SDKHooks, to keep its
medals from players who may not see them). Nothing needs to be
installed for them. A plugin that needs etf2l-api also needs etf2l-api's extensions, SteamWorks and SMJansson.

What the optional dependencies add:

| Plugin         | Optional dependency | Adds                                                                                                       |
|----------------|---------------------|------------------------------------------------------------------------------------------------------------|
| every plugin   | etf2l               | its `!etf2l` subcommand or menu entry where it has one, the `[ETF2L\|...]` prefix, the colors of `configs/etf2l/colors.cfg` and the log level `sm_etf2l_log_level` |
| etf2l          | adminmenu           | the item "ETF2L" in SourceMod's admin menu                                                                 |
| etf2l-division | etf2l-team          | the home team's type (6v6 or Highlander) wins over `sm_etf2l_division_teamtype`                            |
| etf2l-maps     | etf2l-team          | only the home team's map group is shown                                                                    |
| etf2l-maps     | smarchive           | downloads of `.bsp.bz2` files; `.bz2` maps on a local fast download                                        |
| etf2l-sourcetv | smarchive           | compression of uploaded demos; uploads of compressed demos                                                 |
| etf2l-sourcetv | demoadddata         | uploads wait for the demo's rewrite with other plugins' events                                             |
| etf2l-sourcetv | SourceTV Manager    | map changes are held back only while someone watches SourceTV; without it, always                          |
| etf2l-director | demoadddata         | the director's cut goes into the demo SourceTV records; version 1.2.0 or later also the planned rigs' poses |
| etf2l-director | stvcameras          | the planned camera rigs, moved in the frames SourceTV holds back; the causal rigs run without it           |
| etf2l-demo-additions-server-info | smcrypto | the SHA-256 of every plugin's and extension's file in the demo |
| etf2l-preflight | etf2l-configs      | its configs check, and the list of required plugins kept current; without it that check fails |
| etf2l-preflight | etf2l-sourcetv     | its SourceTV check; without it that check fails                                                            |
| etf2l-preflight | afk                 | its AFK check; without it that check fails                                                                 |
| etf2l-feedback | smcrypto            | the SHA-256 of every plugin's and extension's file in the report                                           |
| etf2l-feedback | etf2l-api, etf2l-tournament-state | their state in the report                                                    |

etf2l-maps and etf2l-sourcetv also work together without depending on each other: a map change
from the map menu goes through `changelevel`, which etf2l-sourcetv holds back during and right
after a match (with SourceTV Manager, only while someone watches SourceTV).

## Where to get the dependencies

| Dependency       | Get it from                                                                   | Notes                                                                              |
|------------------|-------------------------------------------------------------------------------|------------------------------------------------------------------------------------|
| afk              | [F2/F2s-sourcemod-plugins](https://github.com/F2/F2s-sourcemod-plugins)       | F2's plugin `afk.smx`, for etf2l-preflight's AFK check.                            |
| demoadddata      | tf2-demo-add-data, not released yet                                           | Only needed when a plugin writes events into demos. etf2l-director's planned rigs' poses need 1.2.0 or later. |
| getopt           | [ETF2L/sm-getopt](https://github.com/ETF2L/sm-getopt)                         | `extensions/getopt.ext.so`. Command line parsing.                                  |
| git              | [ETF2L/sm-git](https://github.com/ETF2L/sm-git)                               | Git over HTTPS for etf2l-configs.                                                  |
| smarchive        | [ETF2L/sm-archive](https://github.com/ETF2L/sm-archive)                       | Install the extension **and** its companion plugin `smarchive.smx`.                |
| smcrypto         | [ETF2L/sm-crypto](https://github.com/ETF2L/sm-crypto)                         | Hashes for etf2l-demo-additions-server-info and etf2l-feedback.                    |
| SMJansson        | [davenonymous/SMJansson](https://github.com/davenonymous/SMJansson)           | JSON for etf2l-api.                                                                |
| SourceTV Manager | [peace-maker/sourcetvmanager](https://github.com/peace-maker/sourcetvmanager) | SourceTV camera shots for etf2l-director; SourceTV viewer counts for etf2l-sourcetv. |
| SteamWorks       | [alliedmodders/SM-SteamWorks](https://github.com/alliedmodders/SM-SteamWorks) | Version 1.2.167 or later; older builds lack the `SteamWorksHTTPRequest` methodmap. |
| stvcameras       | sm-stv-cameras, not released yet                                              | Rewrites entities in the frames SourceTV holds back. Linux only.                   |
| tf2director      | [etf2l/sm-tf2-director](https://github.com/etf2l/sm-tf2-director)             | The director's logic for etf2l-director: cut policy and camera rigs. Linux only.   |
