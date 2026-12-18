# Cvars

## etf2l

| Name                 | Default | Min | Max | Description                                                    |
| -------------------- | ------- | --: | --: | -------------------------------------------------------------- |
| `sm_etf2l_log_level` | `info`  |     |     | Lowest level of ETF2L log lines: debug, info, warning or error |

## etf2l-api

| Name                      | Default                 | Min |  Max | Description                                                                                                                     |
| ------------------------- | ----------------------- | --: | ---: | ------------------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_api_cache_days` | `30`                    |   0 | 3650 | Days a stored answer of the ETF2L API is kept without being fetched again; 0 keeps everything                                   |
| `sm_etf2l_api_maxage`     | `3600`                  |   0 |      | Seconds a stored answer of the ETF2L API is used instead of asking again, for plugins that do not say themselves; 0 always asks |
| `sm_etf2l_api_timeout`    | `10`                    |   1 |  120 | Seconds to wait for an answer of the ETF2L API                                                                                  |
| *`sm_etf2l_api_url`*      | `https://api.etf2l.org` |     |      | Base URL of the ETF2L API; locked after server start                                                                            |

## etf2l-branding

| Name                                  | Default | Min | Max | Description                                                                                                            |
| ------------------------------------- | ------- | --: | --: | ---------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_branding_medals_visibility` | `0`     |   0 |   2 | Who is sent the medals: 0 SourceTV and Replay only, 1 also spectators, 2 everyone; admins editing them always see them |

## etf2l-configs

| Name                            | Default                                       | Min | Max | Description                                                                                                                                                                   |
| ------------------------------- | --------------------------------------------- | --: | --: | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_configs_autoload`     |                                               |     |     | 6v6 or 9v9: at every map start, load the ETF2L config of the map's mode in that format; empty: none                                                                           |
| `sm_etf2l_configs_interval`     | `3600`                                        |  60 |     | Seconds between two fetches of the repository                                                                                                                                 |
| `sm_etf2l_configs_maps`         | `0`                                           |   0 |   1 | 1: also keep the per-map configs (cp_badlands.cfg, ...), which run on every load of their map                                                                                 |
| `sm_etf2l_configs_release_only` | `1`                                           |   0 |   1 | 1: follow the newest release tag, 0: follow the repository's default branch                                                                                                   |
| *`sm_etf2l_configs_url`*        | `https://github.com/ETF2L/gameserver-configs` |     |     | The git repository with the ETF2L configs in its configs/ directory (https only); locked after the first config execution until the plugin is reloaded or the server restarts |

## etf2l-connect

