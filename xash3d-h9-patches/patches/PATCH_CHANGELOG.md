# Patch changelog -- required reading and required editing

**Any agent or session that adds, edits, regenerates, splits, merges, or
removes a `.patch` file in this folder MUST add a dated entry to the log at
the bottom of this file in the same turn, before considering that work done.**
Not a suggestion -- this file exists because skipping it already broke a real
build. See 2026-10-23 below for exactly what that looked like.

## Why this file exists

`xash3d-h9-patches\xash.bat` re-verifies every patch here against the live
`xash3d-fwgs` source on **every build** (its `:patch` subroutine): it tries
`git apply --reverse --check`, and if that succeeds the patch is "in place"
and gets skipped; if it fails, it tries a forward `git apply` instead and
**stops the entire build** if that also fails.

That means a patch file only has to be *technically correct* once: the moment
its content drifts from reality -- another patch gets inserted before it in
the chain and shifts its line numbers, the file it touches gets rewritten by
a *different*, already-committed change on the `h9` branch, or someone hand-
edits the live source without regenerating the matching `.patch` -- it fails
silently (no error) **until the next full rebuild**, which then breaks for
whoever runs it, with no clue which of the 10+ patches is actually stale.
Reading this log before touching a patch, and writing an entry after, is the
only thing that keeps that lag from turning into exactly this.

Two different kinds of "patch" exist in this project and this file is only
about the first kind:
- **Tracked `.patch` files in this folder** -- re-verified on every build as
  described above. This log covers these.
- **Already-committed changes on the `h9` branch** (`git log --oneline` in
  `xash3d-fwgs`, e.g. `engine-h9-spraywad.patch`, `engine-h9-cloak.patch`'s
  own commit) -- baked into the branch, never re-verified by `xash.bat`,
  and a legitimate way for an earlier session's patch to become permanent.
  `git log` is the source of truth for these, not this file. But a *tracked*
  patch generated before one of these commits landed can go stale against it
  without anyone touching the tracked patch at all -- that is exactly what
  happened to `engine-h9-spraypicker.patch` below.

## Current patches, in `xash.bat` apply order

| # | Patch | Files | Purpose |
|---|-------|-------|---------|
| 1 | `engine-library_suffix.patch` | `3rdparty/library_suffix` | webassembly patch, library suffix part |
| 2 | `engine.patch` | engine-wide | webassembly patch, engine part |
| 3 | `engine-mainui.patch` | `3rdparty/mainui` | webassembly patch, mainui part |
| 4 | `freevgui.patch` | `3rdparty/freevgui` | upstream freevgui |
| 5 | `freevgui-h9-scheme.patch` | `3rdparty/freevgui` | H9's VGUI color scheme |
| 5a | `freevgui-h9-fonts.patch` | `3rdparty/freevgui` (`platform/win32/font.cpp`) | the game's own fonts: `<game>\resource\fonts\*.ttf/.otf` registered privately, `fonts.txt` there mapping requested faces onto them (docs/CUSTOM_FONT.txt) |
| 6 | `engine-h9-cloak.patch` | `cl_frame.c`, `cl_main.c`, `cl_view.c`, `client.h` | server-side cloak shown on your own model |
| 7 | `engine-h9-cmdbuf.patch` | `cmd.c` | command buffer holding H9's configs |
| 8 | `engine-h9-chatmouse.patch` | `input.c` | mouse-look stays on while typing in chat |
| 9 | `engine-h9-suddendeath.patch` | `server.h`, `sv_main.c`, `sv_phys.c`, `gl_rmain.c` | sudden-death fog: `h9_fog_*` server cvars into `movevars.fog_settings`, read back client-side |
| 10 | `engine-h9-xray.patch` | `gl_studio.c` | renderfx 64: sudden death's glow shells drawn through walls |
| 11 | `engine-h9-sprguard.patch` | `cl_sprite.c`, `dll_int/cl_game.c` | sprite query family answers 0 on a bad/unloaded HSPRITE instead of crashing |
| 12 | `engine-h9-spraypicker.patch` | `cl_main.c` (`CL_CreateResourceList`) | the bitmap picked from `ts\logos` is remapped into the player's own `tempdecal.wad`, sent under every protocol |
| 13 | `engine-h9-spraycmd.patch` | `cl_main.c` (new `CL_Spray_f`, registered in `CL_InitLocal`) | the `spray` console command: list/equip/unequip from the `ts\logos` shelf. **Applies after #12** -- its hunks assume spraypicker's `CL_CreateResourceList` rewrite already shifted the file |
| 14 | `mainui-h9-gamestartup.patch` | `3rdparty/mainui/BaseMenu.cpp` | menu startup behavior |
| 15 | `engine-h9-userid.patch` | `cl_main.c`, `client.h`, `identification.c` | `cl_h9_userid`: a plain, regenerable client id, salted per destination server via `ID_GetMD5ForAddressEx`, sent as userinfo key `h9_clientid`. **Applies after #12/#13** -- its `CL_InitLocal` registration hunk and connect-packet hunk are numbered against the file state *after* spraypicker+spraycmd. See `docs\CUSTOM_XASH_USERID.txt` |
| 16 | `engine-h9-presence.patch` | `cl_main.c`, `client.h`, `host.c`, `game_launch\game.rc`, `cl_presence.c` (new), `game_launch\havoc9.ico` (new, binary) | Discord Rich Presence: `CL_Presence_Init/Frame/Shutdown/ServerReply`, the exe icon swap to `havoc9.ico`. **Applies after #15** -- its `CL_InitLocal` registration hunk is numbered against the file state *after* userid's own registration line exists. See `docs\RICH_PRESENCE.txt`. Since 2026-11-05 also the modes' names for every build (`CL_H9_ModeName`, `CL_H9_ServerMode`, `CL_H9_StampServerMode`, built into the browser build too) and the stamp of an Xash server's reply with its `mode` for the server browser (`CL_ParseStatusMessage`) |
| 17 | `mainui-h9-sprayui.patch` | `3rdparty\mainui\menus\PlayerSetup.cpp` | Customize screen's logo picker: `Reload()` now chains up so it resyncs with console-side `spray`/`spray off`; `WriteNewLogo()` saves a colored pick back to the shelf file itself (`logos\<name>.<ext>`) instead of a now-unread `remapped.*`; a synthetic `none` row lets a player keep a hand-dropped `tempdecal.wad` as-is, visible and selectable instead of only an incidental, non-durable display fallback. Independent of `mainui-h9-gamestartup.patch` -- different function, no ordering dependency between the two |
| 17a | `mainui-h9-hover.patch` | `3rdparty/mainui/BaseMenu.cpp` | a hover sound: `uiSounds[SND_MOVE]` names `media/launch_move1.wav` |
| 18 | `engine-h9-autoconfig.patch` | `sv_main.c` (`SV_Init`), `sv_init.c` (`SV_ActivateServer`) | `h9_autoconfig` (default on): a second, independent per-map cfg lookup in its own `mapconfigs/<mapname>.cfg` folder, separate from the existing mapper-facing `maps/<mapname>_load.cfg` convention. The exec is queued right after `pfnServerActivate`, so the cfg runs after Metamod/AMXX plugins register their cvars and run their own configs, and overrides them. Server-host-facing, same audience as `engine-h9-userid.patch`. Independent of every other patch in this list -- no ordering dependency |
| 19 | `engine-h9-deltabits.patch` | `net_encode.c` (`Delta_ParseField`, new `Delta_H9WidenIndexField`) | widens `delta.lst`'s model-index fields (`viewmodel`, `modelindex`, `weaponmodel`) to `MAX_MODEL_BITS` and entity-index fields (`aiment`, `event_t.entindex`, `entity_state_t.skin`) to `MAX_ENTITY_BITS` (+1 when signed), `owner` to `MAX_CLIENT_BITS + 1`, when the local `delta.lst` is parsed. The server sends its tables to clients, so clients follow. Never touches `Delta_ParseTableField`: a client must use exactly the widths the server sends. Independent of every other patch -- no ordering dependency |
| 20 | `engine-h9-concolor.patch` | `dll_int/cl_game.c` | `pfnDrawConsoleString`: a string with no colour set is drawn in con_color (GoldSrc's way), so every chat line is, not white |
| 21 | `engine-h9-consolemusic.patch` | `sound/s_stream.c` | the main menu's music plays on while the console is open over the menu |
| 22 | `engine-h9-chatinput.patch` | `dll_int/cl_game.c`, `console.c` | the say: line under the chat lines, not at the top left; `h9_chatmax` (0), how many bytes it takes |
| 23 | `engine-h9-bigworld.patch` | `server/sv_init.c` | big-world coordinates on for a map past +/-4096 |
| 24 | `engine-h9-websound.patch` | `sound/s_main.c` (`S_UpdateChannels`, `S_ClearBuffer`), `platform/platform.h`, `platform/sdl2/s_sdl2.c` | the browser build only (`#if XASH_EMSCRIPTEN`): the mixer skips the time a long frame already played instead of painting into it, and mixes at least 0.2 s ahead whatever `_snd_mixahead` says; its output is played by the page's AudioWorklet on a thread of its own (`Module.audio`), SDL's device the fallback. The Windows build compiles as before |
| 25 | `engine-h9-cvarresync.patch` | `common/cvar.c` (`Cvar_SanitizeAndSet`) | setting a cvar to the string it already holds reads its value from that string again, as GoldSrc does, so a value the client DLL wrote directly (the HL SDK camera's `cam_idealpitch`/`cam_idealyaw`/`cam_idealdist`, `cam_snapto`) can be set back. Independent of every other patch -- no other patch touches `cvar.c` |
| 26 | `engine-h9-webmenu.patch` | `client/avi/avi_ffmpeg.c` (a new `#elif XASH_EMSCRIPTEN` branch), `common/system.c` (`Sys_Quit`), `platform/sdl2/vid_sdl2.c` (`Platform_Minimize_f`) | the browser build only: the main menu's background video (the CIN_MENUBG work) decoded by the page (`Module.video`, client.js) and drawn through the same `GL_UpdateTexture`/`R_DrawStretchPic` calls as the FFmpeg branch; `Sys_Quit` stops the frames and tells the page (`Module.callbacks.gameQuit`, with whether an error ended it) instead of longjmp-ing to a jump buffer the browser build never set; `minimize` asks the page (`Module.callbacks.gameMinimize`). The FFmpeg branch and the Windows build are untouched. Independent of every other patch -- no other patch touches these files |
| 27 | `engine-h9-phsbudget.patch` | `common/mod_bmodel.c` (`Mod_CalcPHS`) | no PHS for a world whose PHS would take more than 192 MB (New Byzantium's 46,744 leaves: 521 MB, which froze a 32-bit listen server or ran it out of memory while the map loaded), or whose rows would take more than 8 GB of merging (a later New Byzantium build, draft vis, 60% of its leaves seen from the average leaf: about 1,300 GB, hours of a frozen load); sounds and PAS messages then reach every player, by `Mod_FatPVS`'s own fallback. Below the budget the compressed PHS is sized in a first pass and allocated once instead of reallocated for every row. Independent of every other patch -- no other patch touches `mod_bmodel.c` |
| 28 | `engine-h9-motd.patch` | `client/cl_motd.c` and `client/cl_motd.h` (new), `cl_main.c` (`CL_ClearState`, `CL_Disconnect`, `Host_ClientFrame`, `CL_Init`, `CL_Shutdown`, an include), `cl_view.c` (`V_PostRender`), `parse/cl_parse.c` (`CL_ParseUserMessage`), `input/in_keys.c` (`Key_Event`), `input/input.c` (`IN_MouseEvent`, `IN_Commands`, `IN_ActivateMouse`), `common/http/net_http_xash.c` (`HTTP_GetToMemoryEx`, a public-address check in `HTTP_FileResolveNS`, a CA check before TLS), `common/http/net_http_tls.c`/`.h` (`HTTP_TlsVerifies`), `common/net_ws.h` (and `HTTP_MemoryStatus`, the status a memory request's answer had, for its callback) | the splash MOTD: the engine takes the `H9Motd` user message `h9_motd.sma` sends, holds TS's `MOTD` text while the splash loads, shows a server's picture (fetched over https, capped at 2 MB and 2048 px a side) or a web page, shown inside the panel through `h9webview.dll` (xash3d-h9-patches\webview, Microsoft Edge WebView2, loaded by the engine when it is there), with the page's picture or text and OPEN PAGE (system browser after a confirmation showing the address, on a click only) when the page cannot be shown; and it hands the text to the client library when the splash fails; in the browser build `Module.motd` (client.js) shows it and answers with `h9_motd_result`. `cl_h9_motd 0` turns it off; `cl_h9_motd_wine` lets Wine and Proton show pages. **Applies after the whole chain**: its `cl_main.c` include hunk sits after `client.h`, clear of the context of `engine.patch`'s `msr_webauth.h` hunk (an include placed right after `msr_webauth.h` broke that patch's reverse check), and its other hunks are clear of cloak/userid/presence's. It also carries the engine's panel kit and registry (`cl_motd.h`: the `H9UI_*` drawing calls, `H9UI_AddPanel`), which #29's prompt registers with, and keeps the server's name from TS's own `ServerName` message (`H9UI_ServerName`). See `docs\H9_MOTD.txt` |
| 29 | `engine-h9-travel.patch` | `client/cl_travel.c` (new), `client.h` (the `CL_Travel_Init` prototype, after `SCR_DrawNetGraph`'s), `cl_main.c` (`CL_Init`, right after `VID_Init`) | `h9_travel <a.b.c.d:port> [name]`: a server's offer to send the player to another server (h9_community.sma's portals), which the engine shows as its own YES/NO prompt and only the player can accept; the connect then runs from the engine's command buffer. IPv4 only, no loopback/private/CGNAT/link-local address unless the current server is on one, never multicast or reserved; one offer at a time, 10 s between offers, 4 offers per server in 120 s; `cl_h9_travel` (default 1) and the userinfo key `_h9travel` that tells servers it is there. In the browser build the page (`Module.travel`, client.js) says which addresses its relay reaches. **Applies after #28**: it registers its prompt with #28's panel registry and draws with its kit (`cl_motd.h`), and never touches `cl_motd.c`/`.h` (a later patch changing #28's new files would break #28's reverse check). See `docs\H9_COMMUNITIES.txt` section 9 |
| 30 | `engine-h9-slots128.patch` | `common/xash3d_types.h`, `common/protocol.h`, `common/net_buffer.c` (`svc_strings`), `common/net_encode.c` (new `Delta_H9SlotField`, called at the end of `Delta_ParseField`), `server/server.h`, `server/sv_client.c` (`SV_ConnectClient`, `SV_FullClientUpdate`, the voice routing), `server/sv_frame.c` (`SV_EmitPings`), `server/sv_game.c` (`pfnVoice_Get/SetClientListening`), `server/sv_init.c` (`SV_InitGame`), `client/parse/cl_parse.c` (`CL_UpdateUserinfo`, `CL_UpdateUserPings`, the svc switch), `client/cl_main.c` (the connect packet's `ext`) | built for 128 player slots: `MAX_CLIENT_BITS` 7 (`MAX_CLIENTS` 128), so `maxplayers` goes to 128. A server of 32 slots or fewer sends exactly what it did: `svc_updateuserinfo` and `svc_pings` keep their 5-bit slot (`MAX_CLIENT_BITS_LEGACY`), which GoldSrc's pings also need on the client. A server of more sends `svc_h9updateuserinfo` (54) and `svc_h9pings` (55), the same messages with the slot as a byte; widens the delta fields that hold a player slot (`owner`, `clientdata_t.iuser2`) to 8 bits; keeps a packet entity ring of half the entities a frame (170 MiB at 64 slots instead of 340); and refuses a client that does not set `NET_EXT_H9_SLOTS128` (bit 24 of the connect `ext`) with a message naming havoc9.org/downloads. The voice listeners are a bit array over every slot (one `uint` aliased slot 33 onto slot 1). `MAX_GOLDSRC_EDICTS` stays sized for 32. **Applies after the whole chain**: `net_encode.c`'s slot step is its own function, clear of #19's hunks; at 32 slots or fewer it narrows #19's `owner` (`MAX_CLIENT_BITS + 1`, 8 bits now) back to 6. See `docs\PLAYER_LIMIT_128.txt` |
| 31 | `mainui-h9-slots128.patch` | `3rdparty/mainui/sdk_includes/common/xash3d_types.h` | the menu's copy of `MAX_CLIENT_BITS`: Create Game takes up to 128 players. Independent of the other mainui patches |
| 32 | `engine-h9-idproof.patch` | `client/cl_idproof.c` (new), `client.h` (a `CL_H9Id_Init` section after `cl_qparse.c`'s), `cl_main.c` (`CL_Init`, right after `CL_LoadProgs`) | the presence ID proof's client half (docs/H9_PRESENCE.txt section 8): the device id in `device_id.ini`, the userinfo key `_h9idv`, and `h9_idchallenge` answered with HMAC-SHA256 keyed with `cl_h9_userid` |
| 33 | `engine-h9-avatars.patch` | `client/cl_avatar.c` (new), `client.h` (a `CL_Avatar_*` section before `cl_efrag.c`'s), `cl_main.c` (the end of `CL_Init`), `parse/cl_parse.c` (`CL_ParseUserMessage`, after `ScreenFade`) | players' havoc9.org pictures on the scoreboard: `H9Avatar` (slot, account, version), fetched from havoc9.org only (or the local test site `cl_h9_site` names), cached in `downloads/h9avatars` under the site's name, handed to client.dll's `HUD_H9Avatar`; a picture that could not be fetched is asked for again (15 s, 60 s, 5 min, then every 10 min, while a slot names it; one not there or no use, 10 min), each failure one console line, and at once on a new `H9Avatar` or another `cl_h9_site` (an H9UI panel's Frame does the asking again); `h9_profile <slot>` opens the slot's account's havoc9.org profile in the web browser (the scoreboard's double-click), the account `H9Account` (slot, account; `CL_ParseUserMessage` takes it after `H9Avatar`, prototype `CL_Avatar_Account` in `client.h`) names, else `H9Avatar`'s. **Applies after #32** (its `CL_Init` line follows #32's) |
| 34 | `engine-h9-shellwhite.patch` | `ref/gl/gl_studio.c` (`R_StudioSetupSkin`) | the glow shell's pass binds `tr.whiteTexture` when the chrome sprite (`sprites/shellchrome.spr`, `cl_sprite_shell`) is not loaded, so the shell is its rendercolor alone and not the model's last skin. Covers the engine's own glow shell, #10's x-ray and The Specialists' client renderer, which all draw the shell through `R_StudioDrawPoints`. Independent of every other patch: its hunk is clear of `engine.patch`'s and #10's in the same file |
| 35 | `engine-h9-consoleoverlay.patch` | `client/console.c` (`Con_DrawNotify`, `Con_Init`) | `con_shownotify` (default 0): the console's last few lines are not drawn over the game; the console history is unchanged, and `con_shownotify 1` restores the overlay. The chat/say line in the same function still draws. **Applies after the whole chain** -- its context is the post-`engine-h9-chatinput.patch` `Con_DrawNotify` and `Con_Init`. No other patch after chatinput touches `console.c`. |
| 36 | `engine-h9-webquit.patch` | `common/cmd.c` (`Cbuf_AddTextToBuffer`, `Cmd_ExecuteStringWithPrivilegeCheck`) | the browser build only (`#if XASH_EMSCRIPTEN`): once the host has shut down (`host.shutdown_issued`), no command text is queued and no command runs. `Sys_Quit` (#26) leaves the module loaded for the page, and client.js still called `Cmd_ExecuteString("disconnect")` from its pagehide handler after quitting; tokenizing then freed the previous command's arguments a second time (`Mem_FreeBlockSmall: not allocated or double freed`, cmd.c `Cmd_TokenizeString`), because `Host_ShutdownWithReason` had already freed `host.mempool`. The Windows build compiles as before. Its hunks sit at the top of both functions, clear of the context of `engine.patch`'s two `cmd.c` hunks (which end on the first line of `Cbuf_AddText`'s and `Cmd_ExecuteString`'s bodies) and of #7's (the queue size at the top of the file) |
| 37 | `engine-h9-typing.patch` | `client/input/in_keys.c` (`Key_SetKeyDest`, new `Key_H9TypingServer`, `Key_H9Typing` and `Key_H9TypingFrame` above it), `client/input/input.c` (`Host_InputFrame` calls `Key_H9TypingFrame`) | the client command `h9_typing 1` when the chat line (`key_message`) opens and `h9_typing 0` when it closes, sent or not, every time, and `h9_typing 1` again every 2 seconds while the line stays open, to a server whose game registered the `H9Typing` user message (ts_floatchat.sma's bubble); any other server is told nothing. `messagemode`/`messagemode2` are the engine's own client commands and never reach the server, on GoldSrc or Xash. **Applies after the whole chain**; #28 also touches `in_keys.c` (`Key_Event`), clear of this hunk |
| 38 | `engine-h9-brushshell.patch` | `ref/gl/gl_rsurf.c` (`R_DrawBrushModel`, new `R_DrawBrushShell` above it) | `kRenderFxGlowShell` on a brush entity: its faces drawn once more after its own pass, pushed out 1 + renderamt/128 units along each face's plane, through the chrome sprite (white without it, as #34 does for models), additive, in its rendercolor. GoldSrc and Xash draw the glow shell on studio models only; ts_matchmode sends its siege objectives (func_wall) this per viewer. Independent of every other patch -- no other patch touches `gl_rsurf.c` |
| 39 | `engine-h9-serverfog.patch` | `ref/gl/gl_rmain.c` (new `R_FogAllowed`, `R_AllowFog`, `R_DrawFog`), `ref/gl/gl_draw.c` (`R_Set2DMode`), `ref/gl/gl_local.h` (its prototype after `R_DrawFog`'s) | the server's movevars fog (#9's sudden-death bog) is drawn whatever `gl_fog` says: The Specialists' client.dll registers a `gl_fog` of its own (default 0, its switch for a map's `ts_fog`) and `Cvar_Get` gives the existing engine cvar that default, so the engine's fog switch is 0 whenever no config sets it back. `gl_fog` still governs water fog and a map's `ts_fog` (TriAPI). Independent of every other patch: its hunks are clear of #9's `R_CheckFog` hunk and of `engine.patch`'s `gl_local.h` hunks |
| 40 | `engine-h9-listen.patch` | `client/cl_h9listen.c` (new), `client.h` (a `CL_H9Listen_Init` section before `cl_pmove.c`'s), `cl_main.c` (`CL_InitLocal`, after `cl_fixtimerate`) | a listen server's own player in presence (docs/H9_PRESENCE.txt section 8a): `h9_idlisten <a.b.c.d:port> [<nonce>]`, answered only over loopback, salts `h9_clientid` with the address the listen server reports as (sent with `CL_UpdateInfo`) and, with a nonce, answers the ID proof with S = that address; the userinfo key `_h9idl` says the game has it. Builds `cl_idproof.c`'s hashing into its own file (`H9_IDPROOF_SELFTEST`) rather than touching #32. **Applies after the whole chain**; its hunks are clear of every other patch's (`cl_main.c` and `client.h` are touched by many, none within three lines of these) |
| 41 | `engine-h9-reliableburst.patch` | `server/sv_frame.c` (`SV_UpdateUserInfo`, new `SV_BroadcastReliable` after it, `SV_UpdateToReliableMessages`), `server/sv_client.c` (`SV_DropClient`'s notification), `server/server.h` (the prototype after `SV_FullClientUpdate`'s) | a userinfo update enters `sv.reliable_datagram` only whole (written apart first; the room check counts the ~24 bytes around the userinfo, not 6), else it waits a frame with `FCL_RESEND_USERINFO` set; a dropped player's update spills into each client's own reliable stream when the shared buffer is full; an overflowed `sv.reliable_datagram` is dropped (and every spawned player's userinfo resent) rather than copied out cut off. **Applies after the whole chain**; #33 (slots128) touches `SV_FullClientUpdate` and `sv_frame.c`'s pings, not these lines |
| 42 | `engine-h9-link.patch` | `client/cl_h9link.c` (new), `client.h` (a `CL_H9Link_Init` section after `cl_remap.c`'s), `cl_main.c` (the end of `CL_InitLocal`, after `cl_list_messages`) | this game's id in `user_id.ini` sealed for the Windows user with DPAPI (`CryptProtectData`, crypt32 loaded at run time, an entropy of its own), read by the engine itself; `cl_h9_userid` loses `FCVAR_ARCHIVE` and gains `FCVAR_READ_ONLY` at run time (#15's definition line is untouched), so config.cfg no longer keeps it and no config sets it; a plain `id=` line (older builds, `enter_userid.cmd`) is sealed on load and `user_id.ini.bak` deleted. `h9_link [open|cancel]`: a device code from h9web (`GET /api/link/start`, `/poll`), the account's player id and a link token sealed on approval, `h9_clientid` salted again while connected; `h9_unlink` (privileged); a linked game asks `GET /api/link/status` once a start, and in a game again a few seconds into each map and every 5 minutes, and unlinks when h9web says so. The link belongs to the site that made it (`site=` in the record, always canonical): the status check asks that site only, while `cl_h9_site` points to it, only its answer unlinks, and `h9_unlink` tells it. `cl_h9_site` is read leniently (no scheme, a trailing slash) and said in the console. A record with an id and no link asks the site to adopt it (`/api/link/adopt`, the ID proof with S = `h9link-adopt`). Cvars `_h9lnk` (userinfo), `_h9link_account`, `_h9link_flow`, `_h9link_code`, `_h9link_text`, `_h9link_site` for the menu; an in-game panel in #28's registry. Windows only, never the browser build. **Applies after the whole chain**; its hunks are clear of every other patch's |
| 42a | `engine-h9-userinfo.patch` | `server/server.h`, `server/sv_client.c`, `server/sv_game.c` | the server half of the long userinfo: `sv_client_t.userinfo` is `H9_MAX_USERINFO`, four times `MAX_INFO_STRING` (1024; twice before 2026-12-21), and `pfnSetClientKeyValue` writes a player's own buffer at that size. At 256 bytes FWGS's `Info_SetValueForKey` removes the key it is writing and saves nothing, which cost a human his `team` infokey on the respawn after joining (TS keeps the team there, and a long team name overran it) and landed him on the emptiest team. The client half is #59 |
| 43 | `mainui-h9-link.patch` | `3rdparty/mainui/menus/Main.cpp` (new `CMenuH9LinkDialog` and `CMenuH9LinkButton` above `CMenuMain`, `H9LinkCb`, two members, the end of `_Init`) | Link your Account / Unlink your Account in the main menu's column directly below Change Game, above Quit (`H9LinkPlace`, after `VidInit`), with the scoreboard's chain beside it (`gfx/vgui/h9_link.tga` green, `h9_unlink.tga` red), all read from #42's cvars: no network call. Hidden in an engine without `_h9lnk`; compiled out of the browser build (`__EMSCRIPTEN__`). Clear of `engine-mainui.patch`'s `VidInit` hunks |
| 44 | `mainui-h9-default64.patch` | `3rdparty/mainui/menus/CreateGame.cpp` (`maxClients.onCvarGet`) | Create Game's Max players starts at 64 (for a `maxplayers` of 1 or less). Made against HEAD's `"16"`, so it carries the untracked `"16"` -> `"32"` hand-edit that sat in the working tree before it. Independent of every other patch |
| 45 | `engine-h9-serverinfo.patch` | `server/sv_client.c` (`SV_Info`), `client/cl_main.c` (`CL_ParseGoldSrcStatusMessage`) | the server's info reply names its bots (`bots`, a line that sat in the working tree in no patch) and says `auth` 1 while the cvar `h9_require_account` (h9_presence's) is 1; a GoldSrc server's A2S_INFO, whose player count holds the bots, reaches mainui with `numcl` the people alone and `bots` apart. Since 2026-11-05 the info reply also carries `desc`, the game description (cut to 31), and a GoldSrc reply's description names the `mode` key mainui is given (`CL_H9_ServerMode`, #16's). **Applies after the whole chain**; clear of #30's and #41's `sv_client.c` hunks. Needs #16 for `CL_H9_ServerMode` |
| 46 | `mainui-h9-browser.patch` | `3rdparty/mainui/menus/ServerBrowser.cpp` | the server browser shows "humans/max (+N bots)", counts a server with bots on it as not empty and its bots against its slots, sorts people then bots, and draws `gfx/shell/h9_account` (the overlay's, an H9 original) in a new image column beside the lock for a server whose info says `auth` 1. Regenerated 2026-11-04 with the server browser's chain column (`COLUMN_CHAIN`, after the favourite column): `gfx/vgui/h9_link.tga`, green, for a server havoc9.org names ok or rp, and `gfx/vgui/h9_unlink.tga`, red and broken, for any other once the list was read; no chain before that, on a LAN list, or on an engine without `_h9srv_gen` (`engine-h9-serverauth.patch` supplies it). A roleplay server's name carries `[UNRANKED: roleplay]`. `RefreshList` asks the engine (`h9_servers`) and `Draw` makes the rows' chains again when `_h9srv_gen` changes. Regenerated 2026-11-05 with the Mode column (`COLUMN_MODE`, between the name and the map; `mode` is the info's key, `ModeCmp` sorts it; the info buffer is 576, room for the key after a full reply). Independent of every other patch (the key is the engine's: #16 and #45) |
| 47 | `engine-h9-largeaddress.patch` | `game_launch/wscript` (`build`) | the launcher (`xash3d.exe`, H9XASH's `HAVOC 9.exe`) linked `/LARGEADDRESSAWARE` when the build is 32-bit Windows with MSVC: on 64-bit Windows the process, the game or a `-dedicated` server, has 4 GB of address space instead of 2. Only the executable carries the flag; no DLL is relinked. A 64-bit or non-MSVC build links as before. A changed wscript makes waf reconfigure once by itself on the next build. Independent of every other patch: none touches `game_launch/wscript` (#16 changes `game.rc` beside it) |
| 48 | `engine-h9-joinscreen.patch` | `client/cl_h9join.c` (new), `client.h` (a `CL_H9Join_Init` section before `cl_tent.c`'s), `cl_main.c` (`CL_CheckClientState`, `CL_CheckForResend`, `CL_Connect_f`, `CL_Disconnect`, `CL_Reconnect_f`, `CL_Retry_f`, `CL_ErrorMsg`, `CL_ReadNetMessage`'s timeout, `CL_ProcessFile`, `CL_PrecacheResources`, `CL_InitLocal`), `parse/cl_parse.c` (`CL_ParseServerData`, `CL_RegisterResources`, `svc_changing`), `parse/cl_parse_gs.c` (`svc_disconnect`), `common/http/net_http_xash.c` (new `HTTP_FileProgress` after `HTTP_Run`), `common/net_ws.h` (its prototype) | the join screen: with a menu that exports the connection progress hooks (`UI_EXTENDED_FUNCTIONS`, mainui-h9-joinscreen.patch), a join (connect, retry, this game's own server) and a map change (`svc_changing`, the server's reconnect) keep the menu up over its own background until the game is in (`ca_active`), in place of upstream's console (`CL_Connect_f`'s TESTTEST lines); the stage, the overall bar (`scr_loading`: 5 connecting, 15 server info, up to 50 by the bytes downloaded, 55 the map, up to 90 by the resources precached, 95 spawning) and the file downloading with n of N, KB of KB and its own bar, over HTTP fast download (`HTTP_FileProgress`) or the netchan, in the read-only private cvars `_h9join`, `_h9join_stage`, `_h9join_server`, `_h9join_file` and `_h9join_fileprog`; the precache draws a frame every 0.15 s. A join or a game the server or the engine ends with a reason (refused, kicked, timed out, a file that could not come or is missing) puts it in `_h9_drop` for the menu, with OK. `CL_ErrorMsg` returns before showing anything for an Xash reject (`disconnect`), which formats no text of its own (upstream showed its uninitialized buffer). `cl_h9_joinscreen 0`, a demo, a timedemo, a background map or a menu without the hooks: upstream's behaviour. Upstream called the hooks once and took them back (d2a8cfe6, the menu stayed up over demos) |
| 49 | `mainui-h9-joinscreen.patch` | `3rdparty/mainui/menus/ConnectionProgress.cpp` (rewritten), `3rdparty/mainui/BaseMenu.cpp` (`UI_StartBackGroundMap`) | the join screen: `CMenuConnectionProgress` as a 640 x 240 panel in the menu's colours (`uiPromptBgColor`, stroke `uiInputFgColor`) over the menu's own background or video, full screen, with the server, the stage, the overall bar, the file line and its bar, and CANCEL (ESC too: `http_clear` and `disconnect`); the console key opens the console in its place. The engine's hooks bring it up (`Connect`, `ChangeLevel`) and take it down (`Disconnect`, or `_h9join` 0 as the game comes in); with the menu down it opens the main menu under itself first (the menu's last window never closes), and a join that ends with `_h9_drop` shows it in a message box. No background map starts while `_h9join` is 1 (the menu's first draw comes during a join when the game starts with +connect). Needs engine-h9-joinscreen.patch for the cvars; without them it shows only its first stage |
| 49a | `mainui-h9-menubgvideo.patch` | `3rdparty/mainui` (`BaseMenu.cpp/.h`, `controls/BackgroundBitmap.cpp/.h`, `enginecallback_menu.h`, `sdk_includes/engine/menu_int.h`) | the mainui side of the menu background video: the `ui_background_video` and `ui_background_video_file` cvars, the `DRAW_VIDEO` background layer in BackgroundBitmap, the enginecallback wrappers and the extended menu API v2 pfn mirror in sdk_includes. Consumes #59a |
| 50 | `engine-h9-deltacounter.patch` | `server/sv_frame.c` (new `SV_H9RebaseClientEntities` above `SV_WriteEntitiesToClient`, its call after the frame's `qsort`) | `svs.next_client_entities`, the packet entity ring's counter, grows by every entity of every frame built for a real client, and at 0x7FFFFFFE `SV_WriteEntitiesToClient` reconnects every client ("Server will restart due delta is outdated"): within one to two hours on a full 64-slot server. At 0x40000000 it is brought down by a multiple of the ring's size, and every client's stored frames with it: a frame still in the ring keeps its slot and stays a delta base, a frame already rolled off stays rolled off (at 0). No type, protocol or other file changes; the wrap check stays as a backstop. Independent of every other patch: its hunks are clear of #30's (`SV_EmitPings`) and #41's (`SV_UpdateUserInfo` and after) |
| 51 | `engine-h9-overflowlog.patch` | `common/h9_overflowlog.c` (new), `common/sys_con.c` (two prototypes after the includes, `Con_Printfv`, new `Con_H9Unprinted`, the early returns of `Con_Printf`, `Con_DPrintf` and `Con_Reportf`) | every console message, printed or held back (developer level, no console), is matched against the engine's overflow and limit messages; a match is appended to `<game>/logs/h9_overflow.log` (`ts\logs`) with the date and time, the side (server, listen or client) and the map, whatever `-dev` or `-log` say. The same message (its first 24 characters) at most once in 10 s, with the count held back; at most 2000 lines a run; C stdio, opened and closed for each line. A held-back developer message is formatted only when its format string matches. Independent of every other patch: no other patch touches `sys_con.c` |
| 52 | `engine-h9-vguitype.patch` | `client/vgui/vgui_draw.c` (`VGUI_IsInGame`) | the VGUI panels stay painted while the chat line is open. The VGUI support library paints only when the engine says the player is in the game, which was `cls.key_dest == key_game`, so every VGUI panel (TS's scoreboard and menus, H9's match bar, banners and menus) vanished while a say key's chat line was open and came back when it closed; `key_message` now counts as in the game too, as on GoldSrc. The console and the menu still hide them. Independent of every other patch |
| 53 | `engine-h9-serverauth.patch` | `client/cl_h9auth.c` (new), `client.h` (`CL_H9Srv_Init` after `CL_Escape_f`), `cl_main.c` (`CL_Init`, after `S_Init`) | the server browser's chain asks havoc9.org and never the servers. `h9_servers` (a restricted command, once in 20 seconds at the most; `cl_h9_servers 0` turns it off) fetches `/api/presence/servers/auth` with `HTTP_GetToMemoryEx` (https with the certificate checked for havoc9.org; `cl_h9_site` names a local test site, as for the pictures) and puts the answer in two cvars the menu reads: `_h9srv` (" address=c address=c ", c o for ok, r for a roleplay map, m for modified) and `_h9srv_gen` (0 until an answer was read). The browser build compiles none of it. The menu's half is in `mainui-h9-browser.patch`. Independent of every other patch |
| 53a | `engine-h9-webwarm.patch` | `client/cl_main.c`, `client/client.h`, `client/parse/cl_parse.c`, `client/cl_h9warm.c` (new) | the browser build only: the files a join will read are fetched before the engine reads them. `CL_PrecacheResources` reads everything the server listed inside one frame, so without this a join held the page still for as long as every file took together -- measured in a real join, 499 files and 269 MB, one task of 46 seconds with no frame and no sound |
| 54 | `engine-h9-intro.patch` | `client/cl_video.c` (cvars `ts_intro` and `ts_intro_vol`, `SCR_SkipStartupVideo`, the intro skipped in `SCR_NextMovie` when it is 0), `client/client.h`, `client/input/in_keys.c` (`Key_Event`), `client/sound/s_stream.c` (`S_StartBackgroundTrack`) | the intro video before the main menu: `ts_intro` (archived, 1), `ts_intro_vol` (archived, 1: how loud it is), any key or mouse button skips a startup video |
| 55 | `engine-h9-glowfix.patch` | `ref/gl/gl_draw.c` (`R_Set2DMode`) | MSR's bloom: `GL_MODULATE` is bound before the compose, so a glowing mesh (lamps, the RepuTengu glasses) is no longer drawn as a white square |
| 55a | `engine-h9-framesize.patch` | `server/sv_frame.c` | `SV_SendClientDatagram` builds a client's frame in `SV_H9_FRAME_MAX` rather than a `MAX_DATAGRAM` buffer of 16,384 bytes. The first update after a spawn holds every entity in view whole, about 10 bytes each and a player about 30, so a spawn seeing ~1,500 map entities passed it: the frame was cleared and not sent ("Datagram overflowed for <name>"), the client got no update and no delta base, and in the game it is a model running its legs while the view does not move |
| 57 | `engine-h9-upscale.patch` | `ref/gl/gl_upscale.c` (new), `ref/gl/gl_fbo.c` (`GL_BlitTarget`), `ref/gl/gl_opengl.c` (two cvars, their registration, `R_Shutdown`), `ref/gl/gl_local.h` | `h9_upscale` 0 or 1 and `h9_upscale_sharp` 0 to 1 (0.84): with `h9_upscale` on, the scene target's blit into the screen target (`GL_BlitTarget` asks `GL_UpscaleBlit` first) is drawn by AMD FidelityFX Super Resolution 1.0 instead: EASU into a target of the screen's size and RCAS from it, or RCAS alone at `r_scene_scale` 1, as GLSL 1.10 shaders through the ARB shader objects `gl_opengl.c` loaded and nothing called. The plain blit when it is off, when the scene is bigger than the screen and whenever the upscaler cannot work (one console line, no retry until `h9_upscale` goes to 0 and 1). AMD's MIT notice is in `gl_upscale.c` and in `overlay/ref_gl.FSR1-LICENSE.txt`. The OpenGL ES and WebGL renderers compile `gl_upscale.c` to a stub (the cvars stay). **Applies after the whole chain**: its hunks in `gl_fbo.c`, `gl_opengl.c` and `gl_local.h` sit clear of every hunk of `engine.patch` (the lines of `GL_BindScreenTarget`, the cvar block and the registration block are its), so every earlier patch still reverse-checks as in place. See `docs\H9_UPSCALE.txt` |
| 58 | `engine-h9-chatraise.patch` (now folded into `engine-h9-chatinput.patch`, file in `retired/`) | `client/console.c` (`Con_ChatInputPosition`, cvar `h9_chatraise`) | the say: line is raised `h9_chatraise` pixels (16; 0 = where the chat lines end), clear of the team box and the health box of TS's HUD in the lower left |
| 59 | `engine-h9-userinfo-client.patch` | `client/cl_main.c` (`CL_H9PacketUserinfo`, `CL_H9SendLateUserinfo`, the two connect packets, `CL_SendCommand`), `client/client.h` (`cls.userinfo`), `common/common.h` (`H9_MAX_USERINFO`), `client/cl_presence.c`, `client/cl_travel.c`, `common/cvar.c`, `client/dll_int/cl_gameui.c` (`UI_UpdateUserinfo`), `common/infostring.c` (`Info_SetValueForStarKey`: `>=`) | the client keeps `H9_MAX_USERINFO` (1024 since 2026-12-21, 512 before) of its own userinfo, where the 255 of before refused keys one by one (h9_clientid, even `_h9rel`); a connect packet gets the keys a server needs first and what else fits in 255, the rest goes with `setinfo` once connected |
| 59a | `engine-h9-menubgvideo.patch` | `client/avi/avi_ffmpeg.c/.h`, `client/client.h`, `client/dll_int/cl_gameui.c`, `common/common.h`, `menu_int.h` | the native (non-browser) FFmpeg menu background video: `CIN_MENUBG`, the extended menu API v2 and its four `ui_extendedfuncs_t` pointers, the `menubg_*` gameui fields, the forced AVI demuxer and the `AVI_REWIND` loop-by-reopen that works around an FFmpeg `avio_seek` crash on long menu sessions, and the `UI_*MenuBgVideo` wiring. **Applies last** -- it edits lines #59 adds, so it is generated from the fully patched tree. Its mainui half is #49a |
| 60 | `engine-h9-hdsky.patch` | `client/dll_int/ref_common.c` (`R_SetupSky`) | with texture replacement on, a whole sky set under `materials/gfx/env` is used before the game's own `gfx/env` one; a missing or half set falls back to the game's |
| 61 | `engine-h9-newrenderer.patch` | `ref/gl` (10 files; new `gl_newrender.c`, `gl_h9water.c`) | HAVOC 9's own renderer behind `h9_newrenderer` (0 = the old renderer, the default): per-pixel light from the map's lights, rev4's reflections on every surface (`h9_nr_reflect_base`), cube shadow maps (`h9_nr_shadows`), interactive water with planar reflection, refraction and player ripples (`h9_nr_water*`), the mcs1v post look (`h9_nr_post_look`), indirect light (`h9_nr_gi`), a halo on light fixtures (`h9_nr_glow`); the sky is left untouched. Applied last, after engine-h9-hdsky.patch. Not for the web client. |
| 62 | `engine-h9-maptitles.patch` | `common/con_utils.c` (`Cmd_CheckMapsList_R`) | the titles in the `maps.lst` the engine writes (Create Game's map list): every `ts_` map is "The Specialists 3.0"; any other map whose worldspawn has no `message` gets the title `<gamedir>/maptitles.txt` gives it, else one made from its file name (a known mode prefix named after " -- ", version words at the end dropped, words capitalised); the file it writes starts with the line `// H9 maps.lst 1`, and a `maps.lst` without it is written again once |
| 63 | `engine-h9-subbsp.patch` | `common/mod_bmodel.c` (`Mod_SetupSubmodels`), `common/model.c`, `server/sv_init.c`, `client/cl_custom.c`, `client/cl_h9warm.c`, `ref/gl/gl_rsurf.c` | sub-BSPs (Jedi Academy's misc_bsp, for HAVOC 9's ships): a BSP loaded as an entity's model names its submodels after its file (`maps/x.bsp*1`) instead of taking the world's `*1`..`*N`; every check that told a submodel by a leading `*` (model cache, resource sizes, the client's download and warm-up, the lightmap loops) knows that form too |
| 64 | `engine-h9-ships.patch` | `client/cl_h9ships.c` (new), `common/net_h9p2p.c` (new), `client/cl_h9link.c` (`CL_H9Link_Post`), `client/cl_main.c`, `client/client.h`, `common/host.c`, `common/http/net_http_xash.c` (`HTTP_PostToMemory`), `common/net_chan.c` (`Netchan_Init`), `common/net_ws.c`, `common/net_ws.h`, `server/server.h`, `server/sv_client.c` (`SV_CheckIPRestrictions`), `server/sv_init.c`, `server/sv_main.c` | boarding a ship of the central roleplay store, from the menu or a port, and a player's own game reached through havoc9.org's relay (no open port); the game of a ship in open space goes by `_h9_shipname` and the player's own `hostname` comes back when it ends; `net_qport` also takes the clock's microseconds, so two games behind one address that start in the same second are two players |
| 65 | `mainui-h9-ships.patch` | `3rdparty/mainui/menus/H9Ships.cpp`, `H9Ships.h` (new), `menus/ServerBrowser.cpp` | Board your ship in the server browser: the ships of the linked account, and starting this player's own game for one in open space |
| 66 | `engine-h9-cursor.patch` | `client/input/input.c`, `platform/sdl2/in_sdl2.c`, `platform/sdl2/host_sdl2.c`, `platform/sdl2/platform_sdl2.h` | HAVOC 9's mouse cursor in menus and windows: arrow, hand and text beam from `gfx/h9/cursor_<name>_<size>.png`, 32 pixels, or 48 from a window height of 1440. `h9_cursor` 0, or a picture that is missing: the system's own |
| 67 | `mainui-h9-cursor.patch` | `3rdparty/mainui/BaseMenu.cpp` (`UI_ClickCursor`), `controls/Action.h`, `BaseItem.h`, `CheckBox.h`, `DropDown.h`, `PicButton.h`, `Switch.h` | the main menu shows the hand over what can be clicked while `h9_cursor` is on, and the arrow as before with 0 |
| 68 | `engine-h9-shiplight.patch` | `ref/gl/gl_newrender.c`, `ref/gl/gl_local.h`, `ref/gl/gl_context.c` (`R_NewMap`) | with `h9_newrenderer` 1, the outside of a ship (a sub-BSP) takes the light of the map it is in, changing as it moves, and shades the ground (`h9_nr_ships`, default 1). `R_NewRenderPrepare`: the new renderer's data of a map is made at the end of the map's load. With `h9_newrenderer` 0 nothing of it runs |
| 69 | `engine-h9-modellight.patch` | `ref/gl/gl_newrender.c`, `ref/gl/gl_studio.c`, `ref/gl/gl_local.h` | with `h9_newrenderer` 1, a model's light is the one each vertex was drawn with, not one value for the whole model, and a lamp's light goes over from the lit side to the other without a step. No switch of its own. After engine-h9-shiplight.patch, whose texture coordinate it shares |
| 70 | `mainui-h9-mainmenu.patch` | `3rdparty/mainui/menus/Main.cpp` (`ListGame`, `Think`) | the main menu lists Resume game and Disconnect only while there is a game, also when that changes with the menu open |
| 71 | `mainui-h9-windows.patch` | `3rdparty/mainui/menus/Configuration.cpp` | Options has Reset windows, which asks and then runs the client's `h9_windows_reset` |
| 72 | `engine-h9-weather.patch` | `ref/gl/gl_triapi.c`, `ref/gl/gl_rmain.c` (the fog), `ref/gl/gl_nrground.c`, `ref/gl/gl_nrground.h` (new), `ref/gl/gl_newrender.c`, `ref/gl/gl_h9water.c`, `ref/gl/gl_studio.c`, `ref/gl/gl_local.h` | the renderer's half of the weather (`reTS/cl_dll/h9_weather.cpp`): a fog that is drawn whatever `gl_fog` says, and with `h9_newrenderer` 1 snow, sand, wet ground and puddles where the sky is over the ground, and the same on glass (`h9_nr_ground`, default 1) and on people and creatures (`h9_nr_wetmodels`, default 1). After engine-h9-modellight.patch |
| 73 | `engine-h9-update.patch` | `engine/client/cl_h9update.c` (new), `engine/client/cl_main.c`, `engine/client/client.h` | the main menu's Update Game: in a game linked to havoc9.org (`_h9lnk` 1), `h9_update_check [open]` reads the build `https://havoc9.org/files/manifest.json` publishes and compares it with `h9_release.txt` (`_h9upd` 0 current, 1 newer, 2 not reached, 3 off, 4 this game ahead, 5 files differ; `_h9upd_build`, `_h9upd_have`, `_h9upd_info`; `cl_h9_updatecheck`, default 1); after each read it runs the folder's updater hidden with `--check-json` for the patch's size or the files that differ; `h9_update <game|hd|both>` starts the game folder's updater (`updater\h9xash-update.exe`, else `H9XASH-Updater.exe`) and quits, or says why not (`_h9upd_msg`, `_h9upd_msgn`). Not in the browser build |
| 74 | `mainui-h9-update.patch` | `3rdparty/mainui/menus/Main.cpp` | in the row above Link your Account: Link to Update (grey, not linked), Checking for updates, Up to Date (grey), Update Game with a waving purple gauntlet (`gfx/vgui/h9_wave0-7.tga`, `tools/make_wave_hand.py`), Unreachable (grey), Updates Off (grey), Ahead of Update (grey, an experimental build) or Repair Game, each with its hint, an update's with the patch's size; an update that cannot start in red in the hint's place for six seconds; the question game / HD textures / both / cancel; the build (`H9XASH 1.71`) with the H9 helmet (`gfx/vgui/h9_helmet.tga`, `tools/make_menu_helmet.py`) in the bottom right corner. After mainui-h9-windows.patch |
| 75 | `mainui-h9-medal.patch` | `3rdparty/mainui/menus/ServerBrowser.cpp`, `3rdparty/mainui/controls/Table.h` | the server browser shows a server's name as it gives it (no "[UNRANKED: roleplay]"); a medal column after the chain: gold when ranked play counts there (havoc9.org's ok), the same medal greyed for anything else (`gfx/vgui/h9_medal.tga`, `h9_medal_off.tga`, `tools/make_rank_medal.py`), with a hint in the hint line over it. After mainui-h9-update.patch |
| 76 | `mainui-h9-links.patch` | `3rdparty/mainui/menus/Main.cpp` | three small buttons left of minimize and close: GitHub, Discord and the website, from the game folder's `h9_links.ini` (`[links] github= discord= website=`; a missing or empty link has no button); a click asks "Open <link> in your browser?" and only Yes opens it; pictures `gfx/shell/h9_github|discord|website_n|f|d.tga` (`tools/make_link_buttons.py`). Not in the browser build. After mainui-h9-medal.patch |
| 77 | `engine-h9-follow.patch` | `engine/client/cl_h9ships.c` | `h9_follow_join [cancel]`: the client DLL runs it when a gate takes the leader this player is tagged to into the leader's own game (H9Go "follow"); it asks havoc9.org (`/api/presence/arp/my/follow`, arpfollow.js) with the link token, and comes in through the relay once the leader's game is up and lets him in, as `h9_ship_join` does. After engine-h9-ships.patch |
| 78 | `engine-h9-menuversion.patch` | `engine/client/console.c` (`cl_h9_menuversion`, `Con_DrawVersion`) | the engine's own version line ("v49/0.21 (win32-i386 build ...)") is not drawn in the main menu's corner, where the menu draws the game's build and the H9 helmet; `cl_h9_menuversion 1` draws it again (still under `scr_drawversion`). Screenshots keep their line. After every other patch |
| 79 | `engine-h9-shippass.patch` | `engine/server/sv_main.c`, `sv_init.c`, `server.h` (`SV_H9ShipName( mapname )`), `engine/client/cl_h9ships.c` (`H9Ships_Password`) | the own hostname back on every map but h9_tsrp_space and the ship name again there; a relay answer's password put in "password" before the connect and taken out after. After #78 |
| 80 | `engine-h9-subbspkeep.patch` | `engine/common/model.c` (`Mod_PurgeStudioCache`) | at a new map only the last map's own `*N` are freed; a sub-BSP's `maps/x.bsp*N` stay with their BSP, which the next map keeps without reading it again, and are freed as unused with it otherwise. Ships kept from the last map had empty submodels (no textures). After #79 |
| 81 | `engine-h9-logout.patch` | `engine/client/cl_main.c` (`CL_H9DisconnectCmd_f`, `h9_disconnect_now`, `h9_logout_cancel`, `_h9_logout_wait`, `CL_H9LogoutFrame`) | a disconnect the player types or picks waits for the server's countdown (ARP_H9Logout) when the server set `_h9_logout_wait`; a server's own disconnect, the engine's and quit are never held; a countdown with no word from the server ends by itself after the wait and 10 s. After #80 |
| 82 | `engine-h9-bodysand.patch` | `ref/gl/gl_nrground.c`, `gl_nrground.h` (`R_BodyCover`, `R_BodyBind`, the model branch of NR_GROUND_SURFACE and NR_GROUND_LIGHT), `ref/gl/gl_newrender.c` (`nrm.sand`) | a model's coat (client.dll's syncbase) carries sand as its third amount, snow + 256 * water + 65536 * sand, and the model shader lays it on as it lays snow, in the colour of sand, where no snow is (h9_newrenderer 1, h9_nr_wetmodels). After #81 |
| 83 | `engine-h9-gamemusic.patch` | `engine/client/sound/s_stream.c` (`S_MusicInGame`, `S_StartBackgroundTrack`, `S_StreamBackgroundTrack`) | a game's music plays on under ESC and the console, and the main menu's plays only while no game is joined: whose track it is goes by the connection, not by the screen that is open. After #82 and engine-h9-consolemusic, which it replaces
| 84 | `engine-h9-seams.patch` | `ref/gl/gl_newrender.c` (`NR_BuildBlends`, `NR_SetBlend`, `NR_LightRect`, `NR_SameSquare`, the shader's `groupw`, `lampw`, `probetap`) | with h9_newrenderer 1 a reflection or a lamp's shine is no longer cut where two brushes meet: faces near a seam fade between the groups of faces there, and the slope of the baked light is read on the face alone (h9_nr_probe_blend, 1). After #83
| 85 | `engine-h9-sharedtex.patch` | `engine/common/model.c` (`Mod_KeepSharedTextures`, `Mod_TextureUsedByOther`, `Mod_UnloadRenderData`) | a BSP that is freed leaves the textures another loaded BSP still uses: the last one that uses a texture frees it. With host_allow_materials 1 a ship kept from the hive lost the pictures of materials\common it shares with it. After #80
| 86 | `engine-h9-gamename.patch` | `engine/server/sv_main.c` (`SV_H9ShipName`), `engine/client/cl_h9ships.c` (`H9Ships_SetWho`, `CL_H9Ships_Who`), `client.h` | a player's own game started by a city's gate is called "<character>'s adventure", not "<player>'s ship"; a ship's game has the character's name too, where the client knows it. After #79 and #85 |
| 87 | `engine-h9-fogplayers.patch` | `ref/gl/gl_studio.c` (`R_StudioFogBegin`, `R_StudioFogEnd`), `ref/gl/gl_newrender.c` (`R_NewRenderStudioFog`), `gl_local.h`, `ref/gl/gl_sprite.c` (`R_DrawSpriteModel`) | a player or a creature no longer vanishes in a linear fog (the weather's, a map's ts_fog): he keeps a fifth of his own colour at the fog's end and is gone at 1.75 times that distance. A see-through sprite (a map's standing haze) leaves no depth, so it no longer cuts away a glowing or half clear player drawn after it. After #84 |
| 88 | `engine-h9-flashlight.patch` | `ref/gl/gl_newrender.c` (`H9_SpotLightsBegin`, `H9_AddSpotLight` exported, `NR_SpotPick`, `NR_SpotReserve`, `NR_SpotDrawMaps`, `NR_SpotDrawBeams`, `NR_ShadowWorldTris`, `NR_ShadowRun`, the shader's `spotShadow` and spot loop, `nr_beam_fs`, `H9_SpotGlare` exported, `NR_SpotDrawGlare`, `nr_glare_fs`) | with h9_newrenderer 1 flashlights are cones of light with shadows and a beam in the air, and a lens turned on you glares (h9_nr_flashlights, h9_nr_flashlight_shadows, h9_nr_flashlight_beam, h9_nr_flashlight_glare, h9_nr_flashlight_others), handed in by client.dll; the OpenGL ES renderers export stubs that answer 0. After #87 |
| 89 | `engine-h9-bloodpools.patch` | `ref/gl/gl_nrblood.c` and `gl_nrblood.h` (new: `H9_BloodPoolsBegin`, `H9_AddBloodPool`, `H9_AddBloodWet`, `H9_BloodPoolsDraw`, `H9_BloodRipple`, `H9_BloodModel` exported, `R_BloodModelPick`, `R_BloodModelBind`), `ref/gl/gl_h9water.c` (`R_H9WaterRippleField`, `R_H9WaterAddDrop`, the ripple field steps while pools are drawn, the cvars and shutdown), `ref/gl/gl_nrground.c` (one line: `NR_GROUND_OWN`), `ref/gl/gl_nrground.h` (`NR_GROUND_DECL`, `NR_GROUND_SURFACE` and `NR_GROUND_LIGHT` renamed `*_WEATHER` and made again as the weather's part followed by `NR_BLOOD_*`; `R_BodyCover` and `R_BodyBind` named `R_BloodBodyCover` and `R_BloodBodyBind` outside gl_nrground.c) | with h9_newrenderer 1 and h9_nr_water 1 blood pools are liquid and fresh prints shine wet (h9_nr_bloodpools), and blood shows on models, boots and the first-person hands (h9_nr_bloodmodels), handed in by client.dll; the OpenGL ES renderers export stubs that answer 0. After #88, the last of the chain |
| 90 | `engine-h9-glowshellguard.patch` | `ref/gl/gl_studio.c` (`R_StudioMeshNorms`, `R_StudioShellIndex`, `R_StudioChromeByTris` new; `R_StudioSetupChrome` and `R_StudioLighting` hold the bone inside MAXSTUDIOBONES; `R_StudioBuildNormalTable` skips a vertex outside the table; the two glow shell chrome builders take `R_StudioShellIndex`; the lighting loop of `R_StudioDrawPoints` stops at the submodel's own normals) | a glow shell on a model whose meshes claim more normals than their submodel has (the lens of the damaged RepuHeavy and RepuTengu variants) no longer crashes the game: Spice's glow on such a model was an access violation in `R_StudioBuildArrayChromeMesh`. Both renderers. After #89, the last of the chain |
| 91 | `engine-h9-nrshadegrid.patch` | `ref/gl/gl_newrender.c` (`nr_up_fs` rewritten: the exact grid `uMap`, a 4 x 4 cubic B-spline, the tent at exactly 2 x 2; `nr_ao_fs` reads the depth at texel centres; `NR_ShadeDivisor`, `NR_ShadeSize`, `NR_ShadeScale`, `NR_ShadeBegin`, `NR_ShadeEnd`, `nrsh_map`; `NR_CompositeTargets` rounds the half- and quarter-size targets up; `nr_fx_program_t.uMap`) | with h9_newrenderer 1 no faint lines down (and across) the screen: the automatic shading resolution is a whole divisor of the screen and the light is put back the same at every column. h9_newrenderer 0 untouched. After #90 |
| 92 | `engine-h9-nullmodel.patch` | `ref/gl/gl_rmain.c` (`R_EntityHasModel` new; `R_DrawEntitiesOnList`'s solid, sprite and translucent loops), `ref/gl/gl_studio.c` (`R_FindParentEntity`) | an entity on the draw list whose model is gone by the time the list is drawn is left out of the frame instead of ending the game with Host_Error "assert failed at ...gl_rmain.c:858" (the solid loop; 898 the sprites, 949 the translucent one); developer 1 names it (index, modelindex and the model that index names, player, rendermode, origin), once a second at most. A parent (MOVETYPE_FOLLOW) without a model is not drawn under its child. Upstream already skipped a player without a model outside the world view. After #91, the last of the chain |
| 93 | `engine-h9-farcull.patch` | `ref/gl/gl_h9water.c` (`Water_MirrorNear` new, `Water_PickPlane`, `R_H9WaterMirrorModels` new), `ref/gl/gl_newrender.c` (cvars `h9_nr_model_dist` and `h9_nr_water_mirror_dist`, `NR_ModelFar` new, `R_NewRenderStudioBegin`, `R_NewRenderShadowCaster`), `ref/gl/gl_studio.c` (`R_StudioFarCulled` new, `R_StudioComputeBBox`), `ref/gl/gl_fbo.c` (`GL_GlowBegin`), `ref/gl/gl_backend.c` (`R_H9SpeedsLog` new, `GL_BackendStartFrame`, `GL_BackendEndFrame`), `ref/gl/gl_opengl.c` (cvar `h9_r_speedslog`), `gl_local.h` | the far view of an open map: the new renderer's planar water mirror only for water within `h9_nr_water_mirror_dist` (4096) of the eye, and in it only the models within twice that (the mirror is the whole scene drawn again: on Rustwater the toxic pools had it re-draw the whole valley whenever one was in sight); a model farther than `h9_nr_model_dist` (4096) is drawn by the old path alone, without the new renderer's second per-vertex pass, its lamp and probe search, or its triangles among the shadow casters; `GL_GlowBegin` is not used from a pass into a target of its own (the mirror, a probe), whose rest it drew into the scene target; `h9_r_speedslog 1` prints the frame rate, the slowest frame, the 3D view's CPU time and r_speeds' counts once a second. After #92 |
| 94 | `engine-h9-printhook.patch` | `engine/client/parse/cl_parse.c` (`CL_H9PrintHooked` new, `CL_ParseCommonHLMessage`'s `svc_print`) | a client.dll that hooks the `H9Print` user message gets each line the server prints to its console (`svc_print`) as well, through `CL_DispatchUserMessage`, after the console has it; a client.dll that does not hook it changes nothing. Strategy's notices show the server console's `say` and the like as a popup with it (client.dll item 244). After #93 |
| 95 | `engine-h9-consolemenu.patch` | `engine/client/cl_view.c` (`V_RenderView`) | the console opened over the pause menu has the game behind it. The menu is not drawn under an open console, and the world was not drawn while the menu was up, so nothing painted there: the last menu frame stayed and the HUD's see-through rows added up to white. After `engine-h9-joinscreen.patch` |
| 96 | `mainui-h9-webupdate.patch` | `menus/Configuration.cpp` (`CMenuOptions::_Init`) | Options has no Update row in the browser build, which is always the site's current one; the desktop keeps it. After `mainui-h9-windows.patch` |
| 97 | `engine-h9-tlsverify.patch` | `engine/common/http/net_http_tls.c` and `.h` (`HTTP_TlsRefused`, `HTTP_TlsForget`, `HTTP_TlsRefuseNoList`, `HTTP_TlsSeen`, `HTTP_TlsRefuse` new, `HTTP_TlsNew`, `HTTP_TlsHandshake`), `engine/common/http/net_http_xash.c` and `engine/common/net_ws.h` (`HTTP_MemoryRefused` new), `engine/client/cl_h9update.c` (`H9Upd_Received`) | without a readable list of trusted certificates no https request goes out (it went on unchecked, except H9's own calls); a refused certificate is named in the console with who signed it, and `_h9upd_info` carries the reason for the player. After `engine-h9-motd.patch` and `engine-h9-update.patch` |
| 98 | `mbedtls-h9-emptyaki.patch` | `3rdparty/mbedtls/mbedtls`: `library/x509_crt.c` (`x509_get_authority_key_id`) | a certificate whose authority key identifier is an empty sequence is read, not refused: Avast's scanner root is such a one |
| 99 | `mainui-h9-tlsreason.patch` | `menus/Main.cpp` (the update button's hint) | "Unreachable" says why when it was the certificate. After `mainui-h9-update.patch` |
| 100 | `engine-h9-menupreview.patch` | `ref/gl/gl_fbo.c` (`GL_BindInsetTarget` new, `GL_BindScreenTarget`), `ref/gl/gl_rmain.c` (`R_SetupGL`), `ref/gl/gl_local.h` | the player models' 3D preview in Customize is drawn over the menu. A view without the world was drawn into the scene's target, and the whole target, black but for the model, was copied over the menu. After `engine-h9-newrenderer.patch` |
| 101 | `engine-h9-goggles.patch` | `ref/gl/gl_newrender.c` (`nr_studio_words`) | with `h9_newrenderer 1` a skin named goggles is cloth, goggles_frame plastic and soft_arms cloth: goggles.bmp is the Recon's whole mask, which shone like a visor. The lens is goggles_glass.bmp, glass by its own word |
| 102 | `engine-h9-outs.patch` | `engine/server/sv_filter.c` (`SV_H9NoteOut`, `SV_H9PutOut` new, `SV_BanID_f`, `SV_AddIP_f`, `SV_InitIDFilter`), `sv_client.c` (`SV_KickPlayer`), `server.h`, `engine/common/net_h9p2p.c` (`H9P_NewGuest`) | `_h9sv_outs`: who was kicked or banned and until when, for the server's plugins, a kick written before the game hears of the drop. Server only, read only, no address and no id in it. And a guest of havoc9.org's relay is 127.100.x.y:port, the 32 bits of x.y and the port being the number of their flow, so that ARP_H9Central names who was put out by the way they came. After `engine-h9-banid.patch` (row 105) |
| 103 | `engine-h9-webmotd.patch` | `engine/client/cl_motd.c` (`H9M_InfoPart`) | browser build only: a splash message from a game on 240.72.57.x, a friend's own game through havoc9.org, is not taken. The page would fetch its picture from an address of the host's choice and so show the host this player's IP address. After `engine-h9-motd.patch` |
| 104 | `engine-h9-nrbatch.patch` | `ref/gl/gl_nruniform.c`, `gl_nruniform.h` (new), `gl_newrender.c` (`R_NewRenderStudioMeshes` new), `gl_studio.c`, `gl_local.h` | `h9_nr_batch` (1, the default since the evening of 2026-12-22; 0 as before). 1: the new renderer hands a model to the graphics driver in whole meshes and does not send a setting its shader has already. |
| 105 | `engine-h9-banid.patch` | `engine/server/sv_filter.c` (`SV_H9BareID`, `SV_H9WholeID`, `SV_H9SameID`, `SV_H9HasID`, `SV_H9Gone`, `SV_H9FindGone`, `SV_H9AddID`, `SV_H9ReadIDs` new, `SV_RemoveID`, `SV_CheckID`, `SV_BanID_f`, `SV_ListID_f`, `SV_RemoveID_f`, `SV_WriteID_f`, `SV_ShutdownIDFilter`), `sv_client.c` (`SV_DropClient`), `server.h` | a ban by id holds, on EVERY server: `banid` and `removeid` take "ID_..." (what this engine gives a plugin as the player's id; 28 of its 32 characters are enough, as amx_ban's texts end there), `banid` takes "#<user id>", a player who left within the last minute, and a whole id of somebody who is not there; `banned.cfg` is read again after a restart (as a list, never run as a config). It stands before `engine-h9-outs.patch` in the chain |
| 106 | `mainui-h9-menuhelm.patch` | `controls/H9MenuLogo.cpp` and `.h` (new), `menus/Main.cpp` (`CMenuMain::_Init`), `menus/VideoOptions.cpp`, `BaseMenu.cpp` and `.h` (cvars `ui_menu_logo`, `ui_menu_smoke`, `ui_menu_smoke_strength`) | the main menu has the website's header over its first row: the H9 helmet whose eyes follow the mouse, HAVOC 9 beside it, and smoke behind the writing that the mouse stirs. Not while a game runs. Two switches in Video options. Pictures `ts/gfx/vgui/h9_logo_*.tga` (`tools/make_menu_logo.py`). After `mainui-h9-viewdist.patch` and `mainui-h9-tlsreason.patch` |
| 107 | `engine-h9-worldbatch.patch` | `ref/gl/gl_rsurf.c` (`WB_*`, `R_WorldBatchShutdown`, `R_RenderBrushPolyBatched` new; `R_DrawTextureChains`, `R_BlendLightmaps`, `R_RenderFullbrights`, `R_RenderDetails`, `R_DrawWorld`, `GL_BuildLightmaps`), `gl_opengl.c`, `gl_local.h` | `h9_world_batch` (1, not saved). Without `gl_vbo` the world's faces that follow each other with the same texture, lightmap page, fullbright or detail texture go to the driver in one call, from one buffer. 0: each on its own, as before. After `engine-h9-nrbatch.patch` |
| 108 | `engine-h9-nrorder.patch` | `ref/gl/gl_newrender.c` (`NR_OrderReady`, `NR_WorldOrder`, `NR_DrawWorldOrdered`, `NR_DrawOrdered`, `NR_FreeOrder` new; `NR_DrawList`, `R_NewRenderDrawWorld`, `NR_FreeVBO`) | `h9_nr_order` (1, not saved). `h9_newrenderer`'s pass over the map: the order of the faces is worked out once a map, not by a sort in every frame. 0: as before. After `engine-h9-worldbatch.patch` |
| 109 | `engine-h9-nrpick.patch` | `ref/gl/gl_newrender.c` (`NR_PickFrame`, `NR_PickFind`, `NR_PickFree` new; `NR_SetFaceShadows`, `NR_ShGridBuild`'s call, `NR_FreeVBO`) | `h9_nr_pick` (1, not saved). `h9_newrenderer`: the lamps whose shadows can fall on a part of the map are looked up once a map, not in every frame. 0: as before. After `engine-h9-nrorder.patch` |
| 110 | `engine-h9-corners.patch` | `ref/gl/gl_h9lod.c` (`R_StudioCorners`, `Corners_*` new; `R_StudioLodForget`), `gl_h9lod.h`, `gl_studio.c` (`R_StudioBuildArrayCorners` new; `R_StudioSubmitMesh`, `R_StudioDrawNewRenderArrays`, `R_StudioDrawPoints`), `gl_local.h`, `gl_opengl.c` | `h9_studio_corners` (1, not saved). A model's different corners are worked out and sent once each, not once for every strip that names them, on both renderers. 0: as before. After `engine-h9-nrpick.patch` |
| 111 | `engine-h9-worldflat.patch` | `ref/gl/gl_rsurf.c` (`WF_*`, `R_WorldFaceSeen`, `R_WorldFlatDecal` new; `R_RecursiveWorldNode`, `R_DrawTextureChains`, `R_BlendLightmaps`, `R_DrawWorld`, `GL_RebuildLightmaps`), `gl_newrender.c` (`NR_DrawFlat`, `R_NewRenderWorldOrder` new; `NR_DrawWorldOrdered`, `NR_DrawList`), `gl_h9water.c`, `gl_decals.c`, `gl_local.h`, `gl_opengl.c` | `h9_world_flat` (1, not saved). What a frame needs of the world's plain faces lies side by side in the memory, the walk down the tree notes a bit a face and the passes run down the bits. Needs `h9_world_batch` 1, with `h9_newrenderer` also `h9_nr_order` 1. 0: as before. The same paused scene on h9_st_rustwater with 38 bots: 29.5 ms a frame with 1, 33.6 with 0; the picture differs no more than two pictures of one setting do. After `engine-h9-corners.patch` |
| 112 | `engine-h9-studiocache.patch` | `engine/common/mod_studio.c` (`h9_store`, `H9_BoxKey`, `H9_StoreFind`, `H9_StoreAdd` new; `Mod_HullForStudio`, `Mod_ClearStudioCache`), `model.c`, `mod_local.h` | xash.dll. `h9_studiocache` (1, not saved). The hit boxes of up to 512 models are kept (8,192 boxes, 1.1 MB), found by a hash; it was about six models. The same boxes. 0: as before. After `engine-h9-worldflat.patch` |
| 113 | `engine-h9-mods.patch` | `engine/common/h9_mods.c` and `.h` (new), `engine/client/cl_h9browse.c` and `cl_h9modget.c` (new), `engine/client/cl_h9update.c` (`CL_H9Upd_Updater`), `engine/client/cl_motd.c` and `.h` (the view lent to Browse Content), `engine/client/cl_view.c` (`V_PostRender`), `engine/common/filesystem_engine.c` (`FS_Rescan_f`, `FS_LoadGameInfo`, `FS_Init`), `engine/client/cl_main.c` (`Host_ClientFrame`, `CL_Init`) | mods in folders of their own, `ts_mods/<number>/<release>/` and `ts_mods/local/<name>/`, laid out as `ts/`, chosen at the start of the game and added after its own folders, so a mod's file wins and nothing is ever copied into `ts/`. Maps, models, sounds, sprites, textures and music only: one file of another kind, a map the game has, or a link inside, and the whole mod is left out. Never searched for DLLs. Command `h9_mod` (for the menu), `-nomods`, and `terms_seen.ini`. Windows: `h9_browse` shows havoc9.org's mods page in the menu through `h9webview.dll` (API 5), docs/MODS_BRIDGE.txt, and `h9_modget` has H9XASH-Updater fetch a mod, update it or say which ones were taken down. Not in a dedicated server and not in the browser build. The last engine patch of the chain; the menu patch 109 comes after it |
| 114 | `mainui-h9-mods.patch` | `controls/H9Mods.cpp` and `.h` (new), `menus/CustomGame.cpp`, `menus/Main.cpp` (`CMenuMain::_Init`, `UI_H9Link_Open`) | Change game is Browse Content, one page with three tabs. Browse: havoc9.org's mods page in the game's window, a step before it while the terms are not agreed to, Link your Account for a game that is not linked, and a plain line while the list is not open. Installed: the mods in `ts_mods`, on and off, their order, Uninstall, Uninstall all, back to the release before, updates automatic or ask first, Update it, a picture, version, maker and size; wheel and scroll bar. Full conversions: all that Change game had. An engine without `h9_mod`, another game folder and the browser build keep Change game under its old name. Picture `ts/gfx/shell/head_browse.tga` (`tools/menu_heads`). After `mainui-h9-menuhelm.patch`; needs `engine-h9-mods.patch` to show the two new tabs |
| 115 | `engine-h9-modcfg.patch` | `engine/common/h9_mods.c` (`s_allowed`, `Mods_ReadOwn`) | xash.dll. A mod may hold `mapconfigs/*.cfg`, with any console commands in them, but none with the name of a map config the game has. After `engine-h9-mods.patch` |
| 116 | `mainui-h9-smokeall.patch` | `BaseMenu.cpp` (`UI_UpdateMenu`), `controls/H9MenuLogo.cpp` and `.h` (`CMenuH9Logo::Backdrop`, `UI_H9Backdrop` new), `menus/CustomGame.cpp` | menu.dll. The smoke of `mainui-h9-menuhelm.patch` is drawn behind every screen of the menu; the helmet and the name only on the main menu, as before. Browse Content's text names map configs. After `mainui-h9-mods.patch` |
| 117 | `engine-h9-modfiles.patch` | `engine/common/h9_mods.c` (`Mods_ReadUpTo`, `Mods_AddFile`, `Mods_WalkFiles`, `Mods_ListFiles`, `Mods_Files`, `Mods_OpenFolder` new; `Mods_ReadText`, `Mods_Label`, `Mods_Record`, `Mods_Show`, `Mods_f`), `engine/client/cl_h9modget.c` (`H9Get_Tell`, `H9Get_Look`) | xash.dll. `h9_mod files <mod>` writes `ts_mods/files.txt`: the mod's files with their sizes, marked added, changed or removed against the release before it when that one is still on the disk. `h9_mod folder <mod>` opens its folder in the system's file window. It hands on which HAVOC 9 a mod is made for. After `engine-h9-modcfg.patch` |
| 118 | `mainui-h9-modfiles.patch` | `controls/H9Mods.cpp` and `.h` (`CMenuH9FileList` new), `menus/CustomGame.cpp` | menu.dll. Browse Content, Installed: the button Files shows the picked mod's files and sizes in place of its picture, green added, orange changed with the old and the new size, red removed; it scrolls. Open folder opens the mod's folder. "Made for HAVOC 9 1.75" stands there and in the question before an install. After `mainui-h9-smokeall.patch`; needs `engine-h9-modfiles.patch` |
| 119 | `engine-h9-manylights.patch` | `ref/gl/gl_newrender.c` (`nr_maxspots` new; `nr_surface_fs`, `NR_BuildSurfaceProgram`, `NR_BuildPrograms`, `NR_SpotPick`, `NR_SpotSetUniforms`, the function that takes a light in) | ref_gl.dll. h9_newrenderer 1 draws up to 32 flashlights at once instead of 8. |
| 120 | `engine-h9-hudshade.patch` | `ref/gl/gl_draw.c` (`R_Set2DMode`) | ref_gl.dll. A panel of the HUD or a menu that fades from corner to corner is drawn smoothly, not as two triangles of one colour each |
| 121 | `mainui-h9-letter.patch` | `menus/Main.cpp` | menu.dll. The main menu's corner shows the letter of a patch, H9XASH 1.75a, when `ts/h9_patch.txt` names one |
| 122 | `engine-h9-winicon.patch` | `engine/platform/sdl2/vid_sdl2.c` (`WIN_SetWindowIcon`, `WIN_SetWindowIconFromDisk` new, `VID_SetWindowIcon`) | xash.dll. The window's icon comes from `ts/h9_logo.ico`, the small and the big one each in its own size. |
| 123 | `engine-h9-modfolders.patch` | `engine/common/h9_mods.c` (`Mods_ReadNames` new; `s_allowed`, `Mods_ReadOwn`, `Mods_CheckFile`) | xash.dll. A mod may have folders inside `maps` and `mapconfigs`, so it can bring ships in `maps/ships`. The game's own files are known in folders below as well. After `engine-h9-modfiles.patch` |
| 124 | `engine-h9-texlimit.patch` | `ref/gl/gl_local.h` (`MAX_TEXTURES`), `ref/gl/gl_image.c` (`GL_AllocTexture`, `GL_LoadTexture`, `GL_LoadTextureArray`, `GL_LoadTextureFromBuffer`, `R_TextureList_f`), `ref/gl/gl_rsurf.c` (`GL_LightmapsNeedLarge` new; `GL_BuildLightmaps`, `LM_UploadBlock`) | ref_gl.dll. Room for 32768 textures, not 8192: a big map no longer ends in "GL_AllocTexture: MAX_TEXTURES limit exceeds" (issue 69). A map with too many faces for 256 lightmap pages of 128 x 128 gets pages of 1024 x 1024 by itself. After `engine-h9-worldflat.patch`. |
| 125 | `engine-h9-nrsheet.patch` | `ref/gl/gl_newrender.c` (`NR_Sheet*`, `NR_WithSheet`, `NR_PickFaceShadows`, `NR_FaceShadowBox`, `NR_ShadowTile`, `NR_ShadowPlace`, `NR_LightVectors`, `NR_OrderedTexture` new; `nr_surface_vs`, `nr_surface_fs`, `NR_Compile`'s callers, `NR_SetFaceShadows`, `NR_SetLights`, `NR_DrawOrdered`, `NR_DrawList`, `R_NewRenderDrawWorld`) | ref_gl.dll. `h9_nr_sheet` (1, not saved). `h9_newrenderer`'s pass over the map: what each face has of its own lies in textures on the card, so a texture's faces go in one call. Taken only where a scene has enough draw calls to gain by it. After `engine-h9-nrpick.patch`, `engine-h9-manylights.patch` |
| 126 | `engine-h9-worldlist.patch` | `ref/gl/gl_rsurf.c` (`WF_BuildList`, `WF_List`, `WF_ListTexture`, `WF_DrawPart`, `WF_GatherPart`, `WF_DrawSegment` new; the passes of the plain faces), `gl_newrender.c` (`NR_SheetList` new; the order and the vertex buffer), `gl_local.h`, `gl_opengl.c` | ref_gl.dll. `h9_world_list` (1, not saved). The triangles of all plain faces in view are listed once a frame, for all passes. Needs `h9_world_flat` 1. After `engine-h9-worldflat.patch`, `engine-h9-nrsheet.patch` |
| 127 | `engine-h9-hudfills.patch` | `ref/gl/gl_context.c` (`R_FillsEnd`, `Fills_*` new; `CL_FillRGBA`, the tables `gReffuncs`, `R_FillRenderAPI`, `R_FillTriAPI`), `gl_local.h`, `gl_opengl.c` | ref_gl.dll. `h9_hud_fills` (1, not saved). The card's settings stay from one filled rectangle of the HUD to the next. |
| 128 | `engine-h9-nrslots.patch` | `ref/gl/gl_newrender.c` (`NR_DrawList`) | ref_gl.dll. `h9_nr_slots` (1, not saved). For a door, a lamp or another thing of the map `h9_newrenderer` goes through the textures it has, not through all of the map's. After `engine-h9-nrsheet.patch` |
| 129 | `engine-h9-menurepair.patch` | `engine/client/cl_h9update.c` (`H9Upd_Run_f`, `CL_H9Upd_Init`) | xash.dll. `h9_update repair`: the updater with `--no-hd --force --repair`. After `engine-h9-update.patch`, `engine-h9-tlsverify.patch` and `engine-h9-mods.patch` |
| 130 | `mainui-h9-menurepair.patch` | `menus/Main.cpp` (`CMenuH9RepairDialog`, `CMenuMain::H9UpdateCb` new; `CMenuH9UpdateButton`) | menu.dll. Up to Date and Ahead of Update can be clicked: a warning with YES and NO, and YES runs `h9_update repair`. After `mainui-h9-update.patch`, `mainui-h9-tlsreason.patch` and `mainui-h9-letter.patch`. |
| 131 | `engine-h9-hiddencheck.patch` | `engine/client/cl_h9update.c` (`CL_H9Upd_ShowChecks` new; `H9Upd_StartFileCheck`), `engine/client/cl_h9modget.c` (`H9Get_Start`), `engine/client/client.h` | xash.dll. The updater the game starts by itself (`--check-json`, `--mods`) is hidden in its start information too, or has a window when `updater.ini` says `game_checks = 1` under `[window]`. After `engine-h9-update.patch`, `engine-h9-mods.patch` and `engine-h9-menurepair.patch`. |
| 132 | `engine-h9-shadowhold.patch` | `ref/gl/gl_newrender.c` (`NR_ShadowAllocate`, `NR_ShadowTakeSlot`, `NR_ShadowDrawLamp`, `NR_RenderShadows`, `NR_ShadowTile`) | ref_gl.dll. Shadows of `h9_newrenderer` do not go out while they wait for their turn. After `engine-h9-nrslots.patch`. |
| 133 | `engine-h9-updatewait.patch` | `engine/client/cl_h9update.c` (`H9Upd_StateAlone`, `CL_H9Upd_Frame` new; `H9Upd_ReadFileCheck`, `H9Upd_PollFileCheck`, `H9Upd_Received`), `engine/client/cl_main.c`, `engine/client/client.h` | xash.dll. The main menu says Checking for updates until the updater has compared the files, and the answer the moment it is there. After `engine-h9-hiddencheck.patch`. |
| 134 | `engine-h9-stockcfg.patch` | `engine/common/host.c` (`Host_ExecConfig` new; `Host_Main`) | xash.dll. Without a `config.cfg`, or with an empty one, the game starts from `config.stock.cfg`. A `config.cfg` the engine never wrote gets the volume and the colours of that file once. After `engine-h9-ships.patch` |
| 135 | `engine-h9-httpchunks.patch` | `engine/common/http/net_http_xash.c` (`HTTP_FileSaveReceivedData`, `HTTP_FileProcessStream`), `engine/common/h9_mods.c` (`H9Mods_PageState`) | xash.dll. An answer in chunks is read whole wherever its packets are cut, and a first install that failed is told to the mods page as version 0. After `engine-h9-mods.patch` |
| 136 | `engine-h9-modretry.patch` | `engine/client/cl_h9modget.c` (`H9Get_Package`, `H9Get_Ask` new), `engine/client/cl_h9browse.c` (`H9B_Ticket`, `H9B_Ask` new, `H9B_Tell`), `engine/common/h9_release.c` (`H9_Version` new) | xash.dll. When havoc9.org does not answer, Browse Content asks twice more by itself; the page hears the version with its patch's letter. After `engine-h9-httpchunks.patch` |
| 137 | `mainui-h9-modretry.patch` | `menus/CustomGame.cpp` | menu.dll. "Try again" under a mod that did not come. After `mainui-h9-modfiles.patch` |
| 138 | `engine-h9-hdoffer.patch` | `engine/client/cl_h9update.c` (`H9Upd_HdOffer`, `H9Upd_HdOffer_f`, `H9Upd_IniOff` new) | xash.dll. Whether the main menu offers the HD textures (`_h9hd`), and its answers (`h9_hdoffer`, `needs_hd.ini`). After `engine-h9-updatewait.patch` |
| 139 | `mainui-h9-hdoffer.patch` | `menus/Main.cpp` (`CMenuH9HdDialog`, `CMenuMain::H9HdOffer` new) | menu.dll. The question itself: Yes, No, Don't show again. After `mainui-h9-letter.patch` |
| 140 | `mainui-h9-alwayswalk.patch` | `menus/AdvancedControls.cpp` | menu.dll. The box Always walk in Adv. Controls (`cl_h9_alwayswalk`, client.dll's). It touches a file no other patch does. |
| 141 | `engine-h9-updatenow.patch` | `engine/client/cl_h9update.c` (`H9Upd_News`, `H9Upd_Calm`, `H9Upd_Play` new; `H9Upd_Received`, `CL_H9Upd_Frame`) | xash.dll. A game that is played asks havoc9.org every ten minutes, and the menu asks to update when an update came out meanwhile (`_h9upd_new`). After `engine-h9-hdoffer.patch` |
| 142 | `mainui-h9-updatenow.patch` | `menus/H9UpdateNow.cpp` (new) | menu.dll. The question, alone over the picture the Escape menu has: `menu_h9updatenow`. A file of its own. |
| 143 | `engine-h9-checklast.patch` | `engine/client/cl_h9update.c` (`H9Upd_ReadFileCheck`, `H9Upd_StartFileCheck`, `H9Upd_Received`) | xash.dll. The menu shows the last file check's good answer at once, for the same published build, while the new check runs. After `engine-h9-updatenow.patch` |
| 144 | `engine-h9-motdclock.patch` | `engine/client/cl_motd.c` (`H9M_PAGE_WAIT`) | xash.dll. A splash page's time to load begins when the game opens it, not when the server named it, is 20 seconds, and a stall of the game does not count. After `engine-h9-webmotd.patch`. |
| 145 | `mainui-h9-hdbox.patch` | `menus/Main.cpp` (`CMenuH9UpdateDialog`, `CMenuH9HdDialog`) | menu.dll. The two questions with three and four buttons show each button's own words, in a box their text fits in. After `mainui-h9-hdoffer.patch`. |
| 146 | `engine-h9-weatherfar.patch` | `ref/gl/gl_newrender.c` (`nr_up_fs`), `ref/gl/gl_nrground.c` (`Ground_ListRoofs`, `Ground_Roofs`, `Ground_ShowRows` new) | ref_gl.dll. Ground under a glass roof or a closed roof door is bare of snow and wet from any distance, and level ground far away takes its light from its own plane. After `engine-h9-bodysand.patch` |
| 147 | `engine-h9-nrauto.patch` | `ref/gl/gl_nrauto.c`, `gl_nrauto_rules.c`, `gl_nrauto.h`, `engine/client/cl_nrauto.c`, `cl_nrauto.h` (new); `ref/gl/gl_opengl.c`, `engine/client/cl_main.c`, `console.c`, `input/in_keys.c`, `engine/common/host.c` | xash.dll and ref_gl.dll. `h9_newrenderer_mode` auto, on or off: auto turns the new renderer on at the start if the PC suits it, and the player's own choice is kept |
| 148 | `mainui-h9-nrauto.patch` | `menus/VideoOptions.cpp` | menu.dll. New renderer: Auto, On, Off in the video options. After `mainui-h9-viewdist.patch` |
| 149 | `engine-h9-samepatch.patch` | `engine/common/h9_release.c` (`H9_Patch` new), `engine/client/cl_main.c` (`CL_H9PacketUserinfo`), `engine/server/sv_client.c` (`SV_H9PatchRefusal` new) | xash.dll. `h9_require_release` 3: a joiner needs the server's letter and its shadow patch too. |
| 150 | `engine-h9-capture.patch` | `engine/client/cl_motd.c` (`H9M_CaptureFrame`, `H9M_CaptureRow` new), `engine/platform/sdl2/vid_sdl2.c` (`VID_SaveWindowSize`) | xash.dll. `cl_h9_capture` (1): recording programs see a game that fills the screen. After `engine-h9-motdclock.patch`. The chain's last link |
| 151 | `engine-h9-updatescreen.patch` | `engine/client/cl_h9update.c` (`H9Upd_Run_f` split: `H9Upd_What`, `H9Upd_Launch`, `H9Upd_PrepStart`, `H9Upd_PrepRead`, `H9Upd_PrepFrame`, `H9Upd_PrepEnd`, `H9Upd_Result`, `CL_H9Upd_Shutdown`), `client.h`, `cl_main.c` (`CL_Shutdown`) | xash.dll. `h9_update` downloads while the game runs, with the updater hidden (`--prepare`), and says how far it is in `_h9updp*`; then the game closes and the hidden updater (`--silent`) puts the files in and starts it again. `h9_update cancel` and `seen` new. **Applies after #150** and every patch of `cl_h9update.c` |
| 152 | `mainui-h9-updatescreen.patch` | `menus/H9Updating.cpp` (new), `menus/Main.cpp` (the question's words) | menu.dll. `menu_h9updating`: the screen for it, as the join screen looks, with CANCEL, and the box with what went wrong. Without it the engine updates in the updater's own window, as before |
| 153 | `mainui-h9-logoingame.patch` | `controls/H9MenuLogo.cpp` (`Backdrop`, `Draw`), `H9MenuLogo.h` (its text) | menu.dll. The helmet and the name also stand in the menu over a running game, over Resume game, and the eyes follow the mouse there too; the smoke stays the main menu's alone. |

Not tracked here (already committed on `h9`, see `git log` in `xash3d-fwgs`):
`engine-h9-spraywad.patch` (the classic-HL "whatever's in tempdecal.wad IS
the spray" rewrite of `CL_CreateResourceList` that spraypicker above now
further builds on), and the webassembly/cloak/cmdbuf/chatmouse base commits
referenced by name in some of the rows above.

There's an existing (informal, undocumented-until-now) convention for this
exact situation: `patches\retired\` is where a tracked `.patch` file goes
once its content is permanently committed on `h9` and it no longer needs
`xash.bat`'s per-build reverse-check -- a historical copy, not a delete.
`engine-h9-spraywad.patch` went through exactly this (its commit date and
the file's retirement both land on 2026-10-23), which is how it was found
while investigating the entry below: safe in `git log`, but its retired copy
is currently an orphan in `export\` and the git mirror (robocopy's plain copy
mode never deletes a destination file that's gone from source) -- harmless,
just a stale leftover, not evidence of lost work.

Still currently uncommitted in the live `xash3d-fwgs` working tree, with
**no tracked patch file at all yet**: a menu-background-video struct
addition (`gameui_static_t.menubg_*` in `client.h`). Real, intentional
in-progress work -- not garbage, do not revert it -- but because it isn't
captured as a patch, `git stash`/`git checkout --` on `client.h` will
silently drop it, and a clean rebuild from scratch will not reproduce it.
If you touch this feature, this is a good time to give it its own tracked
patch instead of leaving it as loose working-tree state (presence, just
above, used to be in the exact same spot -- see the 2026-10-23 log entry for
how that one got fixed).

## Entry format

```
### YYYY-MM-DD -- <patch name(s)>
What changed, why, and what you verified (forward `git apply --check`,
reverse `git apply --reverse --check`, and/or a real `xash.bat` run).
```

## Log

### 2026-10-23 -- engine-h9-spraypicker.patch, engine-h9-spraycmd.patch (fixed), engine-h9-userid.patch (new)

A routine build (verifying new, unrelated `cl_h9_userid` engine edits) failed
on `engine-h9-spraypicker.patch` with "does not apply -- resolve it by hand."
Root cause, found by reading the patch's expected old-side content against
the real file: `engine-h9-spraypicker.patch` had gone stale. It was generated
against code that still had the pre-`engine-h9-spraywad.patch` sanitize/remap
logic in `CL_CreateResourceList` (an older `.patch` file's own base), but
`engine-h9-spraywad.patch` is an *already-committed* change on `h9` that
rewrote that same function to the simpler classic-HL form first -- so by the
time anyone ran a full chain rebuild, spraypicker's expected context no
longer existed anywhere. Nobody edited `engine-h9-spraypicker.patch` when
spraywad landed; it just quietly stopped matching reality and nothing
surfaced that until the next full rebuild.

While fixing it, found a second, related problem: `engine-h9-spraycmd.patch`
was a byte-for-byte duplicate of content that had *also* ended up folded into
the real uncommitted spray-picker hand-edit sitting in the working tree (the
`CL_Spray_f` command function and its registration) -- a leftover from before
that command was absorbed into the picker feature, never removed from
`xash.bat`'s chain. Left as-is, it would have either errored the same way or
silently double-applied once spraypicker was fixed.

Fix: regenerated `engine-h9-spraypicker.patch` to contain only the
`CL_CreateResourceList` remap rewrite (matching the current, post-spraywad
baseline), and regenerated `engine-h9-spraycmd.patch` to contain only the
`CL_Spray_f` function + its `Cmd_AddCommand` registration, correctly numbered
to apply *after* the fixed spraypicker. Verified both forward (`git apply
--check`) and reverse (`git apply --reverse --check`) against a from-clean-
HEAD reconstruction, not just against whatever happened to be in the working
tree at the time.

Also added `engine-h9-userid.patch` (new feature, see `docs
\CUSTOM_XASH_USERID.txt`) and registered it at the end of the chain. Its
`CL_InitLocal` registration hunk originally shared an anchor line
(immediately after `cl_ticket_generator`'s own registration) with the
uncommitted, not-yet-patched Discord-presence hook mentioned above -- moved
it to anchor after `cl_autorecord`'s registration instead so it does not
depend on presence's position at all. Verified forward+reverse against a
from-clean-HEAD-plus-spraypicker-plus-spraycmd reconstruction in a scratch
dir, not against hand-derived line arithmetic (got that arithmetic wrong
twice while working this out -- do not trust it, always verify against real
file content or a real `git apply --check`).

### 2026-10-23 -- engine-h9-presence.patch (new)

While adding `docs\CUSTOM_XASH_USERID.txt` to `export.bat`'s doc-copy list,
noticed `docs\RICH_PRESENCE.txt` was already there, describing Discord Rich
Presence as a finished, on-by-default, shipped feature (`ts_richpresence`
cvar, referenced from `ts\userconfig.cfg`). Checked: the feature was real and
fully wired (`CL_Presence_Frame()` called every frame from `host.c`'s
`Host_Frame`, confirmed via grep, not a stub) -- but it existed *only* as
uncommitted working-tree state across `cl_main.c`, `client.h`, `host.c`,
`game_launch\game.rc`, plus the untracked `cl_presence.c` (498 lines) and
`game_launch\havoc9.ico`. Exactly the risk flagged in the entry above: no
tracked patch, so `git stash`/`git checkout --`/a fresh clone would silently
lose a feature documented as already shipped.

Fixed the same way as spraypicker/spraycmd/userid above: captured a clean,
isolated patch via a from-clean-HEAD scratch reconstruction (chain-applying
the existing patches first, then adding just the presence hunks on top,
rather than diffing the live tree directly -- the live tree has userid,
menubg, and presence all mixed into the same two files). Verified forward
(`git apply --check`) and reverse (`git apply --reverse --check`) against
that reconstruction and against the real tree. Registered at the end of the
chain, after `engine-h9-userid.patch` (its `CL_InitLocal` hunk assumes
userid's registration line already exists).

### 2026-10-24 -- mainui-h9-sprayui.patch (temporary diagnostic added)

The user reports the new "none" entry from the 2026-10-23 entry below still
doesn't show in-game, despite every static check passing: the object file
and the linked `menu.dll` are both timestamped after the source edit (genuine
recompile, not a stale/cached build), no second `menu.dll` exists anywhere in
`H9XASH\` (no shadow copy), `cl_logofile` defaults to `"lambda"` which is a
real file (not an unmatched-cvar stuck state), `hideLogos` cannot be forced
true, `AddItem(logo)` is correctly reached, "Customize" has exactly one entry
point in the whole menu tree and it routes to the edited class, and
`CStringVectorModel` is a dynamic `CUtlVector` with no fixed capacity the
real logo files could be filling. Static analysis is exhausted.

Added a temporary `Con_Printf` at the end of `CLogosListModel::Update()`
printing the final row count, matching this project's own established
pattern (`engine-h9-suddendeath.patch`'s fog debug print) for exactly this
situation: get the one missing data point from a live session instead of
guessing further. Remove once the user confirms what it prints.

### 2026-10-23 -- mainui-h9-sprayui.patch (new)

Part of a separate, larger multi-codebase bug-fix pass (seven reported-broken
items across `ts_matchmode.sma`, this engine, RCBot, and waypoint data -- see
that session's plan file for the full account). This entry covers only the
patch-tracking side of the mainui piece.

Three real findings in `PlayerSetup.cpp`'s Customize-screen logo picker, none
previously tracked as a patch at all (this file had zero prior uncommitted
changes before this session -- confirmed via `git diff --stat` before
touching it, so this is a clean, newly-captured patch, not an untangling):
`Reload()` never chained up to `CMenuFramework::Reload()` (unlike sibling
menus), so the picker's selection went stale after a console-side `spray`
command on any visit after the first each session; `WriteNewLogo()` baked a
chosen color into pixels and saved to a fixed `logos\remapped.*`, a filename
the current engine's `CL_CreateResourceList()` no longer reads at all (it
converts `logos\<cl_logofile>.<cl_logoext>` directly) -- so a colored pick
through the menu was silently never used; and there was no menu entry at all
for "keep whatever's already in tempdecal.wad," by design gap rather than
bug, added as a new synthetic `none` catalog row.

Fixed the `WriteNewLogo` contract by writing straight to `filename` (the
same path `GetFullPath` already computes) instead of a separate
`remapped.*` file -- deliberately overwrites the shelf's own bitmap with the
recolored version, since `logos\*.*` is per-player customizable state, not a
read-only catalog. Caught one latent crash risk while adding the `none` row:
`UpdateLogo()` calls `CBMP::LoadFile()` then unconditionally dereferences the
result (`GetBitmapHdr()`) with no null check -- harmless today because every
real catalog entry corresponds to an actual file, but the new `none` entry
has none, so it needed the same `pos < 0`-style early-out the function
already uses, not a fix to the missing null check itself (left alone,
out of scope, every other call site still assumes a real file exists).

Verified forward (`git apply --check`) and reverse (`git apply --reverse
--check`) against the live submodule tree; confirmed the diff is exactly
these edits (`git diff --stat`, 5 hunks, no surrounding contamination)
before capturing it.

**Open suspicion, not yet confirmed:** the user raised that the sudden-death
green fog bug (investigated at length earlier, root cause never confirmed --
see session history) may be the same class of problem: a tracked patch
(`engine-h9-suddendeath.patch`, touches `server.h`, `sv_main.c`, `sv_phys.c`,
`gl_rmain.c`) silently going stale or incomplete relative to some other
change, rather than the plugin-side logic being wrong (which was already
proven correct by direct tracing). As of this entry, `engine-h9-suddendeath
.patch` reverse-checks cleanly ("in place") against the current tree, so it
is *not* currently stale in the way spraypicker was -- but that only proves
its tracked hunks match current content, not that those hunks still capture
the complete original feature. Worth a dedicated look before resuming that
investigation: diff the patch's own hunks against what the fog feature
actually needs to do, rather than re-tracing the plugin side again.

### 2026-10-26 -- engine-h9-autoconfig.patch (added earlier this day, now revised), engine-h9-deltabits.patch (new)

`engine-h9-autoconfig.patch` was added earlier on 2026-10-26 without a log
entry; this entry covers both its addition and today's revision. As first
written it queued `exec mapconfigs/<map>.cfg` in `SV_SpawnServer`, beside
`maps/<map>_load.cfg`. That ran too early: reTS's `CWorld::Precache` ->
`InstallGameRules` does `exec game.cfg` + `SERVER_EXECUTE` during worldspawn
(`reTS\dlls\gamerules.cpp:220-221`), flushing the whole buffer -- mapconfig
included -- before `pfnServerActivate`, which is where Metamod/AMXX run
`plugin_init`/`plugin_cfg` (AMXMODX `meta_api.cpp:681-684`). A cfg setting a
plugin cvar (`tsm_no_weapons 1`) hit "Unknown command", and the plugins'
global configs then ran after it and won. The exec now sits right after
`pfnServerActivate` in `SV_ActivateServer`, using `sv.name`. The `sv_main.c`
hunk only changed its comment and cvar help text.

Procedure (editing the .patch alone would have stopped the build: the old
hunks were in the tree, so neither the reverse check nor the forward apply
would succeed): reverted the old patch from the tree with `git apply
--reverse`, confirmed `sv_init.c` was back at HEAD and `sv_main.c` carried
only `engine-h9-suddendeath.patch`'s `SV_H9FogCvars();` line, made the edits,
then regenerated from `git diff` with suddendeath's hunk removed from the
`sv_main.c` section and no `diff --git`/`index` lines (the format every other
tracked patch uses).

`engine-h9-deltabits.patch` is new. `delta.lst` (TS/reTS ship the same file)
sends `viewmodel`, `modelindex` and `weaponmodel` in 10 bits, and
`Delta_ClampIntegerField` silently pins any larger value to 1023 (the warning
is `_DEBUG` only). `h9_tsrp_hive` reserves model slots 1..873 for its own
brush models before the game precaches anything, so every model past #1023 --
non-primary weapons and ~359 props/sprites -- drew as model #1023. The patch
raises those fields to `MAX_MODEL_BITS`, entity-index fields to
`MAX_ENTITY_BITS` (+1 signed), and `owner` to `MAX_CLIENT_BITS + 1`, at parse
time in `Delta_ParseField`, printing one console line per widened field per
run. Nothing else in the chain touches `net_encode.c`.

Verified: both patches reverse-check in place; round trip for each (`git
apply --reverse`, file back at HEAD, `git apply --check`, `git apply`, in
place again); then a reverse check of every patch in `xash.bat`'s order --
the four webassembly patches and all 19 here -- all in place. Registered
`engine-h9-deltabits.patch` in `xash.bat` after autoconfig, and added both
to its ENGINE.txt list and the `xash.dll` description.

### 2026-10-28 -- engine-h9-presence.patch (regenerated)

The card's details line now names every mode instead of only siege or "Match
Mode". New `H9P_Mode()` in `cl_presence.c`, in order: the server's
`tsm_pres_mode` key ("siege", "uplink", "survival", "mechwarrior"; a
non-empty `tsm_pres_siege` still means Siege, for older plugins); then the
map's name -- `h9_te_` Team Elimination, `h9_siege_` Siege, `h9_up_` Capture
the Uplink, `h9_mw_` Mech Warrior, `h9_ws_` Wave Survival, `h9_dm_`
Deathmatch, `h9_tdm_` Team Deathmatch, `h9_ctb_` Capture the Briefcase,
`h9_ctf_` Capture the Flag, and a name starting `rp_`/`tsrp_` or holding
`_rp_`/`_tsrp_` Roleplay; then "match" from an H9 server is Match Mode; and
anything else (a stock `ts_` map) is Deathmatch. `H9P_Activity()` adds the
progress `tsm_pres_prog` carries: each side's zones in Capture the Uplink,
the wave in Wave Survival. ts_matchmode 1.54-modes2 publishes
`tsm_pres_mode` as "match"/"siege"/the claimed mode's key whenever
`tsm_enabled` is on.

Only the `cl_presence.c` new-file section changed (498 -> 591 lines, blob
`ee2632a5`), rebuilt from the live file; the `cl_main.c`, `client.h`,
`host.c`, `game.rc` and `havoc9.ico` sections are untouched. Verified:
reverse check in place against the live tree; round trip (`git apply
--reverse`, `cl_presence.c` gone, `git apply --check`, `git apply`) with every
file byte-identical afterwards. No other patch touches `cl_presence.c`.

### 2026-10-31 -- freevgui-h9-fonts.patch (new)

VGUI1 text (the chat, menus, scoreboard, MOTD) took its fonts from Windows by
name, so only an installed font could be used. `FontPlat_Win32::init` in
`platform/win32/font.cpp` now, once per process: registers every `.ttf`/`.otf`
in `<exe dir>\<game>\resource\fonts` and `valve\resource\fonts` with
`AddFontResourceExA(FR_PRIVATE)` (the game is taken from `-game` on the command
line, `valve` without one); reads `fonts.txt` there (the game's, else valve's),
whose `font <asked> = <face> [size <percent>] [weight <n>]` lines map a requested
face onto another; and creates the GDI font in the mapped face, height and
weight. The font keeps the name and size it was asked for, which is what
freevgui's font cache matches on. Lines not starting with `font` (the console
line, comments) are ignored. See docs/CUSTOM_FONT.txt.

Made against freevgui HEAD c83f47f (freevgui.patch and freevgui-h9-scheme.patch
already committed there); the only file touched is `platform/win32/font.cpp`,
which neither earlier patch changes. Registered in `xash.bat` after the scheme
patch, in its ENGINE.txt list and the `vgui.dll` description. Verified: reverse
check in place against the live tree; round trip (`git apply --reverse`, file back
at HEAD, `git apply --check`, `git apply`, byte-identical, in place again); `xash.bat
engine` lists it in place and builds vgui.dll with font.cpp clean under werror.

### 2026-10-31 -- engine-h9-concolor.patch (new)

TS's chat sets a text colour once and then draws each of its lines with
`DrawConsoleString`. FWGS's `pfnDrawConsoleString` used the set colour for one
string and reset it to white, so only the first chat line came out in the set
colour and the rest white. GoldSrc draws a console string with no colour set in
the player's con_color. Now `pfnDrawConsoleString` uses the colour set by
`pfnDrawSetTextColor` for the next string only, and draws a string with none set
(alpha 0: never set, or used by the string before) in `g_color_table[7]`, the
console's colour from con_color.

Made with `git diff` against xash3d-fwgs HEAD 17c23c81; `cl_game.c` had no
uncommitted change from another patch (sprguard's part of it is committed).
Registered last in `xash.bat`, after deltabits, and in its ENGINE.txt list and
the `xash.dll` description. Verified: reverse check in place against the live
tree; round trip (`git apply --reverse`, `cl_game.c` back at HEAD, `git apply
--check`, `git apply`, byte-identical, in place again); `xash.bat engine` lists
it in place and builds xash.dll with `cl_game.c` clean.

### 2026-10-31 -- engine-h9-consolemusic.patch (new)

`S_StreamBackgroundTrack` stopped feeding the background track whenever the
console was open: a track started from the menu (the main menu's `mp3 loop`) is
paused when `key_dest` is anything but `key_menu`, and the console is
`key_console`; on a background map the console paused it outright. Opening the
console over the main menu froze the music until it closed. Now a menu track
plays while `key_dest` is `key_menu` or `key_console`, and the background-map
branch no longer pauses for the console; a track started in a game still pauses
in the menu as before.

Made with `git diff` against xash3d-fwgs HEAD 17c23c81; no other patch touches
`s_stream.c`. Registered last in `xash.bat`, after concolor, and in its
ENGINE.txt list and the `xash.dll` description. Verified: reverse check in place
against the live tree; round trip (`git apply --reverse`, `s_stream.c` back at
HEAD, `git apply`, byte-identical, in place again); `xash.bat engine` lists it
in place and builds xash.dll with `s_stream.c` clean.

### 2026-10-31 -- engine-h9-chatinput.patch (new)

The line typed into with `messagemode` / `messagemode2` (say:, say_team:) was
drawn by `Con_DrawNotify` at the top left of the screen, below the notify lines,
unless the client exports Xash's `pfnChatInputPosition`, which no GoldSrc client
does, TS's included; TS's chat lines are at the bottom left. Now the client's
DrawConsoleString is `pfnDrawConsoleStringNoted`, a wrapper beside the
`gEngfuncs` table that notes, per frame (`host.framecount`), the left edge and
bottom of the strings drawn in the lower-left area (x under a third of the width,
y below half the height: the chat) and then calls `pfnDrawConsoleString`;
`CL_ChatLinesPosition` hands the position over. `Con_ChatInputPosition`, used
by both `Con_DrawNotify` (the line) and the input rect for on-screen keyboards,
lets the client's `HUD_ChatInputPosition` move it first; when that leaves it
where it was, the line goes under the chat lines, or with none on screen where
the HL SDK's chat area ends (x 10, one line above the 60-pixel HUD margin).
"Leaves it where it was" matters: reTS's client.dll exports the HL SDK's own
`HUD_ChatInputPosition`, which moves the line only while spectating, so a rule
of "only for clients without the export" (the first version) never applied
under H9XASH. The HUD is drawn before the console overlay in `V_PostRender`, so
the position is from the same frame.

A wrapper rather than lines in `pfnDrawConsoleString`, because that function is
engine-h9-concolor.patch's hunk: a second patch inside it would make concolor
fail `xash.bat`'s reverse check (the first try did exactly that and stopped the
build at concolor). Made from snapshots of the two files as the tree had them
(cl_game.c carrying concolor uncommitted). `CL_ChatLinesPosition` is declared in
`console.c` rather than `client.h`, which other patches change. Registered after
consolemusic, last in `xash.bat`, and in its ENGINE.txt list and the `xash.dll`
description. Verified: concolor, consolemusic and chatinput all reverse-check in
place together against the live tree; round trip (`git apply --reverse`, both
files back to their snapshots, `git apply`, byte-identical); `xash.bat engine`
lists every patch in place and builds xash.dll with both files clean.

### 2026-10-31 -- mainui-h9-hover.patch (new)

The menu plays `uiStatic.sounds[SND_MOVE]` when the pointer moves onto another
item (`CMenuItemsHolder::MouseMove`) and when the arrow keys move the cursor
(`CMenuItemsHolder::Key`), but FWGS's `uiSounds[]` leaves that slot empty, so the
menu had no hover sound. The patch names `media/launch_move1.wav` for it; as for
the other menu sounds, a missing `media/` file is looked for under
`sound/common/`, where valve_replacements' `tools/make_menu_sounds.mjs` writes it.
`SND_ROLLOVER` stays empty: nothing in mainui plays it.

Made from a snapshot of `BaseMenu.cpp` as the tree had it (an uncommitted hunk at
its lines 36-43 from another patch, well away from `uiSounds[]`); LF line
endings, as the index stores the file and the other mainui patches are.
Registered in `xash.bat` after mainui-h9-sprayui, in its ENGINE.txt list and the
`menu.dll` description. Verified: it and engine-mainui, mainui-h9-gamestartup and
mainui-h9-sprayui all reverse-check in place together against the live tree;
round trip (`git apply --reverse`, `BaseMenu.cpp` back to its snapshot, `git
apply`, byte-identical); `xash.bat engine` lists it in place and builds menu.dll
with `BaseMenu.cpp` clean.

### 2026-10-31 -- engine-h9-presence.patch (regenerated)

The Discord card showed mixed-up values ("Siege 6", "Alive: MSR 6/siege"):
`H9P_Activity` kept the pointers from eight `Info_ValueForKey` calls, but that
function returns one of four static buffers it reuses in turn, so the last four
reads wrote over the first four (side 1's total became the mode key, the siege
progress an alive count). Each value is now copied into its own local buffer as
it is read, and the attacking side and the mode are worked out after the copies.

Only the `cl_presence.c` new-file section changed (591 -> 596 lines, blob
`88907ed4`), rebuilt from the live file; the other sections are untouched.
Verified: reverse check in place against the live tree.

### 2026-10-31 -- engine-h9-bigworld.patch (new)

A map wider than the stock +/-4096 box (New Byzantium) needs two things past it. WRITE_COORD, which carries
the positions of temp entities, sounds and the like, is a 16-bit count of eighths of a unit (+/-4096) unless
the engine's ENGINE_WRITE_LARGE_COORD feature is on (whole units, +/-32768); and the origin fields of
`ts\delta.lst` (entities 16 bits / 8, players 18 / 32, events 16 / 8: +/-4096) are widened alongside this
patch (to 19 / 8, 21 / 32, 19 / 8; clientdata 23 / 128, custom entities 19 / 8: +/-32768), the server
sending its tables to every client. Engine features come from a game's physics interface, which TS has
not, so `SV_SpawnServer` now turns ENGINE_WRITE_LARGE_COORD on itself when the world model's bounds reach
past +/-4096, and off again for a map that fits (only if it turned it on, so a game that asks for it keeps
it). The features reach each client in svc_serverdata, as before.

Made from a snapshot of `sv_init.c` as the tree had it (engine-h9-autoconfig.patch's hunk in
`SV_ActivateServer` is far from this one, by the world's load); both reverse-check in place together.
Registered last in `xash.bat`, after chatinput, in its ENGINE.txt list and the `xash.dll` description.
Verified: reverse check in place against the live tree.

Also `sv_game.c`'s `pfnWriteCoord`: with big-world coordinates on, the first test map
(h9_tsrp_bigtest) was stuck in TS's slow motion. The game DLL's own user messages are read by its client
library, whose READ_COORD divides by 8 whatever the engine does, so a value TS sends with WRITE_COORD came
out an eighth of itself. A coordinate written into a user message (`svgame.msg_index` 0 and up) keeps the
classic eighths now; the engine's own messages (temp entities and the like, read by the engine) take
big-world's whole units.

### 2026-11-01 -- engine-h9-websound.patch (new)

For the browser build of the engine (the H9 web client, havoc9.org\webclient). A frame in a browser can
run long: a game file is fetched the first time the engine reads it, and many players draw through
software WebGL. When a frame outlasts `_snd_mixahead`, the sound device has played past `paintedtime`;
`S_UpdateChannels` then painted from the old `paintedtime`, into ring-buffer space the device had
already played, and that late sound was heard a whole buffer later: doubled sounds, garble in a fight.
Quake's mixer moved `paintedtime` up to `soundtime` in that case; this tree had lost that. The patch
puts it back after `S_GetSoundtime`. It also mixes at least 0.2 s ahead, whatever `_snd_mixahead`
says: a first version gave the cvar a default of 0.2, but TS 3.0's own config.cfg, the one a new
browser player starts with, sets `_snd_mixahead "0.1"`, and the browser's log showed 0.1 in force.
The cvar keeps its 0.12 default and its definition is untouched.

Both changes are inside `#if XASH_EMSCRIPTEN`, so the Windows build compiles exactly as before (the
catch-up would help a native hitch too; it was kept to the browser so H9XASH is unaffected). Written
for H9 from the description in havoc9.org\webclient\DEPLOY.txt section 11; no file of the msr-web kit
was copied.

Made with `diff -u` against xash3d-fwgs HEAD's `s_main.c` (no other patch, tracked or webassembly,
touches that file, so it cannot overlap another patch's context). Registered last in `xash.bat`, after
bigworld, in its ENGINE.txt list and the `xash.dll` description. Verified: `git apply --check` against
the live tree; applied; reverse check in place; round trip (`git apply --reverse`, `s_main.c` back at
HEAD, `git apply --check`, `git apply`, byte-identical); then a reverse check of every patch in
`xash.bat`'s order, all in place. Built for the browser with emsdk 6.0.12 (`waf build`, werror on,
clean) in a copy of the tree, webclient-build\xash3d-fwgs, and run in Opera GX: the engine reaches the
main menu with the mixer up ("Using SDL audio driver: emscripten @ 44100 Hz").

### 2026-11-01 -- engine-h9-cvarresync.patch (new)

Third-person camera cvars set from the console could stay where the client had put them. The HL SDK
camera that TS's client keeps (reTS `cl_dll\in_camera.cpp`) writes `cam_idealpitch`, `cam_idealyaw` and
`cam_idealdist` through the cvar pointer in `CAM_Think` (`->value`, the string untouched), and its
`snapto` command flips `cam_snapto->value`. `Cvar_SanitizeAndSet` returned early when the new string
equalled the stored one, so after `+camin`/`+camout`/`+campitchup`/`+cammousemove`/`snapto` had moved a
value, setting the string the cvar still held (`cam_idealdist 100`, `cam_snapto 0`) changed nothing.
GoldSrc's `Cvar_DirectSet` copies the string and re-reads the value on every set. Now the early return
first reads the value from the string again and calls `Cvar_Changed` when it differs; the string, the
userinfo and the "changed to" broadcast stay as before. This covers the console, configs,
`Cvar_Set`/`Cvar_SetValue` from the DLLs and the menu (all through `Cvar_DirectSet`). The `set` and
`reset` commands (`Cvar_Set2`, FWGS's own, not in GoldSrc) keep their own early return.

Note for whoever reads this about the camera: TS's camera does not use `cam_idealdist` for the
position, and it uses `cam_back`/`cam_right`/`cam_up` only while `cl_camtype` is 3 (reTS `view.cpp`,
`V_CalcNormalRefdef`); types 0, 1, 2 and anything else are fixed offsets. That is a client rule, the
same on GoldSrc, not something this patch changes.

Made with `git diff` against xash3d-fwgs HEAD 17c23c81 (`cvar.c` had no uncommitted change; no other
patch, tracked or webassembly, touches it). Registered last in `xash.bat`, after websound, in its
ENGINE.txt list and the `xash.dll` description. Verified: reverse check in place against the live tree;
round trip (`git apply --reverse`, `cvar.c` back at HEAD, `git apply --check`, `git apply`,
byte-identical, in place again); `xash.bat engine` (run with `JOBS=6`) lists all 27 patches in place,
compiles `cvar.c` without a warning and installs xash.dll into H9XASH.

### 2026-11-01 -- engine-h9-webmenu.patch (new)

For the browser build (the H9 web client). Two things the browser build lacked, both inside
`XASH_EMSCRIPTEN` so the Windows build compiles exactly as before.

The main menu's background video. The CIN_MENUBG work (uncommitted in the tree: `cl_gameui.c`'s
`UI_PrecacheMenuBgVideo`/`UI_DrawMenuBgVideo`, mainui's `BackgroundBitmap.cpp`) plays
`media/<ui_background_video_file>` through the AVI functions, which the browser build compiled as
`avi_ffmpeg.c`'s no-FFmpeg stubs, so the menu showed its plain colour. A new `#elif XASH_EMSCRIPTEN`
branch, between the FFmpeg branch and the stubs, implements the same functions with the page as the
decoder: `AVI_OpenVideo` asks `Module.video.open(path)` (EM_JS) for a handle and the picture size,
`AVI_Think` asks `Module.video.frame` to write the current picture into `Avi->dst` as RGBA when it
has a new one, then uploads it with `GL_UpdateTexture( ..., PF_RGBA_32 )` and draws it with
`R_DrawStretchPic`, setting the same render mode and colour first as the FFmpeg branch does. The page
loops the video itself (`AVI_REWIND` only reports whether it is active); no sound. `AVI_Initailize`
is left as it is, so it still reports no AVI support and `AVI_LoadVideo`'s cinematics stay off: only
the menu background, which `cl_gameui.c` opens directly, uses the branch. H9's menu video is an MJPEG
AVI (each frame a complete JPEG), which client.js decodes with the browser's own JPEG decoder.

Quit and minimize. The browser build's `Host_Main` sets no jump buffer (`setjmp` is under
`!XASH_EMSCRIPTEN`), so `Sys_Quit`'s `Host_ExitInMain` longjmp-ed to an unset buffer after the
shutdown while the main loop went on calling the freed engine: the menu's X, Quit and the console's
quit left a dead canvas. In the browser build `Sys_Quit` now cancels the main loop, calls
`Module.callbacks.gameQuit( error )` (error is 1 when `Sys_Error` brought it there, `HOST_ERR_FATAL`)
and ends the call with `emscripten_exit_with_live_runtime()`, which does not return, as `Sys_Quit`
must not. `Platform_Minimize_f` (the menu's minimize button) calls `Module.callbacks.gameMinimize()`
instead of `SDL_MinimizeWindow`, which a page cannot do. client.js answers: back to the site's front
page, or the error on screen; minimize leaves full screen.

Made with `diff -u`: `system.c` and `vid_sdl2.c` against HEAD (no uncommitted change in either);
`avi_ffmpeg.c` against a snapshot of the file as the tree had it, with the CIN_MENUBG work, so only
the new branch is in the patch. Its hunk is about 60 lines from the CIN_MENUBG work's nearest change
(`avi[3]`) and has none of its lines as context, and it applies to HEAD's file as well. No other patch,
tracked or webassembly, touches the three files. Registered last in `xash.bat`, after cvarresync, in
its ENGINE.txt list and the `xash.dll` description. Verified: reverse check in place against the live
tree; forward check and apply on copies of the three files as they were before the change, each then
identical to the live file; a reverse check of all 28 patches in `xash.bat`'s order, all in place. Not
yet built: no emcc build was allowed while a map compile ran.

### 2026-11-01 -- engine-h9-phsbudget.patch (new)

New Byzantium froze a listen server, or ran it out of memory, while the map loaded. A multiplayer
server builds the world's PHS (`Mod_CalcPHS`, called when `svs.maxclients > 1`): it decompresses every
leaf's PVS and ORs together the rows of every leaf each one sees, in one allocation of
`rowbytes * (numleafs + 1) * 2` bytes, then compresses the result into an array that grew by one
`Mem_Realloc` per row. Both grow with the square of the leaf count: for New Byzantium's 46,744 leaves
that is 521 MB at once in a 32-bit process, and each realloc copying all the rows before it. The hive
(23,797 leaves) needs 135 MB and loads.

Past a budget of 192 MB, between the two, no PHS is built and the console says so. `Mod_FatPVS`
already treats every leaf as audible when it is asked for a PHS the world does not have, so sounds and
PAS messages reach every player: more traffic on a big map, nothing wrong. Below the budget the
compressed rows are measured in a first pass and the array is allocated once, so a large map's PHS no
longer costs a quadratic amount of copying. The budget is a constant in `Mod_CalcPHS`.

Made with `diff -u` against HEAD's `mod_bmodel.c` (no uncommitted change in it; no other patch, tracked
or webassembly, touches the file). Registered last in `xash.bat`, after webmenu, in its ENGINE.txt list
and the `xash.dll` description. Verified: reverse check in place against the live tree; forward check on
a copy of the file as it was before the change.

### 2026-11-01 -- engine-h9-phsbudget.patch (work budget)

A later New Byzantium build froze the load again, with this patch in place. Its world has 26,388
leaves, so the PHS needs only 166 MB and passed the memory budget; but it was compiled with a draft
vis (`-fast`), and from the average leaf 15,842 leaves (60%) are visible. Building the PHS merges one
row of 3,300 bytes for every visible leaf of every leaf: about 1,300 GB of OR operations, hours of a
server at 100% of one core with nothing logged after "Building PHS...".

`Mod_CalcPHS` now also counts the visible leaves from the compressed PVS before allocating anything
(its zero runs skipped; a leaf without visinfo counts as seeing every leaf, as `Mod_DecompressPVS`
treats it) and builds no PHS when the merging would pass 8 GB, a few seconds of work. The console
names both numbers. The memory budget is unchanged.

Made with `git diff HEAD -- engine/common/mod_bmodel.c` (still the only patch touching the file).
Verified: reverse check in place against the live tree; a dedicated server from the repo's H9XASH,
with xash.dll built from the h9 tree minus the unfinished engine-h9-motd.patch, loaded the build in
8 seconds ("PHS not built: 26389 leaves see 15841 leaves each on average, 1284 GB of merging, past
the 8 GB budget"), where the previous xash.dll stopped at "Building PHS...".

### 2026-11-01 -- engine-h9-motd.patch (new)

The splash MOTD (docs\H9_MOTD.txt): a server host can show a picture or a web page at join in place of
TS's text MOTD, the way Source servers do, off unless the host turns it on. The server side is
`h9_motd.sma`; this patch is the client side, in the engine so that it works whatever client library
is loaded and in both builds.

Transport. `h9_motd.sma` registers the `H9Motd` user message and sends it to each H9 client (those
with the `h9_clientid` userinfo key) on its first `PlayerPreThink` of a map, which runs before the
game's own `PreThink` -> `UpdateClientData` -> `InitHUD` -> `SendMOTDToClient`; a user message sent
from `client_putinserver` is dropped by `SV_Multicast` (the client is not `cs_spawned` yet). The
message comes in parts like TS's MOTD (a byte, 1 on the last part, then a string) and makes an info
string: type (image or page), show (connect or map), the picture's and the page's addresses, the
title, and asked (the player typed motd). `cl_motd.c` parses it itself: `Info_ValueForKey` stops
values at 127 characters. `CL_ParseUserMessage` hands every user message to `CL_Motd_UserMessage`
after reading its bytes, next to the engine's own ScreenShake/ScreenFade handling: `H9Motd` never
reaches the client library (which has no handler for it), and TS's `MOTD` parts are held while a
splash loads, dropped once it shows, and dispatched to the client library as they came
(`CL_DispatchUserMessage`) when it fails, so the player then gets TS's text window. A client without
this patch skips `H9Motd` (no pfn) and shows the text.

Native build. The picture is fetched with `HTTP_GetToMemory` (mbedTLS, cacert.pem from extras.pk3),
refused over 2 MB, refused over 2048 px a side from its header before decoding, decoded by imagelib
(PNG, TGA, BMP) and drawn by `CL_Motd_Draw` from `V_PostRender`, after `VGui_Paint`. A page cannot be
drawn: its picture, or the held text, with OPEN PAGE, which shows the whole address and opens
`Platform_ShellExecute` on a click of OPEN IN BROWSER only. While it is up `Key_Event` and
`IN_MouseEvent` give it the keys and clicks (the console key excepted; the release of anything it
took is its too), `IN_Commands` turns the game's mouse off (`IN_DeactivateMouse`) and back on after,
and sends no look events; it draws its own pointer when VGUI has not shown the system's. Addresses
must be https with a host name; 10 s for the picture, then the text. `CL_ClearState` takes it down at
a new map; `CL_Disconnect` clears the once-a-connection flag.

Browser build. `CL_Motd_Frame` hands it to the page (`EM_JS` -> `Module.motd.show`, client.js), which
answers with the restricted command `h9_motd_result 1|0`; no answer in 10 s, or no `Module.motd`, and
the text is shown.

Made with `diff -u` of `cl_main.c`, `cl_view.c`, `parse/cl_parse.c`, `input/in_keys.c` and
`input/input.c` against copies taken before the change (the tree as the whole chain leaves it), and
the two new files against /dev/null. Registered last in `xash.bat`, after phsbudget, in its
ENGINE.txt list and the `xash.dll` description. Verified: a reverse check of all 30 patches in
`xash.bat`'s order against the live tree, all in place (a first cut put the `cl_main.c` include right
after `msr_webauth.h`, which broke `engine.patch`'s reverse check, hence its place after `client.h`);
a forward check and apply on a copy of the five files as they were before, the result the same text
as the live tree; a syntax-only compile of `cl_motd.c` and the five edited files with clang, once in
cl mode with the native build's own include paths and defines (build\compile_commands.json) and once
for wasm32-emscripten with the browser build's: no error, and no warning in `cl_motd.c`. Not built:
the engine build (`xash.bat engine`) and the browser build are left to the user's schedule.

### 2026-11-01 -- engine-h9-motd.patch (regenerated: the page shown inside the game)

The user wants a server's web page displayed as the MOTD, as Source games do, not only offered as a
link. FWGS has no HTML renderer, so the page is hosted by Microsoft Edge WebView2, through a small
helper of H9's own: `h9webview.dll`, built from `xash3d-h9-patches\webview\h9webview.cpp` by
`webview\build_webview.bat` (32-bit MSVC, static CRT, the WebView2 SDK 1.0.4258.31 from NuGet in
`deps\`, its loader linked in statically: the DLL imports only urlmon, ole32, oleaut32, advapi32,
user32 and kernel32; 226,304 bytes then, 248,320 with the proxy below, which adds ws2_32). `xash.bat`'s engine step builds it into `stage\webview` and
copies the DLL, its `.patch` (which carries its whole source) and the SDK's licence into H9XASH.

`cl_motd.c` loads the helper by its full path beside `HAVOC 9.exe` and calls it by name
(`H9WV_ApiVersion`, `H9WV_Runtime`, `H9WV_Wine`, `H9WV_Open`, `H9WV_Place`, `H9WV_Close`). A page splash
is a new state, `H9M_PAGE`: the view is made hidden in the game's own window (`R_GetWindowHandle`),
the page's picture is fetched alongside, and the panel opens with the page once it has loaded; it
keeps the title, "Web page at <host>" (the page's host as it navigates) and CLOSE (ESC) around it, with
no OPEN PAGE. The view's child window is placed over the panel's body every frame and hidden whenever
the panel is not up, the console or the menu is, or the confirm box is (which takes the page's new
windows too). When the page cannot be shown -- no helper, no runtime, exclusive full screen (Xash
minimizes the window when it loses the keyboard, `VID_RestoreScreenResolution`), Wine or Proton
without `cl_h9_motd_wine`, a failed or HTTP-error first load, nothing within 10 s, or a view that stops
later -- the panel is the fallback: "This page could not be shown here.", the picture or the held
text, OPEN PAGE; the reason goes to the console. Reports from the helper arrive inside the game's
message loop and are only noted; the frame acts on them. `IN_ActivateMouse` now asks
`CL_Motd_KeepsMouse` first, because clicking into the page takes the window's focus and focus coming
back would otherwise turn mouse-look on under the panel. `CL_Shutdown` resets the splash so the view
closes while the window still exists. The helper's lockdown is listed in `h9webview.cpp` and
`docs\H9_MOTD.txt`.

Also: the address check refuses localhost's family and the usual private names (.local, .lan,
.internal and the like), as the helper, the plugin and the web client now do.

Made, as before, with `diff -u` of the five edited files against copies taken before any of this
work, and the two new files against /dev/null; the new hunks (`CL_Shutdown`, `IN_ActivateMouse`) sit
clear of presence's and chatmouse's contexts. Verified: a reverse check of all 30 patches in
`xash.bat`'s order, all in place, after the coordinator's phsbudget work budget too; a forward check
and apply on copies of the five files as they were before, the same text as the live tree; syntax-only
compiles of `cl_motd.c`, `cl_main.c` and `input.c` with clang, native (the build's own flags) and
wasm32 (the browser build's), clean. The helper was built for real and driven from a hidden test
window against the installed runtime (156.0.4314.58): google.com and github.com (which refuses
framing) load; http, an IP address and localhost are refused before anything starts; an expired
certificate, a 404, an unknown host and an https-to-http redirect each report a failure. Not built:
the engine (`xash.bat engine`), left to the user's schedule; nothing was run in the game.

### 2026-11-01 -- engine-h9-motd.patch (regenerated: the security audit's findings)

Three findings from the security audit of the splash MOTD, fixed in the same patch.

1. "No IP address" was a rule about how a host is spelled, so `0x7f.1` (which the resolver reads as
   127.0.0.1) or any DNS name pointing into the player's network got past it. Now the address is judged
   after it is resolved. The picture: `HTTP_GetToMemoryEx( ..., HTTP_MEM_PUBLIC_ONLY | HTTP_MEM_VERIFY_TLS )`
   (`net_ws.h`); `HTTP_FileResolveNS` refuses an address that is not public unicast (loopback, private,
   link-local, CGNAT, benchmarking, documentation, multicast, reserved; IPv6 outside global unicast, its
   documentation/Teredo/ORCHID blocks, and the IPv4 inside a mapped, NAT64 or 6to4 address held to the IPv4
   rules), on the first request and on every redirect. The address checked is the one the socket connects
   to (`file->addr`), so the name cannot be re-pointed in between. The embedded page: `h9webview.dll` now
   runs a CONNECT-only proxy on 127.0.0.1 and starts WebView2 with `--proxy-server` to it,
   `--proxy-bypass-list=<-loopback>` (loopback goes through it too) and
   `--force-webrtc-ip-handling-policy=disable_non_proxied_udp`; the proxy resolves each host itself,
   refuses the whole name when any address is not public, and tunnels to the address it checked. Plain
   http through it is refused. That covers every connection of the page, not only navigations: frames,
   subresources, fetch and WebSockets. The navigation rules stay as the first line.
2. The picture's https fetch no longer proceeds unverified: `HTTP_TlsVerifies()` (`net_http_tls.c`) is
   true only with a CA bundle loaded and `http_tls_insecure` off, and a `HTTP_MEM_VERIFY_TLS` request is
   refused otherwise (and refused for plain http). The bundle H9XASH loads is `cacert.pem` from
   `valve\extras.pk3` (the engine's `FS_LoadFile( http_tls_cafile )`, default `cacert.pem`): no other
   `cacert.pem` is in H9XASH's search path; the "4 certificate(s) ... failed to parse" warning comes from
   that bundle, the rest of which loads.
3. `client.js`: the auditor's own change (outside `motdOverlay`) is kept.

Also: under Wine, the console line for a missing runtime now points to Microsoft's Evergreen Standalone
Installer run in the prefix (winetricks has no WebView2 verb).

Made and verified as before: `diff -u` against the pre-edit copies (the four HTTP-client files were clean
at HEAD and are now in the patch), a reverse check of all 30 patches in `xash.bat`'s order, all in place,
a forward round trip on the pre-edit copies, the same text as the live tree; syntax-only compiles of
`cl_motd.c`, `net_http_xash.c` and `net_http_tls.c`, native and wasm32, clean. The helper rebuilt and
driven from the hidden test window: google.com, github.com and example.com load through the proxy;
localtest.me (127.0.0.1) and 10.0.0.1.nip.io fail ("it leads to a private or reserved address"); `0x7f.1`
is refused before anything starts. Not built: the engine.

### 2026-11-01 -- engine-h9-travel.patch (new), engine-h9-motd.patch (regenerated: panels and the server's name)

`h9_travel`, the engine half of `docs\H9_COMMUNITIES.txt` section 9: a server's offer to send the player
to another server, which only the player can accept. FWGS refuses `connect` from a server (it is
`CMD_PRIVILEGED`), so until now a community portal could only print an address to type.

- `client/cl_travel.c` (new): `h9_travel <a.b.c.d:port> [name]`, registered with `Cmd_AddCommand` (not
  restricted, so a server's stufftext reaches it). It never connects by itself. It puts up a prompt the
  engine draws: "Travel to <name>?", the address, "Offered by the server you are on: <its name>, <the
  address the netchan is connected to>", a 15 s countdown, YES (Y) and NO (N). Only Y, Enter or a click
  on YES runs `connect <address>` through `Cbuf_AddText`; N, Esc, NO, 15 s, a new map or a disconnect drop
  it. Refused with an "H9 TRAVEL:" console line: `cl_h9_travel 0` (new; archived, privileged, default 1);
  anything but a strict IPv4 address and port (decimal octets without leading zeros, no names, port
  1-65535); a loopback, private, CGNAT or link-local address unless the current server is itself on one,
  and multicast or reserved always; a second offer while one is up; one less than 10 s after the last
  ended; a fifth from the same server within 120 s. Dropped silently: the server the player is on, not in
  play, a demo. The userinfo key `_h9travel` ("1" while `cl_h9_travel` is on, "0" when off) tells a server
  the command is there. The browser build asks the page (`Module.travel.reachable`, client.js, from
  `/api/servers` and the page's JOIN list) whether its relay reaches the address; for one it does not,
  the prompt says so and offers only OK.
- `client.h`: the `CL_Travel_Init` prototype, after `SCR_DrawNetGraph`'s. `cl_main.c`: `CL_Travel_Init()`
  in `CL_Init`, right after `VID_Init()`, clear of every other patch's context.
- `engine-h9-motd.patch`, regenerated for it. A later patch cannot change `cl_motd.c` (a new file in the
  motd patch, whose reverse check needs it byte for byte), so the motd patch carries what the prompt
  needs. `cl_motd.h` exports the panel kit (`H9UI_Fill`, `H9UI_Line`, `H9UI_Button`, ...) and a registry,
  `H9UI_AddPanel`: each registered panel gets the keys, the mouse and a frame before the splash, is drawn
  above it and is reset with it; `CL_Motd_Active` counts them, and the embedded page is hidden while one
  is up. It also keeps the server's name from TS's own `ServerName` user message (the hostname, sent at
  every join; an FWGS server's serverinfo has no hostname) for `H9UI_ServerName`, cleared on disconnect;
  the message still goes on to the client library.

Made with `diff -u`: the travel patch against copies of `cl_main.c` and `client.h` taken with the whole
chain applied, motd included. For the motd change the travel patch was taken out (`git apply --reverse`),
the motd patch regenerated from its own pre-edit copies and the travel patch put back, so neither carries
the other's lines. Verified: the reverse check of all 31 patches in `xash.bat`'s order, all in place; a
forward round trip of the last two (both taken out, then applied again in order), the 13 files they touch
byte for byte the same; syntax-only compiles of `cl_motd.c` and `cl_travel.c`, native and wasm32, clean;
the address rules extracted into a unit test, 32 cases passing. `h9_community.sma` sends `h9_travel` to a
client with `_h9travel "1"` (amxxpc clean). Not built: the engine.

### 2026-11-01 -- engine-h9-slots128.patch (new), mainui-h9-slots128.patch (new)

The engine half of `docs\PLAYER_LIMIT_128.txt`: built for 128 player slots, servers to run at 64, every
default still 32.

- `MAX_CLIENT_BITS` 7, `MAX_CLIENTS` 128 (`common/xash3d_types.h`, and the menu's copy in its own patch).
  `SV_InitGame`'s clamp, every array sized by it and the server browser's filter follow.
- The two messages that carry a slot in `MAX_CLIENT_BITS` bits keep 5 (`MAX_CLIENT_BITS_LEGACY`, new in
  `protocol.h`) on a server of 32 slots or fewer, so it sends exactly what it did, and GoldSrc's pings,
  which reuse `CL_UpdateUserPings`, stay right. A server of more slots sends `svc_h9updateuserinfo` (54)
  and `svc_h9pings` (55), the same messages with the slot as a byte (54 and 55 were unused in Xash's
  protocol; GoldSrc's 54 and 55 are parsed on their own path). The width cannot follow `svc_serverdata`'s
  maxclients: the reliable broadcast reaches a client before it.
- An older or stock client cannot read them, so a server of more than 32 slots refuses any client without
  `NET_EXT_H9_SLOTS128` (bit 24 of the connect `ext`, which the client now sets on every non-loopback
  connect) with "This server needs a newer H9XASH: download it from https://havoc9.org/downloads/ ...". The
  local client of a listen server is exempt. Older servers ignore the bit.
- The voice listeners were one `uint` a client, `BIT( i )` past 31 shifting out of range: a bit array of
  `MAX_CLIENTS` bits with `SV_LISTENER_TEST/SET/CLEAR`.
- `net_encode.c`: `Delta_H9SlotField`, at the end of `Delta_ParseField`, sizes the fields that hold a
  player slot (`entity_state_t`/`entity_state_player_t` `owner`, `clientdata_t` `iuser2`, the spectator's
  target): 8 bits on a server of more than 32 slots; at 32 or fewer `owner` goes back to the 6 bits
  `engine-h9-deltabits.patch` gave it before `MAX_CLIENT_BITS` changed, and `iuser2` keeps delta.lst's
  width, so `delta.lst` itself is unchanged. It is a function of its own, after the field is parsed,
  because every line of `Delta_H9WidenIndexField` and its call belong to #19's hunks (a first version that
  edited them broke #19's reverse check).
- `SV_InitGame`: past 32 slots the packet entity ring holds half the entities a frame (`NUM_PACKET_ENTITIES
  / 2`): 170 MiB at 64 slots and 340 at 128, in a 32-bit server's 2 GB; at 32 or fewer it is as before. A
  delta base that has rolled off the ring is already sent as a full update.
- `MAX_GOLDSRC_EDICTS` keeps `MAX_CLIENTS_LEGACY * 15`: GoldSrc servers have 32 slots at most.

Made with `diff -u` against copies of the eleven files taken with the whole chain applied (travel
included); the mainui patch the same way, LF like the other mainui patches. Verified: the reverse check of
all 33 patches in `xash.bat`'s order, all in place; the new patch forward on the pre-edit copies, and a
round trip, the eleven files byte for byte the same (line endings aside); syntax-only compiles of the eight
changed `.c` files, native clean; the wasm32 checks fail only on the new names (`MAX_CLIENTS_LEGACY`,
`svc_h9pings`, ...) because that checker reads `webclient-build`'s copy of the headers, which the web
build syncs before it builds. Not built: the engine (one coordinated engine build after this phase).

### 2026-11-02 -- engine-h9-idproof.patch (new), engine-h9-avatars.patch (new)

The engine halves of two H9 features whose server and site halves were already built: the presence ID
proof (docs\H9_PRESENCE.txt section 8) and the scoreboard's pictures (docs\PLAYER_LIMIT_128.txt 11.7).

`engine-h9-idproof.patch`:
- `client/cl_idproof.c` (new). SHA-256 (FIPS 180-4) and HMAC-SHA256 (RFC 2104) of its own: FWGS has MD5
  only. A device id of 16 bytes from the OS (`RtlGenRandom` from advapi32, which the engine already
  links; `/dev/urandom` elsewhere), made on first use and kept in `device_id.ini` in the root folder
  (`g_fsapi.GetRootDirectory`); a file there that holds no valid id is left alone and the proof stays
  off. The cvar `_h9idv` (`FCVAR_USERINFO|FCVAR_PRIVILEGED`) is 1 while the id is there, so the key is in
  the userinfo the server reads. `h9_idchallenge <nonce>` is an ordinary command, so a server's
  stufftext runs it (no filtered prefix); it answers only while connected, a nonce of 32 lowercase hex,
  with a `cl_h9_userid` of 32 lowercase hex, at most four times a minute, with the client command
  `h9_idproof <nonce> <devmask> <proof>` (`CL_ServerCommand`). The browser build compiles neither.
- `client.h`: `CL_H9Id_Init`'s prototype in a section of its own after `cl_qparse.c`'s. `cl_main.c`:
  `CL_H9Id_Init()` in `CL_Init` right after the client library is loaded, clear of #28's lines.

`engine-h9-avatars.patch`:
- `client/cl_avatar.c` (new). The message `H9Avatar`, of fixed size 9 (byte slot, long account, long
  version), is read in `CL_ParseUserMessage` beside `ScreenShake` and `ScreenFade`; one of another size
  goes on to the client library as before. The address is built here from `https://havoc9.org`
  (`cl_h9_site` may name `http://127.0.0.1:<port>` or `http://localhost:<port>` for testing, nothing
  else; both cvars `FCVAR_PRIVILEGED`). `HTTP_GetToMemoryEx` with `HTTP_MEM_PUBLIC_ONLY |
  HTTP_MEM_VERIFY_TLS` (none for the local test site), four at once, 32 KB at most; the PNG's own header
  must say 64 x 64 or less before imagelib decodes it (`FS_LoadImage`, `Image_Process` to RGBA). The file
  is kept as `downloads/h9avatars/<account>_<version>.png` (stage-h9xash.ps1 leaves `downloads` out of the
  package) and read from there next time. The pixels go to the client library's `HUD_H9Avatar( slot,
  version, wide, tall, rgba )`, looked up with `COM_GetProcAddress` (NULL clears the slot); a library
  without it gets nothing. A picture that failed is not asked again this session. `cl_h9_avatars 0` turns
  it off.
- `client.h`: the `CL_Avatar_*` section before `cl_efrag.c`'s. `cl_main.c`: `CL_Avatar_Init()` at the end
  of `CL_Init`, after #32's line and outside its context. `parse/cl_parse.c`: the `H9Avatar` branch after
  `ScreenFade`, away from #28's `CL_Motd_UserMessage` lines.

Made with Python's difflib (three lines of context, `diff --git` headers as git writes them) against
copies of `cl_main.c`, `client.h` and `cl_parse.c` taken with the whole chain applied, slots128 included;
the avatars patch against copies taken after the idproof patch. Verified: the reverse check of all 35
patches in `xash.bat`'s order, all in place; a round trip of the two (both taken out, then applied again
in order), the five files byte for byte the same; MSVC syntax-only compiles (`/Zs`, the arguments waf
recorded) of `cl_idproof.c`, `cl_avatar.c`, `cl_main.c` and `cl_parse.c`, clean; the hashing part of
`cl_idproof.c` compiled alone (`H9_IDPROOF_SELFTEST`) and checked against FIPS 180-4, RFC 4231 and the
proof vectors of docs\H9_PRESENCE.txt section 8, all equal.

### 2026-11-02 -- engine-h9-shellwhite.patch (new)

kRenderFxGlowShell's second pass (`R_StudioRenderModel`, #10's `R_StudioDrawXray`, and The Specialists'
own `StudioRenderModel`, which takes the sprite from `IEngineStudio.GetChromeSprite()`) binds
`sprites/shellchrome.spr` with `TriSpriteTexture` and forces `STUDIO_NF_CHROME`, and `R_StudioSetupSkin`
then binds nothing for each mesh. H9 shipped no `shellchrome.spr` (it is one of the engine's built-in
sprites, `cl_default_sprites` in `cl_tent.c`, which no map or game DLL names, so the Valve-asset audit
never listed it): `cl_sprite_shell` was NULL, `TriSpriteTexture( NULL )` returns 0 without a bind, and
every shell was drawn with the last skin texture the model had drawn, tinted by the rendercolor. That is
the "glow locked to yellow" report: `.stim`'s white glow showed the skin's yellow, `.ammo`'s yellow a
darker yellow, and a model whose last mesh is a green hat glowed green for both.

The fix is twofold: H9XASH\valve now ships an original `sprites/shellchrome.spr` (SMAK, see
valve\REPLACEMENTS.md), and this patch is the engine's fallback for an install without it:
`R_StudioSetupSkin`, under `STUDIO_NF_CHROME`, binds `tr.whiteTexture` when
`GetDefaultSprite( REF_CHROME_SPRITE )` is not a loaded sprite. With the sprite there nothing changes.

Made with `git diff --no-index` against a copy of `gl_studio.c` taken with the whole chain applied
(idproof and avatars included), the paths rewritten to `ref/gl/gl_studio.c`. Verified: the reverse check
on the live tree; forward on the pre-edit copy and a round trip, the file byte for byte the same (line
endings aside).

### 2026-11-02 -- engine-h9-consoleoverlay.patch (new)

The console's top-left overlay (`Con_DrawNotify`) redraws the last few lines of console output
over the game; those lines are not the console history. Added `con_shownotify` (archived client
cvar, default 0): the notify lines are not drawn over the game, while the same lines remain in
the console. `con_shownotify 1` restores the overlay. The chat/say input line is drawn by the
same function and is not affected.

Made with `git diff --no-index` against a copy of `console.c` taken with the whole chain applied
(`engine-h9-chatinput.patch` included), paths rewritten to `engine/client/console.c`. Verified:
reverse check on the live tree; forward on the pre-edit copy with `core.autocrlf=false` and a
byte-for-byte match; the full chain's 36 existing patches reverse-check clean, and the new patch
reverse-checks clean as the 37th. Built: `xash.bat engine` rebuilt and installed `xash.dll`
(SHA256 `755845531AE9CA5A036BE4598552D8FAFF49AD5A24D1323DA09D8ACF61E54846`, 3,972,096
bytes); all 37 patches reported in place.

### 2026-11-02 -- engine-h9-webquit.patch (new)

Quitting the web client (the menu's Quit or X, or `quit` in the console) went back to the site's front
page with "Xash Error: Mem_FreeBlockSmall: not allocated or double freed (free at
..\engine\common\cmd.c:590)". In the browser build `Sys_Quit` (#26) runs `Host_ShutdownWithReason`,
which frees `host.mempool` (`Cmd_TokenizeString`'s `cmd_argv` strings are `copystring`s in it) but
leaves `cmd_argc` as it was, then stops the main loop and tells the page, and the module stays
loaded. client.js's `gameQuit` goes to the front page; its `pagehide` handler then still called
`Cmd_ExecuteString("disconnect")` (`disconnectNow`, which only skips a stopped game), and
`Cmd_TokenizeString` freed the previous command's arguments a second time.

`Cbuf_AddTextToBuffer` and `Cmd_ExecuteStringWithPrivilegeCheck` now return at once when
`host.shutdown_issued` is set, under `#if XASH_EMSCRIPTEN`: those two are behind both of the page's
ways in (`Cbuf_AddText` and `Cmd_ExecuteString`, exported by `engine.patch`), and no frame runs after
the shutdown, so nothing that could still run is dropped. No caller of either runs during
`Host_ShutdownWithReason` itself (checked: the `Cmd_ExecuteString` and `Cbuf_Execute` callers are
input, demo, menu, renderer start-up and server client commands). The guard is not put in
`Cbuf_AddText` or `Cmd_ExecuteString` themselves: `engine.patch`'s two `cmd.c` hunks end on the first
line of those functions' bodies, and a line added there broke its reverse check (tried first; the chain
check caught it).

Made with `git diff -- engine/common/cmd.c` (no earlier uncommitted change in that file; #7 is
committed). Verified: the reverse check on the live tree; forward on the pre-edit copy with
`core.autocrlf=false`, the result byte for byte the same; the full chain's 37 earlier patches
reverse-check clean, and the new patch reverse-checks clean as the 38th.
Built: the web client, from a fresh-clone snapshot of the repository by build-webclient.cmd with the
chain of 42 (this patch and the four after it): xash.wasm 4,808,270 bytes, SHA-1
`bd82a24a21a613d057a498099941ec47d2dc51d6`, both guards in its `cmd.c`. Not yet run in a browser. The
Windows build compiles this patch out; H9XASH\ENGINE.txt lists it from the next `xash.bat engine`.

### 2026-11-02 -- engine-h9-typing.patch (new), engine-h9-brushshell.patch (new)

**engine-h9-typing.patch.** ts_floatchat.sma's "typing" bubble never showed: it hooked
`messagemode`/`messagemode2` with `register_clcmd`, and those are the engine's own client commands
(`Con_MessageMode_f`/`Con_MessageMode2_f` in `console.c`) that run on the client and are never sent
to the server -- the same on GoldSrc. `Key_SetKeyDest`, the one function every change of `key_dest`
goes through on the desktop, now notes whether the chat line (`key_message`) was open before and is
after, and on a change `Key_H9Typing` sets the userinfo key `_h9typing` to "1" or "0" in the
userinfo string and, while connected, sends it with `CL_UpdateInfo` (the `_h9travel` pattern of #29).
A key beginning with `_` reaches the server's game (`ClientUserInfoChanged`) and is not passed on to
other players. Closing the line without sending, or a menu or the console taking over, all go
through `Key_SetKeyDest`, so the key is "0" again before the next connect. A stock server ignores
the key.

**engine-h9-brushshell.patch.** The per-viewer glow ts_matchmode now puts on the siege objectives
(blue to defend, red to attack, white for no side) is `kRenderFxGlowShell` in the entity state, and
an objective is a brush (`func_wall`): the glow shell is drawn only by the studio renderers
(`gl_studio.c`, `r_studio.c`). `R_DrawBrushModel`, after its own pass and before the transform is
reset, calls `R_DrawBrushShell` for a brush with that renderfx: every surface's polys again, each
vertex pushed out along the surface's plane (negated for `SURF_PLANEBACK`) by
`H9_BRUSH_SHELL_PUSH` (1) + renderamt/128 units, textured with the chrome sprite (or `tr.whiteTexture`
when `sprites/shellchrome.spr` is not loaded) with world-planar coordinates scrolling with client
time, `GL_MODULATE` by the rendercolor, blended `GL_SRC_ALPHA, GL_ONE`, depth test on and depth
writes off, fog off for the pass; sky surfaces are skipped. Texture units past 0 are cleaned up
first, and the pass leaves blend off, depth writes on, `GL_REPLACE` and the colour white. ref_soft is
not changed.

Both made with `git diff --no-index` against copies of the two files taken with the whole chain
applied (38 patches, `engine-h9-webquit.patch` the last), paths rewritten. Verified: each reverse-checks
on the live tree; forward on its pre-edit copy with `core.autocrlf=false`, the result byte for byte the
live file; the 38 earlier patches all reverse-check clean with both in place. Built: `xash.bat engine`
rebuilt and installed `xash.dll` (SHA256 `24074E779B17D076B65F9FDC90FFD981A0C4D3754CE2FBA07219101112A87593`, 3,972,096 bytes) and `ref_gl.dll`
(SHA256 `D67F913932E537FF36BC13DF761D3161BE9C0936FAD1130AA3D1DC8BA3D03B91`, 1,095,680 bytes); all 40 patches reported in place.

### 2026-11-02 -- engine-h9-serverfog.patch (new)

The user: sudden death's thick green fog does not show. Traced end to end:
- ts_matchmode: `sudden_fog(true)` runs in the block that turns sudden death on (the same one that shows
  SUDDEN DEATH and starts the x-ray) and sets `h9_fog_r/g/b/density` to `tsm_sudden_fog_*` (40, 140, 45, 90)
  with `set_cvar_num`, which AMX Mod X turns into `Cvar_DirectSet` on the engine's own cvars; round start
  and a clock pushed back above the mark zero them.
- #9 (`engine-h9-suddendeath.patch`, in place, in the shipped xash.dll and ref_gl.dll): `SV_H9ServerFog`
  packs the four into `svgame.movevars.fog_settings` at the top of every `SV_Physics` and sets
  `host.movevars_changed`; `SV_UpdateMovevars` sends the delta on the reliable datagram; `fog_settings` is
  field 27 of FWGS's built-in `movevars_t` delta (32 bits); `CL_ParseMovevars` copies it into
  `clgame.movevars`, which is ref_gl's `gp_movevars`; `R_CheckFog` turns `RI.fogEnabled` on for any non-zero
  value; `R_DrawFog` draws GL_EXP fog before the world (density 90: 0.0035 a unit, half fog at 200 units).
  No other patch touches that path: #10 (x-ray) and #34 (shellwhite) only toggle fog around their own
  passes through `R_AllowFog`; #35 (consoleoverlay) is `console.c` alone.
- The one switch in the way: `R_DrawFog`, `R_AllowFog` and `R_Set2DMode` all require ref_gl's `gl_fog`. TS's
  client.dll (reTS `CHud::Init`) registers `gl_fog` itself with a default of 0 (its own switch: 0 hides a
  map's `ts_fog`), and FWGS's `Cvar_Get` sets an existing cvar to the new registrant's default, so the engine's
  fog switch goes to 0 the moment client.dll loads and comes back only if a config read afterwards says
  `gl_fog 1`. A player whose config has no `gl_fog` line, or who turned TS's map fog off with `gl_fog 0`,
  never sees the bog.

The fix: `R_FogAllowed()` -- `gl_fog`, or the server's fog (`RI.fogEnabled` with `fog_settings` non-zero) --
in place of `gl_fog.value` in `R_DrawFog`, `R_AllowFog` and `R_Set2DMode`. `gl_fog` still decides water fog
and a map's `ts_fog` (`TriFog` is untouched). If the bog still does not show with this in, the client's
`[H9 fog debug]` line (#9, `developer 1`) says whether the value reaches the client at all.

Made with `git diff --no-index` against copies of the three files taken with the whole chain applied (38
patches, brushshell the last), paths rewritten. Verified: reverse check on the live tree; forward on the
pre-edit copies with `core.autocrlf=false` and a round trip, the three files byte for byte the live ones;
the 40 patches in `xash.bat`'s list all reverse-check clean with it in place; MSVC `/Zs` of `gl_rmain.c`
and `gl_draw.c` with waf's recorded arguments, exit 0. Not yet built.

### 2026-11-02 -- engine-h9-listen.patch (new)

The user wants presence on Create Game servers, for the player hosting as for anyone joining. The player
who starts a listen server joins it over loopback, which has no address: `ID_GetMD5ForAddressEx` salts
`h9_clientid` with nothing for `NA_LOOPBACK`, and `cl_idproof.c` signs S = `NET_AdrToString` = "loopback",
so h9web, which keys both to the address the server reports as, knew neither.

The fix asks the server, which knows the address it reports as, to say it: h9_presence 1.4 sends its own
loopback player `h9_idlisten <address>` (and `h9_idlisten <address> <nonce>` in place of `h9_idchallenge`).
`cl_h9listen.c` answers only a loopback connection (never a demo), so no server elsewhere can choose what
a player salts with or signs; it writes the address back in its one form, salts `h9_clientid` with it
through `ID_GetMD5ForAddressEx` (the remote joiner's value exactly), sends the change with `CL_UpdateInfo`,
and with a nonce answers `h9_idproof <nonce> <devmask> <proof>`, as cl_idproof.c does, at most four times a
minute. The userinfo key `_h9idl` "1" says the game has it. `cl_idproof.c` (a whole-file patch, #32) is not
touched: the new file includes its hashing part with `H9_IDPROOF_SELFTEST` defined and reads
`device_id.ini` itself, on first need (a first run makes the file after this init).

Made with `mkpatch.py` (difflib, three lines of context) against copies of `cl_main.c` and `client.h` taken
with the whole chain applied (41 patches, serverfog the last), plus the new file. Verified: the 42 patches
in `xash.bat`'s list all reverse-check clean with it in place; MSVC `/Zs` of `cl_h9listen.c` and `cl_main.c`
with waf's recorded arguments, exit 0.

### 2026-11-02 -- engine-h9-reliableburst.patch (new)

A Create Game server of 64 slots fell over, client and server together, the moment its player joined a
side and the match mode put 63 bots on sides, renamed them and spawned them at once. Every one of those
renames marks the bot `FCL_RESEND_USERINFO`, and `SV_UpdateToReliableMessages` writes the updates into
`sv.reliable_datagram` (16 KB, shared by every client) while `MSG_GetNumBytesLeft` >= the userinfo's
length + 6. The update is the userinfo plus about 24 bytes (command, slot, userid, the active bit, the
digest), so near a full buffer the last one ran past its end: `MSG_WriteUBitLong` then stops at the
buffer's end and marks it overflowed, nothing checked `sv.reliable_datagram`'s overflow, and its bits,
the cut-off update and whatever followed in the buffer, went into every client's reliable stream. 31
bots' updates fit in 16 KB; 63 do not, which is why 32 slots never showed it.

Now `SV_UpdateUserInfo` writes the update into a buffer of its own and copies it into the shared one only
whole; one that does not fit keeps `FCL_RESEND_USERINFO` and goes in a later frame (the updates were
already queued that way when there was no room at all, so the same burst now spreads over a few frames).
The room check counts 32 bytes around the userinfo. `SV_DropClient`'s notification goes through the new
`SV_BroadcastReliable`: into the shared buffer when it fits whole, else into each connected client's own
reliable stream. And `SV_UpdateToReliableMessages` drops an overflowed `sv.reliable_datagram` (pause,
stufftext, decals, lightstyles and the rest still write into it directly) with an error line, marking every
spawned player for a userinfo resend, instead of copying it out cut off. A server of 32 slots or fewer
sends the same messages as before, in the same frames unless the buffer was that full.

Made with `diff -u` against copies of the three files taken with the whole chain applied (42 patches,
listen the last). Verified: reverse check on the live tree; forward on the pre-edit copies with
`core.autocrlf=false`, the three files byte for byte the live ones; the 43 patches in `xash.bat`'s list all
reverse-check clean with it in place.

### 2026-11-02 -- engine-h9-typing.patch (regenerated: a client command, not a userinfo key)

The first version set the userinfo key `_h9typing` on every opening and closing of the chat line.
The user's first test: the bubble showed once, then not again for a long while. FWGS's userinfo
flood protection (`SV_ShouldUpdateUserinfo` in `sv_client.c`: `sv_userinfo_penalty_time` 0.3,
`_multiplier` 2, `_attempts` 4) counts every userinfo change, so two a chat line (open, close)
trip it within a few lines, and from then on the changes inside a growing window are dropped
before the game ever hears them. Exempting the key in the server would still have sent a full
userinfo update to every player and run TS's and the plugins' userinfo handlers on every
keystroke of the chat line, for what is an event, not part of who a player is.

So `Key_H9Typing` now sends the client command `h9_typing 1` / `h9_typing 0` (`CL_ServerCommand`,
reliable, in order, every time; nothing in the userinfo). It is sent only while connected and not
in a demo, and only to a server whose game registered the `H9Typing` user message
(`Key_H9TypingServer`, a look-up in `clgame.msg`): ts_floatchat.sma registers it and never sends
it, so a server without the plugin -- a stock one, a GoldSrc one -- is never sent a command it
would answer with "Unknown command". (A name linked by an earlier server keeps its number until a
message of the new server takes that number, so a stock server visited right after an H9 one may
still be sent the command; it prints nothing but that line in the console.) ts_floatchat keeps
reading `_h9typing` for a client with the first version of this patch.

Every way the line closes goes through `Key_SetKeyDest` -- Enter and Escape (`Key_Message`), the
console, the menu, a level change or a disconnect (`cl_main.c`, `cl_parse.c`, `cl_gameui.c`) -- so
each sends `h9_typing 0` while connected. The user's second report, a bubble left up after Escape,
was the first version's `_h9typing 0` dropped by that same penalty, with no "say" after it to take
the bubble down. And as a safety net the open line is said again: `Key_H9TypingFrame`, called from
`Host_InputFrame` every frame, sends `h9_typing 1` again every `H9_TYPING_KEEPALIVE` (2) seconds
while the chat line stays open, so ts_floatchat lets a bubble go after a few seconds with no word
(a close it never heard), and a line still open across a level change is said again on the new one.

Regenerated with `git diff --no-index` against pre-edit copies of `in_keys.c` and `input.c` (the
whole chain applied up to #36; #28 touches both files, #8 `input.c`, all clear of these hunks); no
later patch touches either file. Verified: reverse check
on the live tree; forward on the pre-edit copy with `core.autocrlf=false`, the result byte for byte
the live file; the 46 patches in `xash.bat`'s list all reverse-check clean with it in place.

### 2026-11-02 -- engine-h9-link.patch (new), mainui-h9-link.patch (new), mainui-h9-default64.patch (new)

The user: link the downloaded game to a havoc9.org account in game, with no id typed or pasted, and
keep the id "salted and hashed" rather than in plain text; a Link your Account button in the main menu
that turns into Unlink account once linked, with the scoreboard's chain beside it; not in the web
client. And, separately, Create Game's Max players at 64.

**engine-h9-link.patch.** `client/cl_h9link.c` (new) owns `user_id.ini` from now on. The id is sealed
with `CryptProtectData` (crypt32.dll, loaded at run time: the engine does not link it) for the Windows
user, with an entropy of the file's own, and kept as `protected=<hex>` under `[client]`; records of
other Windows users (or of the other system of a dual boot) are kept as they were, three at most. The
record inside holds the id and, once linked, the linked id, the account's username and the link token.
A plain `id=` line (older builds, `enter_userid.cmd`, a hand edit) is taken as the id and sealed at
once, and `user_id.ini.bak` (an older id in plain text) is deleted. The engine sets `cl_h9_userid`
from it: `CL_H9Link_Init`, at the end of `CL_InitLocal` (after #15 registered the cvar, before any
config runs), takes `FCVAR_ARCHIVE` off the cvar and sets `FCVAR_READ_ONLY` at run time, so #15's
definition line is not touched (that would break #15's reverse check) while config.cfg stops keeping
the id and no stale `cl_h9_userid` line in config.cfg or `userid_resolved.cfg` can set it; the value
goes in with `Cvar_DirectFullSet`. Per-server salting (identification.c) and the ID proof (#32, #40)
read `cl_h9_userid` as before.

`h9_link` asks h9web for a device code (`GET /api/link/start`, then `GET /api/link/poll` every
interval; the engine's HTTP client is GET only and reads a body only from a 200, so h9web answers 200
with a status for every outcome), shows it (mainui's dialog in the menu; in a game, a panel in #28's
registry and then a one-line notice), opens `<site>/link/?code=` on `h9_link open` (the player's
alone: `open` and `cancel` from a server's stufftext are ignored), and on approval seals the account's
player id, its username and the link token, sets `cl_h9_userid` and, connected to a server whose
`h9_clientid` the connect packet set, salts it again and sends it (loopback is left to #40). A server
may send `h9_link` (h9_link.sma's `.link`): it only puts up a code, at most three in ten minutes and
never while one is up. `h9_unlink` is privileged: a new random id, h9web told. A linked game asks
`GET /api/link/status` once a start, 10 s in, and unlinks itself when h9web says the link is gone
(REVOKE on the ACCOUNT page, or the player id reset). While the menu is up and nothing is connected,
`user_id.ini` is looked at every 2 s (a stat), so a deleted or changed file shows in the menu at once.
The cvars `_h9lnk` (userinfo: servers read it), `_h9link_account`, `_h9link_flow`, `_h9link_code` and
`_h9link_text` carry the state to the menu. The site is `https://havoc9.org` with the certificate
checked; `cl_h9_site` may name the local test site, as for #33. Windows only (Wine and Proton run the
same calls in Wine's crypt32); the browser build gets an empty `CL_H9Link_Init`.

**mainui-h9-link.patch.** `menus/Main.cpp`: `CMenuH9LinkButton`, a `CMenuPicButton` at the top of the
column (above the console button's place, or in it while that is hidden), named Link your Account or
Unlink account from `_h9lnk` and hidden when the engine has no `_h9lnk`; it draws
`gfx/vgui/h9_link.tga` (green, linked) or `gfx/vgui/h9_unlink.tga` (red, broken) after its text, the
presence agent's scoreboard icons. Not linked, it opens `CMenuH9LinkDialog` (a `CMenuYesNoMessageBox`
that reads `_h9link_flow`, `_h9link_code` and `_h9link_text` every frame; OPEN PAGE runs `h9_link
open`, CANCEL `h9_link cancel`); linked, the main menu's yes/no box asks, then runs `h9_unlink`. All
under `#if !defined( __EMSCRIPTEN__ )`. Its hunks sit before `CMenuMain`, in its member lists, after
`HazardCourseDialogCb` and at the end of `_Init`: clear of `engine-mainui.patch`'s `VidInit` hunks.

**mainui-h9-default64.patch.** `menus/CreateGame.cpp`, `maxClients.onCvarGet`: `SetBuffer( "64" )`
for a `maxplayers` of 1 or less. The working tree held an untracked hand-edit there ("16" -> "32",
in no patch); this patch is made against HEAD's "16", so a clean rebuild gets 64 and the loose edit
is gone.

Made with a temporary index: before the edits, `git read-tree HEAD` and `git add` of `cl_main.c` and
`client.h` into an index of its own (the whole chain's state of those files), `git add -N` of the new
file, then `git diff` against that index; the mainui patches with `git diff HEAD` in the submodule
(Main.cpp was unchanged from HEAD, CreateGame.cpp is diffed from HEAD on purpose). LF, as every patch
here. Verified: forward `git apply --check` and a real apply on pre-edit copies (`core.autocrlf=false`
for the engine files, `true` for mainui's CRLF files), the results byte for byte the live files; the
46 patches in `xash.bat`'s list all reverse-check clean with the three in place. The store and the
parsing built alone (`H9_LINK_SELFTEST`, MSVC /W4, 32-bit) and run against a scratch folder: 59
checks (DPAPI round trips, the entropy, the plain id's migration and `.bak`, the link record, an id
changed or kept by `enter_userid.cmd`, other users' records, the JSON reader, the user code, and the
device hash against docs\H9_PRESENCE.txt's test vector), all pass.

**engine-h9-userinfo.patch.** A player's userinfo as the server keeps it (`sv_client_t.userinfo`,
`server.h`) is `H9_MAX_USERINFO`, twice `MAX_INFO_STRING`, and `pfnSetClientKeyValue` (`sv_game.c`)
writes a player's own buffer to that size. At 256 bytes FWGS's `Info_SetValueForKey` removes the key
it is writing and saves nothing when the new value does not fit. TS keeps a player's team in the
"team" infokey (`ChangePlayerTeam`, read back at the respawn), so with the long team name "middle sea
republic" a human, whose userinfo carries the engine's, H9's and the game's keys, lost the team on the
respawn after joining and landed on the emptiest team, the spectators. Bots, with half the keys, never
did. `SV_FullClientUpdate` (`sv_client.c`) copies the whole buffer, strips the `_` keys as before, and
cuts a userinfo still longer than `MAX_INFO_STRING` to the keys a client reads of another player
(`SV_UserinfoForOthers`: name, model, topcolor, bottomcolor, team, skin, *hltv, *sid). Every client,
old ones included, still gets at most what its `player_info_t` keeps; `player_info_t` is unchanged,
since the studio API hands it to client.dll.

Made with a temporary index: before the edits, `git read-tree HEAD` and `git add` of the three files
into an index of their own (the whole chain's state of them), then `git diff` against that index. LF.
Verified: `git apply --reverse --check` in the live tree, a forward `git apply --check` on pre-edit
copies, and all 46 patches in `xash.bat`'s list reverse-check clean with this one in place.

### 2026-11-02 -- engine-h9-link.patch, mainui-h9-link.patch, engine-h9-presence.patch, engine-h9-avatars.patch (regenerated), engine-h9-serverinfo.patch (new), mainui-h9-browser.patch (new)

The user's batch after the 2:40 reset (the link agent's items 11 and 12, and the engine half of item 6).

**engine-h9-link.patch (regenerated: the link's site).** A link made on the local test site
(`cl_h9_site "http://127.0.0.1:8090"`) and checked later against havoc9.org, which does not know its
token, made the game drop the link and the id with it. The sealed record now holds `site=`, the site
the code came from (`https://havoc9.org` or a local test site, checked by `H9L_IsSite`; a linked
record from before, with none, is havoc9.org's). The start's status check asks that site alone, and
only while `cl_h9_site` points to it (otherwise one console line, and the link and the id stay);
`H9L_StatusAnswer` acts only on an answer whose address starts with that site; `h9_unlink` tells
that site. Every request goes through `H9L_GetAt( site, ... )`. The code's flow keeps its own site
(`flow_site`): polled there, and the site of the link it makes. The texts name the site the game
really talks to, and a new read-only cvar `_h9link_site` gives it to the menu (the code's site while
one is up, else the link's, else `cl_h9_site`'s). Only the new-file section was regenerated (git's
own `/dev/null` diff of `cl_h9link.c`); the `cl_main.c` and `client.h` hunks are as they were. The
store's test build (`H9_LINK_SELFTEST`) gained the site cases: 66 checks, all pass.

**mainui-h9-link.patch (regenerated).** The button moves from the top of the column to the row
directly below Change Game, above Quit: `CMenuMain::H9LinkPlace`, called right after `VidInit` (in
`_VidInit` and `DisconnectCb`), moves every shown button above Quit (and the console button, which
`developer` may show later) up one row and puts Link your Account in the row it left; an engine
without `_h9lnk` keeps the column as it was. Texts: "Link your Account" (hint "Link this game to
your havoc9.org account") and "Unlink your Account" (hint "This game is linked to your havoc9.org
account"). The dialogs name `_h9link_site`. `engine-mainui.patch`'s `VidInit` hunks are untouched.

**engine-h9-presence.patch (regenerated).** The Discord card's activity has a party, `"party":{"size":
[people, slots]}`, from the server's own status reply (`numcl` is the people, bots apart), so the card
reads "N of 64". Only the `cl_presence.c` new-file section changed.

**engine-h9-avatars.patch (regenerated).** The cached picture's name holds the site
(`downloads/h9avatars/havoc9_<account>_<version>.png`, `local<port>_...` for the test site), so a
test site's pictures never pass for havoc9.org's; the failed list is for one `cl_h9_site` and starts
over when it changes; each picture that fails says so once in the console, with its address. Only
the `cl_avatar.c` new-file section changed.

**engine-h9-serverinfo.patch (new).** `SV_Info`'s `bots` key sat in the working tree in no patch (the
shipped xash.dll had it, a clean rebuild would not): this patch carries it, made against the chain's
own `sv_client.c` (HEAD through #30, #41 and the userinfo patch, checked equal to the working tree
less that line), and adds `auth` "1" while `h9_require_account` is 1 (7 bytes of the 512, before the
hostname, which is cut to what is left). `CL_ParseGoldSrcStatusMessage` gives mainui `numcl` as
players less bots and `bots` apart; the NetAPI answer below it keeps GoldSrc's count.

**mainui-h9-browser.patch (new).** `server_t` reads `bots` and `auth`; the players column shows
"1/64 (+63 bots)" (180 wide); `IsEmpty` is no people and no bots, `IsFull` people and bots at the
slots; the players sort goes by people, then bots; `COLUMN_ACCOUNT`, an image column after the lock,
shows `gfx/shell/h9_account` (16 x 16, H9's purple person on black like the lock, drawn by
tools\make_account_icon.py into the overlay's ts\gfx\shell) for a server whose info says `auth` 1.

Made: the serverinfo patch with a temporary index holding the chain's `sv_client.c` (the working
tree less the loose line) and the pre-edit `cl_main.c`; the mainui patches with `git diff HEAD`
(neither file has another patch's change); the regenerated sections with `git diff --no-index
/dev/null <file>`, spliced in place of the old section, every other section byte for byte. Verified:
the chain's patches rebuilt `sv_client.c` and `cl_main.c` from HEAD to exactly the pre-images; each
new or regenerated patch round-trips (reversed and applied again on scratch copies of its files,
with the repo's `.gitattributes` and `core.autocrlf`, byte for byte the live files); all 49 patches
in `xash.bat`'s list reverse-check clean.

### 2026-11-02 -- engine-h9-link.patch, engine-h9-avatars.patch (regenerated: cl_h9_site read leniently; adopting a held id)

The user's first try: the game said it could not reach havoc9.org, because its config had
`cl_h9_site ""`, and an unquoted `cl_h9_site http://127.0.0.1:8090` is cut at `//` by the console
(a comment), leaving `http:`. And a game whose id is already an account's (the server proves it, the
scoreboard's chain is green) still offered Link your Account, because its record had no token.

**cl_h9_site.** `H9L_SiteOf` (`cl_h9link.c`, in the store part, so the test build has it) takes
`http://127.0.0.1:<port>`, `http://localhost:<port>`, the same without the scheme, in any case,
with spaces and slashes at the end; anything else is havoc9.org. What it gives is canonical
(`http://host:port`), the only form a record's `site=` holds (the updater reads it too). The port
must be 1 to 65535 with no leading zero (`H9L_LocalSite`, and `H9Av_LocalSite` alike). Two seconds
after start (once the configs have run) and whenever the cvar changes, the console says the site
in use (`H9 SITE: ...`), or why a value was not taken: cut at `//`, or not a local test site.
`cl_avatar.c`'s `H9Av_Site` reads the cvar the same way for the scoreboard's pictures.

**Adopting.** A record with an id and no link asks the site in use, ten seconds after start and
while the main menu is up, once for each id and site (again a minute after a try with no answer):
`GET /api/link/adopt/nonce`, then `GET /api/link/adopt` with key = HMAC-SHA256(the id,
"h9adopt-key1"), first 32 hex, and `H9_IdProof`'s devmask and proof for that nonce with S =
`h9link-adopt` (`cl_idproof.c`'s formulas; the raw id never travels). "linked" brings the account
and a token for the device the proof unmasks: the record takes `linked=`, `account=`, `token=` and
`site=`, is sealed and written, and `_h9lnk` turns 1, so the menu reads Unlink your Account.
"unknown" (an install's own random id) is quiet; a refusal (second_device, suspended, bad_proof) is
one console line. `H9L_DeviceRead` reads `device_id.ini` for both this and the device hash. h9web's
half: `lib/link.js` and `lib/clientids.js` (h9web\README.txt section 19).

Made with git's `/dev/null` diff of each new file spliced in place of its old section, every other
section byte for byte. Verified: both round-trip on scratch copies with the repo's line-ending
rules; all 49 patches reverse-check clean; the store's test build gained `H9L_SiteOf`'s cases: 73
checks, all pass.

### 2026-11-02 -- engine-h9-largeaddress.patch (new)

The user asked for HAVOC 9.exe to get all the memory it can. It is a 32-bit PE whose header lacks
IMAGE_FILE_LARGE_ADDRESS_AWARE (characteristics 0x0102), so the game and a `-dedicated` server had
2 GB of address space on 64-bit Windows; docs\PLAYER_LIMIT_128.txt section 13 counts what fills it
(the packet entity ring alone is 170 MiB at 64 slots and 340 at 128, beside the map, the DLLs, AMX
Mod X and RCBot).

game_launch's `bld.program` passes `linkflags = ['/LARGEADDRESSAWARE']` when DEST_OS is win32,
DEST_CPU x86 and COMPILER_CC msvc (this build's configuration, `build\c4che\game_launch_cache.py`),
so link.exe sets the flag (0x20) in the exe's header. A process's address space follows its
executable's flag alone: xash.dll, the renderers, menu.dll, mp.dll, client.dll, Metamod-R, AMX Mod
X, its modules and RCBot are not relinked, and their own header flags mean nothing to Windows. The
changed wscript makes waf's reconfigure tool run configure once on the next build; nothing else is
needed.

At run time nothing changes until the lower 2 GB is used up or too fragmented for a block: Windows
allocates bottom-up, so addresses above 2 GB are handed out only where the process used to fail
with out of memory. The known hazard there (section 13): on 32-bit Xash a string_t is the string's
address minus a static "" in xash.dll (`SV_AllocString`, `SV_MakeString`), so a string allocated
more than 2 GB above it is a negative string_t. The arithmetic wraps back to the right address;
only a signed test on one misbehaves. A scan of reTS (dlls, cl_dll, game_shared, pm_shared),
Metamod-R, AMX Mod X (core and modules), RCBot and every H9 plugin found two, neither on a live path. AMX Mod X's
`find_ent_by_model` skips an entity whose `v.model` is not `> 0` (modules\engine\entity.cpp:1446).
`v.model` comes from `sv.model_precache` (sv_game.c:250, 5159), inside xash.dll's own image, a
small positive offset; only a model string a plugin allocated itself (fakemeta's `set_pev(pev_model,
...)`) could go negative, and `find_ent_by_model` would then miss that entity. No enabled plugin
calls `find_ent_by_model`. H9's plugins pass `EngFunc_AllocString` results straight to
`CreateNamedEntity` and `set_pev`, never into a comparison. The pointer side: RCBot hashes an edict
pointer as `((int)(pLocation)) % MAX_LOCATION_HASHES` (rcbot-upstream dlls\bot.h:631, 642), which
would index below its table for an edict above 2 GB; nothing calls `AddLocation` or `GetLocation`,
and the edicts are one block allocated when the game DLL loads (sv_game.c:5342). RCBot's
`(int)ptr - (int)&string[0]` (bot.cpp:2161) is a difference inside one array, right at any address.

Made: the change in the working tree, then `git diff --cached HEAD` through a temporary index
(read-tree HEAD, add the file); it is the file's only change. Verified: reverse check on the live
tree; round trip on HEAD's file with the file's `eol=lf` (forward gives the live file byte for
byte, reverse gives HEAD's bytes); all 50 patches in xash.bat's list reverse-check clean.
Built: the next `xash.bat engine` run (the link agent's, 2026-11-02 20:14, exit 0) found it in
place, ran waf's configure once for the changed wscript and relinked the launcher. HAVOC 9.exe
then has characteristics 0x0122 (0x0102 before) in H9XASH, in the stage and, through export.bat,
in export\H9XASH and the git copy; the newest history block of `HAVOC 9.exe.patch` carries the
wscript diff.

### 2026-11-02 -- engine-h9-avatars.patch (regenerated: h9_profile)

The scoreboard's double-click on a linked player's picture opens their havoc9.org profile in the
web browser. `cl_avatar.c` keeps, for each slot, the account the last `H9Avatar` named and the
userid of the slot's player then; `h9_profile <slot>`, a restricted command (a server's stufftext
cannot run it; H9's client.dll can), opens `<site>/api/link/profile/<account>` with
`Platform_ShellExecute`, as OPEN PAGE opens the link page. The site is `H9Av_Site()` (havoc9.org, or
`cl_h9_site`'s local test site); the server gives the account's number and nothing else. Another
player in the slot (another userid), no account, or account 2147483647 (the site's default picture,
everybody's) opens nothing and says why in one console line, and a burst of clicks opens one page.
The browser build has no `h9_profile`. h9web's half: `GET /api/link/profile/:account`
(`lib/link.js`) sends the browser on to the account's forum profile. reTS's half: the scoreboard's
`mouseDoublePressed` (`cl_dll\vgui_ScorePanel.cpp`, H9 PROFILES), which runs `h9_profile` only when
the engine has the command.

Made with git's `/dev/null` diff of `cl_avatar.c` spliced in place of its old section, every other
section byte for byte. Verified: `cl /Zs` with the build's own flags (`build\compile_commands.json`);
the patch round-trips on scratch copies with the repo's line-ending rules; all 50 patches
reverse-check clean; built into xash.dll with the `cl_h9_site` and adopting changes.

### 2026-11-03 -- engine-h9-avatars.patch, engine-h9-link.patch (regenerated: H9Account for h9_profile; the adopt wait)

**H9Account.** h9_presence 1.7 sends each linked player's own account number in a new user message,
`H9Account` (byte slot, long account; 0 none), from h9web's answer's `accounts`, which names the
slots `avatars` names (the green chain), a player on the site's default picture included. Before
it, a player with the default picture came only as `H9Avatar`'s account 2147483647, everybody's,
and `h9_profile` could not open their profile. `CL_ParseUserMessage` (`parse/cl_parse.c`) takes
`H9Account` (size 5) after `H9Avatar` and hands it to `CL_Avatar_Account` (`cl_avatar.c`, prototype
in `client.h`), which keeps the account and the userid of the slot's player then. `h9_profile`
takes `H9Account`'s account for the player now in the slot, else `H9Avatar`'s; a server with an
older h9_presence works as before.

**The adopt wait.** A try to adopt the held id that got no answer waits a minute before the next.
A changed `cl_h9_site` (or id) now starts over at once, while the main menu is up, instead of
waiting out the minute of a try made of the site before (`cl_h9link.c`, the frame's adopt block).

Made: `cl_avatar.c` and `cl_h9link.c` with git's `/dev/null` diff spliced in place of their
sections; `cl_parse.c`'s and `client.h`'s sections of engine-h9-avatars.patch with
`regen_modified.py` (D:\temp\link-work): the file as this patch leaves it, taken from the live
tree by reversing the later patches that touch it (engine-h9-listen.patch and engine-h9-link.patch,
for `client.h`) and then this one, the change made there, git's diff of the two as the new section,
and the later patches put back on top, checked to give the live file plus the change. Every other
section byte for byte. Verified: `cl /Zs` of the three sources with the build's own flags; both
patches round-trip on scratch copies with the repo's line-ending rules; all 50 patches reverse-check
clean; the link store's test build 73/73.

### 2026-11-03 -- engine-h9-motd.patch, engine-h9-avatars.patch (regenerated: pictures asked for again)

The user's report: a scoreboard picture that did not come at the first try (the site restarted for a
second, a timeout) never came that session, as a failed picture was not asked for again until the game
restarted, and h9_presence names a picture again only when it changes.

**engine-h9-motd.patch.** `HTTP_MemoryStatus` (`common/http/net_http_xash.c`, prototype in
`common/net_ws.h`): called from an `http_memory_cb_t`, the HTTP status the request's answer had, 0 for
none (no answer, a timeout, a refused or broken connection). `httpfile_t` keeps `mem_status`, set where
the status line is read; `HTTP_FreeFile` holds it while the callback runs. Nothing else changes.

**engine-h9-avatars.patch.** `cl_avatar.c`: a picture that could not be fetched (status 0, 429, a 5xx)
is asked for again while a slot still names it, 15 s, 60 s and 5 minutes after its first, second and
third failed tries, then every 10 minutes; one the site does not have or that is no use (another status,
or a body that is no PNG of at most 64 x 64) waits 10 minutes, not the session. The slots that wanted a
picture keep wanting it after a failure; a picture nobody names any more is not tried again. A new
`H9Avatar` for a slot forgets the failure of the picture it names and asks at once, the same picture or
not (h9_presence's table starts afresh each map, so the map's first answer names every slot again), and
another `cl_h9_site` starts the list over. Each failure is one console line, with "trying again in N s"
or "asked again in 600 s". The asking again runs in the Frame of an H9UI panel that is never up
(`cl_motd.h`'s registry, once a second while a slot waits), whose Reset forgets the slots' wants on a new
map and the slots' accounts on another server. Four fetches at once, as before.

Made: `cl_avatar.c` with git's `/dev/null` diff spliced in place of its section; `net_http_xash.c`'s and
`net_ws.h`'s sections of engine-h9-motd.patch with `regen_modified.py` (no later patch touches them).
Every other section byte for byte. Verified: `cl /Zs` of both sources with the build's own flags; both
patches round-trip on scratch copies with the repo's line-ending rules; all 50 patches reverse-check
clean.

### 2026-11-03 -- engine-h9-link.patch (regenerated: the link's status asked again during play)

A REVOKE on the site reached the game only at its next start (the status check ran once a start), so a
revoked game kept its id, proved it again at the next challenge, and went green again in game. Now a
linked game in a game (`cls.state == ca_active`) asks its link's site again `H9L_STATUS_MAP` (5) seconds
into each map (the H9UI panel's Reset) and every `H9L_STATUS_EVERY` (300) seconds, one ask at a time
(`status_asking`), through `H9L_StatusCheck`, which the start's check uses too: only while `cl_h9_site`
points to the link's own site, as before. On "unlinked" the game drops its id as at a start
(`H9L_DropLink`: a new id, `_h9lnk` 0, `h9_clientid` salted again), and h9_presence 1.7's id_changed
turns the chain red on every scoreboard at once. h9web's `linkStatusPerIp` (60 in 10 minutes) holds
about twenty games behind one address at that pace.

Made with git's `/dev/null` diff of `cl_h9link.c` spliced in place of its section, every other section
byte for byte. Verified: `cl /Zs` with the build's own flags; the store's test build 73/73; the patch
round-trips on scratch copies with the repo's line-ending rules; all 50 patches reverse-check clean.

### 2026-11-03 -- engine-h9-joinscreen.patch (new), mainui-h9-joinscreen.patch (new), engine-h9-motd.patch (regenerated: eight panels)

Joining a server showed the console (upstream's `CL_Connect_f` "TESTTEST" lines) and then the menu
until the server info, with no bar at all: `scr_loading` never moved and the menu's connection progress
hooks, exported by mainui since 2017, were never called (upstream called them in cb417a3d and reverted it
in d2a8cfe6 because the menu then stayed up over demos). Now the menu stays up from the moment a join
starts until the player is in the game, as GoldSrc's loading dialog does, with H9's purple panel over the
menu's own background or video.

**engine-h9-joinscreen.patch.** `cl_h9join.c` (new): the hooks into the join, which set `scr_loading`
and five read-only private cvars the menu reads each frame (`_h9join`, `_h9join_stage`,
`_h9join_server`, `_h9join_file`, `_h9join_fileprog`) and `_h9_drop`, the reason a join or a game ended.
Begin (connect, retry, this game's own server) and ChangeLevel (`svc_changing`, and the server's
`reconnect` after the disconnect it makes for a connection past `ca_connected`) raise the screen;
`CL_ParseServerData` then leaves the menu up for a join the file began; the precache's stages draw a
frame every 0.15 s from inside their one long frame; `CL_CheckClientState` takes the screen down at
`ca_active`. The downloads come from `HTTP_FileProgress` (new in `net_http_xash.c`: the first file of
the HTTP queue being fetched to disk, its name, bytes and size) or from the netchan's `host.downloadfile`
and `scr_download` with the size from the resource list, in an H9UI panel's Frame that is never up
(`cl_motd.h`'s registry, raised from 4 panels to 8 in engine-h9-motd.patch). A reason comes from
`CL_ErrorMsg` (refusals, kicks), a GoldSrc `svc_disconnect`, the timeout, a file the server could not
send and a missing resource the map needs, with color codes and line ends cleaned out; a reason older
than 15 s explains no disconnect, and one that cleans to nothing keeps the one before it. `CL_ErrorMsg`
also returns before showing anything when nothing was formatted: an Xash server's reject (`disconnect`)
follows the errormsg that said why, and upstream showed its uninitialized buffer for it. Nothing changes
for a demo, a timedemo, a background map (this game's own server's, `sv_background`, as well), with
`cl_h9_joinscreen 0` or with a menu without the hooks.

**mainui-h9-joinscreen.patch.** `ConnectionProgress.cpp` rewritten as the screen (row 49);
`UI_StartBackGroundMap` starts no background map while `_h9join` is 1.

**engine-h9-motd.patch.** `H9UI_MAX_PANELS` 8 (the motd, the link, the avatars and the join screen
are four already).

Made: both new patches with git's own diff between snapshots of the touched files as the chain left them
and the files now, in scratch repositories with the source repositories' line-ending rules
(`cl_h9join.c` from `/dev/null`); `cl_motd.c`'s section of engine-h9-motd.patch with `regen_newfile.py`,
every other section byte for byte. Verified: `cl /Zs` with the build's own flags of every touched source
(`cl_h9join.c` with `cl_avatar.c`'s); both new patches and engine-h9-motd.patch round-trip on scratch
copies with the repos' line-ending rules; all 52 patches reverse-check clean.

### 2026-11-03 -- engine-h9-deltacounter.patch (new), engine-h9-overflowlog.patch (new)

The user approved both, from the overflow list in docs\PLAYER_LIMIT_128.txt.

**deltacounter.** Each frame built for a real client takes `frame_ents.num_entities` places from
`svs.next_client_entities`, an int that only grows; the frame keeps its first place, and its
entities sit at (first + i) modulo the ring's size. At 0x7FFFFFFE `SV_WriteEntitiesToClient`
resets it and sends every client `SV_FinalMessage("Server will restart due delta is outdated",
reconnect)`. Its comment counts on more than a week; at 64 players, cl_updaterate 30 and about
250 entities in view it is 480,000 places a second, the wrap in about 75 minutes (bots get no
frames, so no bot test reaches it). `SV_H9RebaseClientEntities` runs when the counter reaches
0x40000000: shift = ((next - ring) / ring) * ring, a multiple of the ring and at most next - ring.
Every client's SV_UPDATE_BACKUP frames lose the shift, or go to 0 when they start at or below it,
and the counter loses it too. A frame still in the ring (first > next - ring) starts above the
shift, keeps its ring slot (the shift is a multiple of the ring) and passes
`SV_EmitPacketEntities`' rolled-off test exactly as before; a frame already rolled off fails it as
before, at its new value or at 0. Nothing else changes: no type, no protocol, no other file; the
old wrap check stays, unreachable, as a backstop. `Con_Reportf` (-dev 2) names each rebase.

**overflowlog.** The user has no copy of the overflow text, so the next one is kept by itself.
`H9_OverflowLog` (new `common/h9_overflowlog.c`) matches a message's text, in any case, against
"overflow" (every buffer's overflow, "overflowed", "would overflow"), "too long (more than",
"limit exceeded", "no free edicts", "not enough free beams", "bytes, it written", "delta is
outdated", "out of date entities", "too many entities in visible packet list", "illegible server
message" and "svc_bad", and appends a match to `<gamefolder>/logs/h9_overflow.log` relative to the
root FS_Init makes current: the date and time, server (dedicated), listen or client, the map
(`GameState->levelName` while a server runs here, else the client's `clgame.mapname`) and the text
without colour codes. The same message, its first 24 characters (one overflow for many players
is one message), is written at most once in 10 seconds, with the count held back since its last
line; 2000 lines a run at most. C stdio, opened and closed for each line, so the line is on disk
before a crash and no engine allocator is used (any thread may print); `logs` is made with
`_mkdir`/`mkdir`. Nothing is written before gameinfo.txt is read (`FI`, `GI` and the game folder
set). sys_con.c: `Con_Printfv` passes every printed message; `Con_H9Unprinted` takes the ones the
console does not print: `Con_DPrintf` below -dev 1 and `Con_Reportf` below -dev 2 format a
message only when its format string already matches (no cost to the rest), and `Con_Printf`
without a console formats every message, as printing would have, so a Host_Error ("%s: %s") is
caught.

Made: deltacounter from a snapshot of `sv_frame.c` as the whole chain leaves it (#30 and #41 in
it): the snapshot's blob as the file's entry in a temporary index read from HEAD, then `git diff`
of the working tree. overflowlog: both paths added to a temporary index read from HEAD (no other
patch touches `sys_con.c`, so HEAD is its snapshot), `git diff --cached HEAD`. Verified: both
reverse-check on the live tree; both round-trip on scratch copies with the files' `eol=lf`
(forward gives the live files byte for byte, reverse gives the snapshots and removes the new
file); all 54 patches in xash.bat's list reverse-check clean; `cl /Zs` with the configured
compiler, flags and defines (`build\c4che\engine_cache.py`, plus the client's `XASH_SDL=2`) on
`sv_frame.c`, `sys_con.c` and `h9_overflowlog.c`: no errors, no warnings. Not built here: they go
into the link agent's next `xash.bat engine` run. xash.bat's xash.dll description line is now
8,158 of cmd's 8,191 characters.

### 2026-11-03 -- engine-h9-vguitype.patch (new)

The user: the VGUI disappears when a say key (Y, or U for say_team) is pressed, and appears again when
the typing is done.

Cause. `XashPaint` (`3rdparty/freevgui/platform/xash3d-fwgs/app.cpp`) returns at once unless the engine's
`IsInGame()` is true, and `VGUI_IsInGame` (`client/vgui/vgui_draw.c`) answered `cls.state == ca_active &&
cls.key_dest == key_game`. The chat line sets `cls.key_dest` to `key_message`, so while it was open nothing
the VGUI draws was painted: TS's scoreboard and menus and all of H9's panels (the match bar, banners and
menus). The client's own HUD elements, which `V_PostRender` draws before `VGui_Paint` whatever the key
destination, stayed on screen. `XashPaint` is the only user of `IsInGame` in the VGUI library.

Fix. `key_message` counts as in the game too, as on GoldSrc, the same call engine-h9-chatmouse.patch makes
for the mouse. The console (`key_console`) and the menu (`key_menu`) still hide the VGUI.

Made: the file was clean in git and no other patch touches it, so `git diff` of the working tree for
`engine/client/vgui/vgui_draw.c`. Verified: it reverse-checks on the live tree; forward on a scratch copy of
the HEAD blob gives the live file (git apply outside the repo wrote CRLF into the scratch copy; with the CRs
ignored the files are the same) and reverse gives the blob back; all 55 patches in xash.bat's list
reverse-check clean. xash.bat's xash.dll description line holds only the patch's name, and is now 8,184 of
cmd's 8,191 characters. The browser build takes the change with its next rebuild (same file).

### 2026-11-04 -- engine-h9-serverauth.patch (new), mainui-h9-browser.patch (regenerated)

The user: the server browser shows no green or red chain for whether a server is authenticated (the chain the
scoreboard draws for a linked player, and the main menu's link button).

Design (docs\H9_PRESENCE.txt section 4d). h9web judges each game server that reports to it (modules/presence/preset.js):
ok while it runs H9's official preset, rp on a roleplay map (authenticated, nothing ranked), mod when it runs anything
beside the preset, opt when its operator set h9_authenticated 0. It publishes the verdicts at
/api/presence/servers/auth, and the engine reads that: the browser asks the site and never the servers, because a
server cannot say that it is authenticated.

Engine (engine-h9-serverauth.patch). The new `client/cl_h9auth.c`: the restricted command `h9_servers` fetches the list
(`HTTP_GetToMemoryEx`, as cl_avatar.c fetches pictures: havoc9.org over https with its certificate checked and to a public
address only; `cl_h9_site` names a local test site) at most once in 20 seconds, and puts what it read in `_h9srv` and
`_h9srv_gen`. An answer that is not "H9SRV 1" first is not read, and a site that does not answer leaves the list as it was
(one console line). `CL_H9Srv_Init` is called from `CL_Init`, between `S_Init` and `Voice_Init`, and declared in client.h
after `CL_Escape_f`: both places are away from every other patch's hunks. The browser build compiles none of it
(`XASH_EMSCRIPTEN`), so its menu has no `_h9srv_gen` and draws no chain.

Menu (mainui-h9-browser.patch, regenerated). `ServerBrowser.cpp`: a `COLUMN_CHAIN` after the favourite column, drawn with
`CELL_IMAGE_TRANS` (the pictures have an alpha channel), `gfx/vgui/h9_link.tga` for ok and rp, `gfx/vgui/h9_unlink.tga`
for the rest; `H9ChainOf` reads the two cvars (0 for nothing known: before the list was read, on an engine without it, on
the LAN list). A roleplay server's name is shown with `[UNRANKED: roleplay]` after it (`server_t::title`; sorting still
uses `name`). `RefreshList` runs `h9_servers` (the browser refreshes every 20 seconds and on the Refresh button), and
`Draw` makes the rows' chains again when `_h9srv_gen` changes. The change is folded into the browser patch because it
edits the same enum, cell functions and column setup: a separate patch made the browser patch fail its reverse check
(its context lines had changed), which `xash.bat` would have stopped on at the next engine build. The same trap
moved the engine edits away from the avatars patch's lines in cl_main.c and client.h (first tried right after
`CL_Avatar_Init` and `CL_Avatar_Account`).

Made: the browser patch is `git diff` of the working ServerBrowser.cpp against the mainui commit origin/master records
(bb47191c), as xash.bat's workdiffsub makes it (the file with the old patch reversed was the upstream blob, CRs ignored);
engine-h9-serverauth.patch is a diff of snapshots of cl_main.c and client.h taken before the edit, plus cl_h9auth.c as a
new file. Verified: both new or changed patches reverse-check on the live trees and apply forward onto scratch copies of
the pre-edit files (the browser patch onto the upstream blob, giving the working file); all 56 patches in xash.bat's list
reverse-check clean; `cl /Zs` with the build's flags is clean on cl_h9auth.c, cl_main.c and ServerBrowser.cpp. xash.bat:
the call after vguitype, the printed list, the xash.dll description (the new name only, and three phrases elsewhere in
it are a few words shorter to make room: 8,188 of cmd's 8,191 characters) and menu.dll's.

Built 2026-11-04 (`xash.bat engine`, then `build.bat h9_presence`, whose export carried it to the git copy): every patch
"in place", no error; the one compiler warning (cl_sprite.c C5287) is not from this change. xash.dll 1A9ED0D91860 and
menu.dll 9FE1D638009B hold `h9_servers`, `H9 SERVERS`, `_h9srv_gen` and the chain's picture names. xash.dll.patch and
menu.dll.patch keep their notes as earlier builds wrote them (dllmerge) and carry the new diff, which is where the change is.

### 2026-11-04 -- engine-h9-avatars.patch and engine-h9-serverauth.patch (regenerated): the web client gets the scoreboard's pictures and the server browser's chain; WEB_PARITY.json and tools\webclient-sync.mjs (new)

Why. The browser build compiles out the engine's HTTP, so cl_avatar.c (pictures) and cl_h9auth.c (the chain's list) did
nothing there: the web scoreboard kept its silhouette and the web server browser drew no chain, though the web client's
menu has the same chain column and the same `client.dll`. Nothing made a native-only feature need a web half, and nothing
rebuilt the browser engine when the patches changed (export.bat only repackages what is already in webclient-bin).

Pictures (engine-h9-avatars.patch, `client/cl_avatar.c`, a new file, so only its chunk of the patch changed; the three other
chunks, cl_main.c, client.h and cl_parse.c, are byte for byte as they were). `H9Av_Show` moved out of the native-only block so
both builds share it. The browser branch: `H9Av_PageWant` (an `EM_JS` into `Module.avatar.want( slot, account, version )`),
`H9Av_WebPath` (`downloads/h9avatars/web_<account>_<version>.png`), `H9Av_WebShow` (`FS_LoadFile`, then `H9Av_Show`: the same
PNG check, 64 x 64 at most and 32 KB, and the same `HUD_H9Avatar`), and the restricted command
`h9_avatar_page <slot> <account> <version>`, which shows the picture in a slot that still waits for exactly that account and
version. `CL_Avatar_Message` in the browser build: the silhouette for account 0, a picture the page wrote earlier at once,
else the silhouette and a request to the page. The page (`havoc9.org\webclient\client.js`, `avatarFeed`) fetches
`/api/presence/avatar/<account>/<version>.png` from its own site, writes the file into the engine's memory disk and runs
`h9_avatar_page` for each slot waiting for it; a picture that cannot be fetched is tried again after 15 s, 60 s and 5 minutes.
`h9_profile` stays native-only.

Chain (engine-h9-serverauth.patch). The engine side is unchanged in code: one comment in `client/cl_h9auth.c` now says the
browser build's list comes from the page. The page (`chainFeed`) reads `/api/presence/servers/auth` when the engine is up and
every 30 seconds, sets `_h9srv` and `_h9srv_gen` with `set` (cvars the browser build does not register, so they are plain
user cvars), and defines `h9_servers` as an alias for `wait`, which the menu runs on every refresh. The list is cut at a whole
entry before a command line could reach 2047 characters, which the engine drops.

Parity (new). `xash3d-h9-patches\WEB_PARITY.json` says, for each H9 patch that compiles code out of the browser build
(`#if !XASH_EMSCRIPTEN`), what the web client does in its place: avatars (bridged), serverauth (page-fed), motd (bridged) and
four native-only with their reasons (idproof, joinscreen, link, listen). `tools\webclient-sync.mjs` stops at a patch with such
code and no entry, at an engine call into a `Module.*` object that neither the page's engine config nor a patch provides, and at
an entry whose marker is not in client.js. The same program rebuilds the browser engine and client library when the engine
tree, the patch chain (xash.bat's `call :patch` list and each patch's text), the client library's sources or the build scripts
changed, lays out the stage, copies webclient-bin, the stage, the web tools and the page into the git mirror, publishes the
page to this PC's local site, runs `tools\webclient-test\smoke.mjs` in a headless browser, and records the inputs in
`webclient-bin\INPUTS.json`. CLAUDE.md says to finish every engine, client-library or page change with it.

Made: the new `cl_avatar.c` chunk and the `cl_h9auth.c` chunk were cut into their patches from the working files
(`regen_new_file`: nothing else in either patch moved). Verified: all 56 patches in xash.bat's list reverse-check clean.

### 2026-11-04 -- engine-h9-webwarm.patch (new): the browser build fetches what a join reads before it reads it

Why. In the browser build a game file comes over the network the first time the engine reads it, and the engine waits for
it where it stands. `CL_PrecacheResources` reads everything the server listed in one call ("inside one frame",
cl_h9join.c), so a join held the page still for as long as every file took together: measured in a real join through the
local site's relay (tools\webclient-test\perf.mjs with join.mjs), 499 files and 269 MB (three music tracks of 52, 26 and
20 MB, about thirty 2 to 3 MB player models, the map, hundreds of sounds), one task of 46 seconds with no frame, no sound
mixed (a 46 second hole in the audio callback) and no key read. That is the freeze and "crash" a player saw on joining.

Engine. The new `client/cl_h9warm.c` (browser build only; the native build has `CL_H9Warm_Ready` return true). The two callers
of `CL_PrecacheResources`, `CL_ParseResourceList` (cl_parse.c) and `CL_ProcessFile` (cl_main.c), ask `CL_H9Warm_Ready()`
first. In the browser build it builds the list of resources the precache will read and nothing has loaded (models, sounds
with their sound/, generic files and event scripts; not a model's `*N` parts of the world), hands it to the page
(`Module.warm.want`, an `EM_JS`) and returns false: the callers go on without precaching, as they do for a download still
to come. The panel this file registers (the H9UI registry, first use, so no CL_Init hunk) runs each frame: it puts the page's
counts on the join screen's own cvars (`_h9join_stage` Downloading, `_h9join_file` "game files n of N MB", `_h9join_fileprog`,
`scr_loading` between 15 and 50), and when the page says it is done it makes the call the callers would have made
(`CL_PrecacheResources`, `CL_RegisterResources`, the fragments). A page without Module.warm answers -1 and nothing waits; a
page that takes more than 900 seconds is cancelled and the join reads the rest itself; a disconnect or a new server
(the panel's Reset) cancels it. The call sites are single lines away from every other patch's hunks: nothing in the chain
needed regenerating.

Page. `havoc9.org\webclient\client.js` `warmFeed`: want(list) looks each name up in the manifest (the game's folder, then
valve), skips files already read or already fetched, and fetches the rest six at a time into the preload's memory
(`warm`), which `lazyFile` reads before it asks the network; state, done, total, kb and cancel are what the engine polls.

Also (not a patch). `havoc9.org\webclient\settings.json` runs `gl_vbo 1` at start: the renderer's batched world drawing, off
by default and marked "known to be glitchy". Measured in the same join, ingame, 1280 x 800: 602 draw calls and 11,868 GL calls
a frame against 2,108 and 31,824; the page's main thread 58% busy against 96%, the browser's GPU process 52% against 88%;
frame time p95 16.8 ms against 33.3 ms; audio gaps over two buffers 1 against 10 in 30 seconds. `gl_vbo 0` in the console
turns it off.

Made: `make_webwarm_patch.py` from snapshots of cl_main.c, client.h and cl_parse.c taken before the three one-line edits, and
the new file. xash.bat: the call after serverauth, the printed list and the xash.dll description (the name in, two asides
out: 8,141 of cmd's 8,191 characters). Verified: all 57 patches reverse-check clean.

### 2026-11-04 -- engine-h9-webwarm.patch (no change): the server's 60 second limit on a join, found with a throttled first visit

A first visit has nothing cached, so the whole 300 MB of a join comes over the page's connection, and the Xash server has a
limit of its own for that: `sv_connect_timeout` (60 seconds; `SV_CheckTimeouts` in server/sv_main.c). A client that has not
spawned that long after it connected is dropped as timed out, however many packets it still sends: the rule looks at when the
connection began, which only the connect itself and a map change move, not at what arrives. With `sv_connect_timeout_ban` 1
(the default) its address is then banned with `addip` for `sv_connect_timeout_ban_time` (2) minutes, and a browser player's
address is the relay's: that bans every browser player of the server at once.

Seen with the page's fetch held to 3 MB/s (CDP network emulation: tools/webclient-test/perf.mjs --fresh --script prefetch.mjs with
H9_THROTTLE_MBPS=3, an empty cache): the join
was cancelled about 60 seconds in, the page's warm state flipping to done with 48 of 429 files fetched (the engine cancels the
fetch when the client is dropped), with no line in the engine log. An earlier run on a busy machine ended the same way: no spawn,
and the relay closed the idle socket 180 seconds later. The old synchronous join had the same limit (46 seconds measured on a
fast local link; a slower link failed), so this is not new; the pre-fetch only made it visible.

Not an engine change. H9's overlay ts/server.cfg (H9XASH's and the git copy's too) now sets `sv_connect_timeout 600` and
`sv_connect_timeout_ban 0`, and havoc9.org/webclient/DEPLOY.txt section 7, docs/H9WEB_ADMIN.txt and docs/HAVOC9_SETUP.txt list them
with the other settings a server for browser players needs (sv_connect_max_per_ip 0, sv_query_rate_limit 30, sv_timeout 120). With
them the same throttled join ran past 230 seconds without being cancelled. A server without them (the VPS until its config is
deployed) still drops a browser join at 60 seconds. Open: the music tracks are about a third of the 300 MB; a browser build that
did not precache sound/music would join in a fraction of the time (an engine change, not made).

### 2026-11-04 -- engine-h9-joinscreen.patch and mainui-h9-joinscreen.patch (regenerated): the join screen's downloads together

Native client. The join screen showed the file coming (its name, n of N, KB of KB, its own bar) and an overall bar, and the overall
bar stood at 15 for the whole of the downloads: it went by `cls.dl.nTotalToTransfer - cls.dl.nRemainingToTransfer`, and
`nRemainingToTransfer` is set once, to the total, in `CL_StartResourceDownloading` (cl_parse.c) and nothing lowers it (the fields are
GoldSrc's download statistics, which this port keeps and never fills). Now `client/cl_h9join.c` counts the bytes itself: the files that
have finished (each one's size, when the next name appears) and the one coming, against `cls.dl.nTotalToTransfer` (the resource list's
estimate), and the speed over the last seconds. The overall bar goes from 15 to 50 by those bytes (by the files, with the one coming,
while the total is not known). A new read-only cvar `_h9join_total` carries the line the web client's download box has:
"4.0 MB of 27 MB   23 MB to go   about 12 s left", with "so far" alone when the total is not known, empty without a download.
`menus/ConnectionProgress.cpp` shows it in a line of its own under the overall bar; the file line and its bar moved down by 6 and 4
pixels of the menu's 1024 x 768.

Checked: the totals code, as it stands in cl_h9join.c, built with stand-ins for the engine's types and run through simulated joins (three
files at 2 MB/s with a known total, with an unknown one, and with one file of unknown size): the line, the time left and the bar come
out as intended. Not checked in a live download: the servers here have no file this client lacks, so the screen itself has not been
seen with a download on it. The browser build compiles the same code and has nothing to show it on (its own box is client.js's
downloadBox; WEB_PARITY.json keeps the patch native-only). Made: regen_new_file.py for cl_h9join.c, and git's own diff of
ConnectionProgress.cpp for the menu patch (no other patch changes that file). Verified: all 57 patches reverse-check clean.

### 2026-11-04 -- engine-h9-websound.patch (regenerated, a second file): the browser's audio device buffer

The browser build opened its audio device with the 1024 samples (21 ms) the Windows build uses. The page plays that callback through
SDL's ScriptProcessorNode, which runs on the page's main thread, the thread every game frame runs on: a callback waits for the frame in
progress, and one that comes more than a buffer late leaves nothing to play (a click or a hole, and on the player's PC a repeating
chunk). A held key made it loud: the scoreboard open (TAB) or walking (W) makes frames longer, and on a slower PC they no longer fit.
Measured with tools/webclient-test/perf.mjs --script holdkey.mjs, the same 8 seconds each, the page's CPU slowed three times (CDP): an
underrun is a buffer that plays later than the one before it ended. With 1024 samples (21 ms): the first window, idle, 56 underruns
and 0.85 s of silence; TAB held 114 and 4.6 s; W held 77 and 1.7 s; TAB held again 112 and 2.3 s. With 2048 samples (43 ms): 6 and
0.16 s; TAB 29 and 1.5 s (the first draw of the scoreboard still costs a hole of about 180 ms); W 11 and 0.35 s; TAB again 6 and
0.17 s. At full speed on the author's PC the old buffer had 0 to 7 buffers late by more than one buffer with a key held, so the
trouble is a PC whose frames leave little room: the audio callback is delivered by the same thread, and a frame in progress holds it.
The remaining fix, not made, is the audio on a thread of its own (an AudioWorklet fed from the mixer), which needs a new audio
backend for the browser build.

`engine/platform/sdl2/s_sdl2.c`: `.samples = 2048` under `XASH_EMSCRIPTEN`, 1024 elsewhere; a second chunk of this patch (no other patch
changes the file). Verified: all 57 patches reverse-check clean.

### 2026-11-04 -- engine-h9-websound.patch (regenerated, three files): the browser's sound on a thread of its own

The 2048-sample buffer above helped a slower PC and did not cure it: SDL plays the mixer through a ScriptProcessorNode, a callback on the
page's main thread, so a frame in progress, or the browser's own work for a held key, still held the callback and left a hole in the
sound. The browser build now gives the mixer's output to the page, which plays it from an AudioWorklet (havoc9.org/webclient/h9audio.js),
a thread of its own. SDL's device stays the fallback where the page has no `Module.audio`, or the browser no AudioWorklet or secure context.

`engine/platform/sdl2/s_sdl2.c`, under `XASH_EMSCRIPTEN`:
  * `SNDDMA_Init` asks the page (`H9A_PageInit` -> `Module.audio.init`). When it answers, the backend is "page audio thread": a ring of
    65536 stereo frames for the mixer, and nothing opened in SDL.
  * `SNDDMA_BeginPainting` gives the mixer the audio clock as it stands: every frame the audio thread has played, not reduced to the ring.
    `S_GetSoundtime` only unwraps a position that comes back round and counts the wraps it sees, so a clock that jumped by more than a ring
    between two readings (the worklet begins seconds after the engine; a frame stalls for longer than the 1.5 s ring) would leave the mixer's
    time a whole ring behind the worklet's for good, and every push would be late. The first build had the clock reduced to the ring: the
    worklet played silence and its own counters said so (pushed 0.00 s), which is how it was found.
  * `SNDDMA_Submit` sends the frames painted since the last time, with their place in the stream, as floats (`H9A_PagePush` ->
    `Module.audio.push(from, pcm)`); `SNDDMA_H9Flush` (called by `S_ClearBuffer`) drops what the worklet holds.
  * Past 2^30 frames (about 6.7 hours of sound) the clock starts over (`H9A_PageRebase`), as `S_GetSoundtime`'s own 32 bit guard does.
`engine/client/sound/s_main.c`: `S_ClearBuffer` calls `SNDDMA_H9Flush`. `engine/platform/platform.h`: its declaration. The page:
`audioFeed` in havoc9.org/webclient/client.js builds `Module.audio` (init, position, push, flush, activate, close, rebase, stats), and
h9audio.js is the worklet, which keeps no clock of its own: its place in the stream is the audio clock (`currentFrame`) less a base.

Measured with tools/webclient-test/perf.mjs --script holdkey.mjs (the page's CPU slowed three times, a music track playing, 5 seconds
each): idle, TAB held and W held each had 0 frames starved and 5.0 seconds sent; the scoreboard held showed 10 long tasks (615 ms) and a
frame of 117 ms, and the sound did not notice. Verified: all 57 patches reverse-check clean.


### 2026-11-05 -- engine-h9-presence.patch (regenerated): the card names Assault

The Discord card's details line knows the Assault mode (ts_assault.amxx, docs/GAME_MODES.txt). In `H9P_Mode` in `cl_presence.c` the server's
`tsm_pres_mode` key "assault" and the map prefix `h9_as_` both name it "Assault" (a row in each table), and `H9P_Activity` runs the Uplink's
progress branch for it too: `tsm_pres_prog` for Assault is "1/2/5" (side 1's points, side 2's, all of them), and the line reads
"Assault - points: MSR 2, Insurgents 1 of 5" where Capture the Uplink's reads "zones". A client without this engine shows an Assault server as
"Deathmatch" on its card (an unknown key with no known prefix falls through to it); the website and the in-game browser name it from the
server's own report and need no new engine (h9_presence.sma mode_name and detail_line, h9web modules/presence/modes.js).

The same entry also names TS's own capture game by the map's name, after the roleplay check: `ctb_` at the start of a name or `_ctb_` anywhere in it
reads "Capture the Briefcase", `ctf_` or `_ctf_` "Capture the Flag" (the `h9_ctb_` and `h9_ctf_` rows of the prefix table stay). TS has one such
game, its flag is the briefcase (reTS `dlls/ts_briefcase.h`: CTSBriefcase, "the CTF base + flag registry"; the stock `ctb_deadheat` is two
`ts_briefcase` entities and a worldspawn `gamemode 2`), so the two names play alike and only the card's word differs; ts_matchmode's name rule
(`capture_map`), h9_presence.sma's mirror and h9web's modes.js say the same.

Only the `cl_presence.c` new-file section changed (604 -> 616 lines, blob `b2879013`), rebuilt from the live file; the `cl_main.c`, `client.h`,
`host.c`, `game.rc` and `havoc9.ico` sections are untouched. No other patch touches `cl_presence.c`. Nothing was added to the chain, so the
`xash.dll` description line in `xash.bat` is as long as it was. Verified: `git apply --reverse --check` of the whole patch in place against the
live tree.

### 2026-11-05 -- engine-h9-presence.patch, engine-h9-serverinfo.patch and mainui-h9-browser.patch (regenerated): the server browser's Mode column, and the card names Capture the Flag

The in-game server browser (the game's and the web client's, which share mainui) has a **Mode** column between Name and Map: Team Elimination, Siege,
Capture the Uplink, Wave Survival, Mech Warrior, Assault, Capture the Flag, Capture the Briefcase, Roleplay, Match Mode, Deathmatch, Team Deathmatch.
It is named by the list the Discord card already used, now one function for both.

**engine-h9-presence.patch** (`cl_presence.c`, `client.h`, `cl_main.c`). The two tables and the naming rule left `H9P_Mode`, which is inside the
Windows-only block, for `CL_H9_ModeName( map, key, siege )` outside it, so the browser build has them too: NULL when nothing names the mode, which
`H9P_Mode` turns into "Deathmatch" as before. New beside it: `h9p_keys` has the key `ctf` ("Capture the Flag"; ts_ctf.amxx publishes
`tsm_pres_mode` "ctf"), `CL_H9_KeyFromDescription` (a game description to a mode key, the rule of `keyFromDescription()` in h9web's modes.js),
`CL_H9_ServerMode( map, desc, teamplay )` (the browser's word: the card's names, else Team Deathmatch for a teamplay server, else Deathmatch) and
`CL_H9_StampServerMode( info, size )`, which sets the `mode` key of an Xash server's info reply from its `map`, `desc` and `team` keys when the
string has room (no warning when it has not: the browser then shows no mode for that server). `CL_ParseStatusMessage` calls it right after
`CL_Presence_ServerReply`, one more `+` line in that hunk; `client.h` gets the three prototypes in its presence section. `H9P_Activity` runs the Uplink/Assault progress branch
for `ctf` as well: `tsm_pres_prog` is "1/2/3" (side 1's captures, side 2's, the captures that win) and the line reads "Capture the Flag - captures:
MSR 2, Insurgents 1 (first to 3)". The `cl_presence.c` new-file section was rebuilt from the live file (616 -> 721 lines, blob `904e97b7`); the other sections
changed only by the lines named here (`cl_main.c` hunk numbers +1 after it, `client.h` +3 lines).

**engine-h9-serverinfo.patch** (`sv_client.c`, `cl_main.c`). `SV_Info` adds `desc`, the game DLL's `pfnGetGameDescription()` cut to 31 characters, before the
hostname (which is cut to what is left, as before); an H9 server's description is its mode ("Capture the Uplink", "Siege 2/5"). In
`CL_ParseGoldSrcStatusMessage` the game description that was read and dropped is kept in `desc` in both reply formats, and `mode` is set from it and the map
(`CL_H9_ServerMode`) before the hostname. The patch was rebuilt from scratch copies of the two files in the state the chain has them at #45 (presence's new
line in), old patch reversed, new edits in. **Needs #16 now** for `CL_H9_ServerMode`; it applies after it in `xash.bat`'s list, as before.

**mainui-h9-browser.patch** (`menus/ServerBrowser.cpp`). `COLUMN_MODE` between the name and the map, `server_t::mode` read from the info's `mode`, `ModeCmp` and the sort case, `GetCellText`, and `info[576]` in
place of 512 so the key survives a reply that filled its 512. The columns were re-laid so the hostname is cut off less: the chain icon first and the
name beside it at the left edge, the lock, account and favourite icons after the name; the icon columns 20 units wide (a 16 unit icon), the chain's 28
(a gap before the name), in place of 32 each, the players column 160 and the ping 90 in place of 180 and 120, and the rest shared 0.48 name, 0.22 mode, 0.22 map. Regenerated with `git diff HEAD`
in the mainui repo as before.

Nothing was added to the chain, so the `xash.dll` description line in `xash.bat` is as long as it was (8,141 characters on the line, 8,188 as cmd counts
them) and no description text there was changed (it still names #45's bots and auth flag; the changes of this entry are described here and in
`docs\RICH_PRESENCE.txt`). Verified: all 57 patches of `xash.bat`'s list reverse-check in place against the live tree (`git apply --reverse --check`);
`xash.bat engine` built clean (the one warning, `cl_sprite.c`, is upstream's); the browser build follows with `node tools\webclient-sync.mjs`.
A web client player needs nothing: the page loads the engine it was built with, which carries all of it. An older client has no Mode column and shows
nothing wrong; an older server sends no `desc` and its row is named by its map alone.

### 2026-11-05 -- engine-h9-presence.patch, engine-h9-serverinfo.patch, mainui-h9-joinscreen.patch (regenerated) and mainui-h9-browser.patch: the release gate

A server of H9 refuses a player whose game is another release than its own, and says where to get the right one; the game's box then offers to open the
page. docs\H9_RELEASE.txt has the whole of it. A release is the first word of `ts\h9_release.txt` (laid from `xash3d-h9-patches\overlay\ts\`).

**engine-h9-serverinfo.patch.** A new file, `engine/common/h9_release.c` (`H9_Release()`: the first word of `h9_release.txt` in the game folder, read once, 31
characters at most), and in `sv_client.c` the function `SV_H9ReleaseRefusal` above `SV_ConnectClient` and a block in it right after the userinfo is copied
(before the password): with `h9_require_release` (a cvar of h9_presence's, as `h9_require_account` is) above 0 and the joiner not the local client, the
server's release (`h9_plugin_release`, the plugins', else the folder's) is compared with the userinfo key `_h9rel`; a joiner of H9's game (any key of the
form `_h9...` or `h9_...`) with another release, or none, is refused through `SV_RejectConnection` with "Your HAVOC 9 is out of date (...): update it from
https://havoc9.org/downloads/" (his release older, or none) or "This server runs an older HAVOC 9 (...)" (his newer); at 2 every joiner must match. A
server that knows no release asks for none. The patch was rebuilt from scratch copies of the files in the state the chain has them at #45, as before.

**engine-h9-presence.patch.** `CL_Presence_Init` registers the read-only cvar `_h9rel` (userinfo, privileged) and sets it from `H9_Release()`, so every join
carries the release. The browser build gets the same lines (the web client reads the file from its stage). The key is also written into the userinfo with
`Info_SetValueForKey( CL_Userinfo(), ... )`, as `_h9travel` and `h9_clientid` are: `Cvar_DirectFullSet` changes the cvar and never the userinfo (only the ordinary
setters, through `Cvar_UpdateInfo`, do), so without that line the cvar read "2026.11.05" in the console while the connect packet carried no `_h9rel`, and a server
holding its players to one release refused every H9 client as out of date, the right release included. Found by tools\webclient-test\gate.mjs, which joins a
server whose release it sets over rcon; `setinfo` in the console lists the keys a client sends.

**mainui-h9-joinscreen.patch.** `CMenuConnectionProgress::End()`: a refusal whose text names `havoc9.org/downloads` (this gate's, and the 128-slot server's
"needs a newer H9XASH") is shown in a two-button box, OPEN HAVOC9.ORG (`EngFuncs::ShellExecute`, on a click) and Close, in place of `UI_ShowMessageBox`'s OK.
Only the `menus/ConnectionProgress.cpp` section of the patch was replaced (`git diff HEAD`); the `BaseMenu.cpp` section is as it was.

**mainui-h9-browser.patch.** The chain column is 28 units wide (a gap before the name), the other icon columns 20.

Nothing was added to the chain (the `xash.dll` description line in `xash.bat` is as long as it was); the descriptions there still name #45's bots and auth flag,
and this entry is the record. h9_presence.sma registers `h9_require_release` (1) and `h9_plugin_release` (the release build.bat writes into
`include\h9_release.inc` from the overlay's h9_release.txt) and logs a package mismatch.

### 2026-11-09 -- engine-h9-intro.patch (new): the intro video before the main menu, ts_intro, any key skips it

`media/StartupVids.txt` names `media/ts_intro.avi` (the original Specialists intro, cut to 21 s, MJPEG with PCM sound); the engine plays the startup videos before
the main menu shows, and stock FWGS skips one only with escape and has no switch. `cl_video.c`: the archived cvar `ts_intro` (1), registered in
`SCR_InitCinematic` (before `config.cfg` runs, so a saved 0 holds), and `SCR_NextMovie` steps past an entry whose name holds `ts_intro.` while it is 0, so with 0
the list ends at once and the menu shows; `SCR_SkipStartupVideo` (declared in `client.h`): while a startup video plays (a flag `SCR_NextMovie` sets when it starts one from the list, so not one the `movie`
command plays; it prints "ts_intro: startup video skipped") it goes to the next one. `in_keys.c`, `Key_Event`: right after `Key_Rotate`, a key or mouse button going down (not the console key) calls it and
returns. `SCR_PlayCinematic` sets the video's volume (`AVI_VOLUME`, 0 to 255) from the archived cvar `ts_intro_vol` (1) when the file is the intro: 1 is the video as recorded, 0 silent, 0.5 half, a number above 1 is 1. `s_stream.c`, `S_StartBackgroundTrack`: the track's source (the key destination it plays under) is the menu's while a cinematic plays. userconfig.cfg
starts the menu music (`exec menu_music_resolved.cfg`) a few frames after the intro starts; the key destination then is the movie's (key_game), so the track
was recorded as game music, stayed paused behind `snd.streaming` while the video played and, once the menu showed, was paused for good by the rule that a game
track does not play in the menu: no menu music after the intro. Now it waits behind the movie's sound and plays when the menu shows. Made from before and
after copies of the four files in the state the chain has them at #53; five hunks in cl_video.c, one each in client.h, in_keys.c (five lines clear of
engine-h9-motd.patch's hunk there) and s_stream.c (clear of engine-h9-consolemusic.patch's). Added to the end of the chain in `xash.bat` and to the `xash.dll` description line as a bare
name (that line is 8,174 of cmd's 8,191 characters now). The browser build compiles the same code; it has no FFmpeg, so a movie does not start there and the
menu shows as before.

### 2026-11-09 -- engine-h9-glowfix.patch (new): GL_MODULATE bound before the bloom compose

MSR's bloom (`GL_GlowPass`, `ref/gl/gl_fbo.c`) weights each blur tap with its vertex colour and set no texture environment; `R_StudioRestoreRenderer` leaves
`GL_REPLACE` bound (upstream) and the viewmodel is the last studio draw of a first-person frame, so the compose ran under `GL_REPLACE` on desktop GL: the vertex
colour was dropped, the 9 taps of each of four passes were added at full strength, and every additive mesh (the streetlamps of the meridian maps, the glasses of
the RepuTengu models, ceiling lights) was blown out to a flat white rounded square 125 to 150 px wide at 1080p with a soft halo. `gl2_shim` (the browser) ignores
`glTexEnv`, so the browser build always modulated and looked right. `R_Set2DMode` (`gl_draw.c`), the only caller of `GL_BindScreenTarget` and so of the compose,
now binds `GL_MODULATE` first. The line is not in `gl_fbo.c` itself, where `GL_GlowPass` would be the natural place: the bloom is added by `engine.patch`, whose
reverse check fails once a later patch changes a line inside its hunk there. Made from before and after copies of `gl_draw.c`; one hunk, far from
`engine-h9-serverfog.patch`'s. Added to the end of the chain in `xash.bat` and to the `ref_gl.dll` description.

### 2026-11-09 -- engine-h9-presence.patch (changed): a CL_Presence_Frame stub for the dedicated build

`Host_Frame` (`host.c`) calls `CL_Presence_Frame()`, which `cl_presence.c` defines in the client; the dedicated build (`waf configure -d`, `linux/build-linux.sh engine`) has no client code and stopped at the link with `undefined reference to CL_Presence_Frame`. `engine/common/dedicated.c`, where the dedicated build keeps its client stubs, now has an empty `CL_Presence_Frame` after the `CL_Disconnect` stub: one hunk added to this patch, and no other patch touches `dedicated.c`. The file is compiled only into the `-d` build, so `HAVOC 9.exe`, `xash.dll` and the browser engine are unchanged by it.

### 2026-11-11 -- engine-h9-framesize.patch (new): a client's frame is built in 48 KB

`SV_SendClientDatagram` (`sv_frame.c`) wrote a client's whole update for one frame (the time, the clientdata, the entities in view and the unreliable data queued for the client) into a
`MAX_DATAGRAM` buffer of 16,384 bytes, and a frame that passed it was cleared and not sent: "Datagram overflowed for <name>". The first update after a spawn holds every entity in view
whole, about 10 bytes each and a player about 30, so a spawn that sees 1,500 map entities (the open parts of New Byzantium, the plazas of the hive) passed it: the client got no update and no
delta base, and the next update was whole again. The owner's `logs\h9_overflow.log` has it at his spawns on h9_tsrp_newbyzantium (2026-11-08) and h9_tsrp_hive (2026-11-11), and in the
game it is a model that keeps running its legs while the view does not update. The netchan is not what limits it: `SV_GetFragmentSize( FRAGSIZE_UNRELIABLE )` is `NET_MAX_MESSAGE` (about
192 KB), `Netchan_TransmitBits` splits the datagram into packets, and a client puts a split packet back together up to `NET_MAX_FRAGMENT` (65,535 bytes; `XASH_LOW_MEMORY` is 0 on every
H9 build, the browser's too). The buffer is now `SV_H9_FRAME_MAX`, three times `MAX_DATAGRAM` (49,152 bytes: the most a frame holds is 2,048 entities (`MAX_VISIBLE_PACKET`) at 12 bytes,
a player in each of 128 slots at 40 and a full client queue of 16 KB, about 46 KB), with a compile-time check that it stays under `NET_MAX_FRAGMENT`. `cl->datagram` and `sv.datagram`,
the queues the game and the plugins write unreliable messages into, keep their 16 KB. engine-h9-entbudget.patch (spreading the entities new to a client over several updates) stays a
proposal (`xash3d-h9-patches\proposals`). One hunk in `sv_frame.c` at `SV_SendClientDatagram`, made from a copy of the file as the chain leaves it (`git apply --check` clean), built
2026-11-11 15:30. Added to the end of the chain in `xash.bat` and to the `xash.dll` description line (that line is 8,159 of cmd's 8,191 characters now: the line is ONE cmd command, its fifth
argument counts too, and the text about the menu's video lost words for room). A dedicated server on Linux carries it with its next engine build. Not tried in a game: a spawn that sees more
than 16 KB should now get its first update.

### 2026-11-13 -- engine-h9-upscale.patch (new): h9_upscale, AMD FSR 1 in place of the scene's blit

The scene target is carried into the screen target by one `glBlitFramebuffer` (`GL_BlitTarget`, called from `GL_BindScreenTarget` in `ref/gl/gl_fbo.c`).
`GL_BlitTarget` now asks `GL_UpscaleBlit` (new `ref/gl/gl_upscale.c`) first when its source is the scene target and its destination the screen target.
With `h9_upscale` on, FSR 1's EASU, and RCAS when `h9_upscale_sharp` is above 0, draw the frame as GLSL 1.10 shaders through the ARB shader-object pointers
`gl_opengl.c` already loaded and nothing called; a false answer (off, a scene bigger than the screen, anything the upscaler cannot do: one console line, no
retry until `h9_upscale` goes to 0 and 1) leaves the old blit to run. The cvars are defined after `gl_fbo_nearest` (`FCVAR_GLCONFIG`, "0" and "0.84") and
registered after its registration; `R_Shutdown` calls `GL_UpscaleShutdown` after `GL_FreeRenderTargets`. The OpenGL ES and WebGL renderers (`XASH_GLES`)
compile the file to a stand-in that says once that the renderer has no upscaler, and `WEB_PARITY.json` has the entry (native-only).

Why the hook is four inserted lines at the top of `GL_BlitTarget` and not in `GL_BindScreenTarget`, where the blit is called: the bloom's lines there
(`if( tr.targets.glowDrawn )` and `GL_ComposeGlow();` with their three lines of context, 588 to 596 in the file as the chain leaves it) are a hunk of
`engine.patch`, whose reverse check in `xash.bat` fails once a later patch changes a line inside a hunk or cuts one in two. Every other hunk of
`engine.patch` in the three files was kept clear the same way: the two cvar lines go in after line 13 (its hunk is at 41 to 52), the registration after
`gl_fbo_nearest`'s (its hunk is at 1254 to 1263), and the extern lines and prototypes in `gl_local.h` outside its hunks at 200, 358 and 820. Checked with
`git apply --reverse --check` of `engine.patch` and the 46 `engine-h9-*.patch` files of the root chain against the tree with this patch applied: every one
in place, as on the tree without it; the patch applies forward to pristine copies of the three files and gives the work files' bytes, and
`patch --binary -p1 --dry-run` agrees.

Built privately, from a copy of the tree with the engine's own configuration: `ref_gl.dll` for 32-bit Windows with the five `gl_sprite.c` warnings the
unpatched tree gives and none more; `libref_gl.so` for Linux i386 and x86-64 and `ref_gles3compat` with no warning. The file's real source runs on a real
OpenGL context in a test harness (an RTX 3070 driver and Mesa's llvmpipe: 35 life-cycle and fallback checks, 22 picture checks against a CPU reference of
EASU and RCAS) and compiles clean with gcc and clang. Not run in the game. `docs\H9_UPSCALE.txt` has the rest. AMD's licence text is in the header of
`gl_upscale.c` and in `overlay\ref_gl.FSR1-LICENSE.txt` (assemble lays it beside `ref_gl.dll`). Added to the end of the chain in `xash.bat`, to its ENGINE.txt
list and to the `ref_gl.dll` description (the `xash.dll` line is not touched).

### 2026-11-13 -- engine-h9-upscale.patch: h9_upscale defaults to 1

The owner asked for it ON by default. The one changed line is the cvar's definition in `ref/gl/gl_opengl.c` (`CVAR_DEFINE_AUTO( h9_upscale, "1", FCVAR_GLCONFIG, ...`);
no hunk moved, so no other patch of the chain is affected. At `r_scene_scale` 1 the scene is the screen's size and the pass is RCAS alone (a light sharpening with
`h9_upscale_sharp` above 0); a scene smaller than the screen gets EASU and RCAS. A saved `opengl.cfg` that holds `h9_upscale "0"` keeps its 0: the engine loads a
saved GLCONFIG value over the default and nothing rewrites it. `docs\H9_UPSCALE.txt`, `COMMANDS.txt` and `docs\TESTFLOW.txt` say so. Needs the next engine build.

### 2026-11-13 -- engine-h9-chatraise.patch (new): the say: line clears TS's HUD

The owner: the chat box (the say: line, opened with the chat key) clips into the team names and the health of the HUD at the bottom left, "raise it a hair". TS's status panel keeps its team box at
`SH - 68` (19 high) over the health box at `SH - 48`, in fixed pixels, and `Con_ChatInputPosition` (engine-h9-chatinput.patch) put the line at `height - 60 - charHeight` with no chat lines on screen, or under the
last chat line: both ended inside the team box. The patch takes `h9_chatraise` pixels (default 16, `FCVAR_ARCHIVE`, 0 = as before) off that `y`, in both cases and not when the game's own
`HUD_ChatInputPosition` moved the line; `Con_GetInputRect` goes through the same function. The patch is a tail one: made against the `console.c` the chain leaves (the working tree of `xash3d-fwgs`), it applies
forward with `git apply --check` and the result is the intended file; it adds three hunks near the cvar block, `Con_ChatInputPosition` and the registration in `Con_Init`, none in a region another patch
touches after `engine-h9-chatinput.patch` and `engine-h9-consoleoverlay.patch`. Added to the end of the chain in `xash.bat`. Needs the next engine build; the web client takes it with the next `webclient-sync`.

### 2026-11-16 -- engine-h9-userinfo-client.patch: the client's userinfo is no longer cut at 255 characters

A player who joined an H9 server over the ordinary route was left out of its presence report ("players in game: 1 (with a proof: 1); in the last accepted report: 0", `.rank`: "You are not signed in"),
and once the keys had been reshuffled the server kicked the client with "Your HAVOC 9 is out of date". Both came from `cls.userinfo[MAX_INFO_STRING]` (256): a game with H9's userinfo keys (`_h9lnk`,
`_h9idl`, `_h9idv`, `_h9rel`, `_h9arphud`, `_h9chatbubble`, `_h9race`, `_h9tts`, `_h9vgui`, `_h9arpvgui` and the usual ones) is within a few characters of 255 before `h9_clientid` (45) is set, and
`Info_SetValueForKey` refuses a key that does not fit, without a word, so which keys a server got depended on the order they were set. The patch makes `cls.userinfo` `H9_MAX_USERINFO` (512, the size the server
already keeps of each player, `server.h`) and sets the three literal `MAX_INFO_STRING` limits on it (`_h9rel`, `_h9travel`, a userinfo cvar's change) to the same. A connect packet still carries 255 at most
(a stock server refuses more: "invalid userinfo in connect command"): `CL_H9PacketUserinfo` fills it with the keys a server needs to let a player in (name, model, rate, the cl_ ones, `_h9rel`, `_h9idv`,
`_h9lnk`, `_h9idl`, `h9_clientid`), then every other key that fits, and the rest is kept; `CL_H9SendLateUserinfo`, from `CL_SendCommand`, sends those with `setinfo` as soon as the game is connected, which an H9
server takes (its copy holds `H9_MAX_USERINFO`) and a stock server refuses key by key. Both connect packets (the GoldSrc 48 one too) use it. A tail patch: made against the tree the chain leaves, `git apply --check`
forward is clean, added to the end of the chain in `xash.bat`. Needs the next engine build and `webclient-sync` (the browser build has the same `cls.userinfo`).

Same day, the chain: the three literal `MAX_INFO_STRING` limits are not all in this tail patch: `_h9rel` and `_h9travel` are set inside `cl_presence.c` and `cl_travel.c`, which `engine-h9-presence.patch` and
`engine-h9-travel.patch` create, so their `H9_MAX_USERINFO` is in those two patches (a tail patch that edits a line another patch added makes that patch's reverse check fail). The connect code uses file-scope buffers
(`cl_h9_packetinfo`, `cl_h9_fullinfo`) so that no declaration shifts the context of `engine-h9-slots128.patch`, and the GoldSrc write line is left as it was (`engine.patch` has it as context). One thing this
did not cure and did not cause: `engine-h9-chatraise.patch` (tail, 2026-11-13) edits lines of `Con_ChatInputPosition`, which `engine-h9-chatinput.patch` added, so on a tree that holds both, `chatinput`'s reverse check
fails and `xash.bat` stops at it; the build that applied `chatraise` passed only because it was the first to. `xash.bat` now honours `H9_SKIP_PATCH_VERIFY=1` (no patch is checked or applied: for a tree that is already
patched, never for a fresh clone). The lasting cure is to fold `chatraise` into `chatinput` (or bake both into the `h9` branch of `xash3d-fwgs`), a commit-sized job left for when commits are allowed.

### 2026-11-16 -- engine-h9-chatraise.patch folded into engine-h9-chatinput.patch; the chain verifies again

`chatraise` (2026-11-13) was a tail patch that edited lines `engine-h9-chatinput.patch` had added (the body of `Con_ChatInputPosition`, the cvar block). A tree that held both therefore failed
`chatinput`'s reverse check, and `xash.bat` stopped at it on every build after the one that applied `chatraise`. The `console.c` part of `chatinput` is now the diff from the tree before `chatinput`
to the tree after `chatinput` and `chatraise` (made by reversing the console.c patches last to first, then applying `chatinput` and `chatraise`; checked: with `consoleoverlay` applied after,
the result is byte for byte the tree's `console.c`); `chatraise` is out of the chain in `xash.bat` and its file is in `retired/`. Nothing of the tree changed, so no engine build is needed for this.
`H9_SKIP_PATCH_VERIFY` (above) stays as a switch for the next time a patch overlaps another; the build of 2026-11-16 onward runs without it.

### 2026-11-16 -- engine-h9-serverinfo.patch: SV_H9ReleaseOlder, the wording of a release refusal compares numbers

The join gate (`SV_H9ReleaseRefusal`, `docs\H9_RELEASE.txt`) holds a joiner to the server's release and chose between "Your HAVOC 9 is out of date" and "This server runs an older HAVOC 9" with
`Q_strcmp( have, want ) < 0`. The release is the build now (1.64, the same versioning as `VERSION` in `ts_matchmode.sma`) and it used to be a date (2026.11.10): as text a date sorts after any build,
so every player on the dated release would have been told that the SERVER is the older one. `SV_H9ReleaseOlder( a, b )` (added above `SV_H9ReleaseRefusal`, in the same hunk that adds that function) compares
the dotted numbers (up to four, `Q_atoi` each, so "1.100" is after "1.99" and "1.59b" is 1.59) and counts a first number of 1000 or more (a year) as older than any build. The refusal itself is unchanged: any
mismatch is refused. The hunk of `sv_client.c` grew by 44 lines and the two hunks after it moved by the same number (the header counts and starts were recomputed from the hunk bodies); the patch reverse-checks on the
tree and the chain verifies "in place". Needs the next engine build (done for build 1.64).

### 2026-11-16 -- engine-h9-userinfo-client.patch: four fixes from the review of 1.64 (build 1.65)

A reviewer read the userinfo work of 1.64 (the server half in `engine-h9-userinfo.patch`, the client half here) and tried it with AddressSanitizer; the four findings are fixed in this tail patch (it is the end of
the chain, so nothing edits the lines it adds):

1. `common/infostring.c`, `Info_SetValueForStarKey`: `if( Q_strlen( new ) + Q_strlen( s ) > maxsize )` let a result of exactly `maxsize` characters through, and its terminating NUL went one byte past the buffer.
On the server, `SV_UserinfoForOthers` fills `char out[MAX_INFO_STRING]` with the keys a client reads of another player (name, model, colours, team, skin): a 127-character name and a 116-character model make exactly 256,
so a player who could join wrote one zero byte past `out` on the dedicated server's stack (with MSVC's /GS the stack cookie: an abort). On the client the same write moved from 256 to 512 with the larger userinfo and
landed in `cls.physinfo[0]`. The test says `>=` now, as the eviction loop below it always did. Checked with the real `infostring.c` built on its own under AddressSanitizer, with buffers of exactly their size: the old
file aborts on the 256 case at once, the new one takes 300000 random fills of 256 and 512 bytes (the longest result 511 characters). Left alone, because it is stock: `Info_RemoveKey` with an empty key removes the
FIRST key, so a buffer that holds nothing but "important" keys (none can be evicted) and cannot take one more loses its first key (the name, in `SV_UserinfoForOthers`' copy, for such a pathological player); it was a
memory error before.
2. `client/dll_int/cl_gameui.c`, `UI_UpdateUserinfo`: the menu read name, model and the two colours from `player->userinfo`, a 256-byte cut of the 512-byte `cls.userinfo`, so a key set after character 255 read as empty
(the preview ignored a colour). They are read from `cls.userinfo` now; `player->userinfo` is still the cut copy.
3. `client/cl_main.c`, `CL_H9PacketUserinfo`: the GoldSrc connect packet carried `h9_clientid`, the id made for the last H9 server (the modern packet salts it with the address of the server it goes to, the GoldSrc packet
makes none), so a stock server got the token an H9 server knows the player by. `CL_H9SkipKey` leaves it out of the GoldSrc packet and of the late list (`CL_H9PacketUserinfo` has a third argument, true for the GoldSrc packet).

The patch is made again as git's own diff of the saved originals against the tree, six files now (`cl_main.c`, `client.h`, `cl_gameui.c`, `common.h`, `cvar.c`, `infostring.c`); the chain verifies "in place". Needs the
engine build of 1.65 (`xash.dll`, the Linux server, and `webclient-sync` for the browser build: `infostring.c` is shared).

### 2026-11-17 -- engine-h9-spraywad.patch folded into engine-h9-spraypicker.patch; engine-h9-menubgvideo.patch and mainui-h9-menubgvideo.patch added, so a pristine clone rebuilds the engine whole

For `xash3d-fwgs` becoming a pristine-upstream submodule (the engine pinned at FWGS master `e8d773ea`, every H9 change carried by the patches here), the set was checked for completeness: pristine `e8d773ea` plus the applied patches, in `xash.bat` order, must reproduce the current engine tree byte for byte. Two gaps surfaced, both invisible on the live build because it patches the already-committed `h9` dev clone, where a patch that is "in place" is skipped, rather than a fresh tree.

1. `engine-h9-spraywad.patch` is FOLDED INTO `engine-h9-spraypicker.patch` and the file is back in `retired/`. spraywad is the base spraypicker was built on: spraypicker's pre-image was spraywad's post-image (the `CL_CreateResourceList` tempdecal.wad rewrite), so on a pristine tree spraypicker could not apply without spraywad first. Un-retiring spraywad to the top level and wiring it into `xash.bat` after `engine-h9-sprguard.patch` was tried first and REVERTED the same day: its content is already committed on `h9`, so against the dev tree it applies neither forward nor in reverse ("engine-h9-spraywad.patch does not apply") and it broke the master build -- spraypicker supersedes spraywad's 11-line post-image in the very same region, which leaves spraywad neither applicable nor detectable as "in place". The fold serves both trees by changing only spraypicker's PRE-image: its single `cl_main.c` hunk is now the diff from the tree BEFORE spraywad to the tree AFTER spraywad and spraypicker. Pre-image is the 16 upstream lines (the `// sanitize cvar value` comment, the `cl_logoext` bmp/png clamp, `logos/remapped.%s`, the `PROTO_GOLDSRC` convert block); post-image is the 14 picker lines, unchanged from the old patch. New sha `aaa68ef6` (was `d94f1267`). `xash.bat` needed no change: spraypicker keeps its slot between `engine-h9-sprguard.patch` and `engine-h9-spraycmd.patch`, and spraywad stays absent. `spraycmd`'s hunks sit at lines 316+ and 3741+, clear of the 233 region, so the post-image survives untouched on `h9` and reverse-checks cleanly there. Nothing of the engine tree changed, so no engine build is needed.

2. `engine-h9-menubgvideo.patch` is new: the native (non-browser) FFmpeg menu-background-video -- `CIN_MENUBG` (common.h), the extended menu API v2 and its four `ui_extendedfuncs_t` pointers (menu_int.h), the `menubg_*` gameui fields (client.h), the forced AVI demuxer and the `AVI_REWIND` loop-by-reopen that works around an FFmpeg `avio_seek` crash on long menu sessions (avi_ffmpeg.c/.h), and the `UI_*MenuBgVideo` wiring (cl_gameui.c). These sat in the dev tree but only the browser-build bits were in `engine-h9-webmenu.patch`, which stays browser-only; the native delta was unowned. It edits lines `engine-h9-userinfo-client.patch` adds, so it is wired last and generated from the fully-patched tree.

Checked: a repo seeded with pristine `e8d773ea` and every applied main-repo patch in `xash.bat` order reproduces the dev clone's working tree exactly -- 725/725 files, `havoc9.ico` binary-identical, 0 rejects, 0 residual. That run was measured with `engine-h9-spraywad.patch` applied before spraypicker; after the fold (1 above) the chain was measured again exactly as it is wired -- 50 of 50 main patches by plain `git apply`, no `--3way`, 0 rejects, residual empty against the dev clone's working tree (725/725) -- and the new `engine-h9-spraypicker.patch` still reverse-checks "in place" on the `h9` dev clone, so the one chain now serves both trees. `game_launch/havoc9.ico` and the `game.rc` ICON line were found already carried by `engine-h9-presence.patch`, not a gap. No engine build is needed (the tree is unchanged; these only make a fresh clone reproduce it). The nested `3rdparty` submodule patches were then checked the same way: library_suffix and freevgui already reproduce byte-for-byte, and mainui needed one more backfill -- `mainui-h9-menubgvideo.patch` (6 files: the mainui UI side of the menu-background-video, the `ui_background_video`/`ui_background_video_file` cvars, the `DRAW_VIDEO` background layer in BackgroundBitmap, the enginecallback wrappers, and the extended-menu-API v2 pfn mirror in sdk_includes; it consumes `engine-h9-menubgvideo.patch`), wired after `mainui-h9-joinscreen.patch`. `3rdparty/extras/xash-extras`' only delta is its self-regenerating Mozilla CA bundle (cacert.pem), left to the submodule's own update-cacert.py rather than frozen as a patch. With these, pristine submodules + patches reproduce every H9-patched submodule's tree byte-for-byte. The table at the top of this file was then found to be out of step with `xash.bat` itself -- 62 rows against 64 `call :patch` lines -- with `engine-h9-userinfo.patch`, `engine-h9-webwarm.patch`, `engine-h9-framesize.patch` and both menubgvideo patches carrying no row at all. They are added as #42a, #53a, #55a, #49a and #59a, each placed after its predecessor in apply order so that no existing number moved and no `#NN` reference broke. The table is hand-maintained and has now rotted the same way a patch does, so checking it against `xash.bat` belongs to the patch-chain harness rather than to a human counting rows.

### 2026-11-17 -- tools\h9chain: a harness for correcting this chain

No `.patch` file changed, so by the letter of the rule above this entry is not required; it is here because the entry before it ends by saying that checking the table against `xash.bat` "belongs to the patch-chain harness rather than to a human counting rows", and the harness now exists.

`tools\h9chain` (entry point `tools\chain.cmd`, or `chain.sh`) is a developer and agent tool for the job this log keeps describing: finding out which link of the `xash.bat` chain is stale and repairing it without reconstructing the tree by hand. It parses the 64 `call :patch` lines, replays each target's sub-chain against the pinned pristine base with `git apply --cached` in an index-only shared clone, and reports a per-link verdict in both directions plus a residual against the dev clone's working tree. It regenerates one patch as the diff between two cached trees and proves the result by replaying the chain and comparing the four final tree ids, which on this chain are `1d3b2b36`, `b20aba45`, `713ad34b` and `e6a43e63`. `tree <N> --worktree DIR` plus `regen <N> --from DIR` is the path for changing what a patch does rather than refreshing it, and `plan <candidate>` pre-flights a patch before it is wired, which is the check the reverted spraywad attempt needed.

Measured against the two incidents logged above: the 2026-10-23 `engine-h9-spraypicker.patch` staleness is found in about 15 s (REJECT at its link, while the dev clone still reads "in place" for all 64, which is why it was invisible), and the whole find-repair-prove loop runs in about 100 s. Rebuilding the tree at a link was never the slow part -- with plain git and a `--shared` clone that is about 6 s -- the hours went on not knowing which link was wrong.

It also carries the lint this file asked for: one rule compares the patch table here against `xash.bat` row for row and in apply order (today: the order diverges from table row 16, and `engine-h9-chatraise.patch` is declared folded so its record row is not reported), one counts the `:dllpatch` description line against cmd's 8,191-character limit (today 8,159, so 32 left), and one reports a patch whose sha256 moved with no dated entry here.

`tools\submodule-engine-build-scan.sh` and its workflow are unchanged and remain the gate; the harness does not replace them and is not wired into CI. It compiles nothing, and `adopt` -- the one command that replaces a patch file -- ships disabled. See `docs\PATCH_CHAIN_HARNESS.txt`.

### 2026-11-18 -- engine-h9-joinscreen.patch and mainui-h9-joinscreen.patch: the join screen names the map, the map a change brings, and the mode

Both patches regenerated for one change: the map and its mode on the join screen.

`engine-h9-joinscreen.patch` (`engine/client/cl_h9join.c`, which this patch creates whole, so the regeneration is its new-file section): three more read-only, `FCVAR_PRIVILEGED` cvars beside `_h9join_server` -- `_h9join_map` (the map being loaded, or the one left behind while a map change is on), `_h9join_mapnext` (the map that change brings) and `_h9join_mode` (what `CL_H9_ModeName` makes of that map's name and the server's own `tsm_pres_mode` / `tsm_pres_siege`, `cl_presence.c`, which `engine-h9-presence.patch` adds earlier in the chain; empty when neither names a mode). `H9J_Map` records and publishes the pair and `H9J_Mode` the mode. `CL_H9Join_ServerInfo` takes the map from `clgame.mapname`, which `CL_ParseServerData` has set by the time it calls that function, and keeps the map being left beside the new one when the two differ, so a map change reads "<current> to <next>"; `CL_H9Join_ChangeLevel` takes the map being left from `clgame.mapname` while it is still there, before `CL_ClearState` wipes it; the panel's `Frame` recomputes the mode every frame, because the server's own serverinfo (the `fullserverinfo` stufftext) arrives just after the serverdata that carries the map's name, and before it the mode can only come from the map's prefix. Raise and lower clear all three. `svc_changing` carries one bit and no map name, so `_h9join_mapnext` cannot be set from it; it is set from the next map's server info instead. No other patch in the chain touches `cl_h9join.c` (`engine-h9-webwarm.patch` only names it in a comment).

`mainui-h9-joinscreen.patch` (`menus/ConnectionProgress.cpp`; its `BaseMenu.cpp` section is untouched): the map heads the panel where the server's address used to, as "<map> to <next>" while a map change is on, with one more `CMenuAction` under it carrying the mode and the server. Until the map's name comes -- the engine does not know it while it is merely connecting -- the server heads the panel as it did before and the line under it is hidden, so nothing leaves a gap where the map will go. The title moved from y 18 to y 12 to make room for that line; nothing else in the layout moved.

Both are git's own diff against the same pre-image as before (the mainui side keeps blob `3581908`), each reverse-checks "in place", and all 65 `call :patch` lines of the chain were reverse-checked afterwards: all 65 in place. Needs the next engine build (`xash.dll` and `menu.dll`); the browser build takes the engine half at the next `webclient-sync`.

### 2026-11-18 -- engine-h9-presence.patch: the Discord card names the place, not the map

Regenerated for one change, in `engine/client/cl_presence.c`, which this patch creates whole, so the regeneration is its new-file section (blob `c6f8a5ce` -> `afc81c4f`, 733 -> 761 lines). The five text sections before it and the `game_launch/havoc9.ico` binary section after it are kept byte for byte.

The card's `large_image` named the map, so the Discord application needed one art asset per MAP. A place played in several modes therefore needed one upload per mode -- the one map behind `h9_as_wasteland`, `h9_ctf_wasteland`, `h9_mw_wasteland`, `h9_te_wasteland`, `h9_up_wasteland` and `h9_ws_wasteland` needed six, and four of the six had none, so those maps showed no picture at all. The new `H9P_ImageKey` cuts `h9_<mode>_<base>` down to `<base>`, so one `wasteland` asset serves all six and one `drainage` serves the five of drainage. A name of any other shape, a stock `ts_` map among them, is used whole, and a name with no second underscore is used whole. Only the asset key changes: the map's own name still goes in the card's title and its state line, so what a player reads is unchanged. The escape buffer `e_map` is now `e_img`, since it only ever fed `large_image`.

This is the same resolution the site already uses for its own map pictures (h9web's `pictureFor` falls back from `h9_<mode>_<base>` to `<base>.png`), so the two now agree on one name per place. It does mean the application's art assets have to be named by base map -- `wasteland`, `drainage`, `lift`, `neuropolis`, `meridian`, `hive`, `newbyzantium` -- and that a per-mode asset uploaded under the old name is no longer asked for. The 512x512 masters for those seven names are in `presence\maps`.

The patch reverse-checks "in place" and the sections it does not own were compared byte for byte against the copy taken before the edit. Needs the next engine build (`xash.dll`); no menu or game-DLL change, and the browser build takes it at the next `webclient-sync`.

### 2026-11-19 -- engine-h9-joinscreen.patch: three places took the screen back down

The join screen was complete on both sides and never appeared. The engine raised it, the menu
drew it, and three lines of stock FWGS took it away again before a player could see anything, so
what a join showed was exactly what upstream shows without the patch: the menu standing still,
then the console, then the game.

Three hunks, all guarded on CL_H9Join_Up(), two of them in files this patch did not own before:

- engine/client/cl_main.c, CL_ClientConnect: UI_SetActiveMenu( cl.background ) ran the moment a
  server answered the connect packet, which is about as long as a join to a server on the same
  LAN lasts. The menu went down, and the screen with it, roughly one frame after it came up. This
  is the remote-join case, and the one the owner could not see at all.
- engine/client/cl_scrn.c, SCR_BeginLoadingPlaque: the same call, under
  cls.key_dest == key_menu, which is the key destination the screen itself sets. This is the map
  change and this game own server case.
- engine/client/cl_view.c, V_PreRender: it returns false for as long as cls.disable_screen is
  set, so the whole frame is skipped and the window keeps the last picture it had. Host_NewGame
  sets the plaque before CL_CheckForResend begins the local client join, so the guard in
  SCR_BeginLoadingPlaque cannot help there: the screen comes up over a frame nothing redraws.
  Without this, H9J_Pump SCR_UpdateScreen calls during the precache drew nothing either. The
  plaque timeout is left exactly as it was.

cls.disable_screen is still set as before, and nothing else reads it differently; only V_PreRender
stops honouring it while the screen is up. cl_qparse.c has the same UI_SetActiveMenu call and is
deliberately left alone: it parses Quake demos, and the join screen never runs for a demo.

cl_scrn.c is otherwise untouched by the whole chain, so its hunk numbering is the pristine
numbering. cl_view.c is touched by engine-h9-cloak.patch and engine-h9-motd.patch, neither near
V_PreRender return false, and both are applied earlier in the chain.

The patch reverse-checks "in place" against the dev clone. Needs the next engine build
(xash.dll); no menu, game-DLL or cvar change, and the browser build takes it at the next
webclient-sync.

### 2026-11-19 -- engine-h9-radio.patch: internet radio on the background music channel

A station is one more stream format on the music channel: an mp3 stream over http or https,
decoded by the same mpg123 that plays sound/music. h9_radio.sma tunes a player with
"mp3 play <url>", and this patch is the engine half. It is the last patch in the chain, applied
after engine-h9-menubgvideo.patch.

- engine/client/soundlib/snd_http.c (new): the stream. The name is resolved on a thread of its
  own and the socket is nonblocking, so nothing blocks the game; TLS goes through net_http_tls.c,
  checked against the engine's CA bundle. Audio is held in a ring of h9_radio_buffer seconds, and
  a read is always filled while the station is alive (silence while it buffers, runs dry or
  reconnects), because s_stream.c ends a track on a read of 0 bytes. Loopback, private and
  link-local addresses are refused unless the player sets h9_radio_lan 1, which a server cannot.
  Cvars: h9_radio_buffer, h9_radio_lan, h9_radio_debug. Windows only: every other build compiles
  a stub that opens no station and says so once in the console.
- engine/client/soundlib/snd_main.c: FS_OpenStream hands an http:// or https:// name to
  Stream_OpenHTTP before its extension and media/ handling, which would take an address apart.
- engine/common/soundlib/snd_utils.c: Stream_HTTPInit registers the cvars, outside dedicated
  builds.
- engine/common/soundlib/soundlib.h: the two declarations.

Cut from a scratch tree of pristine e8d773ea plus all 51 engine patches in xash.bat order. It
reverse-checks against that tree and forward-checks against TSM\xash3d-fwgs. Its name is bare on
the xash.dll :dllpatch line, which sits close to cmd.exe's 8191-character limit; one phrase of that
line's description (the sprite guard's) was shortened to make room. Stations whose servers leave
out an intermediate certificate need it in valve\cacert-extra.pem (docs\RADIO.txt, section 6).
Needs the next engine build (xash.dll); the browser build takes the stub at the next
webclient-sync.

### 2026-11-19 -- engine-h9-motdclip.patch: the splash page shows over a drawing game

The splash MOTD's web page is a WebView2 child window of the game's window. In full screen and in
borderless full screen it stayed hidden until the player alt-tabbed out: the game draws its whole
window every frame, and without WS_CLIPCHILDREN that drawing covers the child. The page only showed
once the game stopped drawing.

- engine/client/cl_motd.c: just before the page is attached, the game window is given
  WS_CLIPCHILDREN and WS_CLIPSIBLINGS when it lacks them, with SWP_FRAMECHANGED so the new styles
  take effect. Microsoft's guidance is that an OpenGL window carries both; with them Windows keeps a
  child out of its parent's drawing. Windows only, inside the existing XASH_WIN32 block; nothing
  changes for a game that never shows a page.

Cut from the scratch tree (pristine e8d773ea plus the 51 engine patches); reverse-checks there and
forward-checks against TSM\xash3d-fwgs. Applied after engine-h9-radio.patch; its name is bare on the
xash.dll :dllpatch line. Needs the next engine build (xash.dll).

### 2026-11-19 -- engine-h9-motdpopup.patch: the splash page in its own window over the panel

engine-h9-motdclip.patch was not enough: with WS_CLIPCHILDREN on the game window the page still
showed only once the player alt-tabbed out, in full screen and in borderless full screen alike.
So the page no longer lives inside the game window.

- engine/client/cl_motd.c: the page is hosted in a borderless popup that the game window owns
  (H9M_PopupMake), created when the page opens and destroyed when it closes (H9M_ViewClose, and a
  failed open). Every frame H9M_ViewSync puts the popup over the panel's body, converting render
  coordinates to the game window's client pixels and then to the screen, and gives the page the
  popup's whole client area; it moves the popup only when that rectangle changed. An owned window
  always sits above its owner and Windows composites it on its own, so the game's drawing cannot
  cover it. WS_EX_NOACTIVATE keeps the game the active window: clicks reach the page, keys (ESC)
  still reach the game. If the popup cannot be made, the page goes in the game window as a child,
  as before. Windows only, inside the existing XASH_WIN32 blocks; h9webview.dll is unchanged.

Cut from the scratch tree on top of the chain plus engine-h9-radio.patch and engine-h9-motdclip.patch;
reverse-checks there and forward-checks against TSM\xash3d-fwgs. Applied after
engine-h9-motdclip.patch, name bare on the xash.dll :dllpatch line; the consolemusic description on
that line was shortened to keep it under cmd.exe's 8191 characters. Needs the next engine build.

### 2026-11-19 -- engine-h9-motd.patch: the clip styles and the popup folded in

engine-h9-motdclip.patch and engine-h9-motdpopup.patch are gone; their changes are now part of
engine-h9-motd.patch. cl_motd.c is a NEW file of engine-h9-motd.patch, one hunk over the whole file,
so any later patch that edits it makes engine-h9-motd.patch fail its "in place" check on the next
build: the motdclip build applied, and the build after it stopped with "engine-h9-motd.patch does
not apply". This is the trap docs\ADD_AN_ENGINE_CHANGE.txt names in section 6, and the fix is the
one it gives: fold into one patch.

The cl_motd.c section was regenerated from the scratch tree (pristine e8d773ea, the 51 engine
patches, then the two changes) with "git diff e8d773ea -- engine/client/cl_motd.c"; no other
section of the patch changed. TSM\xash3d-fwgs holds the same cl_motd.c, and the regenerated patch
reverse-checks in place there and in the scratch tree. The xash.dll :dllpatch line names
engine-h9-png.patch and engine-h9-radio.patch; the two description phrases shortened for the
removed names stay shortened, which leaves more room under cmd.exe's 8191 characters.

### 2026-11-20 -- engine-h9-motd.patch: the game window composited while the page shows

The page in its own window still showed only after an alt-tab, in full screen and in borderless
full screen, and so did the page with Chromium's occlusion tracking off (h9webview.cpp). A window
that covers its monitor can be taken out of Windows' composition by the graphics driver, and then no
other window is drawn over it while it has focus. A layered window is always composited, so
H9M_PopupPlace makes the game window layered (alpha 255: it looks the same) while the page shows,
and H9M_GameUnlayer makes it ordinary again and redraws it when the page hides or closes. Folded
into engine-h9-motd.patch like the rest of cl_motd.c; reverse-checks in place in the scratch tree
and in TSM\xash3d-fwgs. Needs the next engine build.

### 2026-11-20 -- engine-h9-motd.patch and h9webview.dll: the page drawn in the game's own frame

None of the ways of putting the page's window over the game showed it while the game had the screen,
in full screen or borderless: a child window, WS_CLIPCHILDREN, an owned popup, Chromium's occlusion
tracking off, and the game window layered. Nothing outside the game's own frame was drawn until the
player alt-tabbed out. So the game now draws the page itself.

- webview\h9webview.cpp, h9webview.h (API 2): H9WV_Snapshot asks WebView2 for a PNG of the page
  (CapturePreview) and hands the bytes to the engine on its own thread; H9WV_Script runs a script in
  the page, its result not wanted.
- engine/client/cl_motd.c (API 2): while the page shows, H9M_ViewSync asks for a snapshot about five
  times a second, one at a time; H9M_SnapDone decodes it with the engine's own PNG loader and makes
  it the texture the panel draws where the panel's colour was. A click on the page clicks the element
  under it (or the link or button it sits in) and the wheel and the arrow keys scroll the page, both
  through H9WV_Script with scripts built from numbers only. The game's own cursor is drawn over the
  page. The page's window stays where it was, so it is still there when the player alt-tabs.

Folded into engine-h9-motd.patch like the rest of cl_motd.c; reverse-checks in place in the scratch
tree and in TSM\xash3d-fwgs. The engine and h9webview.dll must be built together (xash.bat does).

### 2026-11-20 -- engine-h9-motd.patch and h9webview.dll: snapshots as plain pixels (API 3)

The snapshots reached the engine as PNG and went through the engine's own image loader, and the
panel stayed the panel's colour. The PNG is now decoded in h9webview.dll by Windows (WIC) into
32-bit RGBA, and the engine builds the texture straight from those pixels (an rgbdata_t of
PF_RGBA_32), so no PNG decoding happens in the engine at all. h9webview.dll links windowscodecs.lib
and uuid.lib for it. cl_h9_motd_debug 1 writes each step to h9_motd_debug.log in the game folder:
the page opening, every report from the view, every change in what decides whether the page shows,
and the first snapshots with their size and texture. engine-h9-motd.patch regenerated as before;
reverse-checks in place in the scratch tree and in TSM\xash3d-fwgs.

### 2026-11-20 -- engine-h9-motd.patch: the page snapshot in colour

The page drawn in the panel showed in gray. H9M_SnapDone built its rgbdata_t with no flags, and the
renderer reads a missing IMAGE_HAS_COLOR as an image without colour and stores it as a luminance
texture (ref/gl/gl_image.c). The snapshot is now flagged IMAGE_HAS_COLOR; it carries no alpha flag,
the page being opaque. Regenerated as before; in place in the scratch tree and in TSM\xash3d-fwgs.

### 2026-11-20 -- engine-h9-motd.patch and h9webview.dll: new windows from the drawn page reach the confirm box (API 4)

A click on the drawn page reached it as a script's click(), which carries no user gesture, so
Chromium's popup blocker stopped every link with target="_blank" (all of the landing page's buttons)
and NewWindowRequested never came; only a click that happened to land on the page's own window got
through. h9webview.dll has H9WV_Click. It clicks the element under the point as before, and while it
does, a new window is caught in the page: a link aimed at a new window (_blank, the page's base
target, or a name no frame in the page has) has its default action cancelled once the page's own
handlers have run, unless they cancelled it, and window.open records its address and returns null,
as a blocked one does. The address comes back from the script and the DLL reports H9WV_NEWWINDOW
(H9WV_BLOCKED when it is not an https host name), the report NewWindowRequested makes, so the
engine's confirm box opens. A page's own click handlers still run, and a link aimed at a named frame
still loads there. The engine calls H9WV_Click in place of the script it built.
engine-h9-motd.patch regenerated as before; reverse-checks in place in the scratch tree and in
TSM\xash3d-fwgs.

### 2026-11-21 -- engine-h9-userinfo-client.patch, engine-h9-joinscreen.patch, engine-h9-serverinfo.patch: a game on the server's release is not refused as out of date

A player on release 1.68 joining a server on 1.68 was told "Your HAVOC 9 is out of date (this server runs release 1.68)". That wording is the gate's text for a joiner whose `_h9rel` is EMPTY
(`SV_H9ReleaseRefusal`), so the connect packet carried no release at all. `_h9rel` is the first pair of `cls.userinfo` (`CL_Presence_Init` runs before any userinfo cvar registers), and the player's
saved `config.cfg` held `setinfo "" "mj"`, a line the userinfo overflow of 1.64 wrote out of `cls.physinfo` (fixed in 1.65; the saved file kept the line). Executed at start, it reached
`Info_RemoveKey( s, "" )`, which compared `Q_strncmp( key, pkey, strlen( key ))`: a length of 0 is equal to everything, so it removed the first pair, `_h9rel`. The console cvar still read 1.68. A
stand-alone build of the real `infostring.c` (WSL gcc, AddressSanitizer, 600000 random sets and removes in buffers of exactly their size) shows the loss with the stock file and none with this change.

1. `engine-h9-userinfo-client.patch`, `common/infostring.c`: `Info_RemoveKey` compares the whole key (`Q_strcmp`), as GoldSrc does, not its first `strlen( key )` characters (so "mj" no longer removes
"mjx" either); `Info_SetValueForStarKey` sets nothing for an empty key; `Info_WriteVars` writes no pair with an empty key, so a config that holds one is written clean at the next exit.
2. `engine-h9-userinfo-client.patch`, `client/cl_main.c`, `CL_H9PacketUserinfo`: `_h9rel` goes into the packet first, from `H9_Release()` and not from what `cls.userinfo` holds, and is written back
into `cls.userinfo` when it is missing there; it left the list of the keys that follow. The join no longer depends on the state of `cls.userinfo`.
3. `engine-h9-joinscreen.patch`, `client/cl_h9join.c`, `CL_H9Join_Drop`: the stock text of a refused connection, "Server was reject the connection", is shown as "Server has rejected the connection"
(the screen cleans the server's text already), whichever engine the server runs.
4. `engine-h9-serverinfo.patch`, `server/sv_client.c`, `SV_RejectConnection`: the server sends "Server has rejected the connection:" in both packets; a server shows it once it runs this engine.

Each change is inside the patch that owns the code (`cl_h9join.c` is that patch's own file); no patch name was added to `xash.bat`. Reverse-checks in place; needs the next engine build.

### 2026-11-23 -- engine-h9-hdsky.patch (new): a sky set under materials/gfx/env is used before the game's own

`R_SetupSky` (`client/dll_int/ref_common.c`) looked for a sky only at `gfx/env/<name><rt|bk|lf|ft|up|dn>` (dds, tga, bmp; with and without an underscore). The HD texture pack puts everything else
under `ts/materials`, which the engine reads when `host_allow_materials` is not 0 (`Mod_AllowMaterials()`), and skies were the one kind of texture it never looked up there.

With `Mod_AllowMaterials()` on, `R_SetupSky` first asks `CheckSkybox` for the same name under `materials/gfx/env/`; a complete set there is used. A missing or half set leaves everything as it was: the
game's own `gfx/env` set, then the default sky. With replacement off the new lines do nothing. At `host_allow_materials 2` it also prints `Looking for sky <name> replacement...OK (materials/gfx/env/<name>)` or `MISS`, the report the world's textures give (docs\HD_TEXTURES.txt section 9). No other patch touches this part of the file (the webassembly patch's two hunks are 600 lines further on).

Cut from the patched tree against its own copy of the file; forward-checks on the file without the change and reverse-checks in place. Applied last, after engine-h9-radio.patch; its name is at the end of the
xash.dll :dllpatch line (8,133 of 8,191 characters). Needs the next engine build (xash.dll).

### 2026-11-30 -- engine-h9-chatinput.patch: the say: line no longer covers the last chat line

`Con_ChatInputPosition` (`client/console.c`) put the say: line under the chat lines the game drew this frame and then raised it by `h9_chatraise` pixels (16), so while chat was on screen the line was drawn over the last chat line. The raise now applies only where no chat lines are on screen (the HL SDK's chat-area position, which is the one that clipped into TS's team box and health box); under the chat lines the say: line sits where they end.
Folded into the patch that owns the function; no patch name added. Reverse-checks in place. Needs the next engine build (xash.dll).

### 2026-11-30 -- engine-h9-newrenderer.patch (new): HAVOC 9's own renderer behind h9_newrenderer

Applied last, after engine-h9-hdsky.patch; reverse-checks in place. ref_gl.dll only. The two engineers' notes follow as written.

## engine-h9-newrenderer, revision R (2026-11-30)

Base: revision 4 (the build in lead\rev4_reference.png, source gl_newrender_testbuild_v4.c with the rev5 hook files,
which rev5 did not change). The step B/C lighting (deferred G-buffer, glow gains, lightmap ring, gain fields, relief
tweaks) is not in this revision. Kept from step B: only the freeze fix R_ClearWorldChains in gl_rsurf.c (every walk
through the world starts with empty texture and sky chains).

Reflections, h9_nr_reflect_base (archived, default 1; 0 = revision 4 exactly; up to 3):
- revision 4's own reflection term (box-projected probe, SSR over it, Schlick Fresnel, lightmap occlusion) now runs on
  every world and brush surface. A material that revision 4 made rough or weak is read and weighed as its glossy
  floors are (roughness 0.18, strength 0.9), so the SSR cut-off at roughness 0.65 no longer leaves surfaces out.
- the diffuse the reflection takes away stays the material's own: the extra reflection only adds.
- every surface gets a probe in sight (the probe placement no longer skips the weakest materials).
- where the reflected ray hits, four halvings find the crossing (no stepped, blocky reflections on flat surfaces).
- a rough surface reads its probe no sharper than 0.6 of its own roughness (a sharper read showed the probe's
  texels as blocks on plaster ceilings).

Water: step W's water merged as it was delivered (D:\temp\wf\water\deliver\water.patch: ref/gl/gl_h9water.c and
its hooks). Two hooks moved to revision 4's places: the declarations follow R_NewRenderStudioMeshEnd in gl_local.h,
and R_H9WaterDraw runs after the solid entities in R_DrawEntitiesOnList (revision 4 has no R_NewRenderDrawSolid).
The water's look is unchanged.

Shadows, h9_nr_shadows (archived, default 1; 0 off):
- the four strongest lamps near the view get a cube shadow map (512 x 512 per face). A texel keeps the distance to
  the nearest caster in 16 bits, once for the world and the models together and once for the world alone.
- casters: the world's own faces in the lamp's reach (in a vertex buffer while the lamp keeps its slot) and the
  models' triangles of the frame before (viewmodel and additive meshes left out). A lamp's map is drawn again only
  when a model is in its reach or the lamp is new.
- the pass: a lamp's highlights and pools follow both shadows; a model's shadow (which the lightmap does not have)
  also takes the lamp's share out of the lightmap, up to 85 %. The rest of the lamps keep the lightmap's baked shadows.
- taken from PrimeXT (branch deoroot/primext-hive-remaster-review, read with git show only): the omni shadow map
  approach of H9XASH/ts/glsl/shadow_omni.h (ShadowOmni, a distance cube per light read along the light-to-point
  direction with a small PCF kernel across it) and reTS/cl_dll/primext/client/render/gl_shadowmap.cpp (a map per
  light near the view, drawn each frame). Copyright (C) 2015 Uncle Mike, GPL-3.0-or-later. The GLSL here is written
  for this renderer (GLSL 1.10, RGBA8 distance packing instead of samplerCubeShadow).

Glow, h9_nr_glow (archived, default 0.3; 0 off, up to 2):
- a faint round halo facing the view at every real light fixture: a texture light (~ name or info_texlights) that
  is not on an additive or glowing brush entity and whose name does not read as a sign, screen, neon, logo or
  poster. Drawn after the world's pass, added to the colour only, depth-tested, no depth written, faded by distance
  and by how much the fixture faces the view. No light on walls or floors; the bloom is as it was.

Screen-size patterns: the ambient occlusion's per-pixel rotation used a sin hash that turns into regular stripes at
large pixel coordinates; it uses interleaved gradient noise now. The reflected ray's confidence fell in 20 steps with
the march index (bands that slid across walls as the view moved); it now fades smoothly with the hit distance.

Sky: the new renderer leaves the sky alone. R_DrawSkyBox (gl_warp.c) writes alpha 0 in the main view's scene; the
composite passes those pixels through untouched (no occlusion, exposure, bloom, glow, tone curve, grade or vignette)
and the bloom/glow bright pass leaves them out. Probes and the water's mirror still see the sky. The water's mirror
draws before the main view, which clears and rebuilds its own sky chain and sky box bounds after it.

Rig (D:\temp\wf\newrender\run_game.ps1): the test game starts without taking the focus or the mouse
(SDL_WINDOW_NO_ACTIVATION_WHEN_SHOWN=1, -noenginemouse, m_ignore 1 in the cfg) and logs a cursor/focus check.

Round R3:
- Colour pass, h9_nr_post_look (archived, default 1; 0 = the h9_nr_post_* values as before): MGS5 tone curve (as
  PrimeXT's tonemap_fp.glsl, ncuxonaT, GPL-3.0+), contrast 1.07, saturation 1.08, cool shadows / warm light split
  tone, vignette 0.3, bloom 0.4 instead of 0.3. A map with an env_postfx_controller (PrimeXT, SNMetamorph/Uncle Mike,
  GPL-3.0+; keys brightness, saturation, contrast, red/green/blue_level, vignette_scale, film_grain_scale,
  color_accent_scale, rendercolor) gets its own values from the entity lump, on the same tone curve. Film grain uses
  a hash that stays noise at any screen size. The sky stays untouched.
- Indirect light, h9_nr_gi (archived, default 1): the face's probe read round the geometric normal at its lowest mip
  (the room's light), strongest where the lightmap is dark, times 1 + 0.6 x the surface's brightness (a second
  bounce), on world, brush entities and models.
- Water mirror cheaper: no new-renderer pass inside the mirror's view (world, brush entities, models drawn by the old
  path there; SSR in it read the main view's frame anyway), and the mirror a third of the view instead of a half.
- Shadows: lamps chosen by what they give the models in reach (texture lights included), a lamp in a slot counts x1.5
  (no flipping); every shadow-mapped lamp darkens its share of the lightmap on every face in reach, not only faces
  whose own light list holds it; texture lights' shadows take their share too; a soft contact shadow under each
  model on what it stands on.
- Reflections a tad less wet: h9_nr_reflect_base default 0.82 (was 1; rough non-metals reflect a little weaker and
  softer), the floors' sharpness boost no longer applies to metals, metals 10 % rougher, SSR hits read with a 5-tap
  cross sized by roughness and hit distance, softer screen-edge fade.

### engine-h9-newrenderer: water (step W) -- reflections, refraction and Unreal-style ripples on every map

New file `ref/gl/gl_h9water.c` and small hooks in `gl_local.h`, `gl_opengl.c`, `gl_rmain.c`, `gl_rsurf.c`,
`gl_studio.c`, `gl_decals.c` (listed one by one in HOOKS.txt). With `h9_newrenderer 1` every water face of every map
(`SURF_DRAWTURB`: the world's and every brush entity's, clear additive pools included; `!fog` volumes not) is drawn
by the new water, with no data from the map, with HD textures or without. Under water, and for faces seen from
below, water is drawn exactly as before.

- **Its colour**: the map's own water texture with the engine's warp, moved by the ripples; its smallest mip is the tint.
- **Refraction** (`h9_nr_water_refract`): what lies under the water, from a copy of the scene and its depth, bent by
  the surface's slope, tinted, and hidden by the water's own colour with depth (half every 40 units); at least 40
  percent of the map's texture always shows. A bent sample that lands on something in front of the water is not used;
  where nothing lies behind the water the body is opaque. Clear additive pools keep their additive look over it.
- **Reflection** (`h9_nr_water_reflect`): 2 = a planar mirror on the main water plane in view: the scene drawn again
  from under the plane at half resolution by the old path (world, brush entities, models; no view model, no model
  events), clipped at the plane by an oblique near plane so nothing under the water is reflected, drawn again
  about 20 times a second (30 percent wider than the view) and read through its own view-projection in between; 1 = the nearest
  reflection probe of the new renderer, parallax-corrected in its box; 0 = none. Fresnel (Schlick, water's F0).
- **Ripples** (`h9_nr_water_ripples`): a height field simulated on the GPU each frame (damped wave equation, 60 steps a
  second, 512 x 512 texels of 2 units round the camera, moved with it). Drops where the local player, other players,
  NPCs and moving models stand in or cross water (a wake behind whoever wades, stronger when fast; a slow ring when
  standing; a splash when landing), where a bullet's or grenade's decal lands under water, and where an explosion's
  light flashes at the surface. The rings spread, cross and fade; still water is flat but for four faint swells. The
  slope bends the reflection, the refraction and the texture, shades the water and gives the crests a highlight.
- **Puddles** (`h9_nr_puddles`, default 0): outdoor floors (upward, under the sky, named as ground: concrete, asphalt,
  stone, tile, dirt...) get shallow reflective puddles from a domain-warped noise field in world units, darker wet
  ground round them, and ripples where someone walks through them.

Cvars, all archived: `h9_nr_water` 1 (0 = the old water exactly), `h9_nr_water_ripples` 1, `h9_nr_water_reflect` 2,
`h9_nr_water_refract` 1, `h9_nr_puddles` 0.

Taken from Deoroot's branch `primext-hive-remaster-review` (c34e769e; commit 9410b6b0, the PrimeXT renderer's
`glsl/forward/scene_bmodel_fp.glsl` and `glsl/cubemap.h`, GPL-3.0-or-later, Uncle Mike / SNMetamorph with Deoroot's H9
changes), re-written in GLSL 1.10 for ref_gl: the water body's thickness tint and opaque void, the refraction offset
smaller than the mirror's and smaller at grazing angles, Schlick with water's F0, the probe ray folded up
(`waterRay.z = abs()`), the box-parallax correction that falls back to the plain ray outside the probe's box
(`CubemapBoxParallaxCorrected`, H9 change), and the texture's last mip as the water's colour. Methods, not code:
the swells follow `tools/primext-data/src/gen_water_normals.py` (H9's own work: travelling waves with deep-water
dispersion), the puddle field follows `tools/primext-data/src/make-puddles.mjs` (H9's own: value noise with a domain
warp). Nothing marked NONE / no licence in PRIMEXT-SOURCES.md was used. The water normal maps (gfx/water) are not
needed: the waves are evaluated in the shader. The ripple simulation, the drops, the mirror pass and the puddles'
placement are new.

Measured (deliver/shots/fps.txt, 1280x720, MSAA 4, HDR, no HD pack; frame time water off -> reflect 2): drainage
3.09 -> 3.56 ms and 5.57 -> 6.33 ms, ts_bikini 2.14 -> 2.45 and 3.24 -> 3.48, alexandria 2.08 -> 2.29 and 1.96 -> 2.65
(the one view over 15 percent: about 0.7 ms of fixed cost at 500 fps). Live switching of every water cvar,
h9_newrenderer, h9_nr_debug 4/6, MSAA and HDR: clean on two maps with the delivered DLL.

### 2026-11-30 -- engine-h9-newrenderer.patch: map setup and switching on reuse the relief maps and shaders

Round R4 (load time, cost):
- The relief/gloss textures are kept for the session, keyed by texture name and size (verified still alive before
  reuse): a second load of a map, a map sharing textures and h9_newrenderer 0 -> 1 reuse them instead of reading
  every texture back and filtering it again. Over 1536 entries, those the current map does not use are freed.
- h9_newrenderer 0 frees the world data, targets and probes but keeps the compiled programs.
- The surface pass draws each face from its own vertex array in one call instead of vertex by vertex.

### 2026-11-30 -- engine-h9-newrenderer.patch: shadows from up to 8 lights, glow on real light fixtures, relief maps built over the first frames

Round R5:
- Shadows: eight shadow-mapped lamps instead of four (texture units 6 to 13); every one darkens its share of the
  lightmap on every face it reaches, whatever the face's own light list holds.
- Glow fixtures in their own list (no light added): faces of textures named in lights.rad and the map's .rad (as qrad
  reads them), ~ / info_texlights textures, textures whose names hold light, lite, lamp, fluor or bulb (never sign,
  neon, screen, monitor, logo, exit, ...), and light entities mounted on a surface. Count logged per map
  (developer 2): h9_tsrp_hive 2295, h9_te_neuropolis 459.
- Relief/gloss maps of textures that cannot glow are built after the load, one a frame, textures already drawn first,
  their relief eased in over half a second; the session cache stays.
- World and brush faces in one static vertex buffer; a texture's faces sorted by lightmap page, probe and light set and
  drawn in runs of the same state.
- No shadow-map lookup for a lamp behind the face; no reflected ray where it could add less than 1/250.

### 2026-12-01 -- engine-h9-newrenderer.patch: shading resolution follows the window (h9_nr_shade_scale)

Round R6 (shading follows the screen):
- h9_nr_shade_scale (archived, default 0 = automatic): above about 1280 x 720 worth of pixels, the world's lighting
  pass runs at a shading resolution scaled to that budget (at most down to a quarter), into two targets: what the
  light adds (highlights, reflections) and what it multiplies the drawn scene by (the keep factor plus the light
  that scales with the texture, as a ratio to the lightmap). A depth-aware 4-tap upsample puts both onto the full-size
  scene, so textures stay sharp; the sky and the HUD are not touched (alpha untouched, no value where the sky is).
  0.25 to 1 forces that fraction, 1 = full resolution as before. Brush entities, models and debug views stay at full
  resolution.
- Bloom and occlusion blur sizes follow the screen's height (they were fixed in texels of their targets).

### 2026-12-01 -- engine-h9-newrenderer.patch: every visible lamp casts shadows (shadow atlas, h9_nr_shadow_*), the first-person self shadow

Round R7 (every visible lamp casts):
- Shadow lamps: every non-sun lamp whose leaf is in the frame's PVS and whose reach meets the view's cone; no fixed
  count (h9_nr_shadow_max 0 = all, N = cap, most important first).
- One shadow atlas (h9_nr_shadow_res: 2048, 4096 default, 8192) on texture unit 6 instead of eight cube maps: a
  quarter of it holds slots of six 512-texel faces, a quarter 256, half 128 (4096: 2 / 10 / 80 lamp slots). A lamp
  asks for 512 when its reach is large on the screen, 256 middling, 128 small; when the atlas is full the least
  important lamps get smaller tiles, then lose theirs to more important ones.
- Cost: a lamp's map is drawn when it gets its tiles and again only while a model is in its reach (otherwise the
  world-only map is kept), h9_nr_shadow_budget lamps a frame (default 8): lamps without a map first, then lamps with a
  model in reach by importance and waiting time. World casters come from the world's vertex buffer, no per-lamp copy.
- Shading: each face reads at most 8 shadow lamps whose reach meets its box (found through a per-frame grid of the
  lamps' reach, strongest first); every one darkens its share of the lightmap on that face whatever the face's own
  light list holds. Brush entities included (their boxes moved by their origin).
- Fix: the new pass left GL's client texture unit at 0 while glState.activeTMU named another, so the engine's
  GL_SelectTexture skipped the switch and the old path's texture coordinate arrays (decals, fullbright/neon pixels,
  r_vbo) went to the wrong unit. The client unit follows glState.activeTMU again after every array set-up. The
  scissor box and test are put back after the shadow atlas and the shading pass.
- Steady shadows: a lamp within 64 units of a more important shadow lamp is the same light (a lamp entity and the
  light texture of its fixture) and casts no second shadow; the redraw budget keeps the lamps it drew last frame; a
  lamp whose map was not redrawn this frame shows the world's shadow only, never a model's shadow from an older frame.
- h9_nr_shadow_self (archived, default 1): in first person the local player's studio model is set up once more after
  the solid entities for the shadow casters only (no colour, no depth, an empty scissor box), so it casts a cube and a
  contact shadow and counts in the lamps' choice; not when dead, spectating, in a camera view or in third person.
- Cvar descriptions: h9_nr_shadows names every lamp the view can see; h9_nr_viewmodel and h9_nr_playermodels
  no longer say they are reserved (both switch the models' new lighting).

### 2026-12-01 -- engine-h9-newrenderer.patch: the first-person body (cl_h9_body) casts no shadow and stays out of the mirror

For client.dll's first-person body (cl_h9_body, reTS cl_dll/h9_body.cpp). The client adds, in first person, a copy of
the local player's entity with his index and the player flag cleared; the engine keeps it (CL_AddVisibleEntity skips
only the entity that is the local player's index AND has the player flag), and the renderer hands it to the client's
StudioDrawModel, which draws it as his legs and lower body. No engine (xash.dll) change.
- gl_local.h: RP_H9BODY( e ), the local player's index without the player flag: how ref_gl knows the body copy.
  R_NewRenderCapturing( ) declared.
- gl_newrender.c: R_NewRenderShadowCaster returns at once for the body copy, so it adds no triangles to the shadow
  maps and no box to the contact shadows or the lamps' choice; the local player's shadow still comes from his whole
  model, head and all (R_StudioDrawLocalShadow, unchanged). R_NewRenderCapturing( ) answers whether a probe's cube
  map is being captured (a stub returning false in the OpenGL ES / WebGL build).
- gl_studio.c: R_DrawStudioModel draws nothing for the body copy in an RF_DRAW_CUBEMAP pass (the water's mirror, cube
  map builds) or a probe capture, nor for a MOVETYPE_FOLLOW model whose parent is the body copy in those passes. The
  main view draws it as any other model, in both renderers (h9_newrenderer 0 and 1).
Generated as before: the scratch tree's ref/gl with the previous engine-h9-newrenderer.patch reversed as the base,
`git -c core.abbrev=8 diff` with xash3d-fwgs's .gitattributes (diff=cpp); the previous patch's hunks are byte for byte
the same, only the three files above gain hunks. The new file gl_newrender.c's index line now names its real blob
(990de553; the previous patch said 3307ce31, from before the cvar-text change).
Checked: `git apply --check` forward on the base (the master tree with the previous patch reversed), and the applied
result identical to the scratch tree; ref_gl.dll built from it with the master tree's own compile commands, no new
warnings.

### 2026-12-01 -- engine-h9-newrenderer.patch: no black patches on models whose vertex normals oppose (the proletarian waists)

Round R8 (black waists on player models):
- Some player models (proletarian, proletarian_healthy, ins_proletarian, ins_prole_helm; merc less) have triangles
  whose vertex normals point opposite ways (Bip01 Bacino / Bip01 Dorso3, the waist). Across such a triangle the
  interpolated normal passes through zero; normalize() gave NaN, the keep factor went NaN and the pixel came out black.
  The normal now eases to the screen-space face normal (facing the eye) where the interpolated one collapses, and a
  NaN keep factor is replaced by 1, as a NaN added light already was by 0.

### 2026-12-01 -- engine-h9-presence.patch: a map with no picture in the Discord application shows the main menu's picture

The owner's report: on a map the application has no art for (FiskCity_EXPANDED6b2), the Discord card's large image was the
application's own icon, the big helmet. H9P_ImageKey (engine/client/cl_presence.c) now checks the place key against the
application's art assets (h9p_place_keys: drainage, hive, lift, meridian, neuropolis, newbyzantium, wasteland, read from the
application's public asset list on 2026-12-01) and names H9P_MENU_KEY (h9_menu, the main-menu card's picture) for any other
map, a stock ts_ map included. A new place's picture is uploaded to the application and its key added to the list.
Generated as before for a file the patch creates: the new-file section made again from the edited file (index line its
real blob, 718e5606); the patch's other sections are untouched. Checked: `git apply -R --check` in place in the master tree.

### 2026-12-03 -- engine-h9-newrenderer.patch: a glow shell is drawn as the old path draws it

The owner: "The renderer also conflicts with glow shells on players". kRenderFxGlowShell is drawn by R_StudioRenderModel as two
passes of the model: the model itself (renderfx set to none for it), then the shell (renderfx put back, the chrome sprite bound,
every face forced to STUDIO_NF_CHROME, additive). R_StudioDrawPoints started the new renderer's model pass in both, so the
shell's pass was drawn by the model program with the model's own textures and lighting instead of the additive chrome. gl_studio.c:
the pass starts only when the entity's renderfx is not kRenderFxGlowShell, which is the shell's pass alone; the model's own pass
keeps the new renderer. One line, the hunk's line count unchanged; edited in the patch and in the tree, `git apply -R --check` in place.

### 2026-12-05 -- engine-h9-newrenderer.patch: the first-person body's kick legs drawn in front of the world (EFLAG_H9_BODYFRONT)

The client's first-person body (cl_dll `h9_body.cpp`, `cl_h9_body_front`) sets `EFLAG_H9_BODYFRONT` (0x80, new in `common/const.h`) on the
body while its legs follow a kick, and `R_DrawStudioModel` (`ref/gl/gl_studio.c`) draws such a body of the local player (`RP_H9BODY`) with the
view model's depth range (`VIEWMODEL_DEPTH_RANGE`), so the kicking legs are not cut by a wall or a player in front of them. Two hunks,
folded into `engine-h9-newrenderer.patch` rather than wired as a tail patch of their own: the `gl_studio.c` hunk sits between lines this
patch owns at the end of `R_DrawStudioModel`, so as a separate tail patch (tried first, `engine-h9-bodyfront.patch`, never wired) it made
this patch's reverse check fail on a tree that already holds both, and `xash.bat` would have stopped there (2026-11-16 above). Made with
`tools\chain.cmd`: `tree 68 --post --worktree` of the chain's end, the two files taken from the dev tree (which differed from the
chain's end by exactly these hunks), `regen 68 --from` it; the proof: every link still applies plain, no link becomes shadowed or
undetectable, the residual for the dev tree goes from 2 paths to 0. The patch's text changes by those two hunks, the `index` line of
`gl_studio.c`, a stale `index` line of the new `gl_newrender.c` (its content unchanged) and one hunk header's function label. Needs
the next engine build (`ref_gl.dll`) and `webclient-sync` (the browser build carries the same renderer).

### 2026-12-05 -- engine-h9-maptitles.patch (new): titles in the maps.lst the engine writes

`Cmd_CheckMapsList_R` (`engine/common/con_utils.c`), which writes `maps.lst` for the menu's Create Game map list, now titles
the maps itself. Every map whose name starts with `ts_` (any case) is "The Specialists 3.0", whatever its worldspawn says.
Any other map whose worldspawn has no `message` (upstream wrote "No Title") gets the title `maptitles.txt` in the game folder
gives it (lines `mapname "title"`, `//` comments; shipped in `overlay\ts\maptitles.txt`), else one made from the file name:
a known prefix becomes the mode after " -- " (`h9_te_` Team Elimination, `h9_siege_` Siege, `h9_up_` Capture the Uplink,
`h9_ws_` Wave Survival, `h9_mw_` Mech Warrior, `h9_as_` Assault, `h9_ctf_` Capture the Flag, `h9_ctb_`, `ctb_` and `ctf_`
Capture the Briefcase, `h9_tdm_` Team Deathmatch, `h9_dm_` Deathmatch, `h9_tsrp_`, `tsrp_` and `rp_` Roleplay, `rc_`
Rally, the prefixes of `docs\GAME_MODES.txt`; any other `h9_` is dropped with no mode), version words at the end are
dropped (`_b<digits>`, `_v<digit>...`, `_rc<digits>`, `_final`, `_beta`, `_alpha`, `_fix`), underscores become spaces and
each word is capitalised: `h9_te_bullet` is "Bullet -- Team Elimination". A map with a title of its own keeps it.

The file it writes starts with `// H9 maps.lst 1`. The menu's parser (`COM_ParseFile`) skips a `//` line, so nothing reads
it as a map. A call that does not ask for a refresh keeps an existing `maps.lst` only when it starts with that line, so a
`maps.lst` an older engine wrote is written again once. The menu itself asks for a refresh every time it opens Create Game
(`CMenuMapListModel::Update`). `maps.lst` is a game temp file and is never committed.

No earlier patch touches `con_utils.c` (the dev tree's file equals upstream `e8d773ea`'s), so the patch is a plain diff
against it. Applied last, after engine-h9-newrenderer.patch. xash.dll only. The web client and the Linux build follow at
the next parity step.

### 2026-12-06 -- engine-h9-subbsp.patch (new): sub-BSPs, a BSP loaded into a running map with its own submodels

For HAVOC 9's ships (docs\ARP_SHIPS.txt when written; the plan follows Jedi Academy's `misc_bsp`). A BSP precached as an entity's
model (`maps/h9_tsrp_cargoship.bsp`) loads through the non-world path of `Mod_LoadBmodelLumps`. Upstream named its submodels `*1`..`*N`
with `Mod_FindName`, which handed back the WORLD's `*1`..`*N` and overwrote them (server and client share `mod_known`): a sub-BSP with
a door broke the host map's doors. `Mod_SetupSubmodels` now names a non-world BSP's submodels after its own file, `maps/x.bsp*1`,
and the world's stay `*N`. Every place that told a submodel by `name[0] == '*'` now asks `Q_strchr( name, '*' )`, so it knows both
forms: model.c (the colour in modellist, `Mod_FreeUserData`, `Mod_FreeModel`, `Mod_FindName` and `Mod_LoadModel` taking a submodel
as present without a file, the cleanup at map change), sv_init.c (no file size for a submodel resource), cl_custom.c
(`CL_CheckFile`: never download `maps/x.bsp*N`, it comes with its BSP), cl_h9warm.c (the warm-up skips it), gl_rsurf.c (the two
lightmap loops in `GL_BuildLightmaps` skip it: its surfaces are the parent BSP's and get their lightmaps once with it). A file
name never holds `*`, so a name with one is always a submodel.

What the patch does not do, by design: the sub-BSP's own entities (doors, buttons, triggers) are spawned by the game library
(reTS `info_h9_subbsp`), which also precaches the BSP and its submodels in order at map load (the parent first, so the client
creates the submodels before it meets their names; and at map load, so the client builds their lightmaps at sign-on). Made with
`tools\chain.cmd tree 69 --post --worktree` and a diff of the six files; `chain plan --last`: it applies after #69 and every link
still applies (the tool's "fold into #68" advice was not taken: the new renderer is its own, larger work in progress, and these
two gl_rsurf.c lines are unrelated to it). Needs the next engine build (xash.dll, ref_gl.dll); the web client and the Linux build
follow at the next parity step.

### 2026-12-06 -- engine-h9-menubgvideo.patch: AVI_CloseVideo no longer calls FFmpeg that is not loaded (the crash on quit)

A dedicated server crashed on every quit: `Crash: address 00000000`, from `Host_Shutdown` -> `CL_Shutdown` ->
`SCR_FreeCinematic` -> `AVI_CloseVideo( CIN_LOGO )`. This patch had taken out `AVI_CloseVideo`'s `if( Avi->active )` guard
so that `AVI_OpenVideo`'s failure paths could free what they had allocated, on the grounds that the FFmpeg frees are
NULL-safe. They are, on their arguments; but with `--enable-ffmpeg-dlopen` each one is called through a function pointer
(`pswr_free`, `pavcodec_free_context`, ...) that is NULL when FFmpeg was never loaded (a dedicated server never loads it, a
client without the 11 FFmpeg DLLs fails to) and NULL again after `AVI_Shutdown` (Sys_FreeLibrary clears the exports). So the
same call to address 0 waited for any client without FFmpeg on quit, on leaving the menu (`UI_SetActiveMenu` closes
CIN_LOGO) and in `UI_PrecacheMenuBgVideo`'s failure path. `AVI_CloseVideo` now returns at once, after clearing the state,
when `avi_initialized` is false (FFmpeg absent, failed to load or validate, or already shut down; `cached_audio` would point
into the freed pool then, so it is not freed either), and each FFmpeg free is also skipped when its own pointer is NULL
(`AVI_FREE_IF_LOADED`, a plain call when FFmpeg is linked rather than dlopened). With FFmpeg loaded nothing changes: the
failure paths and the AVI_REWIND close-and-reopen loop of the menu background video work as before. Generated as the diff
from the tree after `engine-h9-userinfo-client.patch` to the edited tree; only the `AVI_CloseVideo` hunk and the line
offsets of the two hunks after it changed. Checked: the whole chain (68 patches, `xash.bat` order) applied to pristine
`e8d773ea` by plain `git apply`, 0 rejects, and this patch reverse-checks in place in the result.
Then, the same day: `avi_ffmpeg.h` gets `F( av_find_input_format );` in its typeof list as well. The patch had declared `pav_find_input_format` only in the list used without typeof, so wherever `XASH_HAVE_TYPEOF` is 1 (MSVC 19.51 / VS 2026 18.1 and newer, gcc, clang) `avi_ffmpeg.c` failed with C4013 'pav_find_input_format undefined'; the shipped DLL was linked by MSVC 14.50, which takes the other list. Regenerated the same way; the chain checked again (68 of 68 by plain `git apply` on pristine `e8d773ea`, this patch reverse-checks in place), and the engine compiled with MSVC 14.51.

### 2026-12-06 -- no patch changed: the chain checked again after the merge with upstream H9

The merge of upstream's 2026-12-05 work (engine-h9-newrenderer.patch's EFLAG_H9_BODYFRONT and the new engine-h9-maptitles.patch,
above) into the branch with the engine-h9-menubgvideo.patch fix of the same day changed no .patch file (each was changed
on one side only). Checked: the whole chain, 69 links in `xash.bat` order, applied to a fresh clone of pristine `e8d773ea` by plain
`git apply`, 0 rejects; xash.dll built from that tree and its note written by `xash.bat`'s own `:dllpatch` routine. The ref_gl.dll
and filesystem_stdio.dll upstream shipped match that tree's diffs for `ref/gl` and `filesystem` exactly, so only xash.dll was rebuilt.

### 2026-12-08 -- engine-h9-ships.patch and mainui-h9-ships.patch (new); engine-h9-joinscreen, mainui-h9-joinscreen, engine-h9-vguitype, engine-h9-newrenderer and engine-h9-subbsp regenerated

The chain had fallen behind the source: the loading screen, the ships and the relay, the ships' light on models and a change of the new renderer
were in no patch. Each change went to the patch that owns its lines; the ships are two new patches at the end of the chain.

- engine-h9-ships.patch, mainui-h9-ships.patch: see rows 64 and 65. `_h9_shipname` is set by the menu (`H9Ships_Start`, which calls
  `UI_H9Ships_Init` first: a ship also starts from a port, with the server browser never opened), taken by `SV_H9ShipName` and never saved.
- engine-h9-joinscreen.patch, mainui-h9-joinscreen.patch: the join screen is up before the running game ends, also while this game's own
  server starts (`CL_H9Join_Local`, `CL_H9Join_Step`) and through a map change; `CL_H9Join_Pump` keeps it moving from inside the long
  steps of a load, and ESC ends the join there. A dropped player is told twice, beside the reliable stream (`SV_DropClient`).
- engine-h9-vguitype.patch: the release of shift goes to the client DLL also when the press went to the game (`Key_Event`), so a text box
  opened in between does not stay in capitals. A shift released while the console or the menu is open is still not told to it.
- engine-h9-subbsp.patch: `refState.max_surfaces` only grows, so a ship that stays loaded over a map change is drawn whole; a BSP that is
  not the world takes the world's clipnode format, and one kept from a map of the other format is loaded again; models and players
  aboard are lit by the ship (`R_SubBspLight`, `R_InSubBsp`).
- engine-h9-newrenderer.patch: gl_newrender.c, gl_local.h and gl_studio.c as the installed ref_gl.dll (2026-12-07 01:18) was built: a
  texture's material also goes by the model it is on. The new renderer's light on ships (`h9_nr_ships`) and the join screen's steps
  inside the new renderer's map setup (`R_NewRenderPrepare`) are in the source tree, in no patch and in no installed DLL.

Proof, in index-only repositories on upstream e8d773ea and mainui bb47191c: all patches apply in xash.bat's order, and the last tree is the
source xash.dll and menu.dll were built from, file for file. On a tree that is patched already these do not reverse, because a later patch has lines
beside theirs: engine.patch, webwarm and upscale (as before), and now presence, autoconfig, motd, link, joinscreen, serverauth and
mainui-h9-browser. Such a tree is built with H9_SKIP_PATCH_VERIFY=1; a fresh clone needs it unset.
xash.dll and menu.dll. The web client and the Linux build follow at the next parity step.

### 2026-12-08 -- engine-h9-cursor.patch and mainui-h9-cursor.patch (new)

`h9_cursor` (default 1, saved). `SDLash_CheckCursors` runs once a frame and changes the cursors only when `h9_cursor` or the size that goes
with the window's height asks for others. A picture that is missing, or is not a true colour picture of its size, leaves the system's
cursor for that one. Nothing here grabs, moves or hides the mouse. The pictures are `ts/gfx/h9/cursor_{arrow,hand,beam}_{32,48}.png`.

Needs xash.dll and menu.dll of one build; an older menu.dll shows the arrow everywhere. The sizing and "no" cursors stay the system's.
Proof, in index-only repositories: both apply plainly at the end of the chain.
Tested in a private game at 1280x720: the arrow in the main menu and the inventory window, the hand over the menu's buttons, the system's cursors
with `h9_cursor` 0 and with the pictures missing, and back. Not tested: the beam in a game and the 48 pixel pictures.

### 2026-12-08 -- engine-h9-shiplight.patch (new)

A ship's lightmaps are baked away from the map it lands in. With the new renderer its inside keeps them; its outside goes to the light of the
place where it is. What lamps, sun, sky and lit walls are worth is measured on the map's own lightmaps (`NR_FieldFit`), so no map needs data of
its own, and a map with nothing to measure (open space) leaves ships as baked. `h9_nr_ships` 0 draws ships as before.

`R_NewRenderPrepare` (from `R_NewMap`) makes the programs and the map's data outside any frame, where the join screen can move on. It does not
depend on `h9_nr_ships`.

Proof, in an index-only repository: it applies plainly after engine-h9-cursor.patch, and the result is the source tree's `ref/gl`, file for file.
Tested on h9_tsrp_hive in a private game, with engine-h9-modellight.patch in the same DLL. `h9_newrenderer` 0: the map and a still model are the same pixel for pixel as with the
DLL before; figures that breathe differ no more than two pictures of one DLL. `h9_newrenderer` 1: a ship docked and landing takes the bay's light, and `h9_nr_ships` 0 looks as
before. `timerefresh`, best of ten, two runs each, in three places: 0.4 to 2.5 ms a frame more with `h9_nr_ships` 1 (of 7 to 17 ms); the times scatter.

### 2026-12-08 -- engine-h9-modellight.patch (new)

The new renderer's pass over a model used one light for the whole model, so faces came out flat or with hard steps. It now takes the light
the studio renderer gave each vertex (`R_StudioSetColorArray`, texture coordinate 4), and for models a lamp's light is spread softly over the edge between lit and unlit.

Proof, in an index-only repository: it applies plainly after engine-h9-shiplight.patch.
Tested on h9_tsrp_hive in a private game: the hard edges across the Dock Master's face and coat are gone. Other models were not compared.

### 2026-12-08 -- mainui-h9-mainmenu.patch (new)

The main menu laid its column out only when it was opened. A message box about the end of a game can open it before the end is through: the
plugins' `server_exec` while the server shuts down runs the rest of the line that ended it. Resume game and Disconnect then stayed in a
menu without a game. `CMenuMain::Think` lays the column out again when the game's state is not the one it lists.

Proof, in an index-only repository: it applies plainly after engine-h9-modellight.patch.
Tested in a private game: the box for a player without a ship in open space, with the menu.dll before (both buttons stay after OK, Resume game ends in the console)
and with this one (both are gone); the menu's own Disconnect. Not tested: a map change with the menu open.

### 2026-12-08 -- mainui-h9-windows.patch (new)

The Options page gets a button, Reset windows: it asks first, then runs `h9_windows_reset` (client.dll), which puts every HAVOC 9 window and panel
the player moved back in its own place. No other patch touches `menus/Configuration.cpp`. Compiled, not seen in a game.

### 2026-12-08 -- engine-h9-weather.patch (new)

The fog: `TriFog` with `bOn` 2 is the weather's, linear, without the sky, and drawn whatever `gl_fog` says, so that every player sees equally far.
Any other value does what it did.

The ground, with `h9_newrenderer` 1 and `h9_nr_ground` 1 (default, saved): client.dll writes how much lies into `h9_nr_ground_weather`, `_snow`, `_water` and
`_rain`; gl_nrground.c finds where the sky is over the ground from the map itself, in slices of 1.5 ms a frame, so no map needs data of its own. The
world's programs are made a second time with `NR_GROUND` and used only while something lies. The weather's puddles do not need `h9_nr_puddles`. It uses texture
units 7 and 8; a card with fewer has no snow. `h9_nr_ground_ready` tells client.dll that the ground is drawn, for its footprints. It is for the eye alone: nothing
moves or collides by it. The GLES and web renderers have only the cvar `h9_nr_ground`, which does nothing there.

People and creatures, with `h9_newrenderer` 1 and `h9_nr_wetmodels` 1 (default, saved): client.dll keeps how much snow and water is on each body
(`reTS/cl_dll/h9_weather_body.inl`) and hands it over in `cl_entity_t::syncbase`, which nothing else uses: snow 0 to 255 plus 256 times water 0 to 255. The model
program is made a second time with `NR_GROUND` and used only for a model with some on it. Snow lies on what faces up in the world; its pattern goes by the place on
the model at rest, sent in texture coordinate 2, so it does not swim when the model moves. Only models drawn solid have it: none on a cloaked or translucent one, and
none on a player's corpse, which the game draws translucent.

Glass, with the same switch: a solid brush entity drawn translucent has what lies on the ground, on its flat and leaning faces; an upright pane has faint drops and a
line at its lower edge. client.dll finds the panes and tells when one is gone or back (`reTS/cl_dll/h9_weather_glass.inl`); the ground below then gathers over 75
seconds, as under any roof that goes away. Sand comes by `h9_nr_ground_sand`. Not seen in a game yet.

Proof, in an index-only repository: it applies plainly at the end of the chain and back. Without `NR_GROUND` the shaders are those before, line for line, but for one
local variable (`matRefl`) in place of `uMatA.y`.
Tested in a private game on h9_tsrp_hive with the weather's plugin: the map loads, the programs with `NR_GROUND` build without an error (NVIDIA), and 39.4% of the map's cells
are found under the sky (364 ms of work, spread over frames). Under a roof the pictures with `h9_nr_ground` 1 and 0 look the same (under 0.1% of the pixels differ by more than 24 of 255). Not seen in a game yet: snow, wet ground, puddles and
footprints under the open sky. Not tested: a map change, other cards, the cost of a frame.


### 2026-12-09 -- engine-h9-ships.patch and mainui-h9-ships.patch (the gate of a city)

What changed: `engine/client/cl_h9ships.c` gets the restricted command `h9_adv_start <adv_map> [character slot]` (a map that starts with `adv_` and holds only
a-z, 0-9 and _, at most 44 characters). It runs `menu_h9adv_start <map> <slot> <from>`, `<from>` being the server he leaves when that is a plain address, else `-`.
mainui `menus/H9Ships.cpp`: `H9Ships_Start` takes a gate flag, a slot and a from; it sets the cvars `_h9_gate`, `_h9_gate_slot` and `_h9_gate_from`; the new menu command
`menu_h9adv_start` checks the `adv_` prefix and that the game has the map, then starts his own game on it. The three cvars are registered in `UI_H9Ships_Init`.
Why: ARP_H9Gate sends "adv <map> <slot>" (client.dll h9_travel.cpp, `h9go::AdvParse`); the engine had no way to start his own game on a named adventure map.
Verified: h9chain regenerated both from edited worktrees; every link applies plain, no link is shadowed, the residual is no worse. Not built into a DLL yet; not tried in a game.
old sha256 ace6ef1805e8b5927cbad1998ca7097d4cb9717bd626d6dff8d9be5e79d3d93c / new 5d02448ba61d4a1b3c69f7df95034335cf249da73380069a9bc2be57faa2466a (engine)
old sha256 63aac88c2df16db4d7b1824994caf3133e890d4f540b0fb577547860be82c87b / new 9a84d626fbae1f6efc59f3569d3620b00c21825e9b123b2d6031a4ce6c148f89 (mainui)

### 2026-12-10 -- engine-h9-update.patch and mainui-h9-update.patch (new)

What changed: `engine/client/cl_h9update.c` (new). `h9_update_check [open]` fetches `<site>/files/manifest.json` (https://havoc9.org, public
addresses and TLS checked; `cl_h9_site` a local test site, read as `cl_h9auth.c` reads it) and compares its `build` with this folder's
`h9_release.txt` (`H9_Release()`): `_h9upd` 0 the same, 1 another, 2 not reached or no build, 3 the check is off (`cl_h9_updatecheck 0`).
Only a game linked to a havoc9.org account (`_h9lnk` 1) asks. The site is asked at most every 600 s, 60 s after a failure, and at once on
`open` after a failure (at most every 10 s). `h9_update <game|hd|both>` starts the game folder's updater on its own: the copy every update
keeps current, `updater\h9xash-update.exe` (Linux `updater/h9xash-update`), else the ZIP's own `H9XASH-Updater.exe` (Linux
`H9XASH-Updater`), with `--dir <folder> --yes --no-pause --skip-link --wait-pid <pid> --launch` and `--no-hd`, `--hd-only` or `--hd`
(ShellExecute; fork, setsid, execv), then quits. With neither, nothing starts, `_h9upd_msg` says "The updater (H9XASH-Updater.exe) is not
in the game folder: download it from havoc9.org" and `_h9upd_msgn` counts up. `CL_H9Upd_Init` from `CL_Init`. All of it is compiled out of
the browser build.
mainui `menus/Main.cpp`: `CMenuH9UpdateButton` in the row above Link your Account (`H9LinkPlace` makes a row for each). Not linked: Link
to Update, grey, nothing asked; it changes by itself when the game is linked. Linked: Checking for updates, Up to Date (grey), Update
Game with the hand `gfx/vgui/h9_wave0.tga` to `h9_wave7.tga` waving beside it (eight frames there and back in a second, then 0.6 s still),
Unreachable (grey) or Updates Off (grey), each with its own hint in the hint column. It runs `h9_update_check open` when the menu opens or
the game is linked and `h9_update_check` every 5 s while the menu is up. A new `_h9upd_msgn` shows `_h9upd_msg` in red in the hint's place
for six seconds. `CMenuH9UpdateDialog`: Update the game / HD textures / Both / Cancel. `CMenuMain::Draw` writes `H9XASH <build>` in the
bottom right corner with the H9 helmet `gfx/vgui/h9_helmet.tga` (`tools/make_menu_helmet.py`, from `havoc9.org/h9helmet.png`) to its
left, as tall as the capitals and level with them.
Why: the owner asked for an Update Game in the main menu, usable by a linked game, greyed out when there is nothing to update. The root
H9XASH-Updater.exe is never part of an update, so the managed copy comes first.
Verified: both cut from the T tree with every patch in place; each applies forward to the tree before it and reverses on the tree with
it. xash.dll and menu.dll build. Main menu pictures on the private rig against a local manifest (build 1.71, 1.72, none): Link to Update
and back, Up to Date, Update Game and the wave, Unreachable turning into Up to Date by itself a minute after the site came back, and the
red line of an update with neither updater in the folder, gone after six seconds. The helmet is level with the capitals at 1280 x 720
and 1920 x 1080, and one pixel taller at 1600 x 900.
Not tested: an actual update through the button (an updater starting), the managed copy being chosen, Linux, a real havoc9.org
manifest, a real link or unlink (the pictures set `_h9lnk` by hand).

### 2026-12-10 -- mainui-h9-medal.patch (new)

What changed: `menus/ServerBrowser.cpp`: `server_t::UpdateChain` no longer adds "  [UNRANKED: roleplay]" to a roleplay server's name; the
name stands as the server gives it. A column `COLUMN_MEDAL` after the chain: `gfx/vgui/h9_medal.tga` (gold, a purple ribbon) when
`H9ChainOf` says 1 (havoc9.org authenticates the server and it is not on a roleplay map), `gfx/vgui/h9_medal_off.tga` (the same picture
desaturated and dimmed) for 0, 2 and 3. Not sortable, as the chain. While the mouse is over a row's medal the browser's hint line says
"Ranked: matches here count on havoc9.org" or "Not ranked". `controls/Table.h`: `GetHighlightIndex()`, the row under the mouse.
The pictures are drawn by `tools/make_rank_medal.py` (Pillow, no other art).
Why: the owner: the website already says whether a server is ranked; a medal reads better than a word in the name.
Verified: cut from the T tree; applies forward to the tree before it and reverses on the tree with it; menu.dll builds. The browser on
the private rig with three local servers answering its query (an ok one, a roleplay one, one havoc9.org does not name): gold medal and
green chain, grey medal and green chain with the name as given, grey medal and red chain, at 1280 x 720 and 1920 x 1080.
Not tested: the hint over a medal (the rig never moves the mouse), a real havoc9.org list.

### 2026-12-10 -- mainui-h9-links.patch (new)

What changed: `menus/Main.cpp`: three small buttons at the top right, a gap to the left of minimize and close and sized like them:
GitHub, Discord and the website, in that order from the left. The links are the game folder's `h9_links.ini` (`ts\h9_links.ini`,
`[links]` with `github=`, `discord=` and `website=`; the overlay ships https://github.com/2cwldys/HAVOC-NINE,
https://discord.gg/b76pqqVsNY and https://havoc9.org). A link that is missing, empty, not http:// or https://, or holds a space or a
quote has no button, and the others close up toward minimize. Each names its link in the hint line. A click asks first in the menu's
own box, "Open <link> in your browser?", and only Yes opens it with the system browser (`EngFuncs::ShellExecute`, as Custom game's
web site does). The pictures are `gfx/shell/h9_github_n/_f/_d.tga`, `h9_discord_*` and `h9_website_*`, drawn in the close button's
purples by `tools/make_link_buttons.py` (Pillow, no other art). The browser build leaves them out (WEB_PARITY.json).
Why: the owner asked for the repository, the Discord server and the website one click from the main menu.
Verified: cut from the T tree; applies forward to the tree before it and reverses on the tree with it; on the pristine replay it
applies at the end of the chain (tools\h9chain plan --last), shadowing earlier Main.cpp links as the update patch does, so the dev
tree builds with H9_SKIP_PATCH_VERIFY=1 as before. The stager keeps `h9_links.ini` as it is: no line in it is a secret, an id or an
address by its scrub rules.

### 2026-12-10 -- engine-h9-follow.patch (new)

What changed: `engine/client/cl_h9ships.c`: the command `h9_follow_join [cancel]`, restricted. The client DLL runs it when a city's gate
takes the leader this player is tagged to into the leader's own game: the server they left sends H9Go "follow" and the leader's name
(ARP_H9Gate), and names no game and no address. It asks `<site>/api/presence/arp/my/follow` with this game's link token (h9web
arpfollow.js: the leaving server told the site who follows whom, for five minutes) every few seconds for at most three minutes, and reads
the answer as `h9_ship_join` reads its own: relay (`NET_H9P2P_Join`, then connect to the leader's game, with "Following <name> into their
game" over the join screen), wait (the leader's game is not up, or has not opened the relay yet), or no. It shares `h9_ship_join`'s
state: one way into somebody's game at a time.
Why: the owner asked that tagged players follow their leader into his own game, not only to a server.
Verified: cut from the T tree (LF, as the chain makes the file); applies forward to the file before it and reverses on the file with it;
on the pristine replay it applies at the end of the chain (tools\h9chain plan --last). The site's side passes its own test
(h9web test/arpfollow.test.js) and the whole suite.
Not tested: a build of xash.dll with it and a follow in a game (the heavy lock was held by another render while this was written).

### 2026-12-10 -- engine-h9-update.patch (edited), engine-h9-menuversion.patch (new)

What changed: engine-h9-update.patch, `engine/client/cl_h9update.c` only: the check reads `/downloads/release.json` (the manifest's head,
public; the host's receive-deploy.ps1 writes it at every delivery) in place of `/files/manifest.json`, which answers 404 without the updater's own headers, so every
linked game showed Unreachable. `H9Upd_Build` became `H9Upd_Key` (any key; colons allowed for "published"). With the published build
equal to this game's, the "published" the updater recorded (`.h9xash-updater/installed.json`, its source) is compared with the site's:
a later one is an update (a shadow patch). engine-h9-menuversion.patch: `cl_h9_menuversion` (0) hides the engine's version line in the
main menu, which sat over the game's build in the corner.
Why: the owner saw Unreachable while linked, and the two lines drawn over each other.
Verified: both reverse-check on the T tree (git apply --reverse --check). The update section was regenerated from the file
(new-file section, 445 lines). Not built yet: the engine is built once for this round.

### 2026-12-10 -- mainui-h9-links.patch (edited)

What changed: `menus/Main.cpp`: the link buttons set no hint text (`szStatusText`), so nothing of theirs is drawn in the hint line
where the main menu's items describe themselves; `h9linkHint` and `s_h9LinkName` went with it. The question on a click is unchanged.
The Discord picture (gfx/shell/h9_discord_n/_f/_d.tga, tools\make_link_buttons.py) is drawn upright, its horns at the top.
Why: the owner saw the links' hint text drawn over the menu's own descriptions, and the Discord mark upside down.
Verified: regenerated from the file before the patch (reverse-applied on the T tree) and the edited file; it reverse-checks on the T
tree. Not built yet: the engine and menu are built once for this round.

### 2026-12-10 -- engine-h9-shippass.patch (new)

What changed: `engine/server/sv_main.c`, `sv_init.c`, `server.h`: `SV_H9ShipName( mapname )` runs at every `SV_SpawnServer`. The
player's own hostname comes back on any map but h9_tsrp_space (a landing in his own game is a changelevel, which never reached
`SV_H9ShipNameEnd`), and the ship's name is taken again back on the space map; `SV_H9ShipNameEnd` at shutdown is unchanged.
`engine/client/cl_h9ships.c`: a "relay" answer's optional last word is the password of the game it leads to (ARP_H9Ships,
arp_h9_ships_password; the site gives it only to those it lets in). `H9Ships_Password` puts it in the cvar "password" before the
connect (letters and digits, 32 at most) and takes out only a password it set, on any other answer and when the relay's way ends.
Why: the owner saw "<name> ship" stay as the hostname after landing, and asked for ship games to be passworded automatically.
Verified: cut from the T tree against the files before (cl_h9ships.c rebuilt from engine-h9-ships and engine-h9-follow); it
reverse-checks on the T tree. After engine-h9-menuversion.patch. Not built yet: the engine is built once for this round.

### 2026-12-10 -- engine-h9-subbspkeep.patch (new)

What changed: `engine/common/model.c`, `Mod_PurgeStudioCache`: engine-h9-subbsp.patch made it free every model whose name holds a `*`,
so a sub-BSP's submodels went at every map change while their BSP stayed loaded (it is NL_PRESENT for the next map and not read
again), and the ship was drawn from emptied submodels: no textures. Now only names that start with `*` (the last world's) are freed
there; a sub-BSP's are marked unused like any model, kept when the next map precaches them, freed by Mod_FreeUnused otherwise.
Why: the owner's ship lost its textures when the hive changed map to h9_tsrp_space in his own game; loading the space map fresh was fine.
Verified: cut from the T tree; it reverse-checks there. After engine-h9-shippass.patch. Not built yet.

### 2026-12-10 -- engine-h9-logout.patch (new)

What changed: `engine/client/cl_main.c`: the command disconnect is CL_H9DisconnectCmd_f. Typed or picked by the player (a privileged
command) on a server that set `_h9_logout_wait`, it sends h9_logout and waits for the server's h9_disconnect_now (or h9_logout_cancel);
the wait ends by itself after the seconds and 10 more. Anything else calls CL_Disconnect_f as before. CL_Disconnect sets the cvar back
to 0. Why: the owner asked that leaving an adventure or roleplay server waits out the same 30 s as the character screen.
Verified: cut from the T tree; it reverse-checks there. After engine-h9-subbspkeep.patch. Not built yet.

### 2026-12-10 -- engine-h9-bodysand.patch (new)

What changed: `ref/gl/gl_nrground.c` R_BodyCover reads a model's syncbase up to 16777216 and gives sand, (v >> 16) / 255, besides
snow and water; R_BodyBind puts it in uGnd.z. `gl_nrground.h`: under NR_MODEL the surface part lays sand (gndCover of uGnd.z, 0.7 of
it, where no snow is) and the light part takes a sand colour for it. `gl_newrender.c`: nrm.sand. Why: the owner asked for sand on
people and creatures in a sandstorm, as snow and water already are; client.dll item 112 gathers it. Verified: made from the working
files with git diff --no-index; it turns the saved originals into the new files. After engine-h9-logout.patch.

### 2026-12-10 -- engine-h9-logout.patch (changed)

What changed: `engine/client/cl_main.c` CL_H9DisconnectCmd_f no longer skips the countdown for a game the player hosts
(Host_IsLocalClient): the host waits out the server's countdown too, and CL_Disconnect_f ends the hosted game when it is over.
Why: the owner, testing on his own hosted roleplay map, was disconnected at once. Verified: the patch reverses cleanly off the
working cl_main.c. xash.dll bbed56bd.

### 2026-12-10 -- engine-h9-update.patch (changed)

What changed: `engine/client/cl_h9update.c` compares the game's build with the published one as numbers, part by part
(H9Upd_BuildCmp: "1.73" against "1.9" is newer), and a game whose build is NEWER than the published one is up to date (`_h9upd` 0),
not "another build is published". Why: the owner's own game, already at 1.73 while havoc9.org still published 1.72, was offered an
update to the older build by the main menu's Update Game. Verified: regenerated from the working file (regen_newfile_patch.py); the
patch reverses cleanly off the working tree (git apply -R --check).

### 2026-12-11 -- engine-h9-bodysand.patch (changed)

What changed: `ref/gl/gl_nrground.c` Ground_AskNear's roof trace is CL_TraceLine( from, to, PM_STUDIO_IGNORE ) instead of
PM_TraceLine( ..., PM_TRACELINE_PHYSENTSONLY, 2, -1 ): the map and brush entities only. A hull-2 trace against a studio physent
runs its hitbox bones (pm_trace.c PM_AllowHitBoxTrace, Mod_HullForStudio, pBlendAPI->SV_StudioSetupBones) in the middle of the
frame, 16 times a frame, among crowds of bots and creatures; a roof is never a model. Why: the owner's view model hands fly off
the screen in tight ramp corridors with the new renderer and weather, and only while h9_nr_ground is 1 (0 stops it; the water
mirror, h9_nr_water_reflect, does not matter); this trace is the only thing the ground layer does to the game's state. The
change sits in the last patch that edits the file (engine-h9-weather.patch makes it): made with git diff --no-index from the file
as the weather patch leaves it to the working file; it reverses cleanly off the working tree (git apply -R --check).

### 2026-12-11 -- engine-h9-logout.patch (changed)

What changed: `engine/client/cl_main.c` CL_Quit_f and CL_RequestQuit (the window's close button without a quit menu) set the cvar
_h9_quitting to 1 before the game shuts down. A local server's plugins read it as their host leaves: ARP_H9Central counts the host
closing his own game as an unsafe exit (the owner asked for the "you left unsafely" notice on a local server too), where before the
shutdown looked the same as a map change to them. Why: the owner closed his hosted game and was never told. Verified: the cl_main.c
section regenerated (the file before the edit with this patch's section reversed, to the working file); the patch reverses cleanly
off the working tree (git apply -R --check). It is the last patch in the chain to touch cl_main.c.

### 2026-12-11 -- engine-h9-weather.patch (changed: the rarity sheen)

What changed: `ref/gl/gl_studio.c`: the rarity sheen. R_StudioSheenBegin (from R_StudioDrawPoints, before the meshes are drawn)
reads a mark the client puts on the entity for one draw (client.dll item 122, h9_sheen.cpp): curstate.fuser4 9219.0
(H9_SHEEN_MAGIC) and curstate.vuser4 = { colour 0xRRGGBB, strength 0..1.5, the band's place 0..1 }; neither field is sent by the
server (delta.lst). It projects the vertices of the meshes that take it on the entity's forward axis tilted a little up, and
R_StudioSetColorArray adds the colour to a vertex's light where the band is (R_StudioSheenAdd; half width 0.16 of the weapon's
length, at most half the colour at strength 1). Left out: textures named arm, hand, glove, sleeve, finger, skin, body, face, head,
flesh (a view model's arms), additive and fullbright meshes, a translucent entity, a glow shell, the shadow casters' pass.
Colour only: no vertex, bone, origin or view moves. h9_newrenderer's model pass reads the same vertex light
(R_StudioDrawNewRender), so both renderers show it. Why: the owner asked for a brief, very subtle coloured shimmer on rolled
weapons by their rarity, on the view model and on the weapon others hold. It is in the last patch that edits gl_studio.c.
Verified: the gl_studio.c section regenerated (git diff --no-index from the file as engine-h9-newrenderer.patch leaves it, that
is the working file with this patch's old section reversed, to the working file); it applies forward on that base and reverses
off the working tree (git apply -R --check --include=ref/gl/gl_studio.c). The patch's other sections are unchanged (as before,
its gl_newrender.c and gl_nrground.* sections do not reverse on their own over the later patches' changes).

### 2026-12-11 -- engine-h9-bodysand.patch (changed, a test switch)

What changed: `ref/gl/gl_nrground.c` and `gl_newrender.c`: the cvar h9_nr_ground_debug (not saved, 0), whose bits take parts of the ground
out while the rest stays: 1 the ground programs on walls and floors (NR_WithGround), 2 the glass panes (R_PaneCover), 4 the near grid
(Ground_Near: the roof traces and the texture upload), 8 the puddles' places (R_GroundOpenAt/In), 16 h9_nr_ground_ready kept 0 (the
game's prints and splashes). Why: the view model hands still fly in tight ramps with h9_nr_ground 1 after the roof trace change, the
view log shows the client places them right, so the owner bisects in game which part does it. To be taken out again with the fix.
Verified: both sections regenerated from the pre-edit files; the patch reverses cleanly off the working tree.

### 2026-12-11 -- engine-h9-weather.patch (changed: the water's modelview) and engine-h9-bodysand.patch (h9_nr_ground_debug 32, 64)

What changed: `ref/gl/gl_h9water.c` Water_FlushFaces and Water_DrawPuddles read the GL modelview as they begin (pglGetFloatv) and
load exactly that back as they end, where they loaded RI.modelviewMatrix. At that point of the frame RI.modelviewMatrix can still be
the last entity's (a door, a body, the local shadow's set-up), so everything drawn after the water and the weather's puddles (the
view model, the game's triangles: blood pools; translucent entities: bodies) followed that matrix: the owner's "hands fly off the
screen in tight ramps", "the blood pool and the ragdoll move with the camera", only with h9_nr_ground 1 (the weather's puddles).
gl_nrground.c: h9_nr_ground_debug 32 (R_GroundWater 0: no weather puddles) and 64 (R_GroundRain 0: no rain rings), for the test.
Verified: the gl_h9water.c section of engine-h9-weather.patch regenerated (the last patch of that file) and reverses cleanly
(git apply -R --check --include); bodysand regenerated and reverses cleanly. Not seen in a game.

### 2026-12-11 -- engine-h9-logout.patch: the menu closes as the logout countdown starts

engine/client/cl_main.c, CL_H9DisconnectCmd_f: a disconnect held for the server's countdown (ARP_H9Logout, the adventure's) closes the
main menu it was picked in (UI_IsVisible, UI_SetActiveMenu false), so the countdown's bar and the transporter's light are seen; the
owner asked for it. Verified: the cl_main.c section of engine-h9-logout.patch (the last patch of that file) regenerated, and it reverses
cleanly (git apply -R --check --include). Not seen in a game.

### 2026-12-11 -- engine-h9-bodysand.patch (the new renderer keeps the weather's fog) and engine-h9-weather.patch (acid rain's puddles)

What changed: `ref/gl/gl_newrender.c`, the surface pass (both its forms, NR_SPLIT or not): the pass is blended over what the old path
drew, and that is fogged already. It kept `1 - fogv * (1 - keep)` of it and added its own light times fogv, so the fog counted twice in
the part kept and not at all in the part replaced: where the pass replaces most of the light the near fog was all but gone (20 percent
of fog came out about 4). Now it keeps `keep` of it and adds its own light times fogv plus the fog's own colour (gl_Fog.color) times
(1 - fogv)(1 - keep): the same fog as the old path at every distance. NR_BeginPass sets GL_FOG_COLOR to RI.fogColor before the pass,
as a multi-pass of the old path can leave it scaled. Why: the owner did not see the weather's fog close to him (the client's fog itself
now begins round the player as well: reTS h9_weather_calc.h WeatherFog, client.dll item 128).
`ref/gl/gl_h9water.c`: the new cvar h9_nr_ground_acid (0 to 1, not saved, the game sets it: how much of the water that lies is acid
rain's), given to the weather's puddle program as uPudFog.z; the puddles turn a faint sickly green by it, most where they stand deepest.
Rain's puddles stay as they were (0).
Verified: the gl_newrender.c section of engine-h9-bodysand.patch (the last patch of that file) and the gl_h9water.c section of
engine-h9-weather.patch (the last of that file) regenerated from the pre-edit files (the current files with that section reversed),
with the lead's h9_nr_ground_debug and modelview hunks kept; bodysand reverses cleanly (git apply -R --check), the weather patch's
gl_h9water.c section too (--include). Not seen in a game.

### 2026-12-11 -- engine-h9-joinscreen.patch, engine-h9-cursor.patch, mainui-h9-cursor.patch: menu music after a game, mouse look in chat

Menu music: the main menu played media/gamestartup once per launch (BaseMenu.cpp UI_UpdateMenu, "static bool first"), so after a
game it stayed silent (the owner's report). `engine/client/cl_h9join.c` (engine-h9-joinscreen.patch, its new-file section): the new
read-only private cvar _h9_disconnected, 1 while cls.state is ca_disconnected (no game, no join, no map loading), set every frame in
H9J_Frame. `BaseMenu.cpp` UI_UpdateMenu (mainui-h9-cursor.patch, the last patch of that file): every frame, before the early return
for a closed menu, a running game (CL_IsActive) is remembered; once the menu is up again with _h9_disconnected 1, host_serverstate 0,
_h9join 0, cl_background 0 and no demo, the start-up track plays once (UI_HasStartupTrack) and the memory is cleared. A map change or
a level load keeps a client state or a server, and a game behind an open menu is still active, so neither starts it. CL_Disconnect
stops the track before, so a playing one is not restarted.
Mouse look in chat: `engine/client/input/input.c` (engine-h9-cursor.patch, the last patch of that file), IN_Commands: the client's
pfnLookEvent (The Specialists' IN_ClientLookEvent, its only mouse path on this engine) was sent only with key_dest key_game, so the
open say / say_team line (key_message) dropped the mouse; engine-h9-chatmouse.patch already kept the mouse grabbed. Now key_message
sends the look too, not the move, with the new cvar cl_h9_chat_mouselook (default 1, archived; 0 as before).
Verified: the three sections regenerated (regen_section.py; the new-file section rewritten whole) and each reverses cleanly (git
apply -R --check --include). Not seen in a game.

### 2026-12-12 -- mainui-h9-cursor.patch: menu music after a game, the HAVOC 9 track

The 12-11 fix played media/gamestartup after a game, which HAVOC 9 does not ship: its menu music is the track h9xash.bat picks from
ts\menu_music.txt and writes to ts\menu_music_resolved.cfg (`mp3 loop sound/music/<track>.mp3`), which userconfig.cfg runs at start.
So after a game the menu stayed silent (the owner's report, 12-12). `BaseMenu.cpp` UI_UpdateMenu: when there is no start-up track,
the same moment now runs `exec menu_music_resolved.cfg` when that file exists. Verified: the section regenerated (regen_section.py)
and reverses cleanly (git apply -R --check --include). Not seen in a game.

### 2026-12-12 -- engine-h9-gamemusic.patch (new)

The ambient music of a game stopped whenever ESC or the console was open (the owner's report): a track was marked the game's or the
menu's by the key destination as it started, and was silent while the other kind of screen was up. `engine/client/sound/s_stream.c`:
S_MusicInGame() is true while a server is joined (cls.state from ca_connected, no startup video, no background map); a track started
then is the game's and plays whatever screen is open; one started otherwise is the menu's and is silent while a game is joined. A
paused game (cl.paused) is silent only on the game screen, so ESC in a game that pauses does not stop its music. The menu's track
after a game is started by the menu as before (mainui-h9-cursor.patch).
Verified in a listen server on ts_awaken, with a log line each second (not in the shipped DLL): the game's track plays in the game,
under the ESC menu and under the console; leaving from the ESC menu runs menu_music_resolved.cfg and its track plays. The rest of the
engine was built from the chain as shipped, whose source matches xash.dll.patch line for line.
It changes lines engine-h9-consolemusic.patch and engine-h9-intro.patch added: a tree already patched by hand or by an earlier build
is built with H9_SKIP_PATCH_VERIFY=1, a fresh one without.

### 2026-12-13 -- engine-h9-seams.patch (new)

Reflections and highlights of the new renderer ended in a hard line where two brushes of one floor or wall meet (the owner's
report). Two causes, both in `ref/gl/gl_newrender.c`:
1. The slope of the baked light, which the shader takes the light's direction from, was read 0.75 of a luxel to each side of the
pixel. At the edge of a face that is another face's part of the lightmap page, so a false direction gave a bright false highlight
along the brush's edge. Each face now has the bounds of its part of the page (texture coordinate 5, NR_LightRect; the vertex buffer
has 20 floats a vertex), the taps stay inside them, and a shorter tap is made good by its length.
2. Faces of one plane share one reflection probe and four lamps by group, and both changed at once at a group's edge. Groups are now
squares of 768 units of their plane (NR_SameSquare), a piece under 160 units joins the group it touches, and the faces of brush
entities are grouped too. A face that other groups come near (128 units, through groups that touch) has up to 8 of them with their 4
probes and 12 lamps (NR_BuildBlends), and the shader weights each by the pixel's distance to the group's box, which both sides of a
seam work out alike. Every other face is drawn by the path it had. Needs 12 texture units; without them the groups' edges stay.
h9_nr_probe_blend 0 turns both off. `h9_nr_info` says how many faces fade; `h9_nr_info seams` lists the long seams of the floors and
`h9_nr_info face` what the faces down the middle of the view are lit by.
Seen in a game on h9_tsrp_hive (before and after from the same places: the road by Snack Archive, the shop's door sill at -760 2826,
the lounge of the Black Lion), and started on ts_awaken, adv_mars and h9_tsrp_newbyzantium, with no GL error (gl_check_errors 1).
Frames a second at r_scene_scale 3 on an RTX 5060 Ti, off and on: 77/77, 100/99, 73/71, 56/52.

### 2026-12-14 -- engine-h9-sharedtex.patch (new)

A ship's textures were still missing in open space for a player who came there from another server (the owner's report, after
engine-h9-subbspkeep.patch). A texture read from a file (materials\common with host_allow_materials 1, a WAD, a detail texture) is one
for every BSP that uses its name. maps/ships/cargoship.bsp has 28 textures, and 27 of them are in materials\common and in
h9_tsrp_hive.bsp as well. The space map keeps the ship's BSP loaded, the hive's is freed, and Mod_BrushUnloadTextures deleted those 27
although the ship still drew with them. `engine/common/model.c`: before the renderer frees a brush model's textures,
Mod_KeepSharedTextures takes out of it every texture that another loaded BSP uses; the last one that uses it frees it.

### 2026-12-14 -- engine-h9-gamename.patch (new)

A game started by the adventure gate was called "Proletarian's ship" (the owner's report). The menu starts a ship and the gate's
adventure by the same function (menus/H9Ships.cpp, H9Ships_Start), which sets _h9_shipname to the cvar name and "'s ship", and the cvar
is "Proletarian" for who never chose a name. `SV_H9ShipName` now ends the name with "'s adventure" when the map that starts is adv_...,
and keeps it on the adventure maps that follow. `cl_h9ships.c` remembers whose game it is as the ship or the gate is gone to: the
character of that slot in the list of ships, else the name the player has on the server he leaves (the character's, with
arp_h9_central_names 1). Neither known: the player's name, as before. menu.dll is unchanged.

### 2026-12-14 -- engine-h9-fogplayers.patch (new)

Players vanished in fog (the owner's report). A linear fog is all of its colour from its end on, about 910 units in a blizzard and about
1,250 in the kind "fog", and a player there had exactly the colour of the wall behind him, although nothing hid him. For a player's model
and a creature's (movetype STEP or PUSHSTEP) `R_StudioSetupRenderer` now moves the fog's end away so that at most 80 percent of the fog
is on it at the fog's end, rising to all of it at 1.75 times that distance; `R_StudioRestoreRenderer` puts the map's fog back. Nearer
than where the fog is 80 percent nothing changes. The world, the water's fog and an exponential fog are as they were. Both renderers. It
is the same for every player, so there is no cvar.

The Drainage maps have no such fog: their haze is 28 sprites of 640 by 160 units (`h9_drain_fog.spr`, rendermode 2), and players vanished
there as well. A sprite in rendermode 1 or 2 wrote its whole rectangle into the depth. The translucent list is sorted by the distance to
the origins, so a player behind the rectangle but with the nearer origin came after it and failed the depth test, where the haze was next
to clear as well. That is every player in that list: with a glow shell, under spawn protection, cloaked. `R_DrawSpriteModel` now turns the
depth writes off for these two modes, except for an alpha tested sprite, whose light pass compares with its own depth. A plain solid player
is drawn before all sprites and was not cut by this.

Built, not yet seen in a game: neither the fog's part nor the sprite's.

### 2026-12-14 -- engine-h9-update.patch and mainui-h9-update.patch (changed)

What changed: `engine/client/cl_h9update.c`: a game whose build is newer than the published one is `_h9upd` 4, not 0. After each
read of release.json that finds this game the published build or an older one, the engine starts the folder's updater
(`updater\h9xash-update.exe`, else `H9XASH-Updater.exe`) hidden and at low priority (CreateProcessA with CREATE_NO_WINDOW and
BELOW_NORMAL_PRIORITY_CLASS; fork, nice, execv elsewhere) with `--check-json .h9xash-updater/check.json`, a new option of
H9XASH-Updater that compares the folder with the published manifest, changes nothing and writes the counts. `h9_update_check` reads
the file once the updater has ended (it is ended after ten minutes, and before `h9_update` starts an update) and only when its build
and "published" are the ones just read: an older game stays 1 and `_h9upd_info` (new) says how big the patch is ("14 files, 23.1 MB");
the published build with every file as published is 0, also when it was published again; published again with other files is 1;
files missing or changed, or an update that did not finish, is 5 with what differs in `_h9upd_info`. No updater, an older updater
that does not know the option, or a failed check: what the build alone said. `menus/Main.cpp`: Ahead of Update (grey) with "You are
working with an experimental build of HAVOC 9.", Repair Game (the update's question, to put the published files back), and the
patch's size in the update's hint; the text is redrawn when the state or `_h9upd_info` changes.

Why: the owner asked that the main menu know when a delta patch is ready and when a game's files differ although its build is the
published one, and that a game ahead of the published build say so instead of Up to Date.

Verified: all 94 patches apply in xash.bat's order to xash3d-fwgs e8d773ea with its pinned mainui, freevgui and library_suffix;
`cl_h9update.c` passes MSVC's syntax check (/Zs /W4) and `menus/Main.cpp` likewise (/Zs /W3, one old warning in BMPUtils.h).
tools/updater/test_updater.py checks `--check-json` against an older install and against a folder with a file missing and one
edited. Not yet built or seen in a game.

### 2026-12-14 -- engine-h9-update.patch (changed)

What changed: `H9Upd_ReadFileCheck` reads a new "dev" from the updater's check: a game folder inside a source checkout (a git
checkout, or beside xash3d-h9-patches or export.bat) that is not older than the published build is `_h9upd` 4, Ahead of Update, when
files differ ("12 files differ from build 1.74" in `_h9upd_info`), and 0 when none do, never Repair Game. H9XASH-Updater's
`--check-json` now runs in such a folder (it changes nothing) and writes "dev" 1.

Why: the owner's own game, inside the repository with work not yet published, said Up to Date: its build number was the published
one, and the file check had refused the folder. Repair Game there would have offered to overwrite the work.

Verified: the patch applies in xash.bat's order; test_updater.py checks a folder with a .git ("dev" 1, one changed) and one without.
Not yet built or seen in a game.

### 2026-12-15 -- engine-h9-presence.patch and engine-h9-maptitles.patch (changed): adv_ maps are Adventure

What changed: `engine/client/cl_presence.c`: `h9p_maps` has `adv_` "Adventure", after the h9_ prefixes, so `CL_H9_ModeName` names an
adventure map (any case) before the roleplay, capture and "match" rules, and a server's own key (siege and the rest) still comes first.
`engine/common/con_utils.c`: `h9_mapprefixes` has `adv_` "Adventure", so an adventure map with no title of its own is listed as
"Space Asteroid -- Adventure". The new-file hunk of cl_presence.c grew by 3 lines (one in the table, two in the comment above
`CL_H9_ModeName`); the first hunk of con_utils.c grew by 1 and the hunks after it start 1 line later.

Why: the owner's report: adv_space_asteroid read Team Deathmatch in the server browser. An adventure server is a teamplay server and
no rule named adv_, so `CL_H9_ServerMode` fell back to Team Deathmatch. h9_presence.sma's `mode_name()` (which said Deathmatch) and
h9web's `modeFor()` name it Adventure the same way.

Verified: both patches apply to the pristine files (con_utils.c from e8d773ea; cl_presence.c is the patch's own new file) and the results
differ from the shipped engine source (xash.dll.patch) by exactly the lines above. Not yet built: the next engine build (xash.dll, and the
web client's engine) carries it; until then the browser keeps reading Team Deathmatch for an adventure server.

### 2026-12-15 -- engine-h9-presence.patch (changed): "legacy" is Legacy Roleplay

What changed: `engine/client/cl_presence.c`: `h9p_keys` has `{ "legacy", "Legacy Roleplay" }`, so a server whose `tsm_pres_mode` is
"legacy" (the card, the join screen) or whose game description is "Legacy Roleplay" (the server browser, through
`CL_H9_KeyFromDescription` and `CL_H9_StampServerMode`) reads Legacy Roleplay, whatever its map is named, before the map-name rules.
The comment above `CL_H9_ModeName` names the key. The new-file hunk of cl_presence.c grew by 2 lines; no other patch touches the file.

Why: the owner's Legacy Roleplay (docs/LEGACY_ROLEPLAY.txt): a server with `h9_rp_legacy 1` runs stock Apollo RP, and every browser
must say so. ts_matchmode sets the game description "Legacy Roleplay" and `tsm_pres_mode` "legacy" then; h9_presence's `mode_name()`
and h9web's `modeFor()` name it the same way.

Verified: the cl_presence.c part applies to an empty tree (`git apply --check`) and the result holds the new row. Not built: xash.dll is
not rebuilt in this change (the next engine build, and the web client's engine, carry it); until then the in-game browser reads a Legacy
Roleplay server by its map's name (Roleplay on an rp_ map), while the web lists already show the server's own description.

### 2026-12-16 -- engine-h9-flashlight.patch (new)

What changed: `ref/gl/gl_newrender.c` only. Two exported functions, `H9_SpotLightsBegin` and `H9_AddSpotLight`, take the frame's
flashlights from client.dll (lens, direction, cone, reach, colour, holder). The nearest 8 to the view light every surface and model in
a cone: smooth inner and outer edges, an inverse square windowed to the reach (1024 for a gun's light), a warm white. The nearest
`h9_nr_flashlight_shadows` (4) get a shadow map each, one perspective face along the beam, in a slot of the shadow atlas the flashlights
hold (`nr_shslot_t.light` -2; `NR_ShadowFreeSlot` now counts only -1 as free), drawn every frame apart from `h9_nr_shadow_budget`.
The holder's own model is left out of his beam's map (`NR_ShadowRun` notes which entity each run of caster triangles is). With
`h9_nr_flashlight_beam` the composite marches each view ray through the 4 nearest cones (`nr_beam_fs`, 24 steps, one shadow tap a step)
and adds the light in the air before the bloom; your own beam in first person is fainter. The world triangles in a reach are one helper
now (`NR_ShadowWorldTris`), used by the lamps' maps and the flashlights'. The spot light is added whatever the lightmap holds, so a
flashlight lights a black room, in the split pass too. The OpenGL ES and WebGL renderers export stubs that answer 0.

Why: the plan for real flashlight cones (impulse 100, the gun's flashlight attachment and the ARP flashlight item). client.dll draws its
old dot of light and the engine's EF_DIMLIGHT light whenever `H9_SpotLightsBegin` answers 0 or is missing, so h9_newrenderer 0, an older
ref_gl.dll and the web client look exactly as before.

Why a new patch at the end of the chain rather than an edit to engine-h9-newrenderer.patch: the newrenderer patch is early in the chain and
seams, modellight, weather, bodysand and fogplayers all patch the same file after it; regenerating it would shift every later patch's
hunks. Appended after #87 it touches nothing before it.

Verified: applied to the chain's result (`git apply --reverse --check` clean). ref_gl.dll built with waf (`--targets=ref_gl`,
configured without FFmpeg, which only xash.dll uses; VS 2022 BuildTools 14.44) and its exports listed with dumpbin. Every surface
program variant (surf, model, split, with and without NR_BLEND and NR_GROUND) and the beam program compiled and linked on an NVIDIA
driver (GL 4.6) in a hidden context, from the strings as the source gives them. Not seen in a game.

### 2026-12-16 -- engine-h9-flashlight.patch (the glare, h9_nr_flashlight_others)

What changed: `ref/gl/gl_newrender.c` only, in the same patch. A third export, `H9_SpotGlare(key, strength, size)`, after a cone's
`H9_AddSpotLight`: how strongly its lens glares at the view (0 to 4) and the glow's size in units at the lens. client.dll works the
strength out (`reTS/cl_dll/h9_spotlight.h` GlareOf, tested): full within 25 degrees of the beam's middle, gone past 50, times 0.35 +
120 / distance (at most 4); size 2 + 0.02 a unit of distance. The composite draws one small quad a lens after the beams and before the
bloom (`nr_glare_fs`): a glow with a soft horizontal streak, additive into the HDR scene, hidden by what stands in front of the lens
(five taps of the scene's depth round its middle, each world point against the lens's distance; the view model's slice of the depth
hides it too). Never the viewer's own lens in first person. `h9_nr_flashlight_glare` (1; 0 off, up to 2). `h9_nr_flashlight_others`
(1): at 0 `H9_AddSpotLight` refuses another player's cone (the holder is not the local player), and client.dll lights that one the
old way (its dot of light, EF_DIMLIGHT, and a flash.spr glare). The OpenGL ES renderers export a stub `H9_SpotGlare` that answers 0.

Why: the owner's plan for the flashlights: a light pointed at you should dazzle, and a weak PC may keep the cones to its own.

Verified: the whole chain applies to the pristine tree in order (webassembly `engine.patch`, every `engine-h9-*` patch,
`engine-h9-bloodpools.patch` last) with `git apply --cached` on a scratch index, and the result is the live tree byte for byte in
`gl_newrender.c`, `gl_nrblood.c`, `gl_h9water.c` and `gl_nrground.*`. ref_gl.dll built with waf (`--targets=ref_gl`), the new export
present. The glare program compiled and linked on an NVIDIA driver (GL 4.6) in a hidden context, from the string as the source gives
it. Not seen in a game.

### 2026-12-16 -- engine-h9-bloodpools.patch (new)

What changed: a new file pair, `ref/gl/gl_nrblood.c` and `gl_nrblood.h`, and small hooks in three files. Six exported functions take
the gore's blood from client.dll each frame, found by name as the flashlights' are: `H9_BloodPoolsBegin` (1 when this frame's pools
are drawn here: h9_newrenderer 1, h9_nr_water 1, h9_nr_bloodpools 1), `H9_AddBloodPool` (up to 24: middle, normal, axis, an outline
of 16 radii, lit colour, wet, gloss, thinned by a rain puddle, covered by snow, acid rain, the ground), `H9_AddBloodWet` (up to 64
fresh prints and splashes that shine), `H9_BloodPoolsDraw` (called from client.dll's solid triangles), `H9_BloodRipple` (a ring into
the water's ripple field) and `H9_BloodModel` (six stains on a model where its bones are, each with colour, wetness and how far it
ran, and its boots; key -1 the view model). A pool is a fan with a sharp, slightly ragged edge; its shader gives depth, a meniscus, the ripples,
and a reflection from the probe and along the reflected ray in a copy of the scene and its depth. `gl_h9water.c`: the ripple field
also steps while pools were drawn in the last second, two small public accessors, and the cvars' registration and shutdown call the
blood file's. The model blood goes in without touching a line engine-h9-bodysand.patch (#89 in the h9chain plan) owns:
`gl_nrground.h` renames its three shader macros `NR_GROUND_DECL_WEATHER`, `NR_GROUND_SURFACE_WEATHER` and `NR_GROUND_LIGHT_WEATHER`
and, at its end, makes `NR_GROUND_*` again as the weather's part followed by `NR_BLOOD_DECL`, `NR_BLOOD_SURFACE` and `NR_BLOOD_LIGHT`
(under NR_MODEL the wet model program reads the stains, `gndBlood`: wet blood glossy, dry blood matte, its colour put over the texture as
the snow's is). It also declares `R_BloodBodyCover` and `R_BloodBodyBind` and, in every file but gl_nrground.c and gl_nrblood.c (they
define `NR_GROUND_OWN`), names `R_BodyCover` and `R_BodyBind` after them: the new renderer's calls go to the blood file's wrappers, which
call the weather's own and add a model with blood this frame. `gl_nrground.c` gains that one `#define`. The OpenGL ES and WebGL
renderers export stubs that answer 0.

Why: liquid blood pools, footprints and blood on bodies for the gore (reTS/cl_dll/h9_gore_blood.h, h9_gore_wade.h, h9_gore_stain.h).
client.dll draws its flat pools exactly as before whenever `H9_BloodPoolsBegin` answers 0 or is missing (h9_newrenderer 0, an older
ref_gl.dll, the web client), and sends no model blood then.

Why a new patch at the end of the chain: gl_newrender.c is the flashlight patch's, still being worked on; this patch leaves it alone
and puts its code in a new file, with hooks only where the water and the weather's model layer already are.

Verified: `h9chain check --all` gives this link (#96 in its plan) OK: it applies after engine-h9-flashlight.patch and shadows nothing
before it. Applied to the live tree, ref_gl.dll built with waf (`--targets=ref_gl`) with no warnings in the new file. In a short test
game on the new renderer the liquid pool drew (h9_nr_bloodpools 1) and the flat pool came back with h9_nr_bloodpools 0. Not yet looked
at in a game: the reflections in a lit room, the ripples, the weather's looks and the blood on models.

### 2026-12-18 -- engine-h9-glowshellguard.patch (new)

What changed: `ref/gl/gl_studio.c` only. The lighting loop of `R_StudioDrawPoints` walks each mesh's `numnorms` through the submodel's
norminfo and normals; it now stops at the submodel's own normals (`R_StudioMeshNorms`), and a chrome mesh cut short there takes its
chrome from the normals its triangles use (`R_StudioChromeByTris`). `R_StudioSetupChrome` and `R_StudioLighting` hold a bone number
inside MAXSTUDIOBONES, `R_StudioBuildNormalTable` leaves out a vertex number outside the table, and the glow shell's two chrome
builders (`R_StudioDrawChromeMesh`, `R_StudioBuildArrayChromeMesh`) take their index from `R_StudioShellIndex`, which falls back to
the triangle's own normal when `normaltable[]` holds nothing usable.

Why: the owner's game crashed after using Spice (ARP_H9Mining), which gives the player a glow shell (`arp_h9_spice_glow`). Crash at
ref_gl.dll+0x77624 (load base 0x62DF0000, the only base at which all four ref_gl return addresses of the report follow a call). A
ref_gl.dll built from this chain with waf has the shipped DLL's .text size to the byte, and its PDB names the frames:
`R_StudioBuildArrayChromeMesh` (gl_studio.c:2029, `g_studio.chrome[idx][0] * s`), called from `R_StudioSubmitMesh` (:2079), from
`R_StudioDrawPoints` (:2395), from `R_StudioDrawModelInternal` (:3654, `pStudioDraw->StudioDrawModel`: an entity without the player flag, in first
person client.dll's own body, a copy of the player, drawn with his glow). The "H9_BloodPoolsBegin" names in the report are only the nearest
export; the client.dll addresses were stale words on the stack. The cause: 29 of the player models (RepuHeavy, RepuHeavyGld,
RepuHeavyM, repuheavyw and reputengu in their blooded, soot, soot_blood and stripped variants, repuheavy_fem and repuheavy_fem_m
likewise, the ARP uniforms' list `arp_h9_models_msr`) carry an added lens mesh, chrome_lens.bmp, that uses the 16 normals of the lens
under it and claims 16 more of its own (a submodel of 16 normals whose meshes add up to 32; 1937 against 1953 on the fem models). The
stock loop then read norminfo past its end and took the bytes there as bone numbers, up to 235, and `R_StudioSetupChrome` wrote
`chromeup[]` and `chromeage[]` of those "bones" over `normaltable[]` (it follows them in `studio_draw_state_t`). Without a glow shell
nothing reads that table; with one, `g_studio.chrome[normaltable[v]]` read a float or a frame count as an index, far outside the DLL.
`tools\studio_norms_check.py` (new; `--self-test` builds small models and checks it) replays the stock loop over every model: of
the 1235 in H9XASH\ts\models, those 29 claim more normals than they have, and on 28 of them (not repuheavy_recon, whose stray bytes
are small) the stock glow shell reads outside the tables. With the loop stopped at the submodel's normals no bone byte is read past
norminfo, so nothing is written over the table.

Verified: forward `git apply --check` on the chain's result (pristine e8d773ea, webassembly `engine.patch`, every `engine-h9-*` patch
xash.bat lists, `engine-h9-bloodpools.patch` last), reverse `git apply --reverse --check` on the patched tree. ref_gl.dll built with
waf (`--targets=ref_gl`, MSVC 14.44, x86), no warning in gl_studio.c; the shipped ref_gl.dll.patch's diff is the chain's to the line
but for these hunks. Shared code for h9_newrenderer 0 and 1 (the new renderer's model pass is skipped for a glow shell as before).
No `#if !XASH_EMSCRIPTEN`, so the web client takes it unchanged at its next sync. Not seen in a game yet.

### 2026-12-18 -- engine-h9-nrshadegrid.patch (new)

What changed: `ref/gl/gl_newrender.c` only, the new renderer's own code (h9_newrenderer 0 draws nothing of it).
- `NR_ShadeScale` with `h9_nr_shade_scale 0` (automatic) is 1 / n, n the whole number (1 to 4) whose share of the screen comes
  nearest NR_SHADE_BUDGET (1280 x 720 worth): full up to about 1700 x 950, half at 1920 x 1080 and 2560 x 1440, a third at
  3840 x 2160. It was the square root of the budget's share: 2/3 at 1920 x 1080, 0.94 at 1366 x 768. A set fraction (0.25 to 1)
  stays as it was.
- `NR_ShadeBegin`: the shading targets are the screen's size at that scale rounded up (`NR_ShadeSize`; an odd width keeps its
  last column), the viewport covers the view's pixels exactly, and `nrsh_map` tells the upsample how a screen pixel meets the
  shading texels (`uMap`, new in `nr_fx_program_t`). The targets are made again whenever the screen's size changes, as before.
- `nr_up_fs`: the texel under a pixel from `uMap`; the light put back with a cubic B-spline over the 4 x 4 texels round it (each
  still only where its depth is the pixel's own and the target holds a value), or the plain tent where a texel is exactly 2 x 2
  pixels (uP.y); each of the two passes reads only its own target. Where no texel counts, the multiplier is 1 and nothing is
  added, as before.
- `nr_ao_fs` reads the full-size depth at a texel's centre, not on the edge between two that a half-size pixel's centre falls
  on; the occlusion and bloom targets round up (`( w + 1 ) / 2`, `( w + 3 ) / 4`).

Why: the owner saw thin, evenly spaced, faint vertical lines over the whole screen with h9_newrenderer 1, "no matter where you
look", most of all on dark smooth walls, "sometimes". Above 1280 x 720 worth of pixels the world's light is worked out at the
shading resolution and put back by `nr_up_fs` with bilinear weights from nearest-sampled targets. At 1920 x 1080 that was
1280 x 720, a texel to 1.5 pixels: every third column sat on a texel centre and the two between were blends, so the fine
light of the bump relief kept its contrast in one column of three and lost it in the others: lines every 3 pixels, down and
across the screen, that a busy or bright texture hides and a dark smooth one shows. "Sometimes" is the window: at 1280 x 720
or below the pass is off, at 2560 x 1440 the ratio is exactly 1/2 and its two phases mirror each other, at 1366 x 768 the
lines were about 16 pixels apart.

Verified: forward `git apply --check` on the chain's result (pristine e8d773ea, webassembly `engine.patch`, every patch
xash.bat lists, `engine-h9-glowshellguard.patch` last), reverse `git apply --reverse --check` on the patched tree. The changed
shaders (`nr_up_fs`, `nr_ao_fs`, `nr_comp_fs`) compiled and linked from the C strings on an NVIDIA RTX 5060 Ti. The old and
the new `nr_up_fs` were run on that GPU over a dark wall whose bump light was worked out at the shading size (offline, no
game): how much the light's fine contrast differs from one column phase to the next, against 0.001 for light worked out at
full size: 1920 x 1080 before 0.73 (0.86 on a wall turned 35 degrees), after 0.000; 3840 x 2160 before 2.98, after 0.28 (no
grid to be seen); 2560 x 1440 0 both; with the old 2/3 kept, the B-spline alone gives 0.14. ref_gl.dll built with waf
(`--targets=ref_gl`), no warning in gl_newrender.c. Not seen in a game yet. The automatic light at 1920 x 1080 is now
960 x 540, cheaper and a little softer than 1280 x 720; `h9_nr_shade_scale 1` gives full-size light.

### 2026-12-17 -- engine-h9-presence.patch and engine-h9-maptitles.patch (changed): h9_st_ maps are Strategy

What changed: `engine/client/cl_presence.c`: `h9p_keys` has `{ "strategy", "Strategy" }` (the key ts_strategy.amxx claims the map
with, published as `tsm_pres_mode`, and the game description "Strategy" through `CL_H9_KeyFromDescription`), and `h9p_maps` has
`{ "h9_st_", "Strategy" }` after `h9_as_`, so `CL_H9_ModeName` names a Strategy server on the card, the join screen and the in-game
browser. The comment above `CL_H9_ModeName` names the key. `engine/common/con_utils.c`: `h9_mapprefixes` has `h9_st_` "Strategy",
so an untitled h9_st_ map is listed as "<Name> -- Strategy" and not with its prefix dropped and no mode. The new-file hunk of
cl_presence.c grew by 3 lines (its `index` line now carries the new blob's real hash); the first hunk of con_utils.c grew by 1 and
the hunks after it start 1 line later.

Why: the new Strategy mode (docs/STRATEGY.txt, docs/GAME_MODES.txt), map prefix `h9_st_`. h9_presence.sma's `mode_name()`,
ts_matchmode's `capture_map()` and h9web's `modeFor()` name it the same way.

Verified: `h9chain check presence,maptitles --no-dev` (repo root C:\GITStorage\HAVOC-NINE for the pristine e8d773ea submodule,
this branch's xash.bat and patches) replays all 96 links plain, offset 0, both links forward-clean. Its two findings (SHADOW on
#19's cl_main.c lines, DRIFT on #69's index metadata) are the same on origin/main's patches and are not from this change. Not built:
xash.dll is not rebuilt in this change; the Strategy milestone's final engine build (xash.dll, then the web client's engine and the
Linux build) carries it. Until then the in-game browser and the card read an h9_st_ server as Team Deathmatch (teamplay, no rule)
while havoc9.org already shows "Strategy".

### 2026-12-18 -- the merge of origin/main into strategy-mode: no patch changed, the chain order checked

What changed: nothing in any patch. origin/main brought #90 `engine-h9-glowshellguard.patch` and #91 `engine-h9-nrshadegrid.patch`
(ref_gl), wired in xash.bat after `engine-h9-bloodpools.patch`, the last two links; strategy-mode had changed only
`engine-h9-presence.patch` and `engine-h9-maptitles.patch` (xash.dll, the entry of 2026-12-17 above), which stay in their places
(#19 and #69 in h9chain's plan). The table's rows 90 and 91 are main's; no row was added or renumbered.

Verified: `h9chain check --all --no-dev` (repo root C:\GITStorage\HAVOC-NINE for the pristine e8d773ea submodule, this branch's
xash.bat, patches and webassembly-patch) replays all 98 links plain; its findings (39 SHADOW, 16 DRIFT, exit 11) are word for word
those of the same check on origin/main's xash.bat and patches, and the final mainui, freevgui and library_suffix trees are
main's; only the engine tree differs, by the two strategy-mode patches in engine/. ref_gl.dll is therefore main's build as it
is (no ref/gl source differs) and is not rebuilt; xash.dll is not rebuilt either, as the entry of 2026-12-17 says.

### 2026-12-18 -- no patch changed: xash.dll rebuilt for the h9_st_ mode names; xash.bat's ref_gl.dll note line fixed

What changed: no patch. `xash.bat engine` was run on strategy-mode so the installed xash.dll carries `engine-h9-presence.patch`'s
`CL_H9_ModeName` ("h9_st_" -> "Strategy") and `engine-h9-maptitles.patch`'s title entry (the server browser called h9_st_ servers
"Team Deathmatch"). All 98 links applied to the pristine e8d773ea submodule in order. Against the build of 2026-12-16 the xash.dll
diff differs only in cl_presence.c (+3 lines) and con_utils.c (+1). ref_gl.dll, menu.dll, vgui.dll, filesystem_stdio.dll and
HAVOC 9.exe were rebuilt by the same script from unchanged source (their notes say so, with Size, SHA256 and MD5).
xash.bat: the `call :dllpatch ref_gl.dll` line passed its second note as an argument of about 3,300 characters, which :dllpatch
expands three times in one line; cmd stops with "The input line is too long" past 8,191, after the xash.dll note and before the
others. Its text now goes through `MORE` like xash.dll's. Note for the next builder: a submodule whose origin/master has moved on
(here f31b8c3b, 141 commits past the pin) makes :workdiff write every upstream change as a reversal into the notes; the notes of this
build were taken with origin/master set back to e8d773ea for the run (the ref restored afterwards), and the tree restored to pristine.

### 2026-12-19 -- engine-h9-nullmodel.patch (new): no "assert failed at gl_rmain.c:858"

What changed: a new link at the end of the chain, #92, in `ref/gl` only (ref_gl.dll).
- `R_DrawEntitiesOnList`'s three loops (the opaque entities, their sprite pass, the translucent ones) asked
  `Assert( RI.currententity != NULL ); Assert( RI.currentmodel != NULL );`. The renderer's Assert (`ref/common/ref_common.h`) is
  `gEngfuncs.Host_Error( "assert failed at %s:%i" )` in every build, release included (xash.bat configures `-T release`): with
  developer 0 a "Host Error" box, and the game back at the menu. `R_EntityHasModel` now leaves such an entity out of the frame and,
  with developer 1, names it once a second at most (index, modelindex and the model that index names, player, rendermode,
  origin), so the next one says which code put it there. Upstream's own skip of a player without a model outside the world view
  (the menu's model preview) stays, silent as before. `R_FindParentEntity` (MOVETYPE_FOLLOW) takes no parent without a model.

Why: the owner's game stopped on 2026-12-19 with "assert failed at C:\GITStorage\HAVOC-NINE\xash3d-fwgs\ref\gl\gl_rmain.c:858".
Line 858 of the source the installed ref_gl.dll was built from (pristine e8d773ea plus the chain, as H9XASH\ref_gl.dll.patch
holds it) is `Assert( RI.currentmodel != NULL )` in the first loop. Every way onto the draw list refuses a NULL model at the time
of adding (`CL_AddVisibleEntity`, the client's `CL_CreateVisibleEntity`, temporary entities), so an entity lost its model after it
was added: the list holds pointers. Not reproduced in four runs of the AI engineer and three of the null-model engineer
(a dedicated server with a capture client for 640 s and for 500 s, a listen game for 423 s; Strategy battles on h9_st_rustwater
with 18 vehicles, two walkers, the helicopter, soldiers, the Lance, the commander view, deaths and spectating), so which entity it
was is open; the developer-1 line is there to name it next time. docs\PITFALLS.txt section 4 says how to find it.

Verified: `xash.bat engine` on the pristine e8d773ea submodule, origin/master set to the pin for the run and put back, the tree
restored: every link applied, #92 included (h9chain check --all: engine-h9-nullmodel.patch plain, offset 0, OK; the run also
built a trial xash.dll that is not part of this change), ref_gl.dll built without a
warning in gl_rmain.c or gl_studio.c (1,559,040 bytes; Size, SHA256 and MD5 in its note). That ref_gl.dll ran a 500 s
dedicated-server Strategy battle with a developer-1 capture client: no assert and no `R_EntityHasModel` line.

### 2026-12-21 -- engine-h9-farcull.patch (new): the far view of an open map, the new renderer's share

What changed: a new link at the end of the chain, #93, in `ref/gl` only (ref_gl.dll).
- `gl_h9water.c`: `h9_nr_water_reflect 2` gave the planar mirror to the upward water plane with the most water in sight by
  area / distance squared, from 0.002; Rustwater's six toxic pools (about 3,000,000 square units each) pass that 37,000 units off,
  so from either base looking across the valley the whole scene, world and every model, was drawn a second time for the mirror,
  again every 0.05 s while the eye moved or turned. Now only water whose box is within `h9_nr_water_mirror_dist` (4096; 0 no
  limit) of the eye counts (`Water_MirrorNear`); farther water takes the reflection probes, as every other face does. In the
  mirror's own pass a model farther than twice that from its eye is not drawn (`R_H9WaterMirrorModels`, `R_StudioFarCulled`).
- `gl_newrender.c`: every studio mesh was drawn twice with the new renderer on, the old path's and then
  `R_StudioDrawNewRender`'s, immediate mode a vertex at a time with its own light, after `R_NewRenderStudioBegin` had looked up
  the model's lamps (a line of sight to each) and its probe; and every mesh went to the shadow casters. A model farther than
  `h9_nr_model_dist` (4096; 0 no limit) from the eye (`NR_ModelFar`) is now drawn by the old path alone and casts no shadow in
  the lamps' maps, so it no longer brings a lamp's map to be drawn again either. Up close nothing changes.
- `gl_fbo.c`: `GL_GlowBegin` (msr-web's bloom, additive studio meshes) returns false in a pass with `RF_DRAW_CUBEMAP` (the
  water's mirror, a probe's face): `GL_GlowEnd` binds the scene's target, so the rest of such a pass was drawn into the scene
  with the pass's own view.
- `gl_backend.c`: `h9_r_speedslog 1` prints `[h9 speeds] fps .. slowest .. ms view .. ms wpoly .. epoly .. spoly .. models ..
  sprites ..` once a second: the frame rate, the slowest frame, the CPU time of the 3D view (`GL_BackendStartFrame` to
  `GL_BackendEndFrame`) and r_speeds' counts as a frame's mean. The perf harness reads it from the client's -log.

Why: the owner, 2026-12-19, on h9_st_rustwater: "the game lags EXTREMELY bad when looking across at the other end of the map",
"the epoly count is like nearly half a million", worse with the new renderer.

Measured (a listen server with 16 bots in its capture client, 1920 x 1080, h9_r_speedslog, the same DLL with these cvars at 0
for "before"): MSR spawn looking north, new renderer 9.9 fps, 474k epoly, 47.9k wpoly, 561 models -> 17.5 fps, 230k epoly,
25.7k wpoly, 239 models; INS spawn looking south 9.9 -> 17.9 fps (493k -> 243k epoly); the middle looking west 29 -> 50 fps,
east 44 -> 85. The old renderer is unchanged by this link (36.5 fps, 242k epoly at the MSR spawn looking north).

Verified: h9chain check --all with the link: #100 engine-h9-farcull.patch applies plain, offset 0, and adds no shadow
(55 findings before and after, all older). ref_gl.dll built from the chain's tree with waf, release, msvc.

### 2026-12-21 -- engine-h9-printhook.patch (new): the server's console lines to client.dll

What changed: a new link at the end of the chain, #94, in `engine/client/parse/cl_parse.c` only (xash.dll).
- `CL_ParseCommonHLMessage`, `svc_print`: the line still goes to the console (`Con_Printf`); then, when client.dll has hooked the
  `H9Print` user message (`CL_H9PrintHooked`, new: a look through `clgame.msg` for the name and its function), it is handed to it as
  well with `CL_DispatchUserMessage("H9Print", ...)`. Nothing is sent to the server; a client.dll without the hook sees no change.

Why: the owner, 2026-12-21: every notification on a Strategy map is a popup. The server console's `say` comes as `svc_print`
(`SV_ConSay_f`, "<hostname>: text"), and engine-h9-consoleoverlay.patch keeps the console's notify lines off the screen, so a player
never saw it. client.dll (h9_stnote.cpp, item 244) shows such a line as a notice on a Strategy map while the console is closed (a
line he asked for in his console, a plugin's console_print, stays there).

Verified: h9chain check --all --no-dev with the link: #101 engine-h9-printhook.patch applies plain, offset 0, and adds no finding
(55 before and after, all older). xash.dll is not built in this change: the next engine build of the chain carries it.


### 2026-12-21 -- engine-h9-userinfo.patch and engine-h9-userinfo-client.patch: H9_MAX_USERINFO 1024 (four times MAX_INFO_STRING)

What changed: `H9_MAX_USERINFO` is `( MAX_INFO_STRING * 4 )`, 1024, in both places it is defined (`server/server.h` in #45, `common/common.h`
in #64; the two stay the same value, so server.h's definition after common.h's is an identical redefinition). Comments say so. Both links
were regenerated with `h9chain regen` from their own post trees (`tree 45 --post`, `tree 64 --post`), so their hunk headers and index
lines are re-anchored to the chain as it is (they had applied with an offset of one line); no other line of either patch changed.

Why: a human's userinfo on an H9 server was 499 of 512 bytes (42 keys; about 18 one-flag `_h9*`/`_ms*` keys from client.dll), so TS's own
`team` key (`"middle sea republic"`, 30 bytes with its separators) no longer fit: `Info_SetValueForStarKey` removes the key it writes and
saves nothing when the result does not fit. TS re-derives the team at every spawn from that key, found none, gave the player the team with
the fewest players (often Spectator) and ts_matchmode's drift check then sent jointeam, which kills a living player: the owner's "silent
deaths" (STRATEGY_FIX_LOG #26/#28). The other half of the cure, in its own change, is client.dll packing its one-flag keys into one.

Audit of every place a whole userinfo is held or copied at the new size (the patched chain's final tree):
- Server: `sv_client_t.userinfo` [H9_MAX_USERINFO]; `SV_FullClientUpdate`'s `info[H9_MAX_USERINFO]` copy, then `Info_RemovePrefixedKeys`
  and, when still >= `MAX_INFO_STRING`, `SV_UserinfoForOthers` cuts it to 255 for the other players (unchanged): every client, a stock
  one too, still gets at most what its `player_info_t.userinfo[256]` keeps, so the 320-byte message buffers in `SV_DropClient`'s
  notification and `SV_UpdateUserInfo` (`MAX_INFO_STRING + 64`) still hold it. The connect packet's `userinfo[MAX_INFO_STRING]`
  (`SV_ConnectClient`, refused above 255) and `SV_FakeConnect`'s bots stay at 256: a stock client's path is unchanged. `SV_SetInfo_f`,
  `SV_UserinfoChanged` and `pfnSetClientKeyValue` write with `sizeof( cl->userinfo )`. `pfnSetValueForKey` writes only localinfo and
  serverinfo. `pfnGetInfoKeyBuffer` hands the game the pointer; reTS, Metamod-R, RCBot, msscript and AMX Mod X read single values from it
  (`pfnInfoKeyValue`, at most 127 characters) and none copies the whole buffer into a fixed array (searched). `SV_UpdateUserInfo`'s room
  check counts `strlen( cl->userinfo ) + 32`, which only waits a frame sooner. Nothing is saved to a savegame or a demo from it.
- Common: every `Info_*` function works key by key with `MAX_KV_SIZE` (128) buffers and takes the buffer's size from its caller;
  `Info_SetValueForStarKey`'s `new[1024]` holds one pair. `Info_WriteVars` (config.cfg) works per pair.
- Client: `cls.userinfo` [H9_MAX_USERINFO]; `cl_h9_late`, `cl_h9_fullinfo` and `CL_H9SendLateUserinfo`'s copy are H9_MAX_USERINFO;
  the connect packets (`cl_h9_packetinfo`, the GoldSrc 48 one included) stay at `MAX_INFO_STRING`. `cvar.c`, `cl_presence.c`,
  `cl_travel.c`, `cl_h9link.c`, `cl_h9listen.c`, `cl_game.c`'s `pfnSetValueForKey` write with H9_MAX_USERINFO / `sizeof( cls.userinfo )`.
  `UI_UpdateUserinfo` copies 255 into the menu's `player_info_t` and reads its keys from `cls.userinfo` (unchanged). The players' own
  `cl.players[].userinfo` stays 256 (filled from the server's cut message).
Old and new together: an old server (512) with a new client: the late keys that do not fit are refused key by key, as a stock server
does. A new server with an old client: nothing changes for it. Memory: 512 bytes more per client slot (64 KB at 128 slots).

Verified: h9chain regen 45 and regen 64, PROOF pass (every link still applies plain, no shadow, residual 125 as before).

### 2026-12-21 -- engine-h9-farcull.patch (the view distance folded in) and mainui-h9-viewdist.patch (new)

What changed: the perf engineer's view-distance work (written as a new link, engine-h9-viewdist.patch) is folded into
engine-h9-farcull.patch (#100, ref/gl only, ref_gl.dll), because as a separate link it changed lines farcull owns
(gl_backend.c, gl_local.h) and farcull would stop reverse-checking. `h9chain fold 102 --into 100`: every link applies plain, the
final engine tree is unchanged (5972710d077a either way), and no link is shadowed that was not already (the shadowed set is a
subset of the 39 of the baseline). mainui-h9-viewdist.patch is a new link at the end of the mainui list (#102, menu.dll).
- The view distance. The server's is the far clip the renderer already had, 1.73 x sv_zmax (a map's MaxRange, or Strategy's
  st_viewdist, ts_strategy.amxx); the player's own cl_h9_viewdist (client.dll item 340) can only shorten it. client.dll pulls the
  frame's fog in to end there and gives such a fog as TriFog's new kind 3 (`gl_triapi.c`): drawn whatever gl_fog says (as 2 is),
  with the sky in it (as 1 is), so what the renderer leaves out past the fog's end is all fog. `R_FogAllowed` takes kind 2 and 3.
  An engine without this link takes 3 as 1.
- `gl_rmain.c` `R_H9FogCullDist`, `R_H9FogCullBox` (new), `gl_rsurf.c` `R_RecursiveWorldNode`, `gl_studio.c`
  `R_StudioFarCulled`: a world node, a world face or a model that lies wholly deeper along the view than a linear fog's end
  (players and creatures 1.75 times it, the fade engine-h9-fogplayers.patch gives them) is not drawn, in both renderers and in
  the water's mirror. Only when the sky is in the fog too (kinds 1 and 3), so what shows through is all fog; never with the
  water's or the server's exponential fog, nor from the overview. GL's linear fog goes by the eye's depth or by the distance,
  never less, so the test by depth along the view loses no pixel. `h9_r_fogcull` (1; 2 also prints what decides it once a
  second; 0 off).
- `gl_triapi.c` `TriFog`: the fog it turns on or off is `glState.isFogEnabled` from then on (it was read once a view, before
  client.dll gave its fog, so `R_AllowFog( false )` could not take the fog off an additive sprite drawn after a mid-frame TriFog:
  the far-view "black boxes" round muzzle flashes, #13).
- `gl_studio.c` `R_StudioFarCulled`: a model that is not a player or a creature is not drawn when its bounding sphere's radius
  would cover fewer than `h9_r_studio_minpx` (2) pixels: a sandbag line 13,000 units off, a dropped gun, a shell, a gib.
- `gl_newrender.c`: `h9_nr_shadow_dist` (6144): a lamp whose reach ends farther than that from the eye casts no shadow map
  (its light stays); on an open map every lamp in sight had one, redrawn whenever a model was in its reach. Each lamp's world
  triangles are found once and kept (`nrsh_wtri`), instead of a look through every face of the map each time its map is drawn.
- `gl_backend.c`: `h9_r_speedslog 2` also lists the models that drew the most triangles over the second.
- `mainui`: Video options has a View distance slider under the test picture (cl_h9_viewdist: 2,048 at the left to 62,000; its
  right end 0, as far as the server lets you); the test picture is a little smaller, the same shape.

Verified: h9chain check --all, against the baseline without the change: the new findings are RESIDUAL (the dev mirror is not
rebuilt yet) and NOT_IN_DEV for the new mainui link, both expected. ref_gl.dll and menu.dll built with waf (release, msvc) from the
chain's materialized tree; client.dll item 340 and ts_strategy's st_viewdist with them; viewdist_test all passed.


### 2026-12-21 -- the build keeps to the chain: xash.bat resets the tree to the pin first, and diffs each DLL against the pin

The engine build of 07:39 left the chain applied in xash3d-fwgs's working tree (124 files, plus mainui, freevgui and
library_suffix). After the farcull fold above, that tree no longer matched any link: farcull neither reverse-checked nor
applied, so the next xash.bat stopped there. Forty links are edited again by later links (h9chain class SHADOW), so an already
patched tree can never be re-checked link by link; only a tree at the pin applies every link.

- The tree was checked before it was reset: it was byte for byte the chain as it stood before the farcull fold (pristine
  e8d773ea and the 101 links of that xash.bat, replayed with :patch's own steps). Nothing in it was outside the chain. It was then
  put back to the pinned commits.
- `xash3d-h9-patches\pristine.ps1` (new), run by xash.bat before the first link unless H9_SKIP_PATCH_VERIFY=1: a tree (or one of
  the three patched submodules) with changes is saved first under `stage\worktree-backup\<time>\` (`<repo>.diff` from
  `git diff --binary`, its new files under `<repo>.new\`, `<repo>.status.txt`), then checked out and cleaned (ignored files,
  the build output, stay). A submodule not at the commit the engine records is never moved: the script stops and says so.
  H9_SKIP_PATCH_VERIFY=1 still builds a tree edited in place as it stands.
- xash.bat diffs each DLL's `.patch` against PIN, the superproject's xash3d-fwgs gitlink (e8d773ea), not origin/master. A fetch
  had moved origin/master to f31b8c3b, so xash.dll.patch's diff of 07:39 carried upstream's later changes reversed (the PS4
  port deleted, and so on) and did not replay on the pin.
- H9XASH `xash.dll.patch`, `ref_gl.dll.patch` and `menu.dll.patch` gained a block re-taken from the chain's tree (pristine e8d773ea
  and all 102 links): xash.dll's against the pin; ref_gl.dll's and menu.dll's because their diffs were the builds before the
  view distance (the DLLs themselves were built from it: ref_gl.dll has h9_r_fogcull, h9_r_studio_minpx, h9_nr_shadow_dist).
- `tools\h9chain\chain.config.json`: repo_root and dev_root are this checkout and its submodule (they named D:\ folders that are
  gone, so every run stopped at ENVIRONMENT), and work goes to `xash3d-h9-patches\stage\h9chain` (ignored).

Verified: all 102 links of xash.bat apply, in order, to pristine e8d773ea and its three submodules with :patch's own steps (no
link skipped as in place, none by --3way). Each of the five DLL .patch files (xash, ref_gl, menu, vgui, filesystem_stdio) applies
with plain `git apply` to the pin and gives the chain's files exactly (vgui and filesystem_stdio already did). pristine.ps1 on a
copy of the chain's tree: 125 + 26 + 6 + 4 entries saved and reset, all four clean, a second run reports pristine, and the
backup put back gives the chain's tree again; run through xash.bat's own lines in cmd. `tools\chain.cmd check --all --no-dev`:
102 links, no CHAIN or REJECT; SHADOW (40) and DRIFT (14) as before.

### 2026-12-21 -- engine-h9-farcull.patch: h9_r_studio_minpx 8 (was 2), and not saved

What changed: one line of `gl_opengl.c` in #100: `h9_r_studio_minpx` defaults to 8 and loses FCVAR_ARCHIVE (a config.cfg that
kept the old default, as the owner's did, would otherwise hold every player at 2 for ever). Regenerated with `chain regen 100`
from its post tree: PROOF pass (every link applies plain, no new shadow, residual 125 as before).

Why: queue item 4c, the new renderer's far epoly. Measured on h9_st_rustwater (listen server + capture client, 1920x1080,
r_speeds, fixed cameras; scratchpad opus\vd\results-lodsweep.json and shots-lodsweep): new renderer, MSR spawn looking north
200,509 -> 140,205 epoly, 142 -> 68 models, 30.1 -> 35.2 fps; INS spawn looking south 204,371 -> 129,447 epoly, 30.9 -> 37.0 fps;
the middle 105,668 -> 90,209 epoly, 55.9 -> 60.3 fps; the old renderer 52.7 -> 71.4 fps at the MSR spawn. Players and creatures are
never left out; the pictures of 2 and 8 show no missing building, vehicle or soldier. The other knobs tried gave nothing reliable:
h9_nr_model_dist 2048 and h9_nr_shadow_dist 3072 (within noise, epoly up or flat).

### 2026-12-21 -- mainui-h9-viewdist.patch: the slider's floor 4096, and its hint (viewdistance_maps.ini)

What changed: #102, `menus/VideoOptions.cpp`: the View distance slider's left end is 4,096 (was 2,048), the floor client.dll now
clamps a player's own distance to; its status line says it applies on large maps listed in viewdistance_maps.ini and never farther
than the server allows. The slider stays enabled everywhere (owner, 2026-12-21). Regenerated with `chain regen 102`: PROOF pass
(every link applies plain, no shadow, residual as before). menu.dll built with waf from a scratch tree materialized from the chain;
the submodule untouched.

Why: the owner's "add a viewdistance_maps.ini file ... and then the options in the main menu settings lets them tweak it, regardless if
map youre on or not supports it". The rule that decides is client.dll's (item 340: ts/viewdistance_maps.ini, h9vd::MapListed,
tested in reTS\cl_dll\tests\viewdist_test.cpp); the engine is unchanged.

### 2026-12-21 -- engine-h9-consolemenu.patch and mainui-h9-webupdate.patch (new)

What changed: `V_RenderView` returned while `UI_IsVisible()`, which stays true when the console is opened over the pause menu, and
`UI_UpdateMenu` draws no menu while the console has the keyboard. Now the world is drawn whenever the console has the keyboard. The white
boxes at the left were the rows of a server menu: see-through fills added onto a frame nobody cleared. The second patch compiles
Options' Update row out of the browser build.

Why: seen in the web client on 2026-12-21, while the menu's smear was checked (that one was the page's, client.js).

Verified: the whole chain applies clean from the pin (tools\webclient-tree.mjs, 104 patches), the submodule untouched. The code of the
first patch is shared, so the desktop has the same fault by reading; the desktop has not been built or run with it.
In the browser (local package and server, Edge, 2026-12-22): the console over the main menu, over the join screen and its file list, over the
pause menu, and in the main menu after a game: full picture each time, no old frame, no white boxes, the menu or the game as before once it
is closed; Options has no Update row. Not seen: other browsers, the live site signed in.

### 2026-12-22 -- engine-h9-farcull.patch: no dark box behind see-through things over the sky (#29); far models with fewer triangles, off

What changed (#100, ref/gl only): `R_NewRenderSeeThrough`, `...Begin` and `...End` (gl_newrender.c): what is blended over the scene
keeps the sky's mark (alpha 0), so the last pass no longer grades the sky inside the quad of a blast, a puff, a beam, a particle or a
client triangle; called from gl_sprite.c, gl_triapi.c, gl_rpart.c, gl_rmain.c (beams, added-light brushes and models) and gl_studio.c
(a mesh of added light, the view model's too). An additive sprite sent as a blended one (TE_SPRITE_SPRAY, TE_SMOKE) is added.
gl_h9lod.c/.h new: `h9_r_studio_lodpx` draws a far model from a coarser copy whose corners moved no farther than so many pixels;
0, off, until its measurements are in. Regenerated with `chain regen 100 --from`: PROOF pass (every link applies plain, no link
shadowed, residual 0). ref_gl.dll built with waf from the chain's tree; the submodule untouched.

Seen in the game (2026-12-22, h9_st_rustwater, one camera under an overcast sky, thirteen kinds of see-through thing each alone against it,
before with the DLL that was installed and after with this one, h9_newrenderer 1 and 0): before, the sky inside the quad of an additive
sprite was 8 of 255 darker than beside it, with a straight edge (79 67 62 beside, 71 59 54 inside); after, it is the same as with the old
renderer to a tenth (81 69 64, the sprite's own black is not quite black). The same for the glow, the puffs of smoke, blood, beams and
beam rings; the tank's cannon and pintle MG in snow, a blast in a sandstorm: no edge. h9_r_studio_lodpx was 0 throughout.

### 2026-12-22 -- engine-h9-farcull.patch: no dark square round a glowing skin against the sky (#29, second part)

What changed (#100, ref/gl/gl_fbo.c): `GL_ComposeGlow` puts the blurred halo of glowing skins over the scene with the alpha channel closed.
The blur's own alpha lay in a wide square round every pair of glowing eyes, and the last pass of h9_newrenderer 1 took the sky in it for
the world's. Regenerated with `chain regen 100 --from`; every link applies plain; ref_gl.dll built from the chain's tree, the submodule
untouched.

Seen in the game (2026-12-22): ts_lobby and alexandria_msr_b5, h9_newrenderer 1, a soldier with glowing eyes before a wall, glass and
water: the halo shows, no square. The view against Rustwater's sky was covered by a window in that run and is taken again.

### 2026-12-22 -- engine-h9-tlsverify.patch, mbedtls-h9-emptyaki.patch and mainui-h9-tlsreason.patch (new)

What changed: see rows 97 to 99. mbedTLS is a fifth repository of the chain, two folders deep (`3rdparty/mbedtls/mbedtls`), so
`pristine.ps1`, `tools\h9chain` and `:dllpatch` for xash.dll know it now.

Why: on a PC whose Avast scans HTTPS the game could not reach havoc9.org although h9_cacerts.ps1 had put Avast's root in the list.
The root has an empty authority key identifier, which RFC 5280 (4.2.1.1) allows and OpenSSL takes; mbedTLS 4.1.0 read past its end
and left the root out, with nothing but a developer message.

Verified offline (2026-12-22): Avast's own root and its certificate for havoc9.org, checked with the engine's mbedTLS and config:
refused before, accepted after; a root made for the test with the same empty field: the same. The engine's net_http_tls.c against a
local TLS server, over pipes: good list connects; missing, empty, broken and cut-off list, unknown signer, expired certificate and
another site's name are refused, the server got no request. `http_tls_insecure 1` still connects. The chain applies clean from the
pin (tools\webclient-tree.mjs, 107 patches), the submodule untouched.

### 2026-12-22 -- engine-h9-farcull.patch, mainui-h9-viewdist.patch; engine-h9-menupreview.patch and engine-h9-goggles.patch (new)

What changed: h9_r_studio_lodpx is 1 by default (it was 0). Under TriFog's kind 3 (the view distance) `R_AllowFog( false )` keeps the fog
in black instead of taking it off, so additive sprites, beams and triangles fade with the haze; every other fog is as it was. Video
options' View distance slider stands under Brightness with the rows closer, Auto scale HUD under the test picture, and its hint alone on
a line below all options. For the two new patches see rows 100 and 101.

Why: far models were the bulk of a large map's polygons; a zone's ring shone white through the nearest haze; the slider's hint was drawn
over Texture filtering; the 3D preview blacked out the menu; the Recon's mask was a mirror in the new renderer.

### 2026-12-22 -- engine-h9-banid.patch: a ban by id holds (new)

What changed: see row 105.

Why: a ban by id never held. The id a plugin passes begins with ID_, which banid did not take off; the ban comes a frame after the kick,
when the player is gone ("no such player"); #<user id>, which the ban menu sends, was answered with "not supported"; removeid ID_... compared
the whole text and lifted nothing; and a ban written by writeid was never read again, because the engine does not run banned.cfg, and
running it would not have helped: banid refused an id that was not on the server.

A change for every server: amx_ban, amx_addban and the ban menu now keep the player out, through map changes and, when permanent,
through restarts. A temporary ban is not written and ends with the server, as before. An old banned.cfg counts from the first start with this
engine: each line "banid 0 <whole id>" is a ban again; lines with any other id (STEAM_..., a part of an id) do nothing, as before, and are
counted in the console. A ban by a whole id (28 characters or more) holds for every connection with that id, also when several have it at
the same time, and all of them are named as banned; only a shorter piece that fits two players is refused. listip.cfg (bans by address) is still not read by the engine after a restart; nothing about it was changed.

### 2026-12-22 -- engine-h9-outs.patch: a plugin can tell a kick from somebody who left (new)

What changed: see row 102. It stands after engine-h9-banid.patch in the chain.

Why: a browser player in a friend's own game must not come straight back after a kick or a ban, and a plugin could not tell a kick from
somebody who left.

### 2026-12-22 -- engine-h9-webmotd.patch: no splash page from a friend's own game in the browser (new)

What changed: see row 103.

### 2026-12-22 -- engine-h9-farcull.patch: no ghost of the last picture in the sky past the haze

What changed: `R_DrawWorld` (ref/gl/gl_rsurf.c) draws the whole sky box while faces behind a fog are left out (`r_h9_fogcull`), by the new
`R_WholeSkyBox` (ref/gl/gl_warp.c, gl_local.h). Without such a fog nothing changed.

Why: the sky is drawn only where the world has sky faces in view. Those past the haze's end were left out with the rest of the world, nothing
else drew there, and the colour buffer is not cleared: a band of old hills and soldiers stood under a clear sky once the View distance
slider was moved.

Verified: h9chain: every link applies plain. In the game on h9_st_rustwater (2026-12-22, 1920x1080, both renderers): clear, overcast, rain and sandstorm, with cl_h9_viewdist 4096, 20480 and 0, the
view turned from the left and from the right to the same spot, and a picture in the middle of turning: no trace of an earlier picture in the sky. The slider
moved with the arrow keys in a running game writes the cvar (0 at the right end). Not seen: a night sky (this map has none).

### 2026-12-22 -- engine-h9-nrbatch.patch: models in whole meshes in the new renderer (new, off by default)

What changed: see row 104. `gl_nruniform.c` keeps what each of the new renderer's shader programs was last told and leaves a repeat out;
`R_NewRenderStudioMeshes` draws a model's meshes with one state for all that share it. With `h9_nr_batch 0` every call goes out as before.

Why: at a base with many soldiers and vehicles the new renderer spends its time in the driver, in thousands of small calls.

Verified: h9chain's tree plus this patch is, file for file, what was built with waf without an error (then with 1 as the default). NOT verified:
that every picture is the same with 1; that is why it is off. The ref_gl.dll in H9XASH does not hold it: the next build of it will.

### 2026-12-22 -- mainui-h9-menuhelm.patch: the website's helmet, name and smoke in the main menu (new)

What changed: see row 106. `CMenuH9Logo` is the menu's first item, so everything else is drawn over it. The smoke is the website's own
(assets/smoke.js, the same formula, numbers and random table): worked out 30 times a second on a grid of 112 rows, a few rows in each frame, and
handed to the renderer as one picture (`#h9_menu_smoke.tga`, the way the colour picker does it), drawn with `PIC_DrawAdditive`. The mouse pushes
it aside and leaves a swirl that closes again within 2.8 seconds. The eyes: the lenses' colour, their bright spots, and then the helmet, which has holes for them. All of it goes by the
clock, not by the frame, and no engine function is new. The small helmet beside the build's number stays.
`ui_menu_logo` and `ui_menu_smoke` are saved, 1 by default; the browser build starts with the smoke off.
A picture that is missing leaves its part out.

Later the same day: the smoke three times as strong as the website's (`SMOKE_GAIN`), because the menu's film is brighter and busier than the
website's page and the owner did not see it; the eyes' violet light as before. `ui_menu_smoke_strength` (saved, 1, from 0 to 4) scales both.

And then, asked for by the owner: the smoke comes from all sides. The website's drifts one way, up and to the right, and its large clouds can
leave a side bare for a long time. Now it drifts inwards from the left, the right, the top and the bottom, each at its own changing pace
(`DriftIn`), in two layers that take turns every 5 seconds, and `SmokeEven` holds the amount in each of 12 parts of the screen near the right
one, which rises and falls slowly and at different times. The clouds' own formula, the strength, the eyes' light and the mouse's swirl are unchanged.

Why: asked for by the owner, after the header of havoc9.org.

Verified: h9chain: the link applies plain. In the game's menu (2026-12-22, own folder): the old renderer at 1920x1080 and the new one at 1024x768
and 640x480, the smoke and the logo each switched off, Video options with both boxes, a start without the helmet's pictures and one without any:
no crash, the menu goes without. The smoke beside the website's, out of the game and before it was made stronger: the same clouds, swirl and brightness (red 4.0 to 3.8 of 255 on
average, 16 at most in both), 0.4 to 0.8 ms of CPU a frame at 60 frames a second. NOT verified yet: the mouse's push and the frame time in the
game itself, the menu over a running game (left out by code), and the browser build.
The smoke from all sides: out of the game, over 60 seconds, the four quarters have 13.2, 12.4, 13.3 and 13.9 of 255 on average (before: 17.1, 12.0,
9.4 and 11.9), at the worst moment one has 2.3 times as much as another (before: 11.7), 1.3 ms of CPU a frame at 60 frames a second (before: 0.7).
Started once in the menu with the new renderer at 1920x1080, exit 0. Not tried: the frame time in the game.

### 2026-12-22 -- engine-h9-worldbatch.patch: the world in batches without gl_vbo (new)

What changed: see row 107. The same corners, coordinates, order and triangles (the polygon's own fan) as `DrawGLPoly` and `DrawGLPolyChain` sent one by
one now lie in a buffer made once a map, and `glDrawElements` takes all that share a texture. Water, conveyors, tiled faces, brush entities, dynamic
lightmaps and decals stay on the old path, at their place in the order. Not with `gl_vbo 1`, `-glcore`, GLES or the browser build.

Why: measured on h9_st_rustwater at a base with 38 bots (2026-12-22): the world took 31 of a frame's 82 ms, all of it in 54,000 calls for 25,000
faces, each drawn once for its texture and once for its lightmap.

Verified: h9chain: the link applies plain, and its tree is what was built with waf without an error. NOT verified when this was written: the picture
beside the old one and the time it saves. Both come with the next start.

### 2026-12-22 -- engine-h9-worldbatch.patch and engine-h9-nrbatch.patch: in the shipped ref_gl.dll, both on by default

What changed: `h9_nr_batch` is 1 by default (one number in the patch; its help text still says "not yet tried enough"). `h9_world_batch` stays 1.

Measured in one start of h9_st_rustwater at the base with 38 bots, 1280x720 (2026-12-22): with both off 74.9 ms a frame, with the world alone 70.4
(the soldiers' sight in RCBot was off in that part too, which costs 3 ms), with both 56.0. The world went from 54,588 calls and 32.6 ms to 4,017 calls
and 24.0 ms, a part of a player from 416 calls to 8, all models from 18.4 ms to 10.8.

Verified: pictures one after the other from one place with 0/0, 0/0, 1/0, 0/1 and 1/1. The scene moved, so they are not equal as a whole. What stands
still (floor, building, hills, the gun) differs between old and new no more than between two old ones. The players look the same by eye. The floor
has two looks between which it changes, also with both off and in older runs: not from these patches.
NOT verified: a picture of a moving model pixel for pixel.

### 2026-12-22 -- engine-h9-nrorder.patch: the new renderer's order of the map's faces, once a map (new)

What changed: see row 108. `NR_SortChain` sorted each texture's faces in every frame, and each face was asked again for its lightmap page, seam, probe,
lamps and shadow lamps. Now each face has its place in that order from the start (texture, then `NR_SurfOrder`, then the group that shares a pick of
shadow lamps), what the list needs of it lies side by side in the memory, and a face with the same state as the one before it only adds its
triangles. The faces, their state and the depth test are the same. Brush entities and ships go the old way.

Why: with the world in batches (engine-h9-worldbatch.patch) the world still takes 24 ms of a frame's 56 at a base with 38 bots, 25,414 faces, in only
4,000 calls: the rest is work of the processor.

Verified: h9chain: the link applies plain; built with waf without an error. In one start on h9_st_rustwater, the scene paused, 38 bots at the base:
`h9_nr_order` 0 43.3 ms a frame, 1 39.1 ms; the two pictures differ in 5 pixels, by 3 of 255 at most.

### 2026-12-22 -- engine-h9-nrpick.patch: the lamps that can shade a part of the map, once a map (new)

What changed: see row 109. Every frame `NR_ShGridBuild` put the frame's shadow lamps into a grid of cells of 256 units, and `NR_SetFaceShadows` walked
up to 64 cells for every group of faces in view to find the strongest eight. Now a group, a seam or a face of no group keeps the list of all lamps whose
reach meets its box, the strongest first, from the first time it is seen; the frame's pick runs down that list and takes those with a map. The grid is
made only when a brush entity or a ship asks for it.

One difference on purpose: the grid holds 65,536 entries and dropped every lamp after that without a word. h9_st_rustwater's 102 lamps need 108,848 if all
have a map, so a lamp's shadow could be missing on a face and come back with the next look. The lists drop none. Two lamps of exactly the same strength at
a face may stand in another order than before; it matters only where a face has more than eight.

Why: with `h9_nr_order` 1 this pass still takes 8.2 of the world's 17.3 ms at a base with 38 bots.

Verified: h9chain: the link applies plain; built with waf without an error. In one start on h9_st_rustwater, the scene paused, 38 bots at the base:
`h9_nr_pick` 0 38.9 ms a frame, 1 32.0 ms; the two pictures differ no more than two pictures of the same setting do.

### 2026-12-22 -- engine-h9-corners.patch: every corner of a model once (new)

What changed: see row 110. A mesh comes as strips and fans, and a corner stands in each of them again: hel_assault.mdl names 8,640 for its 2,880
triangles, of which 3,179 differ. Each was given its light, place and texture coordinates, copied, copied again by the driver, and all of it a second time
for `h9_newrenderer`. Now a mesh keeps the list of its different corners (vertex, normal, s, t) and its triangles from the first time it is drawn, and a
frame works through the list. The triangles, their order and the order of their corners are the strips' own. A model that is freed takes its lists with it
(`R_StudioLodForget`). Glow shells keep the old way. Also: without a dynamic light at the model the place of each vertex to the lights is not worked out.

Why: the models' meshes take 19 of a frame's 61 ms at a base with 38 bots.

Verified: h9chain: the link applies plain; built with waf without an error. `Corners_Make` as a DLL over 500 models of the game: 2,374 meshes, 1,204,066
triangles, all the same as from the strips; 1,409,082 corners in place of 2,936,724. In one start on h9_st_rustwater, the scene paused, 38 bots at the
base: `h9_studio_corners` 0 34.0 ms a frame, 1 32.0 ms; the two pictures differ no more than two pictures of the same setting do.

### 2026-12-22 -- engine-h9-worldflat.patch: the world's faces read once (new)

What changed: see row 111. A frame asked each face in view for its surface, plane, box, texture, lightmap page and polygon, each in another place of the
memory, and did so in the walk down the tree, for the textures, for the lightmaps and for `h9_newrenderer`'s pass. Now the walk reads one record of 44
bytes a face, by the face's number, and notes a bit for each face in view, by its place in the order that is worked out once a map (`h9_nr_order`'s, or the
texture and the lightmap page without the new renderer). The passes run down the bits and read a second short record. What is culled, and how, is
`R_CullSurface`'s and the fog's rule as before. Old and unchanged is the way of every face that needs more: water, sky, tiled, conveyor, animated, or
near a dynamic light in this frame. A face with a light style that changes, with a decal, a detail or a glow texture is asked for that only.
The faces of one texture come in the order of the list, no longer in that of the walk; the depth test decides as before.

Why: with `h9_nr_pick` 1 the world still takes 16 of a frame's 46 ms at a base with 38 bots, for 26,427 faces.

Verified: h9chain: the link applies plain; built with waf without an error. NOT verified when this was written: the picture and the time it saves. Both
come with the next start.

### 2026-12-22 -- engine-h9-studiocache.patch: the hit boxes of a whole crowd are kept (new, xash.dll)

What changed: see row 112. Every trace that passes the box of a player, bot or soldier asks `Mod_HullForStudio` for his hit boxes, which means working out
all his bones. The engine keeps answers, but only 128 boxes, about six players, and drops them all when one more comes. With 38 players at a place nothing
was ever found again. Now 512 models and 8,192 boxes are kept, the oldest go first. An answer is used again only for the same model (and the same file in
the memory), sequence, frame, angles, place, size, controllers, blending and shield, and nothing else goes into the engine's own bones. A game library with
bones of its own (`Server_GetBlendingInterface`; ours has none) keeps the old store. Emptied at a map change as before. Server and client use the same one.

One difference on purpose: the old store did not look at the shield (`v.gamestate` 1), so a man who had just raised or lowered it could be answered with
the boxes from before.

Verified: h9chain: the link applies plain, `engine-h9-mods.patch` of the branch browse-content applies on top; xash.dll built with waf without an error.
`tests/studiocache/test_studiocache.py` runs mod_studio.c itself as a library over the game's 1,346 models with hit boxes (78,505 sequences): 1,020,000
questions about 6 to 3,000 men who move, turn, change model, sequence, frame, controllers, blending and shield, each compared with the boxes worked out
anew: all the same. A look at one of 38 men who stand: 1.06 microseconds before, 0.05 now. NOT verified: in a game. The xash.dll in H9XASH is not
built with it yet.

### 2026-12-22 -- engine-h9-mods.patch: mods in folders of their own (new)

What changed: see row 113. `docs/MODS_BRIDGE.txt`, section 7, has the folders and the files a mod may hold.
The list `ts_mods/mods.lst` says which mods are on and in what order; what is changed counts from the next start.
A start with mods writes `ts_mods/starting.txt` and removes it after 60 drawn frames: found again at the next start, the mods stay
out of that one and the menu says why. A mod with a config is left out whole because the engine runs `ts.rc` and `userconfig.cfg` from whatever
folder has them. Removing takes a mod's number and nothing else, deletes only `ts_mods/<number>/`, does not follow links and does not touch
`ts_mods/local/`; a mod in use goes at the next start. The same routine is for Uninstall and for mods havoc9.org has taken down.
`h9_mod` lists what it finds into `ts_mods/shown.txt`, which the menu reads.
`terms_seen.ini` holds the version of the mods pages' terms that the site has stored the account's Yes to (`H9Mods_Terms`, `H9Mods_SetTerms`;
the message that calls them comes with the window).

Why: asked for by the owner: a mod browser that does not put files into the game's folder and can take a mod out whole.

Verified: `h9_mods.c` out of the game, as a DLL in a test: 66 cases, no fault (order and flags, the marker, `-nomods`, 21 kinds of forbidden files
and names, a link inside a mod, as the mod's folder, as `local` and as `ts_mods` itself, removing a mod in use, read-only files, names that lead out,
Uninstall all with and without the hand-made ones, going back a release, a damaged record, `terms_seen.ini` missing and broken).
A folder given to the engine with the same flags, once in the game: its file wins over `ts/`, a DLL in it is not loaded. `xash.dll` compiles.
NOT tried yet: a start of the game with this patch. Not in the shipped xash.dll.

### 2026-12-22 -- mainui-h9-mods.patch: Browse Content in place of Change game (new)

**What it does.** The main menu's Change game is called Browse Content where the engine has `h9_mod` and the game is
`ts`. The page (`menu_customgame`, as before) has three tabs. Full conversions is the old page whole: the sortable table
with the running game picked, Activate with its question, Visit web site, Done, and the keys d, a and v. Installed draws
`ts_mods/shown.txt`, which `h9_mod list` writes, and does everything by `h9_mod` commands, so the menu itself never
touches a file. Browse says that the list is not open yet; the window for it comes with a later patch.

**Installed.** A click on a row picks the mod, a click on its box or Enter turns it on or off, Del asks to uninstall it.
Move up and Move down set who wins when two mods hold the same file. Uninstall asks with the size; one in use is marked
and goes at the next start. Mods put in by hand have no Uninstall, only a line that says where their folder is. Uninstall
all asks once with number and size, and takes the ones put in by hand only with a tick of its own. The bottom line
counts the changes that wait for a start, and Restart now starts the game again (asking first in a running game). When a
start with mods did not reach the menu, the page opens on Installed and says so.

**Also.** Change game's table had no first direction for its sorting (`CMenuModListModel::m_bAscend` was never set), so
it could come up from Z to A. It starts at A now.

**Tried** with this menu's own code in one DLL that paints into a picture instead of a screen: every button, the
dialogs, 640 x 480 to 2560 x 1080, 0, 4 and 20 mods, together with the real `h9_mods.c`. Not tried in a game yet.

### 2026-12-22 -- engine-h9-mods.patch, mainui-h9-mods.patch and h9webview.dll (API 5): the mods page in the menu

**What it does.** The Browse tab shows https://havoc9.org/mods/ inside the menu, signed in as the account this game is linked
to, and the page can ask the game to turn a mod on or off or to uninstall one (docs/MODS_BRIDGE.txt). Installing came
after this, see the next entry. While the site's part is closed the tab says that the
list is not open yet.

**h9webview.dll.** `H9WV_OpenMods` opens the view for those pages and no others: the address is in the DLL, the ticket goes
into the body of one POST, and a link elsewhere is reported (the player's own browser opens it, only after a click). Web
messages are on for this view alone, from a document of those pages in the top frame, up to 256 characters. It has a private
session of its own, and its cookies are deleted when it opens and when it closes. `H9WV_Open`, the splash's way, has the same
rules as before. The engine and h9webview.dll must be built together (xash.bat does).
In a test on a hidden desktop the window once showed /forum/ and WebView2 had not asked first: the site's music.js shows other
pages in a frame of the page that holds the music, and only changes the address (history.pushState), which is no navigation.
In the game's window music.js no longer runs. There a frame loads nothing, and the address is looked at whenever it changes
(SourceChanged, ContentLoading): any other than /mods/ ends the view. Compiled, not yet seen at work.

**cl_motd.c.** There is one view, so Browse Content and a splash take turns: opening the tab ends a splash on its way (its
text comes), and a splash or another map closes the page. Its window may take the keys, for the search box; a splash's may not.

**cl_h9browse.c (new).** The ticket (`POST /api/mods/ticket`, with the link's token, which stays in the engine), the messages
and the answers. A message that is not exactly one of the agreement is dropped. Uninstall is asked in the menu, with the name
and size from the game's own record. A page that failed is not opened again by itself.

**Tried** offline: the bridge in a test DLL with stand-ins (50 checks, among them 20000 messages with random faults), the
menu's states in the renderer that paints into a picture, and the 67 checks of `h9_mods.c` again. NOT tried: the window with
a real page, a splash with the new h9webview.dll, and a start of the game. Not in the shipped files.

### 2026-12-22 -- engine-h9-mods.patch and mainui-h9-mods.patch: mods are fetched, updated and taken down

**What it does.** Install and Update, on havoc9.org's page or under Installed, fetch the mod. The game asks the site for the
release, H9XASH-Updater checks who signed it and what is in it, and the menu asks the player: name, version, size, whose
server the files come from, that this server sees his internet address, that HAVOC 9 does not host them, own risk. An older
release says so in its first line. After the Yes the files come from the author's server, with a bar, Stop, and going on later
from where it was. A new mod is on and at the top of the list, from the next start of the game.

**cl_h9modget.c (new, Windows: the account link is Windows' own).** The engine asks the site and starts the updater hidden
(`--mods check`, `install`, `removed`; tools/updater/h9mods.py with DeltaPatcher's client); they talk through files in
`ts_mods/.job/`. No signature is judged in the engine. In the menu, ten seconds after the start and then once an hour, it reads the
list of mods taken down and the newest releases, only when a mod from havoc9.org is installed. A mod on a list with a good
signature is removed through `H9Mods_Remove`, with one line that says which and why; one that is in use goes at the next start.
Updates set to automatic are fetched without a question, never an older release, and stop when a game begins.

**The approval key is not built in yet** (tools/updater/h9mods.py, APPROVAL_KEY), so the updater refuses every mod for now. A
game whose updater is older than this says that the game has to be updated first.

**Also.** Uninstall, Uninstall all and clear_mods take away what an unfinished download has left.

**Tried** offline: engine code in a test DLL with the updater's own code and a stand-in for the site and for the author's
server (44 checks from the page's message to the files on the disk, taken down and gone at the next start), the 51 and 67 checks
of before, and the menu's states in the renderer that paints into a picture. NOT tried: the game, the updater as an exe, the
real site. Not in the shipped files.

### 2026-12-23 -- mainui-h9-mods.patch: the texts of Browse Content break into even lines

**What it does.** `UI_H9TextBox` breaks a text itself (`H9_Lines`): as few lines as fit the box, then the narrowest width that needs no
more of them, so no word is left alone on the last line. A line break in the text is kept. Lines stand up to 1.2 of their height
apart where the box has room, and it returns where it ended, so the texts of the Browse tab follow each other instead of
standing at fixed places. Those texts are shorter.

**Tried** in the renderer that paints into a picture (1920x1080, 1024x768, 640x480: Browse, Installed, the empty list, the note, the
questions before an install) and in the game at 1280x720 in a test folder. In the shipped menu.dll.

### 2026-12-23 -- engine-h9-modcfg.patch: map configs in mods (new)

**What it does.** `mapconfigs/<map>.cfg` is on the list of what a mod may hold. The engine runs it by itself when that map starts in a
game this PC hosts (`engine-h9-autoconfig.patch` looks through the normal file search, so it finds the one in a mod). What stands in it is
not looked at: any console command may. A mod with a map config of the game's own name is refused, as with maps. The same rule is in
tools/updater/h9mods.py and h9web/modules/mods/rules.js.

**Tried:** the updater's and the site's tests. NOT tried in a game. In the shipped xash.dll.

### 2026-12-23 -- mainui-h9-smokeall.patch: the smoke on every screen of the menu (new)

**What it does.** The smoke was part of the main menu's helmet and went away on every other screen. `UI_UpdateMenu` now draws it right after
the background, so every screen has it behind its own things. `ui_menu_smoke` and `ui_menu_smoke_strength` work as before; not in a game
that is running, as before.

**NOT tried** in a game. In the shipped menu.dll.

### 2026-12-23 -- engine-h9-modfiles.patch and mainui-h9-modfiles.patch: the files of a mod (new)

**What they do.** Under Installed each mod has a button Files. It shows every file of the mod with its size, and what the release in use has
added (green), changed (orange, old -> new size) and removed (red) against the release before it, as long as that one is still on the disk.
What is not the same comes first. A changed file of the same size is told by the hashes in DeltaPatcher's own notes in each release
(`.deltapatcher/state.json`); without them by the size alone. A mod put in by hand has a plain list. A long list scrolls: wheel, bar, arrows,
Page Up and Down, Home and End. Open folder beside the mod's name opens its folder in the file explorer; it only ever opens a folder. Which HAVOC 9 a mod is made for comes from havoc9.org with the release, through the updater
(`game` in .job/state.txt and in ts_mods/<number>/<release>.txt), and is to show only. The files are read when the button is
pressed, not at the start. The website's mod page and the approval list show the same (havoc9.org/mods/files.js).

**Tried** in the renderer that paints into a picture, with the real h9_mods.c, at 1920x1080 and 1024x768, with 448 files too. NOT tried in a game. In the shipped
xash.dll and menu.dll.

### 2026-12-23 -- engine-h9-worldflat.patch: no map on The Specialists' own maps (fixed)

What was wrong: on ts_dojo and other small maps floors, walls and roofs were missing with `h9_world_flat` 1, on both renderers, from one place and not
from another. `R_BlendLightmaps` is not the world's alone: every brush entity with a lightmap (a door, a lamp, a sliding panel) goes through it as well,
and each took the world's plain faces of the view into its own pass once more. There `wb.active` is off, so nobody began or ended the list. Once it was
full, `WB_Flush` drew it in the middle of the entity and left the vertex arrays on; the next frame's texture pass then took its pointers for set. The list
holds a whole map's corners: soon full on a small map with many such entities, hardly ever on h9_st_rustwater, the one map this was tried on before.

What changed: `R_BlendLightmaps` takes the world's plain faces only in `R_DrawWorld`'s call (`worldflat`: `r_worldflat.active && wb.active`).

Verified in the game, 1280x720, `h9_newrenderer` 1. ts_dojo, one view: 7,350 faces in a frame's lightmap passes before, for 350 in view. The same three
spawn points with `h9_world_flat` 1 against 0: 37, 10 and 4 dB before (two of the three without the map), 31, 42 and 47 dB now; the first pair differs in
the text on the screen and a thing that swings. ts_bikini at three places 37 to 43 dB, ts_awaken at one 44 dB; ts_casa and ts_neobaroque looked at. The
old renderer looked at on ts_dojo. h9chain: every link applies plain. NOT measured: the time it saves. The browser build never had the fault: `WB_Ready` is off there
(`XASH_EMSCRIPTEN`), and with it all of this patch.

### 2026-12-23 -- engine-h9-webidproof.patch (new)

- `engine/client/cl_idproof.c`: the browser build answers the server's question for the player id too, as the Windows game does.
- After `engine-h9-modfiles.patch` in `xash.bat`. The Windows build's code is unchanged by it; the browser build was rebuilt with it.

### 2026-12-23 -- engine-h9-manylights.patch: 32 flashlights at once (new)

- `ref/gl/gl_newrender.c`: the surface shader's flashlight arrays hold 32 instead of 8 (`NR_SPOTS`), and its loop ends at the first empty one, so a view with
  one light costs what it did. What the renderer has no room for it refuses, and client.dll draws the old dot of light for it.
- 32 lights take about 1,180 of the shader's uniform numbers. A driver that has fewer than 1,280 (`GL_MAX_FRAGMENT_UNIFORM_COMPONENTS`) keeps 8, so the
  new renderer still starts there. That case was NOT tried: no such card here.
- The fault this came from, no light for a player past slot 32, was in client.dll (item 376), not here.
- After `mainui-h9-modfiles.patch` in `xash.bat`. The browser build has no new renderer (`XASH_GLES`), so nothing changes there.

Tried in the game on ts_dojo, 1280x720, a server with 128 of 128 players: lights from slots 90, 126, 127 and the player's own in 128; 90 lights at once ran at
about 120 frames a second (GeForce RTX 5060 Ti). No GL errors.

### 2026-12-23 -- engine-h9-hudshade.patch: no diagonal across the panels (new)

- `ref/gl/gl_draw.c`, `R_Set2DMode( true )`: the 2D drawing starts with `GL_SMOOTH`. The model and beam drawing can leave `GL_FLAT` on, and a panel with a
  colour at each corner (the UI v2 slabs, client.dll) was then two triangles in one colour each, a diagonal edge across it.
- After `engine-h9-manylights.patch` in `xash.bat`. The browser build's `gl2_shim` knows `ShadeModel` already, so the line does its work there too.

Tried in the game on ts_dojo, 1280x720, team deathmatch, the scoreboard open: the installed ref_gl.dll shows the diagonal, the new one does not. No GL errors.

### 2026-12-23 -- mainui-h9-letter.patch: the letter of a patch in the main menu's corner (new)

- `menus/Main.cpp`: the corner says `H9XASH 1.75a` when `ts/h9_patch.txt` names a patch of this build (`tools/patch-letter.mjs` writes it). No file, another
  build's letter or anything else there: the build alone, as before. The join gate and the update check do not look at it.
- The chain's last link in `xash.bat`. The browser build shows no build there, so nothing changes in it.

### 2026-12-23 -- engine-h9-winicon.patch: the window's icon in the size Windows asks for (new); engine-h9-presence.patch: a new icon in the exe

- `engine/platform/sdl2/vid_sdl2.c`: on Windows `VID_SetWindowIcon` first looks for the .ico that gameinfo.txt names (`ts/h9_logo.ico`, new) and takes two
  pictures out of it, one in the size of the title bar's icon and one in the size of the taskbar's and Alt+Tab's (`GetSystemMetrics`, so it follows the display's
  scale). Before, one 16 x 16 .tga was stretched to every size. Without the .ico the .tga is used as before (other systems use it always), then the icon of the exe,
  now in both sizes as well.
- The .tga's pixels are freed after SDL has read them. Upstream frees them before, so the icon was read from freed memory.
- `engine-h9-presence.patch`: `game_launch/havoc9.ico` is the new helmet with the glowing eyes, in nine sizes from 16 to 256 (it was one of 32 x 32).
- Nothing changes in the browser build.

### 2026-12-23 -- engine-h9-menuversion.patch (edited): no engine version text anywhere

- `engine/client/console.c` (`Con_DrawVersion`): `cl_h9_menuversion` 0, the default, hides the engine's version line everywhere, not in the main menu alone: it
  still came up for some seconds at the start, after Alt+Tab, and in screenshots. `cl_h9_menuversion 1` draws it in all of these, unless `scr_drawversion` is 0.

### 2026-12-24 -- engine-h9-presence.patch, engine-h9-maptitles.patch (edited): the Duel mode has its name

- `engine/client/cl_presence.c`: the mode "duel" (what `h9_presence.sma` says) and, with no word from the server, a map called `ts_duel_<name>` are
  "Duel" on the Discord card. It said Deathmatch before.
- `engine/common/con_utils.c`: the map list puts `ts_duel_` maps under Duel.
- Nothing changes in the browser build beyond the map list's name.

### 2026-12-24 -- engine-h9-modfolders.patch: ships and other maps in folders (new)

- `engine/common/h9_mods.c`: a mod's `.bsp` and `.txt` may lie in folders inside `maps`, its `.cfg` in folders inside `mapconfigs`. The kind of the file is what
  counts, as in `models` and `sound`. The game refused the whole mod before, so nobody could bring a ship for the sub-BSP system (`maps/ships/<ship>.bsp`, listed in
  `maps/<map>_subbsp.txt`).
- `Mods_ReadNames`: the names of the game's own files are read from the folders below too, so a mod cannot take the place of `maps/ships/cargoship.bsp`.
- The same rule is in tools/updater/h9mods.py, h9web/modules/mods/rules.js and tools/mods_publishing.
- Nothing changes in the browser build.

### 2026-12-25 -- engine-h9-texlimit.patch: big maps have room for their textures (new, issue 69)

What a player saw (issue 69): a big map ended the game with "GL_AllocTexture: MAX_TEXTURES limit exceeds", and had not in 1.74.

- Why: the renderer had 8192 places for textures, and every map, model and sprite shares them. HAVOC 9's own models and sprites take most of a third to more
  than half before the map has any: counted with `texturelist`, 1.74 against 1.75c, ts_casa 3311 and 3436, h9_tsrp_hive 5483 and 5858. The new weapons, tools
  and icons of 1.75 are the difference. `h9_newrenderer 1` makes a normal map for each of the map's textures, so the map's share doubles (the hive: 6439 and 6820),
  and a change of map holds some of both maps for a moment. No texture is left behind by a change of map: ts_casa, the hive, ts_casa again came to 3488.
  With `h9_newrenderer 1` up to 1536 normal maps of earlier maps are kept on purpose, so that going back is quick (4377 the second time); that was so in 1.74.
- `ref/gl/gl_local.h`: `MAX_TEXTURES` is 32768. That is the most the number's narrowest holders can take, `decal_t::texture` and `cl.decal_index` (signed shorts).
  The arrays of that size are `gl_textures`, its hash table, `fullbright_surfaces` and `detail_surfaces`: 9.6 MB more memory. No frame walks them whole.
- `ref/gl/gl_image.c` (`GL_AllocTexture`): when even these are full the game goes on, says so in the console and leaves the texture out (0, drawn with the default one).
  The last 257 places are kept for the lightmaps, which come last. `texturelist` says how many there is room for.
- `ref/gl/gl_rsurf.c` (`GL_LightmapsNeedLarge`): the next limit such a map meets is 256 lightmap pages, "LM_UploadBlock: full". A map whose faces need more than half
  of them at 128 x 128 gets pages of 1024 x 1024, as `r_large_lightmaps 1` gives every map.
- No code of it is for one system alone, so WEB_PARITY.json has no entry for it; the browser build gets the same source with its next build.
- `ref/soft` keeps its own 8192: it is not shipped.

Tried in hidden games (GeForce RTX 5060 Ti, 1280x720), with maps made for it out of ts_casa. 4,904 textures: 1.74 ran it with 8,040 places taken, 1.75c ended with
the error, this one runs it with 8,166, and with `h9_newrenderer 1` with 13,077. 31,104 textures: runs, with models left out and the console's line; those models stay
bare on the next map too, until the game is started again. ts_casa with lightmaps 3.2 times finer: 1.75c ended with "LM_UploadBlock: full", this one has 5 pages.
ts_casa, h9_st_rustwater and h9_tsrp_newbyzantium have the lightmap pages they had.

### 2026-12-25 -- engine-h9-nrsheet.patch, engine-h9-worldlist.patch, engine-h9-hudfills.patch: more frames, the same picture (new)

What changed: see rows 125 to 127.

- nrsheet: `h9_newrenderer`'s pass over the map set each face's lamps, seam, probes and shadow lamps between two draw calls, about 4,000 calls a frame on an open
  Strategy map. Now they lie in a texture, a row for each kind of face, worked out when the map's order is (10 to 27 ms, at the start of a map). Each corner has
  its kind's number, the shader reads the row, the probes are the layers of one cubemap array, and only the shadow lamps that changed are sent. Reading costs
  the card about half a millisecond at 1920 x 1080 (GeForce RTX 5060 Ti), so the sheet is taken from 700 of the old way's draw calls on and until they fall under
  450 (`NR_SHEET_FROM`, `NR_SHEET_UNTIL`); a small map or a room is drawn as before. `h9_nr_sheet 2` takes it always. A card without GLSL 1.30 or cubemap arrays, a
  shader that does not compile, or a map too large for it: the old way, by itself.
- worldlist: the plain faces' triangles were gathered again for each pass (textures, details, lightmaps, the new renderer's). Now once a frame, in one index
  buffer all passes share. For both renderers.
- hudfills: the HUD draws about 1,700 filled rectangles a frame, and each switched the texture off and the blending on and both back. Now the switching back waits for the first call that is
  not another rectangle. **A new entry in `gReffuncs`, `R_FillRenderAPI` or `R_FillTriAPI` that draws or changes the card's settings must go through a `Fills_`
  function too.**
- Each has its cvar, 0 is the way before. `H9XASH/ref_gl.dll` is built with /d1trimfile and /PDBALTPATH, so it holds no folder names of the machine that built it.

Verified, at 1920 x 1080, all three at 0 against all three at 1 in the same scene, with a renderer that also measures (ms a frame):
h9_st_rustwater with bots: 19.4 to 9.4 (the Republic's base), 11.5 to 6.8 (the middle), 19.2 to 9.3 (the Insurrection's base); in snow at 1280 x 720 23.8 to 10.9; a battle that
moves 24.6 to 13.4; with `h9_newrenderer 0` 11.1 to 8.0. h9_tsrp_newbyzantium in the town 60.3 to 36.6. rc_rally01 3.6 to 2.0. h9_mw_asteroid 4.3 to 2.8.
h9_te_neuropolis 9.6 to 8.7 and 11.9 to 9.9. ts_dojo, ts_frigid, ts_neobaroque, xenoncity_final, adv_space_derelict_1: the same within the measurement.
Pictures with the game paused: at most 3 of 255 apart on at most 0.013 % of the pixels where nothing moves by itself (rounding).
In one start, four changes of map and each cvar here and of rows 108 to 111 switched in play: no new OpenGL error.
h9chain: the links apply plain, and each builds.

NOT verified: another make of graphics card; Linux; the browser build (its `gl2_shim` has no cubemap arrays, so nrsheet stays off there; the other two are to be
tried when the browser build is made next).

### 2026-12-25 -- engine-h9-worldlist.patch (again), engine-h9-nrslots.patch (new): maps with many textures

- worldlist: its first version was slower than no list on a map with hundreds of textures (h9_tsrp_newbyzantium: 29.5 ms a frame against 26.9). Two reasons. The
  lightmaps' pass made a draw call of every texture's part of a page: short parts now go together (`WF_GatherPart`). And a map that changes its light
  once after it has loaded sent every face in view to the lightmaps' chains from then on, in every frame, as `h9_world_flat` alone still does: the list
  has a face's lightmap brought up to date once for each change of its light and draws the face with the rest.
- nrslots: `NR_DrawList` ran through all of the map's textures twice for every brush entity. `h9_nr_slots 0`: as before.

Verified, in ms a frame at 1920 x 1080, the lightmaps' and textures' passes of h9_tsrp_newbyzantium together: 4.3 with the first version, 0.95 without the list, 0.25 now.
A whole frame there: all four cvars 0 37.2, all 1 28.9. h9_st_rustwater, the Republic's base: 12.0 without the list, 8.4 with it. Doors and lamps on
h9_tsrp_newbyzantium with nrslots: 8.0 to 5.1 in one run, 2.45 to 2.33 in another (the graphics driver shares its work out differently from start to start).
Pictures with the game paused, on h9_tsrp_newbyzantium, h9_st_rustwater, ts_neobaroque, xenoncity_final and h9_te_neuropolis: at most 3 of 255 apart.

### 2026-12-25 -- the four links above, after engine-h9-texlimit.patch (merge of renderer-fps)

The two lines of work met here: the links apply after engine-h9-texlimit.patch without a change of theirs but the line numbers. `H9XASH/ref_gl.dll` is built from both.
Verified again with it: h9_st_rustwater, the Republic's base, 20.7 to 9.3 ms a frame; h9_te_neuropolis with `r_large_lightmaps 1` (pages of 1024 x 1024, as texlimit
gives a big map) 13.3 to 9.6; pictures with the game paused at most 3 of 255 apart.

### 2026-12-26 -- engine-h9-menurepair.patch (new), mainui-h9-menurepair.patch (new): a game that is up to date, or ahead, can be repaired

What changed: see rows 129 and 130.

- Up to Date and Ahead of Update were grey. Now a click opens a warning that says what a repair does, with YES and NO; NO and Escape change nothing. YES runs
  `h9_update repair`: the game closes, the updater puts back every game file that differs from the published one, and the game starts again. Files the player
  added, settings and saves stay; the updater's `--rollback` undoes it.
- `--repair` is new in the updater: every file is read in full. Without it a file whose size and time did not change since the last update is taken as
  unchanged, so a file damaged that way still counted as up to date. The engine gives `--repair` only to `updater/h9xash-update.exe`, which every update keeps
  current; the ZIP's own `H9XASH-Updater.exe` may be older and would stop at an option it does not know.
- `--force` goes with it, because the updater leaves a game folder inside a source checkout alone without it, and Ahead of Update is what such a folder shows.
- Update Game and Repair Game ask what they asked before. The hints of the row are shorter.

Verified, with the real client on a desktop of its own and a stand-in for the site on 127.0.0.1: the row says Up to Date with build 1.75 there, Ahead of Update with 1.74
and Update Game with 1.76; both warnings; NO closes the warning and nothing starts; YES starts the updater with `--no-hd --force --repair` and the game closes by itself 1.5
seconds later. `tools/updater/test_updater.py`: a source checkout is refused without `--force`, repaired with it, an added file and config.cfg stay, `--rollback` brings
the changed files back; a file damaged with its size and time as they were is found by `--repair` alone.

NOT verified: the mouse (the test ignores it, the keys were used); Linux.

### 2026-12-27 -- engine-h9-hiddencheck.patch (new): the updater's window stays away when the game only looks

What changed: see row 131.

- The report: the updater's window came up when the game was started. The game does start it then, to compare the files, without a window (`CREATE_NO_WINDOW`). But a
  security program that looks at a new, unknown file starts it again in its own way, and then it had a window like any console program.
- The updater hides a console window of its own when it runs for the game (`tools/updater/h9xash_updater.py`, `hide_own_console`). A console the command was typed in
  stays. The start information says hidden too (`STARTF_USESHOWWINDOW`, `SW_HIDE`), for whoever starts it again with it.
- `updater.ini` in the game folder, `[window]` `game_checks = 1`: the game's checks have a window, which closes by itself. `updater.ini.example` explains it.
- Update Game and Repair Game are started as before: their window is seen.

### 2026-12-27 -- engine-h9-shadowhold.patch (new): people's shadows no longer blink where many lamps are in view

What changed: see row 132.

- The report: walking, shadows went out and came back, most of all in the hive's hallway with the benches near the Lord Minister's gate. The fault is older than the
  drawing lists of 2026-12-25; with more frames a second it is seen more often.
- `h9_newrenderer` draws at most `h9_nr_shadow_budget` (8) lamps' shadow maps a frame. A lamp with a person in reach that was not drawn in a frame lost the people's shadows for that
  frame, though they were in its map. Now a map up to 30 frames old (`NR_SHADOW_HOLD`) keeps them. Only the world reads these maps, not people or the gun in the hand.
- With more lamps waiting than the budget, 5 of the 8 go to the most important and 3 to those that waited longest. Before, the least important could wait for ever.
- A lamp that gets a bigger place in the shadow texture keeps its map until the new one is drawn. Before, it was without shadows until its turn came.
- The number of maps drawn a frame, the settings and their defaults are as before.

Verified, with a measuring build that wrote down every frame of a walking player among 9 bots, without and with the patch (how often a person's shadow went out though its lamp had a map):
the hive's hallway 746 times in 9877 frames, now 0 in 10266; ts_neobaroque 20, now 0; h9_tsrp_newbyzantium on one path, two runs each, 308 and 520, now 16 and 0. Frame time, frames with
as many lamps in view compared: up to 250 lamps the same or less (hive 7.5 ms, now 7.2); with more, in New Byzantium, 0.6 to 1.2 ms more in the middle, in runs that did not look at the same
places. The same build looked for buffers and arrays left on before the shadow maps, after them and at the gun: none, in any frame.

NOT verified: the jutter of the gun in the hand. It was not found in the renderer; with `gl_vsync 1` it did not come. Not changed: with more lamps in view than the shadow texture has
places, the least important have no shadows (New Byzantium, up to 657 lamps). Linux and the browser build.

### 2026-12-27 -- engine-h9-updatewait.patch (new): Ahead of Update is shown at once, not after Up to Date

What changed: see row 133.

- The report: a game that is ahead said Up to Date first, and Ahead of Update only after going through other menus and back.
- The site's build number comes first and the updater's comparison of the files some seconds later. For the same build the menu said Up to Date in between, though
  the comparison alone can tell. It now says Checking for updates until the comparison has ended.
- The menu looked for the answer every 5 seconds, or at once when it was opened again. The engine now looks every frame while a comparison runs (`CL_H9Upd_Frame`), so the
  button changes by itself the moment it has ended. The comparison took 2.5 to 4.5 seconds on a developer's folder.
- When the comparison says nothing (it failed, was ended after `H9UPD_CHECK_MAX`, or there is no updater), the build number alone decides as before.
- An answer that is there stays while it is asked again. An older game says Update Game at once, as before.

Verified: it builds, and the chain applies. NOT verified: in a running game.

### 2026-12-28 -- engine-h9-stockcfg.patch (new), engine-h9-chatinput.patch (h9_chatmax): defaults without config.cfg, and a chat line that holds what is sent

What changed: see rows 134 and 22.

`engine-h9-stockcfg.patch`:

- The report: without `config.cfg` the game had no letter and no number keys. Only the launchers made that file, as a copy of `config.stock.cfg`; a start of `HAVOC 9.exe` itself
  did not. And the ZIP held a `config.cfg`, so unpacking a new one over an older install lost the player's settings.
- The engine now runs `config.stock.cfg` while the game folder has no `config.cfg`, or an empty one. It looks in the game folder alone, not in `valve`. It writes `config.cfg` as the
  game closes, as before. `h9xash.bat` and `h9xash.sh` copy nothing, and no package holds a `config.cfg`.
- `userconfig.cfg` set the volume, the music's volume and the HUD's and the console's colours at every start, over what the player had chosen. They are in `config.stock.cfg` now.
- An older install's `config.cfg` that this engine wrote has those values already. One it never wrote (from an older ZIP, before the first start; or brought from another game) has
  TS's own, much louder. The six values are taken from `config.stock.cfg` then, that once: such a file gets no other change. The engine's own file is known by its first lines.

`engine-h9-chatinput.patch`:

- `h9_chatmax` (0, not saved): how many bytes the say: line takes, 0 for the 255 it has. client.dll sets it while the line is open, to what is sent, so nobody types text that is cut off.
- Typing and pasting stop there. Overstrike over what is there goes on. A UTF-8 character that does not fit whole is refused whole, with `h9_chatmax` 0 too.
- `engine-h9-consoleoverlay.patch`, `engine-h9-joinscreen.patch` and `engine-h9-menuversion.patch` apply 56 lines further down.

Verified: it builds for Windows; all 143 links of the chain apply plainly, and the built tree is the same as the chain's replay. `tests/startcfg/test_startcfg.py` compiles the changed
functions out of the patched source and passes its 19 checks: no `config.cfg`, an empty one, one this engine wrote, one it did not, no stock file; `h9_chatmax` with typing, pasting,
overstrike and two-, three- and four-byte characters at the edge.

NOT verified: in a running game (the keys at a first start, a changed volume after a restart). Linux and the browser build.

### 2026-12-28 -- engine-h9-httpchunks.patch (new): long answers are read whole

What changed: see row 135.

- The report: installing a model of the goldmine ended with "havoc9.org did not answer", and the model then stood there as installed.
- The site sends a longer answer in chunks (`Transfer-Encoding: chunked`). The engine read the line with a chunk's size only when the whole of it was in one packet. The end of a
  chunk or its size came in the next one often enough: with the site's own answers of 13 and 167 KB every time. The answer was dropped with the status 200, which says "did not answer".
- The line is now gathered over as many packets as it takes. A size of more than six digits, or none, is refused.
- What came of the body together with the end of a head that itself came in more than one packet was cut short by the length of the first ones. It is taken whole now.
- A chunked answer that is read to its end is done. The engine went on reading from the closed connection, and told whoever had asked a second time, that it had failed.
- A mod that is not in the game was given to the mods page with the version that could not be fetched. It is 0 now, as `docs/MODS_BRIDGE.txt` has it.

Verified: the function, compiled out of the source before and after, with the site's own answers in the pieces they came in (6 times each): 0 of 12 whole before, 12 of 12 after. 300 made-up
answers cut anywhere: 183 before, 300 after. NOT verified: in a running game. Linux and the browser build.

### 2026-12-28 -- engine-h9-modretry.patch, mainui-h9-modretry.patch (new): Browse Content tries again, and tells 1.75b from 1.75

What changed: see rows 136 and 137.

- The report: Installed said "Not fetched: havoc9.org did not answer" and there it stayed, with nothing to press.
- No answer, half of one, or an error of the server (5xx, but not 503, which means closed): the same is asked again after 2 seconds and after 5 more. Only then does the player hear of it.
  So for a release (`/api/mods/package`) and for the page itself (`/api/mods/ticket`). A plain no (not linked, terms, not in the list, too many tries) is not asked again.
- "Try again" stands in the bottom row under Browse and Installed after a mod did not come (`h9_modget get` with the same numbers).
- The mods page hears "1.75b" and not "1.75": `H9_Version`, the release with the letter of `h9_patch.txt`, read as the main menu's corner reads it. Who may join whom still goes by
  `H9_Release` (`_h9rel`, `h9_require_release`), and so does `_h9upd_have`.

Verified: it builds for Windows and the chain applies. NOT verified: in a running game. Linux and the browser build.

### 2026-12-28 -- engine-h9-hdoffer.patch, mainui-h9-hdoffer.patch (new): the main menu offers the HD textures

What changed: see rows 138 and 139.

- Nothing in the game said that there are HD textures: they were a choice inside Update Game, and Repair Game leaves them out on purpose.
- A linked game that has none asks once, a second after its main menu is up: Yes, No, Don't show again. It has them when the updater installed them (`.h9xash-updater/hd/installed.json`)
  or the pack is there another way (`ts/materials/hd-pack.json`). Without an updater in the folder it does not ask.
- Yes sets `host_allow_materials 1`, which is 0 in a new game, so the textures show when the updater starts the game again, and runs `h9_update hd`.
- No is for this run and for the game that it starts (Change Game, Browse Content). Don't show again writes `needs_hd.ini` in the game folder. `updater.ini`, `[hd] offer = 0`, counts too.
- `needs_hd.ini` is the player's: no package, no update and no git has it. `updater.ini` was missing in the list of `stage_h9xash.py` and is there now.

Verified: the engine's part, compiled out of the source: 26 cases of files there, missing, broken and with every answer. NOT verified: in a running game. Linux.

### 2026-12-30 -- engine-h9-checklast.patch, engine-h9-motdclock.patch (new): the main menu's check, and the welcome page
What changed: see rows 143 and 144.
- "Checking for updates" stood in the menu until the updater had compared every file, 38 seconds on a busy PC. The last answer is kept as `.h9xash-updater/check_last.json` and shown at once when it is of the build and "published" just read and there was nothing to do. An answer that asks for a repair or an update is never remembered.
- The server names its welcome page while the map still loads, and the ten seconds ran from then on. When the player was in the game only after them, the page was given up in the moment it was opened: "This page could not be shown here."
- The first frames on a big map can take seconds each, in which the page cannot report. Such a frame counts as half a second.

### 2026-12-30 -- mainui-h9-hdbox.patch (new): the words on the buttons
What changed: see row 145.
- A button with a stock picture draws the picture's word, whatever its name is: the HD textures question read "Ok / Cancel / Cancel" for Yes, No and Don't show again, and Update Game "Ok / Ok / Ok / Cancel" for Update the game, HD textures, Both and Cancel. They have no picture now, as in `menus/H9UpdateNow.cpp`.
- Both texts were longer than the box of a plain yes and no, and ran over the buttons. The box is wider and taller.

### 2026-12-30 -- engine-h9-weatherfar.patch (new): the snow under a roof that went as one walked up
What changed: see row 146.
- With the lighting worked out below full resolution (h9_nr_shade_scale 0 from 1920 x 1080 on) the enlarging pass took a texel only when its depth was within 3 percent of the pixel's. On level ground the next row is farther than that from about 3,000 units on (1,400 crouched), so none counted. A texel on the pixel's own plane counts now. It is a strip just under the horizon: pictures of h9_st_rustwater before and after are alike.
- A roof that is a brush entity was known only within 960 units, so snow lay under it from afar and went as one walked up. The map's roofs are read with the map's grid now and put into its texture; each frame 8 of them are asked whether they are still in their place. Seen in the hive's spaceport: white at the far end of the closed bay before, bare now.

### 2026-12-30 -- engine-h9-nrauto.patch, mainui-h9-nrauto.patch (new): the new renderer by itself
What changed: see rows 147 and 148.
- The owner asked for it as the default where the PC is fast enough, with the player's choice respected. A config.cfg from before: a saved 1 is a choice, a saved 0 was only the old default.
- What counts as the player's choice is what he types or has on a key, and the video menu. A map's config, a server, a script and the command line hold for the session.
- The card list is judgement from one measured PC (an RTX 5060 Ti); other makes of card were never measured.

### 2027-01-02 -- mainui-h9-logoingame.patch (new): the logo also in the menu over a running game
What changed: see row 153.
- Players took the missing logo for a fault. It had been left out while a game runs, with the smoke, since mainui-h9-menuhelm.patch. The owner wants the logo always and the smoke in the main menu alone.

### 2027-01-01 -- engine-h9-updatescreen.patch, mainui-h9-updatescreen.patch (new): the update on a screen of the game
What changed: see rows 151 and 152.
- The owner asked for no updater window over what he has open, and for an update started in the game to show itself there, as joining a server does.
- Windows replaces no file that a running game holds, so the last step still needs the game closed: everything is downloaded before that, and the last step only swaps files.
- Only the copy every update keeps current (`updater\h9xash-update.exe`) is asked for `--prepare`; an updater that does not know it leaves no `prepare.json`, and the update runs in its own window as before.
- The panel has the last six lines of what was done (`_h9updp_log`, from `log1` to `log6` of `prepare.json`): the build that was found, how many files were compared, the settings that stay, then each file by name with its size.
- `_h9upd_build` has the letter of the patch (`1.76c`), so the hint of Repair Game and the title of this screen say it; only the number stood there. Nothing compares that cvar.
- A failure changes nothing and is said in a box; one of the last step is said by the main menu of the game that comes back (`result.json`).

### 2026-12-31 -- engine-h9-capture.patch (new): OBS recorded a black screen
What changed: see row 150.
- A window that fits the monitor exactly is given the monitor by the graphics driver, and Windows then cut off whatever recorded the screen about 20 times a second, which OBS showed as black. While the game fills the screen, borderless or full screen, its window now reaches one row over the top edge (one column over the right edge when another monitor stands above) and is layered; neither happens any more.
- `VID_SaveWindowSize` leaves that row out, so the game still draws the monitor's own size: no resolution changes for anyone.
- The HUD, the VGUI windows and the web pages are recorded with the picture. Seen in OBS by the owner.
- `cl_h9_capture 0` gives the window back its exact size and style at once. A game in a window, and one under Wine or Proton, is left alone. Compiled for Windows only.

### 2026-12-30 -- engine-h9-samepatch.patch (new): a server that wants exactly its own game
What changed: see row 149.
- The join gate compared the build alone, so 1.76, 1.76a and 1.76b played together whatever `h9_require_release` said, and nothing told a game with the newest shadow patch from one without. At 3 all of it counts; 0, 1 and 2 are as they were.
- A shadow patch keeps the version, so it has a number of its own in `ts\h9_shadow.txt` ("1.76b 3", `tools/patch-letter.mjs --shadow`). Nothing shows it. The number of another version counts as none, so a new letter needs no tidying up.
- A game sends both in the userinfo key `_h9pat` when it joins (`H9_Patch`, "1.76b.3"). One from before this patch sends none and is told to update.
- `deploy-vps.ps1 -SameLetter` stops when game files changed and the number did not.

### 2026-12-29 -- engine-h9-updatenow.patch, mainui-h9-updatenow.patch (new): an update that comes out during play
What changed: see rows 141 and 142.
- The owner asked for a question in the game when an update comes out while somebody plays, not at a new start. What was published when the game was started, or first asked, is no news; a newer build is, and the same build published again later (a patch with a letter).
- The question waits until neither key nor mouse was touched for two seconds, so it never takes the keys in a fight. Yes runs `h9_update game`; No goes back to the game, and that update is not asked about again.
- Without news nothing is compared: during play only `release.json` is read, one small answer in ten minutes. A linked game only, and none with `cl_h9_updatecheck 0`. The browser build has none of it.
- Tried in the hidden game against a local site: no question for what was out before, none while a key is held, then the question, No, no second one, and the next update again.

### 2026-12-29 -- mainui-h9-alwayswalk.patch (new): Always walk in Adv. Controls
What changed: see row 140.
- The owner asked for a player's choice in the controls: walk all the time and hold the walk key to run, off by default. The rule is client.dll's (`input.cpp`, `H9_Walks`): `cl_h9_alwayswalk` turns round what +speed does.
- A menu whose client library has no such cvar shows the box empty, and ticking it does nothing.
- It stands under Raw input. The page was full, so the header (`banner.SetCoord( 72, 22 )`) and the rows above it stand 50 higher than upstream's.
