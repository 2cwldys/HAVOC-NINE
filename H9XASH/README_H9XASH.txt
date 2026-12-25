===============================================================================
 H9XASH -- The Specialists 3.0 with the H9TE client, on Xash3D FWGS
===============================================================================

 What this is
 ------------
 A ready-to-run Xash3D FWGS install of The Specialists 3.0 with H9's client on
 top: reTS game libraries, H9's maps, models, sounds and sprites, and the purple
 UI. It is built in layers, each one over the last:

   1. Stock TS 3.0          the original 2007 install (ts-3-final.exe)
   2. reTS                  the rebuilt game libraries: cl_dlls\client.dll,
                            dlls\mp.dll, delta.lst (its own Metamod/AMXX bundle
                            is left out: layer 6 brings H9's)
   3. H9TE client           H9's ts\ content, purple textschemes and resource\
   4. Xash overlay          gameinfo.txt, userconfig.cfg, gfx\shell\colors.lst,
                            this file, h9xash.bat
   5. Engine                Xash3D FWGS, 32-bit, built from xash3d-fwgs\ with the
                            webassembly patches and H9's own (below)
   6. Server side           Metamod, AMXX with ts_matchmode, and RCBot -- the live
                            Steam install's ts\addons and rcbot\, so a listen server
                            here runs H9 matches with bots exactly as Steam TS does

 ts_advertise.cfg here is an EMPTY template on purpose: the real one holds the
 Discord bot token, and a local test server would post its matches to Discord. Put
 a token in this copy only if that is what you want; it is never overwritten, and
 it is git-ignored.

 NO HALF-LIFE NEEDED
 -------------------
 valve\ here is H9's own, not Half-Life's: replacements made for HAVOC 9 for every
 Half-Life file TS and its maps use, under the same names, and Xash's own
 extras.pk3. valve\REPLACEMENTS.md lists each one and where it comes from. Nothing
 copies Half-Life's files in. Keep valve\ next to HAVOC 9.exe: without it the game
 stops at once with "couldn't load gfx.wad".

 Starting the game
 -----------------
     h9xash.bat                     main menu, with a random menu track
     h9xash.bat -dev 2 -log         the same, with a full engine.log
     h9xash.bat +map h9_te_neuropolis

 h9xash.bat picks the menu track from ts\menu_music.txt (one file per line from
 ts\sound\music\), and the menu background video from ts\menu_bg_videos.txt (one file
 per line from ts\media\, same format) -- add more .avi files there to have it pick a
 different one each launch. Set ui_background_video 0 to turn the video off entirely.
 The helmet with the name and the smoke in the main menu: Video options, Menu logo and
 Menu smoke (ui_menu_logo and ui_menu_smoke, 0 for off). How strong the smoke is:
 ui_menu_smoke_strength in the console (1; 0.5 half as strong, 2 twice, at most 4).
 Then it runs  HAVOC 9.exe -game ts -console .

 Updating
 --------
 H9XASH-Updater.exe, in the dist folder of the HAVOC-NINE repository
 (github.com/2cwldys/HAVOC-NINE), brings this folder up to date instead of a new
 ZIP: it asks havoc9.org which files the current build has, downloads only the
 ones that are new or changed (each checked against its SHA-256), and never
 touches your own (config.cfg, user_id.ini, device_id.ini, networking.ini, saves,
 screenshots, logs, histories, downloads, your spray). It needs no Git. Close the
 game, put the updater beside this folder or in it, and run it. --check shows
 what an update would change and --rollback undoes the last one. On its first
 run it offers to link this install to your havoc9.org account.
 tools\updater\README_UPDATER.txt in the repository has the details.

 When a mod keeps the game from opening
 --------------------------------------
 The mods you installed are in ts_mods, beside this file, each in a folder of its own;
 ts itself is never changed by a mod. Main menu, Browse Content, Installed turns them
 on and off, puts them in order and uninstalls them. A start with mods that did not
 reach the menu is not repeated: the next one leaves them out and says so.
 If the game does not open at all, close it and run clear_mods.bat (clear_mods.sh on
 Linux). It lists your mods and turns all off, or deletes them; the ones you put into
 ts_mods\local yourself only when you say so. It touches ts_mods and nothing else.
 Or start the game once with  -nomods .

 Putting your own maps, models and sounds on the mods page
 ----------------------------------------------------------
 mods_publishing\publish_a_mod.bat (publish_a_mod.sh on Linux) takes a folder of yours
 to Browse Content, one question at a time. Link the game to your havoc9.org account
 first (main menu). mods_publishing\README.txt says more.

 The port
 --------
 A server started here takes the port named by port= under [server] in
 networking.ini, 27015 as it ships: h9xash_server.bat and h9xash_server_debug.bat
 for a dedicated server, and Create Game (h9xash.bat passes it as -port). Change it
 to run a second server on this PC, or where a network blocks 27015, and open it in
 the firewall and the router. A -port given to a launcher wins. A networking.ini
 from before the port was in it gets the line at the next launch, through
 h9xash.bat; one you set stays as you set it.

 Priority, cores and memory
 --------------------------
 priority= under [process] in networking.ini is the priority h9xash.bat,
 h9xash_server.bat and h9xash_server_debug.bat start HAVOC 9.exe at: Normal,
 AboveNormal (as it ships, and when the line is missing) or High. It matters only
 while the PC is busy; High suits a PC that only hosts. Realtime runs as High: a
 busy game at Realtime holds back Windows' own input, disk and network work.
 Nothing pins the game to some cores: Windows runs it on any of them. Its game
 simulation is one thread, so a faster core helps a server and more cores do not;
 they run other servers and programs beside it. HAVOC 9.exe is a 32-bit program
 marked large-address-aware: on 64-bit Windows it can use 4 GB of memory, not 2.

 Overflow log
 ------------
 When the game or a server here meets one of the engine's overflow or limit
 messages, it also writes a line to ts\logs\h9_overflow.log: the date and time,
 server, listen (Create Game) or client, the map and the message, whether or not
 the console shows it. The same message goes in once in 10 seconds at most. Send
 that file with a report of a dropped game or a crash.

 Your havoc9.org account
 -----------------------
 Link your Account in the main menu (a red, broken chain beside it) links this game
 to your havoc9.org account: it shows a code, OPEN PAGE opens havoc9.org/link in your
 browser, you sign in and press LINK, and from then on H9's servers see this game as
 your account (presence, your name in game, your picture on the scoreboard). The
 button then reads Unlink your Account, with a green chain. On an H9 server, .link in chat
 does the same. The game keeps its id protected for your Windows user in user_id.ini,
 so a copy of this folder on another PC is not your account there.
 docs\CUSTOM_XASH_USERID.txt in the repository has the details.

 Command reference
 -----------------
 Type exec commands in the game console to print the command reference: the text of
 COMMANDS.txt, line for line.

 Discord rich presence
 ---------------------
 Show what you are playing on your Discord profile: the map, the players and the
 bots, and on a siege map the progress. It is on by default, while the Discord desktop
 app is open. To turn it off, put this in the console, or in ts\userconfig.cfg to
 keep it:

     ts_richpresence 0

 Set it back to 1 to turn it on again. docs\RICH_PRESENCE.txt has what the card
 shows.

 A server's splash MOTD
 ----------------------
 A server can show a picture or a web page when you join, in place of TS's text
 MOTD. A web page is shown live inside the game: it scrolls, and its links and
 buttons work. It uses Microsoft Edge WebView2, which Windows 10 and 11 already
 have (otherwise: https://go.microsoft.com/fwlink/p/?LinkId=2124703). ESC or
 CLOSE close the splash; ESC works inside the page too. When a page cannot be
 shown in the game (no WebView2, exclusive full screen -- fullscreen 1 -- or a
 page that fails to load), the panel says so and offers OPEN PAGE, which shows
 the page's whole address before your own browser opens it. To always get the
 text MOTD instead, put this in the console (config.cfg keeps it):

     cl_h9_motd 0

 Typing motd in the console shows the server's MOTD again. docs\H9_MOTD.txt has
 the whole account, and docs\HTTP_SERVER_MOTD.txt is the guide for hosts.

 On Linux (Wine or Proton) pictures and the text MOTD work as on Windows, but a
 web page is not shown in the game unless you turn it on: the panel offers
 OPEN PAGE instead, which opens your Linux browser. Chromium's sandbox does not
 run under Wine, so a page there runs without it, and a runtime installed into
 a Wine prefix does not update itself; that is your choice to make. To turn it
 on: Wine 10 or later (a GE-Proton based Proton), the WebView2 runtime in the
 prefix (winetricks has no WebView2 entry: run Microsoft's "Evergreen
 Standalone Installer" from developer.microsoft.com/microsoft-edge/webview2 in
 the prefix, MicrosoftEdgeWebView2RuntimeInstallerX64.exe /silent /install;
 README_LINUX.txt shows the command), then

     cl_h9_motd_wine 1

 (2 if pages show blank or black: it turns the GPU off for them). H9XASH then
 sets Wine's Windows version for msedgewebview2.exe to win8 if you have not set
 one. Instead of installing it you can put Microsoft's Fixed Version WebView2
 runtime (x86) in webview2\runtime beside HAVOC 9.exe, on Linux or Windows; it
 never updates itself, so replace it for security fixes. docs\H9_MOTD.txt,
 section 5, has the details.

 Portals to other servers
 ------------------------
 On a community's servers a ring on the map can lead to another of its
 servers. After you pick 1. Go, the game itself asks: "Travel to <name>?", with
 the address and the server that offered it, YES (Y) or NO (N). Only your own
 YES connects; a server cannot press it for you, and the offer closes by itself
 after 15 seconds. To ignore such offers (servers then give you the address to
 type instead):

     cl_h9_travel 0

 docs\H9_COMMUNITIES.txt, section 9, has the whole account.

 Finding servers and joining them
 --------------------------------
 The Internet tab shows the FWGS public list, plus any server lists named in
 networking.ini, which sits next to h9xash.bat:

     [client]
     list_static=
     list_bot=https://havoc9.org/serverlist
     steam_broker=0

 Every launch rewrites ts\xashcomm.lst and ts\networking_resolved.cfg from that
 file, so edit networking.ini and start the game again. A server list is a small text
 file the game fetches from <address>/v1/servers/ts. Each line is "ip host:port" for
 an Xash server. list_bot points at the H9 list bot (TSM serverlist-bot\), a small
 service that tracks which servers are actually up, hosted at havoc9.org (for a test
 with one running on this PC: list_bot=http://127.0.0.1:8081) --
 docs\NETWORKING.txt section 7 has its setup and a port it's best to avoid on Windows. docs\NETWORKING.txt has the
 full guide: the file format, how to run a list on your own machine for testing, and
 the Steam trade-offs.

 Steam
 -----
 H9XASH is not a Steam game, so Steam does not know it until you add it:

   * Non-Steam shortcut. Close Steam, then run h9_add_to_steam.ps1 from this folder.
     Use -DryRun first to see what it would change. It adds a HAVOC 9 entry that
     starts h9xash.bat. Or add it by hand: Steam > Add a Game > Add a Non-Steam
     Game, choose h9xash.bat, and rename it HAVOC 9.

   * Steam broker, for servers that need Steam sign-in. The broker is NOT in this
     folder. Put steam_broker.exe and steam_api.dll in a steam\ folder next to
     h9xash.bat, set steam_broker=1 in networking.ini, and keep Steam running and
     logged in. While the broker runs, Steam may file the game under Spacewar (480)
     instead of HAVOC 9, because the broker is the program that starts Steam's
     session. The AppID is set in networking.ini, under [broker].

 What is different from the Steam install
 ----------------------------------------
 * The purple VGUI colours are built into the engine's own vgui.dll (FWGS ships
   freevgui, an open VGUI1, so Valve's patched vgui.dll does not apply here).
   Patch: TSM\xash3d-h9-patches\patches\freevgui-h9-scheme.patch.
 * The cloak on your own model: the Steam install binary-patches client.dll; here
   the engine does the same job for any client.dll. The cvar cl_h9_cloakfix
   (default 1) turns it off. Patch: TSM\xash3d-h9-patches\patches\engine-h9-cloak.patch.
 * The menu track plays: FWGS's menu asks for media\gamestartup on its first
   frame, and the engine stops the playing track before it finds TS has none.
   It now asks only when the game has one, as GoldSrc's menu does.
   Patch: TSM\xash3d-h9-patches\patches\mainui-h9-gamestartup.patch.
 * exec takes a whole config, as GoldSrc's does: the command buffer holds 256 KB
   (ts_matchmode.cfg is about 86 KB).
   Patch: TSM\xash3d-h9-patches\patches\engine-h9-cmdbuf.patch.
 * The mouse still turns your view while you type in say or say_team, as on
   GoldSrc. Patch: TSM\xash3d-h9-patches\patches\engine-h9-chatmouse.patch.
 * Sudden death: every living enemy glows through walls, Insurgents red and MSR
   blue (renderfx 64, drawn with the depth test off), and the map fogs over from
   the server's h9_fog_* cvars. Patches: engine-h9-xray.patch and
   engine-h9-suddendeath.patch, in TSM\xash3d-h9-patches\patches.
 * Xash's main menu reads gfx\shell\colors.lst, not resource\trackerscheme.res;
   the purple colours are carried over there. The menu background is still H9's
   resource\background tiles.
 * gameinfo.txt sets max_edicts 2048 for H9's maps. Xash rewrites gameinfo.txt
   when liblist.gam is newer, so leave liblist.gam's date alone.

 Patched DLLs
 ------------
 Every DLL here that differs from its upstream build has <name>.patch beside it:

   xash.dll, ref_gl.dll,         source diffs against FWGS master, written by
   filesystem_stdio.dll,         xash.bat on every engine build, so they always
   menu.dll, vgui.dll            match the binaries next to them
   ts\dlls\mp.dll                reTS: the 81-slot carry ceiling lifted (2 bytes),
                                 and ts_matchmode's powerup grant under nopowerup 1
                                 (only while tsm_enabled is on)
   ts\addons\amxmodx\modules\    reTSX: Xash's ID_BOT bots count as bots
     tsx_amxx.dll
   rcbot\dlls\rcbot_mm.dll       rcbot-ts-teams.patch (teams, follow, cloak)

 Rebuilding
 ----------
 This folder is GENERATED by TSM\xash3d-h9-patches\xash.bat and exported to git by export.bat.
 Edit the sources in TSM, never the copy here:

     xash.bat engine      build the engine from TSM\xash3d-fwgs (MSVC, 32-bit)
     xash.bat assemble    lay the layers into TSM\H9XASH
     xash.bat addons      refresh only the server side (build.bat runs this
                          after every deploy)
     xash.bat assets      refresh only the client files from export\ts and the
                          overlay (export.bat runs this before it copies
                          H9XASH; a file newer here is kept)
     xash.bat             all of it

 Not here yet: 64-bit, and the browser build (emsdk) -- the webassembly patches
 are applied to the engine source already.