| Name                                  | Default                                                                                              | Min | Max | Description                                                                                                                                                                                                         |
| ------------------------------------- | ---------------------------------------------------------------------------------------------------- | --: | --: | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_connect_direct_address`     |                                                                                                      |     |     | The server's direct address for !connect, !stv, status and the block message, an IP or host name with an optional port; empty to take the ip cvar or Steam's public IP with hostport                                |
| `sm_etf2l_connect_direct_show`        | `2`                                                                                                  |   0 |   2 | Show the direct address in !connect, !stv, the status summary and the SDR refusal message to players without access to sm_etf2l_connect_admin: 0 never, 1 always, 2 only on a server launched without -enablefakeip |
| `sm_etf2l_connect_password`           | `1`                                                                                                  |   0 |   1 | Include sv_password in the connect commands and steam links of !connect and !sdr_me, and tv_password in those of !stv                                                                                               |
| *`sm_etf2l_connect_sdr_address`*      |                                                                                                      |     |     | The server's fake SDR address, set by the plugin once Steam allocated it; read only, a value set by hand is put back                                                                                                |
| `sm_etf2l_connect_sdr_announce`       | `2`                                                                                                  |   0 |   2 | SDR clients in chat on connect: 0 not at all, 1 a line for admins, 2 the join line says via SDR for everyone                                                                                                        |
| `sm_etf2l_connect_sdr_block`          | `0`                                                                                                  |   0 |   1 | Refuse connections through SDR                                                                                                                                                                                      |
| `sm_etf2l_connect_sdr_block_immunity` |                                                                                                      |     |     | Admin flag letters, any of which lets an admin connect through SDR while blocked; empty refuses everyone at connect                                                                                                 |
| `sm_etf2l_connect_sdr_block_message`  | `This server does not accept connections through Steam Datagram Relay. Connect directly to {direct}` |     |     | Message a refused SDR client sees; {direct} becomes the server's direct address                                                                                                                                     |
| `sm_etf2l_connect_sdr_log`            | `1`                                                                                                  |   0 |   1 | Append (sdr "1") to the game log's connected and entered lines of SDR clients                                                                                                                                       |
| `sm_etf2l_connect_sdr_offer`          | `1`                                                                                                  |   0 |   1 | Allow !sdr_me, which offers a player to reconnect through SDR                                                                                                                                                       |
| `sm_etf2l_connect_sdr_offer_time`     | `30`                                                                                                 |   5 | 300 | Seconds the connect dialog of !sdr_me stays                                                                                                                                                                         |
| `sm_etf2l_connect_sdr_status`         | `2`                                                                                                  |   0 |   2 | SDR lines after the status output: 0 none, 1 server console and RCON only, 2 also clients (without client addresses)                                                                                                |
| `sm_etf2l_connect_stv`                | `1`                                                                                                  |   0 |   1 | Allow !stv, which shows the SourceTV connect commands through SDR and direct                                                                                                                                        |

## etf2l-demo-additions-client-cvars

| Name                                     | Default | Min | Max | Description                                                                    |
| ---------------------------------------- | ------- | --: | --: | ------------------------------------------------------------------------------ |
| `sm_etf2l_demoadd_client_cvars_interval` | `2.0`   | 0.5 | 600 | Seconds between two queries of one player; each asks for the next listed cvar. |
| `sm_etf2l_demoadd_client_cvars_timeout`  | `10.0`  |   1 | 120 | Seconds after which a query without an answer is written as unanswered.        |

## etf2l-demo-additions-hitscan

| Name                            | Default | Min | Max | Description                                                                                        |
| ------------------------------- | ------- | --: | --: | -------------------------------------------------------------------------------------------------- |
| `sm_etf2l_demoadd_hitscan_bots` | `0`     |   0 |   1 | 1 also writes the shots and hits of bots; their command fields are the bot's own and mean nothing. |

## etf2l-demo-additions-inputs

| Name                             | Default | Min | Max | Description                                                                                                                                                                                          |
| -------------------------------- | ------- | --: | --: | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_demoadd_inputs_angles` | `0`     |   0 |   1 | 1 writes every user command with its exact view angles, mouse movement, command number and tick count.<br>0 writes a user command only when its buttons, weapon switch, impulse or movement changed. |

## etf2l-demo-additions-networking

| Name                                      | Default | Min | Max | Description                                                                                                               |
| ----------------------------------------- | ------- | --: | --: | ------------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_demoadd_networking_include_sdr` | `1`     |   0 |   1 | 1 also writes the network values of players connected through Steam Datagram Relay, not only of those connected directly. |
| `sm_etf2l_demoadd_networking_interval`    | `1.0`   | 0.1 |  60 | Seconds between two samples of a player's network values.                                                                 |

## etf2l-director

| Name                               | Default | Min |   Max | Description                                                                                             |
| ---------------------------------- | ------- | --: | ----: | ------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_director_capture_push`   | `4`     |   0 |    12 | Attackers near the point that make an uncontested capture a forced shot; 0 forces every capture         |
| `sm_etf2l_director_capture_radius` | `700`   |   0 | 10000 | Units from a control point within which defenders and attackers count for a capture shot                |
| `sm_etf2l_director_enabled`        | `1`     |   0 |     1 | Direct SourceTV spectators                                                                              |
| `sm_etf2l_director_hold_margin`    | `1.0`   | 0.5 |     5 | Seconds beyond a shot's end the engine director is held off; must exceed the director interval          |
| `sm_etf2l_director_lead_time`      | `2.0`   |   0 |    10 | Seconds a shot is cut before the event it frames reaches spectators                                     |
| `sm_etf2l_director_map_cameras`    | `1`     |   0 |     1 | Use the map's observer point cameras for fixed shots; 0 computes every fixed camera                     |
| `sm_etf2l_director_max_shot`       | `10.0`  |   1 |    60 | Longest shot in seconds before the director reconsiders                                                 |
| `sm_etf2l_director_min_shot`       | `4.0`   | 0.5 |    30 | Shortest shot in seconds unless an event forces a cut                                                   |
| `sm_etf2l_director_planned_rigs`   | `1`     |   0 |     1 | Put rig shots on camera paths planned from the known future (needs stvcameras); 0 keeps the causal rigs |
| `sm_etf2l_director_preroll`        | `0.25`  | 0.1 |     1 | Seconds the director decides ahead of the broadcast, so the planned rigs are in place before a cut      |
| `sm_etf2l_director_rig_max_flight` | `4.0`   | 0.5 |    30 | Seconds a planned camera may fly within its shot before it jumps instead                                |

## etf2l-division

| Name                                    | Default | Min | Max | Description                                                                                                                                 |
| --------------------------------------- | ------- | --: | --: | ------------------------------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_division_announce`            | `1`     |   0 |   1 | Announce a player's team and division in chat when they connect                                                                             |
| `sm_etf2l_division_announce_adminsonly` | `0`     |   0 |   1 | Show the connect announcement to admins only                                                                                                |
| `sm_etf2l_division_enable`              | `1`     |   0 |   1 | Look up and show ETF2L divisions                                                                                                            |
| `sm_etf2l_division_maxage`              | `7`     |   1 |  31 | Days a player's stored answer is used before the ETF2L API is asked again                                                                   |
| `sm_etf2l_division_seasonsonly`         | `1`     |   0 |   1 | Judge a team by its newest season only; 0 counts cups too                                                                                   |
| `sm_etf2l_division_teamtype`            | `6v6`   |     |     | The team type to show, as the API names it: 6v6, Highlander, 2v2, 1v1; the home team's type of etf2l-team wins when it is 6v6 or Highlander |

## etf2l-maps

| Name                             | Default                          | Min |  Max | Description                                                                                                                                                                                                                                       |
| -------------------------------- | -------------------------------- | --: | ---: | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_maps_download`         | `1`                              |   0 |    1 | Download missing maps: from the menu, with sm_etf2l_maps download, and for sm_map and changelevel                                                                                                                                                 |
| `sm_etf2l_maps_download_maxsize` | `512`                            |   1 | 2047 | Largest map in megabytes to download, compressed and uncompressed                                                                                                                                                                                 |
| *`sm_etf2l_maps_download_url`*   | `https://fastdl.serveme.tf/maps` |     |      | The fast download directory maps are downloaded from, as <url>/<map>.bsp(.bz2); locked after the first config execution until the plugin is reloaded or the server restarts                                                                       |
| *`sm_etf2l_maps_fastdl_path`*    |                                  |     |      | Absolute path of a local fast download's maps directory, which every downloaded map is put into as well (as .bsp.bz2 with smarchive); empty for none; locked after the first config execution until the plugin is reloaded or the server restarts |
| `sm_etf2l_maps_maxage`           | `6`                              |   1 |  168 | Hours the etf2l-api plugin's stored answers are used before the ETF2L API is asked again                                                                                                                                                          |

## etf2l-pause

| Name                           | Default | Min | Max | Description                                                                                                                    |
| ------------------------------ | ------- | --: | --: | ------------------------------------------------------------------------------------------------------------------------------ |
| `sm_etf2l_pause_agree`         | `0`     |   0 |   1 | Whether a team without a pause left can pause a match when its opponents agree in a vote                                       |
| `sm_etf2l_pause_agree_min`     | `3`     |   1 |     | How many players of the other team must agree to such a pause (all of them when the team is smaller)                           |
| `sm_etf2l_pause_auto`          | `0`     |   0 |   1 | Whether a match is paused at once for a team whose player disconnected or is timing out                                        |
| `sm_etf2l_pause_auto_cooldown` | `60`    |   0 |     | Seconds after the unpause of a team's pause for a missing player in which it gets no automatic pause, 0 for none               |
| `sm_etf2l_pause_auto_limit`    | `-1`    |  -1 |     | How many times per map a match is paused automatically for a team, -1 for no limit                                             |
| `sm_etf2l_pause_countdown`     | `5`     |   0 |     | Seconds of the countdown before the game is unpaused, 0 unpauses at once                                                       |
| `sm_etf2l_pause_extra`         | `0`     |   0 |   1 | Whether one extra pause is there for the first team without a pause left, once a match has been played long enough on a map    |
| `sm_etf2l_pause_extra_after`   | `2700`  |   1 |     | Seconds a match must have been played on a map, pauses not counted, before the extra pause is available                        |
| `sm_etf2l_pause_extra_length`  | `300`   |   1 |     | Seconds the extra pause may last                                                                                               |
| `sm_etf2l_pause_freeze`        | `1`     |   0 |   1 | Whether players are frozen while the game is paused: 1 skips their simulation and user commands, 0 is the game's own behaviour |
| `sm_etf2l_pause_join`          | `1`     |   0 |   1 | Whether players can join while the game is paused (a joining player is sent one snapshot)                                      |
| `sm_etf2l_pause_length`        | `0`     |   0 |     | Seconds a single pause of a team may last in a match, 0 for no limit                                                           |
| `sm_etf2l_pause_length_total`  | `0`     |   0 |     | Seconds all pauses of a team may last combined per map, 0 for no limit                                                         |
| `sm_etf2l_pause_limit`         | `-1`    |  -1 |     | How many pauses per map a team has in a match, manual and automatic ones together, -1 for no limit                             |
| `sm_etf2l_pause_manual_limit`  | `-1`    |  -1 |     | How many times per map the players of a team may pause a match, -1 for no limit                                                |
| `sm_etf2l_pause_ready`         | `0`     |   0 |   1 | Whether a match is unpaused only after every player of both teams said to be ready                                             |

## etf2l-preflight

| Name                                  | Default | Min | Max | Description                                                                                                                                                                                                    |
| ------------------------------------- | ------- | --: | --: | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_preflight_check_afk`        | `1`     |   0 |   1 | 1: no player may be AFK (F2's afk plugin), 0: not checked                                                                                                                                                      |
| `sm_etf2l_preflight_check_configs`    | `1`     |   0 |   1 | 1: the ETF2L configs must be current and their values set (etf2l-configs), 0: not checked                                                                                                                      |
| `sm_etf2l_preflight_check_demo`       | `1`     |   0 |   1 | 1: every player must record a demo (ds_enable 2 or 3 and a recording that started), 0: not checked                                                                                                             |
| `sm_etf2l_preflight_check_plugins`    | `1`     |   0 |   1 | 1: the plugins of ETF2L's list etf2l_plugins.txt must run in the versions it asks for, 0: not checked                                                                                                          |
| `sm_etf2l_preflight_check_sourcetv`   | `1`     |   0 |   1 | 1: SourceTV must be on the server to record the match (etf2l-sourcetv), 0: not checked                                                                                                                         |
| `sm_etf2l_preflight_check_whitelist`  | `1`     |   0 |   1 | 1: the game must have loaded the item whitelist mp_tournament_whitelist names, 0: not checked                                                                                                                  |
| `sm_etf2l_preflight_demo_full_update` | `1`     |   0 |   1 | 1: a player's demo recording must be seen to start (a full update in the recording window), 0: ds_enable 2 or 3 is enough                                                                                      |
| `sm_etf2l_preflight_demo_window`      | `30`    |   1 |     | Seconds after a player's first move to spectator or first class choice on a map, and after mp_tournament turns 1, within which the client must ask for a full update, the sign that its demo recording started |
| `sm_etf2l_preflight_enforce`          | `0`     |   0 |   1 | 1: a failed check blocks the ready-up, 0: the failed checks are only announced                                                                                                                                 |

## etf2l-sourcetv

| Name                                | Default                     | Min | Max | Description                                                                                                                                                                             |
| ----------------------------------- | --------------------------- | --: | --: | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `sm_etf2l_sourcetv_compress`        | `0`                         |   0 |   1 | Compress a demo after its upload (needs the smarchive extension).                                                                                                                       |
| `sm_etf2l_sourcetv_compress_format` | `bzip2`                     |     |     | Format of the compression: bzip2 (.dem.bz2), gzip (.dem.gz), xz (.dem.xz), zstd (.dem.zst), lz4 (.dem.lz4) or brotli (.dem.br).                                                         |
| `sm_etf2l_sourcetv_compress_keep`   | `0`                         |   0 |   1 | Keep the .dem next to its compressed demo.                                                                                                                                              |
| `sm_etf2l_sourcetv_compress_level`  | `9`                         |   0 |  22 | Level of the compression, clamped to the format's range: bzip2 and gzip 1 to 9, xz 0 to 9, zstd 1 to 22, lz4 1 to 12, brotli 0 to 11.                                                   |
| `sm_etf2l_sourcetv_count_viewers`   | `1`                         |   0 |   1 | Hold back a changelevel only while someone watches SourceTV (a relay counts as a viewer).<br>Needs the SourceTV Manager extension; without it the changelevel is always held back.      |
| `sm_etf2l_sourcetv_demostf_apikey`  |                             |     |     | API key for demos.tf.                                                                                                                                                                   |
| `sm_etf2l_sourcetv_demostf_url`     | `https://demos.tf`          |     |     | Base URL of demos.tf.                                                                                                                                                                   |
| `sm_etf2l_sourcetv_filename`        | `match-#Y#m#d-#H#M#S-#map`  |     |     | Name of match demos, without .dem.<br>Placeholders: #Y year, #m month, #d day, #H hour, #M minute, #S second, #map map, #red and #blue team names.                                      |
| `sm_etf2l_sourcetv_fix_slot`        | `1`                         |   0 |   1 | Reload the map of an empty server when tv_enable turns on, so the SourceTV bot joins.                                                                                                   |
| `sm_etf2l_sourcetv_list_max`        | `20`                        |   1 |     | Demos the list and the menus show.                                                                                                                                                      |
| `sm_etf2l_sourcetv_manual_filename` | `manual-#Y#m#d-#H#M#S-#map` |     |     | Name of manual demos, without .dem. Placeholders as in sm_etf2l_sourcetv_filename.                                                                                                      |
| `sm_etf2l_sourcetv_min_footage`     | `60`                        |   0 |     | Seconds of footage a demo of a reset match must have to be kept.                                                                                                                        |
| `sm_etf2l_sourcetv_min_rounds`      | `1`                         |   0 |     | Rounds a match ended midgame must have played to be uploaded.                                                                                                                           |
| `sm_etf2l_sourcetv_path`            | `demos`                     |     |     | Directory of the demos, relative to the game directory.<br>Takes the placeholders of sm_etf2l_sourcetv_filename, but not in its first directory.                                        |
| `sm_etf2l_sourcetv_rewrite_timeout` | `30`                        |   0 |     | Seconds an upload or the deletion of a discarded demo waits for demoadddata's rewrite of the stopped demo (which puts events in), then goes on with the demo as it is; 0 does not wait. |
| `sm_etf2l_sourcetv_stop_delay`      | `5`                         |   0 |     | Seconds the recording goes on after game over.                                                                                                                                          |
| `sm_etf2l_sourcetv_upload_delay`    | `3`                         |   0 |     | Seconds between the end of a recording and its upload.                                                                                                                                  |
| `sm_etf2l_sourcetv_upload_timeout`  | `300`                       |   1 |     | Seconds an upload may take in total.                                                                                                                                                    |
| `sm_etf2l_sourcetv_wait_mapchange`  | `1`                         |   0 |   1 | Hold back a changelevel during or after a match until SourceTV's viewers saw the end.<br>Forces tv_delaymapchange_protect to 0 while on.                                                |

## etf2l-team

| Name                              | Default | Min | Max | Description                                                                                         |
| --------------------------------- | ------- | --: | --: | --------------------------------------------------------------------------------------------------- |
| *`sm_etf2l_team_admins_enable`*   | `1`     |   0 |   1 | Give the members of the team admin rights by their role; locked after server start                  |
| *`sm_etf2l_team_buddy_flags`*     | `n`     |     |     | Admin flags a team buddy gets; locked after server start                                            |
| *`sm_etf2l_team_buddy_group`*     |         |     |     | Admin group from admin_groups.cfg a team buddy inherits, empty for none; locked after server start  |
| *`sm_etf2l_team_buddy_immunity`*  | `10`    |   0 |  99 | Immunity level of a team buddy; locked after server start                                           |
| *`sm_etf2l_team_coach_flags`*     | `n`     |     |     | Admin flags a team coach gets; locked after server start                                            |
| *`sm_etf2l_team_coach_group`*     |         |     |     | Admin group from admin_groups.cfg a team coach inherits, empty for none; locked after server start  |
| *`sm_etf2l_team_coach_immunity`*  | `10`    |   0 |  99 | Immunity level of a team coach; locked after server start                                           |
| *`sm_etf2l_team_deputy_flags`*    | `z`     |     |     | Admin flags a team deputy gets; locked after server start                                           |
| *`sm_etf2l_team_deputy_group`*    |         |     |     | Admin group from admin_groups.cfg a team deputy inherits, empty for none; locked after server start |
| *`sm_etf2l_team_deputy_immunity`* | `50`    |   0 |  99 | Immunity level of a team deputy; locked after server start                                          |
| *`sm_etf2l_team_id`*              |         |     |     | ETF2L team id of the team this server is for, empty for none; locked after server start             |
| *`sm_etf2l_team_leader_flags`*    | `z`     |     |     | Admin flags a team leader gets; locked after server start                                           |
| *`sm_etf2l_team_leader_group`*    |         |     |     | Admin group from admin_groups.cfg a team leader inherits, empty for none; locked after server start |
| *`sm_etf2l_team_leader_immunity`* | `99`    |   0 |  99 | Immunity level of a team leader; locked after server start                                          |
| *`sm_etf2l_team_member_flags`*    | `n`     |     |     | Admin flags a team member gets; locked after server start                                           |
| *`sm_etf2l_team_member_group`*    |         |     |     | Admin group from admin_groups.cfg a team member inherits, empty for none; locked after server start |
| *`sm_etf2l_team_member_immunity`* | `10`    |   0 |  99 | Immunity level of a team member; locked after server start                                          |

## etf2l-tournament-state

| Name                                        | Default  | Min | Max | Description                                                                               |
| ------------------------------------------- | -------- | --: | --: | ----------------------------------------------------------------------------------------- |
| `sm_etf2l_tournament_state_score_ctf`       | `game`   |     |     | What the score of a ctf match counts: game (the flag captures) or rounds                  |
| `sm_etf2l_tournament_state_score_other`     | `game`   |     |     | What the score of any other match counts: game (the round wins) or rounds                 |
| `sm_etf2l_tournament_state_score_stopwatch` | `rounds` |     |     | What the score of a stopwatch match counts: game (the captures) or rounds (the pairs won) |
