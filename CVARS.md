# Cvar index

Every cvar HAVOC 9 adds, in five parts: the **engine**, the **module** (the mod's own game and client libraries), the
**plugins** (the game modes and everything around them, and the Apollo RP roleplay scripts), **msscript** (the adventure) and the **bots**.
TS's, Half-Life's and RCBot's own cvars are not listed. This file is written by [tools/gen_cvar_index.py](tools/gen_cvar_index.py) from
the sources, so it is as current as the last time that was run.

> [!IMPORTANT]
> **Normal The Specialists 3.0 stays fully playable.** Everything below has a stock "off" or a default that leaves the game as
> TS plays it: for example `h9_customweapons 0` gives TS 3.0's own weapons, `h9_customhands 0` its own hands and `h9_customvgui 0`
> its own colours. The game modes run only on maps named for them, and any other map plays as TS plays it.

**Where a cvar is set.** A plugin's cvars have their defaults in the plugin's own config file in `ts\addons\amxmodx\configs\`
(`ts_matchmode.cfg`, `ts_assault.cfg`, ...), which also explains each one at length. A map can set them for itself in
`ts\mapconfigs\<map>.cfg`, which runs after the map has loaded and wins for that map (see the README's presets and map configs).
A preset swaps whole config files. The console and `rcon` set a cvar until the next map. Client cvars (`cl_h9_*`, and
`h9_customvgui`) are the player's own and are kept in their `config.cfg`.

- [Part 1: the engine](#part-1-the-engine)
- [Part 2: the module](#part-2-the-module-the-mods-own-libraries)
- [Part 3: the plugins](#part-3-the-plugins)
- [Part 4: msscript](#part-4-msscript)
- [Part 5: the bots](#part-5-the-bots)

## Part 1: the engine

The Xash3D FWGS engine of H9XASH, with the H9 patch chain in `xash3d-h9-patches/`. Its description is the one its code gives it.

| Cvar | Default | What it does | Patch |
|---|---|---|---|
| `cl_h9_avatars` | `1` | H9: show players' havoc9.org pictures on the scoreboard (cl_avatar.c) | `engine-h9-avatars.patch` |
| `cl_h9_capture` | `1` | H9: 1 lets recording programs such as OBS see the game while it fills the screen; 0 gives the picture straight to the monitor | `engine-h9-capture.patch` |
| `cl_h9_chat_mouselook` | `1` | H9: the mouse turns the view while the say or say_team line is open (0: it does not) | `engine-h9-cursor.patch` |
| `cl_h9_cloakfix` | `1` | H9: show a server-side cloak on your own model instead of the client dll's own third person transparency | `engine-h9-cloak.patch` |
| `cl_h9_joinscreen` | `1` | H9: the menu's join screen while a server is joined (0: the console, as upstream) | `engine-h9-joinscreen.patch` |
| `cl_h9_menuversion` | `0` | H9: the engine's own version text in the corner: main menu, start, Alt+Tab, screenshots (0 hidden, 1 drawn, unless scr_drawversion is 0) | `engine-h9-menuversion.patch` |
| `cl_h9_motd` | `1` | H9: show a server's splash MOTD (a picture or a web page) in place of its text MOTD: 1 = on, 0 = the text MOTD | `engine-h9-motd.patch` |
| `cl_h9_motd_debug` | `0` | H9: 1 writes what the splash MOTD's web page does, with the time, to h9_motd_debug.log in the game folder | `engine-h9-motd.patch` |
| `cl_h9_motd_wine` | `0` | H9: under Wine or Proton, show a server's web page inside the game with Edge WebView2, without Chromium's sandbox: 0 = no, its picture or text and OPEN PAGE; 1 = yes; 2 = yes, with the GPU off | `engine-h9-motd.patch` |
| `cl_h9_servers` | `1` | H9: ask havoc9.org which servers are authenticated, for the server browser's chain (cl_h9auth.c) | `engine-h9-serverauth.patch` |
| `cl_h9_site` | (empty) | H9: for testing only, http://127.0.0.1:&lt;port&gt; or http://localhost:&lt;port&gt; in place of https://havoc9.org for the scoreboard's pictures | `engine-h9-avatars.patch` |
| `cl_h9_travel` | `1` | H9: a server may offer to send you to another server (community portals): 1 = ask me, 0 = ignore its offers | `engine-h9-travel.patch` |
| `cl_h9_updatecheck` | `1` | H9: ask havoc9.org which build it publishes, for the main menu's Update Game (0 never: the button stays grey; cl_h9update.c) | `engine-h9-update.patch` |
| `cl_h9_userid` | (empty) | H9: this install's regenerable client id -- see docs/CUSTOM_XASH_USERID.txt | `engine-h9-userid.patch` |
| `con_shownotify` | `0` | draw console notify lines over the game | `engine-h9-consoleoverlay.patch` |
| `h9_autoconfig` | `1` | H9: exec mapconfigs/&lt;mapname&gt;.cfg once the map and its plugins are up | `engine-h9-autoconfig.patch` |
| `h9_chatmax` | `0` | bytes the chat input line may hold, 0 is as many as fit in it (the game sets it while the line is open) | `engine-h9-chatinput.patch` |
| `h9_chatraise` | `16` | raise the chat input line by this many pixels, clear of the HUD in the lower left | `engine-h9-chatinput.patch` |
| `h9_cursor` | `1` | H9: the mouse cursor of HAVOC 9 in menus and windows, from gfx/h9 (0: the system's own) | `engine-h9-cursor.patch` |
| `h9_hud_fills` | `1` | 1: the settings of the graphics card stay from one filled rectangle of the HUD to the next (the same picture, less work a frame: radars and bars are hundreds of them); 0: set and put back for each, as before | `engine-h9-hudfills.patch` |
| `h9_newrenderer` | `0` | HAVOC 9's own renderer: per-pixel lighting, materials, reflections and colour (0 the old renderer, 1 the new) | `engine-h9-newrenderer.patch` |
| `h9_newrenderer_mode` | `auto` | HAVOC 9's own renderer: auto on if the PC suits it, on, off; set by the video menu and by typing h9_newrenderer 1, 0 or auto | `engine-h9-nrauto.patch` |
| `h9_nr_ao` | `1` | h9_newrenderer: screen-space ambient occlusion in corners and edges (0 off, 1 normal, up to 2) | `engine-h9-newrenderer.patch` |
| `h9_nr_ao_radius` | `24` | h9_newrenderer: how far ambient occlusion reaches, in map units (4 to 96) | `engine-h9-newrenderer.patch` |
| `h9_nr_batch` | `1` | h9_newrenderer: 1: models go to the graphics driver in whole meshes and settings it has already are not sent again (less work a frame, not yet tried enough); 0: as before | `engine-h9-nrbatch.patch` |
| `h9_nr_bloodmodels` | `1` | h9_newrenderer: blood on people, creatures and corpses where they were hit or splashed, on boots and on the first-person hands (0 off, 1 on) | `engine-h9-bloodpools.patch` |
| `h9_nr_bloodpools` | `1` | h9_newrenderer: blood pools as liquid, with depth, a meniscus, ripples and reflections, and wet fresh prints (0 flat as before, 1 on; needs h9_nr_water) | `engine-h9-bloodpools.patch` |
| `h9_nr_bloom` | `1` | h9_newrenderer: a soft glow round bright light and lamps (0 off, 1 normal, up to 3) | `engine-h9-newrenderer.patch` |
| `h9_nr_bounce` | `1` | h9_newrenderer: light colour bouncing onto nearby surfaces, from the probes (0 off, 1 normal, up to 3) | `engine-h9-newrenderer.patch` |
| `h9_nr_brushents` | `1` | h9_newrenderer: the new lighting on brush entities, doors, glass (0 off, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_bump` | `1` | h9_newrenderer: relief from each texture's own pixels (0 flat, 1 normal, up to 3) | `engine-h9-newrenderer.patch` |
| `h9_nr_debug` | `0` | h9_newrenderer: show what the pass gives each face (0 off, 1 reflection strength, 2 lamp light gain, 3 material class); a face the pass does not draw keeps its texture | `engine-h9-newrenderer.patch` |
| `h9_nr_dlights` | `1` | h9_newrenderer: highlights from dynamic lights, the flashlight and muzzle flashes (0 off, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_emitters` | `1` | h9_newrenderer: light from what glows, signs, neon, screens and light panels, onto what is near it (0 off, 1 normal, up to 3) | `engine-h9-newrenderer.patch` |
| `h9_nr_exposure` | `1` | h9_newrenderer: exposure of the scene (0.25 to 4, 1 as the map was lit) | `engine-h9-newrenderer.patch` |
| `h9_nr_flashlight_beam` | `1` | h9_nr_flashlights: the beam seen in the air, with the shadows in it (0 off, 1 normal, up to 3 thicker) | `engine-h9-flashlight.patch` |
| `h9_nr_flashlight_glare` | `1` | h9_nr_flashlights: the glare of a flashlight pointed at you, a glow on its lens with a soft streak, hidden behind walls (0 off, 1 normal, up to 2 stronger) | `engine-h9-flashlight.patch` |
| `h9_nr_flashlight_others` | `1` | h9_nr_flashlights: other players' flashlights are cones too (0: only your own is a cone, theirs the old dot of light) | `engine-h9-flashlight.patch` |
| `h9_nr_flashlight_shadows` | `4` | h9_nr_flashlights: how many flashlights, the nearest first, cast shadows (0 none, up to 6; needs h9_nr_shadows) | `engine-h9-flashlight.patch` |
| `h9_nr_flashlights` | `1` | h9_newrenderer: flashlights light a cone from the lens, with soft edges, instead of a dot of light where they point (0 off: the old dot, 1 normal, up to 3 brighter) | `engine-h9-flashlight.patch` |
| `h9_nr_gi` | `1` | h9_newrenderer: indirect light, the room's light bounced off what is round a surface, from the reflection probes (0 off, 1 normal, up to 3) | `engine-h9-newrenderer.patch` |
| `h9_nr_glow` | `0.3` | h9_newrenderer: a faint halo at real light fixtures (texture lights, not signs, screens or neon), drawn over them only, no light on walls or floors (0 off, up to 2) | `engine-h9-newrenderer.patch` |
| `h9_nr_ground` | `1` | h9_newrenderer: snow and water that lie on the ground in the weather (0 off, 1 on) | `engine-h9-weather.patch` |
| `h9_nr_ground_acid` | `0` | h9_nr_ground: how much of the rain is acid rain, 0 to 1: the weather's puddles turn a faint sickly green (the game sets it) | `engine-h9-weather.patch` |
| `h9_nr_ground_debug` | `0` | h9_nr_ground test, bits that take parts out: 1 walls and floors, 2 glass, 4 the near grid (traces, upload), 8 puddle places, 16 the game's prints and splashes, 32 the weather's puddles (no water lying for them), 64 the rain's ... | `engine-h9-bodysand.patch` |
| `h9_nr_ground_rain` | `0` | h9_nr_ground: rain falling now, 0 to 1 (the game sets it) | `engine-h9-weather.patch` |
| `h9_nr_ground_ready` | `0` | h9_nr_ground: the ground is drawn with what lies on it (the renderer sets it) | `engine-h9-weather.patch` |
| `h9_nr_ground_sand` | `0` | h9_nr_ground: sand lying now, 0 to 1 (the game sets it) | `engine-h9-weather.patch` |
| `h9_nr_ground_snow` | `0` | h9_nr_ground: snow lying now, 0 to 1 (the game sets it) | `engine-h9-weather.patch` |
| `h9_nr_ground_water` | `0` | h9_nr_ground: water lying now, 0 to 1 (the game sets it) | `engine-h9-weather.patch` |
| `h9_nr_ground_weather` | `0` | h9_nr_ground: this map has weather (the game sets it) | `engine-h9-weather.patch` |
| `h9_nr_hdr` | `1` | h9_newrenderer: draw the scene in half floats, so bright light does not clip (0 off, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_lighting` | `2.2` | h9_newrenderer: per-pixel light from the map's lamps on every surface, a pool in each lamp's colour (0 off, 2.2 normal, up to 3) | `engine-h9-newrenderer.patch` |
| `h9_nr_materials` | `1` | h9_newrenderer: materials from sound/materials.txt and texture names (0 every texture is concrete) | `engine-h9-newrenderer.patch` |
| `h9_nr_model_dist` | `4096` | h9_newrenderer: models farther than this are drawn by the old path alone and cast no shadow in the lamps' maps; the pass's light, metal and shadows show up close (0 no limit) | `engine-h9-farcull.patch` |
| `h9_nr_order` | `1` | h9_newrenderer: the order the map's faces are drawn in is worked out once a map, not in every frame: the same picture, less work (0 as before) | `engine-h9-nrorder.patch` |
| `h9_nr_pick` | `1` | h9_newrenderer: which lamps' shadows can fall on a part of the map is looked up once a map, not in every frame (0 as before) | `engine-h9-nrpick.patch` |
| `h9_nr_playermodels` | `1` | h9_newrenderer: metal and lighting on players and NPCs (0 drawn as before) | `engine-h9-newrenderer.patch` |
| `h9_nr_post` | `1` | h9_newrenderer: the colour pass over the 3D picture (0 off, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_accent` | `164 123 22` | h9_newrenderer colour pass: the accent colour, red green blue 0 to 255 | `engine-h9-newrenderer.patch` |
| `h9_nr_post_accent_scale` | `0` | h9_newrenderer colour pass: how far colours unlike the accent go grey (0 none to 1) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_blue` | `1` | h9_newrenderer colour pass: blue level (0 to 3, 1 none) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_brightness` | `0` | h9_newrenderer colour pass: brightness added (-1 to 1, 0 none) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_contrast` | `1.04` | h9_newrenderer colour pass: contrast (0 to 3, 1 none) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_grain` | `0` | h9_newrenderer colour pass: film grain (0 none to 1) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_green` | `1` | h9_newrenderer colour pass: green level (0 to 3, 1 none) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_look` | `1` | h9_newrenderer: the look of the colour pass (1 mcs1v's: its tone curve, grade and vignette, or the map's own env_postfx_controller; 0 the h9_nr_post_* values) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_red` | `1` | h9_newrenderer colour pass: red level (0 to 3, 1 none) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_saturation` | `1` | h9_newrenderer colour pass: saturation (0 grey to 3, 1 none) | `engine-h9-newrenderer.patch` |
| `h9_nr_post_vignette` | `0.22` | h9_newrenderer colour pass: how much the corners darken (0 none to 1) | `engine-h9-newrenderer.patch` |
| `h9_nr_probe_blend` | `1` | h9_newrenderer: where two parts of one floor or wall meet, their reflections and lamps fade into each other (0 a hard line, 1 on) | `engine-h9-seams.patch` |
| `h9_nr_probe_size` | `128` | h9_newrenderer: a probe cubemap's face size (32 to 512) | `engine-h9-newrenderer.patch` |
| `h9_nr_probes` | `64` | h9_newrenderer: most reflection probes a map gets (0 none, up to 128) | `engine-h9-newrenderer.patch` |
| `h9_nr_puddles` | `0` | h9_newrenderer: shallow reflective puddles on outdoor floors that ripple when walked through (0 off, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_reflect_base` | `0.82` | h9_newrenderer: every world and brush surface reflects as the glossy floors do; below 1 rough surfaces reflect a little weaker and softer (0 each material its own, 0.82 default, 1 as strong as the floors, up to 3) | `engine-h9-newrenderer.patch` |
| `h9_nr_reflections` | `1` | h9_newrenderer: cubemap reflections on metal, glass and tile (0 off, 1 normal, up to 3) | `engine-h9-newrenderer.patch` |
| `h9_nr_shade_scale` | `0` | h9_newrenderer: the resolution the lighting is worked out at (0 automatic: about 1280 x 720 worth of pixels, full above none; 0.25 to 1 that fraction of the screen, 1 full) | `engine-h9-newrenderer.patch` |
| `h9_nr_shadow_budget` | `8` | h9_nr_shadows: lamps whose shadow map is drawn again in one frame (new lamps first, then lamps with a model in reach; 1 to 256) | `engine-h9-newrenderer.patch` |
| `h9_nr_shadow_dist` | `6144` | h9_nr_shadows: a lamp whose reach ends farther from the eye than this casts no shadow map (its light stays); on an open map every lamp in sight had one drawn (0 no limit) | `engine-h9-farcull.patch` |
| `h9_nr_shadow_max` | `0` | h9_nr_shadows: how many lamps cast shadows at most (0 every lamp the view can see) | `engine-h9-newrenderer.patch` |
| `h9_nr_shadow_res` | `4096` | h9_nr_shadows: the shadow atlas's size (2048, 4096 or 8192; bigger holds more lamps at full size) | `engine-h9-newrenderer.patch` |
| `h9_nr_shadow_self` | `1` | h9_nr_shadows: your own player casts a shadow in first person too (0 off, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_shadows` | `1` | h9_newrenderer: shadow maps for every lamp the view can see, cast by the world and by players and models (0 off, 1 on; h9_nr_shadow_max caps them) | `engine-h9-newrenderer.patch` |
| `h9_nr_sheet` | `1` | h9_newrenderer: the lamps, probes and shadow lamps of all the map's faces lie on the graphics card, and a texture's faces are drawn in one go: the same picture, far fewer draw calls (1 where a scene has enough of them to gain by ... | `engine-h9-nrsheet.patch` |
| `h9_nr_ships` | `1` | h9_newrenderer: the map's light on ships, changing as they move, and their shade on the ground (0 off: drawn as baked, 1 on, between: part of it) | `engine-h9-shiplight.patch` |
| `h9_nr_slots` | `1` | h9_newrenderer: 1: for a door, a lamp or another thing of the map only the textures it has are gone through (the same picture, less work on a map with many textures and many such things); 0: all of the map's, as before | `engine-h9-nrslots.patch` |
| `h9_nr_specular` | `1` | h9_newrenderer: highlights from the map's lights (0 off, 1 normal, up to 3) | `engine-h9-newrenderer.patch` |
| `h9_nr_ssr` | `1` | h9_newrenderer: screen-space reflections of what is on screen, over the probes (0 off, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_tonemap` | `1` | h9_newrenderer: roll bright light off softly instead of clipping it to white (0 off, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_viewmodel` | `1` | h9_newrenderer: metal and lighting on the view model (0 drawn as before) | `engine-h9-newrenderer.patch` |
| `h9_nr_water` | `1` | h9_newrenderer: water that reflects, shows what lies under it and ripples where someone moves through it (0 drawn as before, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_water_mirror_dist` | `4096` | h9_nr_water_reflect 2: water this near gets the mirror, farther water the reflection probes; models farther than twice this are left out of the mirror (0 no limit) | `engine-h9-farcull.patch` |
| `h9_nr_water_reflect` | `2` | h9_newrenderer: water reflections (0 none, 1 the reflection probes only, 2 a mirror of the scene on the main water plane in view) | `engine-h9-newrenderer.patch` |
| `h9_nr_water_refract` | `1` | h9_newrenderer: see through water to what lies under it, tinted with depth (0 the water's texture as before, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_water_ripples` | `1` | h9_newrenderer: rings on water where players, NPCs and objects move, land or are hit (0 off, 1 on) | `engine-h9-newrenderer.patch` |
| `h9_nr_wetmodels` | `1` | h9_newrenderer: snow and rain on people and creatures in the weather (0 off, 1 on) | `engine-h9-weather.patch` |
| `h9_r_fogcull` | `1` | leave out the world and models past the depth where a map's linear fog is all of its colour, so they cost nothing (0 draw them) | `engine-h9-farcull.patch` |
| `h9_r_speedslog` | `0` | once a second in the console: the frame rate (mean and slowest frame) and the world, model and sprite polygons and models drawn, a frame's mean (0 off) | `engine-h9-farcull.patch` |
| `h9_r_studio_lodpx` | `1` | a far model is drawn with fewer triangles, none of its corners moved more than this many pixels (0 every model whole); not saved | `engine-h9-farcull.patch` |
| `h9_r_studio_minpx` | `8` | leave out a model that is not a player or a creature when its bounding sphere's radius covers fewer pixels than this on screen (0 draw them all); not saved, so a new default reaches everyone | `engine-h9-farcull.patch` |
| `h9_radio_buffer` | `4` | H9: internet radio, the seconds of audio it holds (2 to 15) | `engine-h9-radio.patch` |
| `h9_radio_debug` | `0` | H9: internet radio, each step of the connection in the console | `engine-h9-radio.patch` |
| `h9_radio_lan` | `0` | H9: 1 lets internet radio play a station on a loopback or private address (a server cannot set it) | `engine-h9-radio.patch` |
| `h9_studio_corners` | `1` | a model's corners are worked out and sent once each, not once for every strip that names them: the same picture, less work (0 as before); not saved | `engine-h9-corners.patch` |
| `h9_studiocache` | `1` | with r_studiocache 1: 1: the hit boxes of up to 512 models are kept, so that a shot or a look at a crowd does not work them out again and again (the same boxes); 0: of about six, as before | `engine-h9-studiocache.patch` |
| `h9_upscale` | `1` | upscale the scene rendered with r_scene_scale with AMD FSR 1, EASU then RCAS (0 off, 1 on) | `engine-h9-upscale.patch` |
| `h9_upscale_sharp` | `0.84` | how strongly h9_upscale sharpens (RCAS): 0 none, 1 the most, 0.84 is AMD's recommended 0.25 stops | `engine-h9-upscale.patch` |
| `h9_world_batch` | `1` | without gl_vbo: 1: the world's faces with one texture go to the graphics driver in one call (the same picture, much less work a frame on a large map); 0: each on its own, as before | `engine-h9-worldbatch.patch` |
| `h9_world_flat` | `1` | without gl_vbo: 1: what a frame needs of the world's plain faces lies side by side in the memory and is read once for all passes (the same picture, less work a frame on a large map; needs h9_world_batch 1, with h9_newrenderer ... | `engine-h9-worldflat.patch` |
| `h9_world_list` | `1` | without gl_vbo: 1: the triangles of the world's faces in view are listed once a frame, on the graphics card, for the textures, the details, the lightmaps and h9_newrenderer's pass (the same picture, less work a frame on a large ... | `engine-h9-worldlist.patch` |
| `sv_h9_relayonly` | `0` | H9: 1: nobody joins this game but its own player and those who come through havoc9.org's relay (a ship in open space; the roleplay plugins set it) | `engine-h9-ships.patch` |
| `ts_intro` | `1` | play the intro video before the main menu | `engine-h9-intro.patch` |
| `ts_intro_vol` | `1` | how loud the intro video is: 0 silent, 1 full | `engine-h9-intro.patch` |
| `ts_richpresence` | `1` | show your game on Discord (Rich Presence): 1 = on, 0 = off | `engine-h9-presence.patch` |

**Set by the engine itself.** These carry state between the engine and the menu or the plugins. Read them, do not set them.

| Cvar | Default | What it holds | Patch |
|---|---|---|---|
| `_h9_disconnected` | `1` | H9: 1 while the client has no server, no join and no map loading (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9_drop` | (empty) | H9: why the last join or game ended (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9_logout_wait` | `0` | H9: seconds this server counts down before a disconnect leaves it (set by the server, ARP_H9Logout) | `engine-h9-logout.patch` |
| `_h9browse` | `0` | H9: the mods page in Browse Content: 0 closed, 1 loading, 2 there, 3 failed, 4 not open yet, 5 not linked (set by the engine, cl_h9browse.c) | `engine-h9-mods.patch` |
| `_h9browse_ask` | (empty) | H9: what the mods page asks the player for: remove &lt;number&gt;; h9_browse yes or no answers (set by the engine) | `engine-h9-mods.patch` |
| `_h9browse_terms` | `0` | H9: the version of the mods pages' terms this game's account has agreed to, terms_seen.ini (set by the engine) | `engine-h9-mods.patch` |
| `_h9browse_text` | (empty) | H9: why the mods page cannot be shown (set by the engine) | `engine-h9-mods.patch` |
| `_h9hd` | `0` | H9: 1 the main menu offers the HD textures, once: not installed here and not declined for good, 2 the same because h9_hdoffer show asked (set by the engine, cl_h9update.c) | `engine-h9-hdoffer.patch` |
| `_h9idl` | `0` | H9: 1 in a game that answers its own listen server's h9_idlisten (set by the engine, cl_h9listen.c) | `engine-h9-listen.patch` |
| `_h9idv` | `0` | H9: 1 while this game can answer the presence ID proof (set by the engine, cl_idproof.c) | `engine-h9-idproof.patch` |
| `_h9join` | `0` | H9: 1 while the join screen is up (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_file` | (empty) | H9: the file the join screen downloads (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_fileprog` | `0` | H9: that file's progress, 0 to 100 (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_loads` | (empty) | H9: the map that loads, for the join screen's picture (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_map` | (empty) | H9: the map the join screen loads (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_mapnext` | (empty) | H9: the map a map change brings, for the join screen (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_mode` | (empty) | H9: the mode that map plays, for the join screen (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_next` | (empty) | H9: what the next trip is, set by the menu or the client right before it begins | `engine-h9-joinscreen.patch` |
| `_h9join_say` | (empty) | H9: what the trip is, for the join screen (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_server` | (empty) | H9: the server the join screen joins (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_stage` | (empty) | H9: the join screen's stage (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9join_total` | (empty) | H9: the downloads together, for the join screen (set by the engine) | `engine-h9-joinscreen.patch` |
| `_h9link_account` | (empty) | H9: the havoc9.org account this game is linked to (set by the engine) | `engine-h9-link.patch` |
| `_h9link_code` | (empty) | H9: the code h9_link shows (set by the engine) | `engine-h9-link.patch` |
| `_h9link_flow` | `0` | H9: h9_link's code: 0 none, 1 asking, 2 waiting for its approval, 3 linked, 4 failed (set by the engine) | `engine-h9-link.patch` |
| `_h9link_site` | `havoc9.org` | H9: the site h9_link's code comes from, as the player reads it (set by the engine) | `engine-h9-link.patch` |
| `_h9link_text` | (empty) | H9: where h9_link stands, in words (set by the engine) | `engine-h9-link.patch` |
| `_h9lnk` | `0` | H9: 1 while this game is linked to a havoc9.org account (set by the engine, cl_h9link.c) | `engine-h9-link.patch` |
| `_h9modget` | (empty) | H9: the mod that is being fetched, for the menu: step, mod, release, percent, older, size, bytes to fetch, name, version, the version here, host, text, made for (set by the engine, cl_h9modget.c) | `engine-h9-modfiles.patch` |
| `_h9mods_news` | `0` | H9: goes up when the mods have changed without the menu, for the menu | `engine-h9-mods.patch` |
| `_h9mods_note` | (empty) | H9: why the mods are left out in this game, for the menu | `engine-h9-mods.patch` |
| `_h9mods_told` | (empty) | H9: which mod was removed and why, for the menu | `engine-h9-mods.patch` |
| `_h9mods_wait` | `0` | H9: how many changes to the mods wait for the next start, for the menu | `engine-h9-mods.patch` |
| `_h9p2p_host` | `0` | H9: this game's relay session: 0 none, 1 no answer yet, 2 up, 3 lost (set by the engine, net_h9p2p.c) | `engine-h9-ships.patch` |
| `_h9p2p_join` | `0` | H9: the relay to the game this player joined: 0 none, 1 no answer yet, 2 up, 3 lost (set by the engine, net_h9p2p.c) | `engine-h9-ships.patch` |
| `_h9rel` | (empty) | H9: the release of this game, sent to every server (h9_release.txt) | `engine-h9-presence.patch` |
| `_h9ship_text` | (empty) | H9: how the way aboard a ship goes, in words (set by the engine, cl_h9ships.c) | `engine-h9-ships.patch` |
| `_h9ships` | `0` | H9: the list of ships: 0 not asked yet, 1 read, 2 this game is not linked, 3 no answer (set by the engine, cl_h9ships.c) | `engine-h9-ships.patch` |
| `_h9ships_gen` | `0` | H9: counts the changes of the list of ships (set by the engine, cl_h9ships.c) | `engine-h9-ships.patch` |
| `_h9srv` | (empty) | H9: the servers havoc9.org names, each with its verdict (set by the engine, cl_h9auth.c) | `engine-h9-serverauth.patch` |
| `_h9srv_gen` | `0` | H9: 0 until the list of servers was read, then counts its changes (set by the engine, cl_h9auth.c) | `engine-h9-serverauth.patch` |
| `_h9sv_outs` | (empty) | H9: who was kicked or banned last, for the server's plugins (set by the engine, sv_filter.c) | `engine-h9-outs.patch` |
| `_h9upd` | (empty) | H9: empty not asked yet, 0 up to date, 1 another build is published, 2 havoc9.org could not be reached, 3 the check is off (set by the engine, cl_h9update.c) | `engine-h9-update.patch` |
| `_h9upd_build` | (empty) | H9: the build havoc9.org publishes (set by the engine, cl_h9update.c) | `engine-h9-update.patch` |
| `_h9upd_have` | (empty) | H9: this game's build, h9_release.txt (set by the engine, cl_h9update.c) | `engine-h9-update.patch` |
| `_h9upd_info` | (empty) | H9: the patch's size, what files differ, or why the site's certificate was refused, for the menu's hint (set by the engine, cl_h9update.c) | `engine-h9-tlsverify.patch` |
| `_h9upd_msg` | (empty) | H9: why the last h9_update could not start, empty for none (set by the engine, cl_h9update.c) | `engine-h9-update.patch` |
| `_h9upd_msgn` | `0` | H9: how many times h9_update could not start, for the menu (set by the engine, cl_h9update.c) | `engine-h9-update.patch` |
| `_h9upd_new` | (empty) | H9: the update that came out while this game runs, for the menu's question (set by the engine, cl_h9update.c) | `engine-h9-updatenow.patch` |
| `_h9updp` | `0` | H9: 1 while the update screen is up (set by the engine, cl_h9update.c) | `engine-h9-updatescreen.patch` |
| `_h9updp_bar` | `0` | H9: the update screen's bar, 0 to 100 (set by the engine, cl_h9update.c) | `engine-h9-updatescreen.patch` |
| `_h9updp_err` | (empty) | H9: why the update ended, for the menu's box (set by the engine, cl_h9update.c) | `engine-h9-updatescreen.patch` |
| `_h9updp_line` | (empty) | H9: the update screen's megabytes, files and time left (set by the engine, cl_h9update.c) | `engine-h9-updatescreen.patch` |
| `_h9updp_log` | (empty) | H9: the last lines of what the update did, the newest last (set by the engine, cl_h9update.c) | `engine-h9-updatescreen.patch` |
| `_h9updp_stage` | (empty) | H9: what the update screen says happens (set by the engine, cl_h9update.c) | `engine-h9-updatescreen.patch` |
| `_h9updp_title` | (empty) | H9: what the update screen updates (set by the engine, cl_h9update.c) | `engine-h9-updatescreen.patch` |
| `h9_newrenderer_fit` | `0` | what h9_newrenderer_mode auto does on this PC, and why (1 the new renderer, 0 the old; read-only) | `engine-h9-nrauto.patch` |

## Part 2: the module (the mod's own libraries)

reTS is the mod's game library (`mp.dll`) and client library (`client.dll`), rebuilt from the Half-Life SDK. These are the cvars H9 adds to them.

| Cvar | Default | What it does | In |
|---|---|---|---|
| `_h9arpvgui` | `1` | the userinfo key through which the server learns whether this game draws Apollo RP's menus as panels (set from cl_h9_arpvgui) | client library |
| `_h9bank` | `0` | the userinfo key the server reads, 1 or 0 | client library |
| `_h9corpse` | `1` | His game says it draws a dead player's body with the look its player had (H9Corpse): the server sends the look to games that say 1 (reTS dlls\ts_deadcorpse.cpp). | client library |
| `_h9f` | (empty) | a plain cvar of the key's name, so that config.cfg never keeps _h9f as a setinfo line | client library |
| `_h9hive` | `1` | the server sends H9Go "hive" only to a game that says it reads it (ARP_H9Gate) | client library |
| `_h9look` | (empty) | Frame: what the server may know of it (h9_uinfo.cpp puts it in the userinfo) | client library |
| `_h9qt` | `1` | the server sends H9QThrow only to a game that says 1 | client library |
| `_h9race` | `0` | the userinfo key through which the server learns whether this game draws the race HUD (set from cl_h9_racehud) | client library |
| `_h9rage` | `1` | the server sends H9Rage (Spice's red rage haze) only to a game that says it knows it | client library |
| `_h9rank` | (empty) | 2, the message this game reads, or empty, which takes no room in the userinfo | client library |
| `_h9shop` | `0` | the userinfo key the server reads | client library |
| `_h9sttab` | `2` | the window's protocol (PROTOCOL), in the userinfo from the connect on | client library |
| `_h9wx` | `1` | the server sends H9Weather only to a game that says it knows it | client library |
| `cl_h9_aimplaque` | `1` | the teammate under the crosshair as a plaque (his name, class, health and armour over a bar), with TS's own green name left out, on a server that sends it (tsm_hover_plaque; 1); 0 | client library |
| `cl_h9_alwayswalk` | `0` | 1: you walk by yourself and hold the walk key (+speed, Shift) to run; 0: you run and the key walks. | client library |
| `cl_h9_arp_ui` | `1` | the new look of Roleplay's and Adventure's windows, menus, HUD and scoreboard (1); 0: the look of before, with the same buttons. | client library |
| `cl_h9_arpfeed` | `1` | what Apollo RP tells you (its [ARP] lines) in the event log at the bottom left (1); 0: in the chat. | client library |
| `cl_h9_arphud` | `1` | Apollo RP's HUD as panels (1); 0: the server's text HUD instead, all of it, and the panels' other switches do nothing. | client library |
| `cl_h9_arphud_icon` | `1` | the picture of an item lying on the floor, above the notice that names it; 0 leaves the notice as text alone | client library |
| `cl_h9_arphud_needs` | `1` | the needs (1): the second panel, with hunger as a bar, and the line under it when starving; 0 hides the panel, not as text either. | client library |
| `cl_h9_arphud_ooc_lines` | `6` | its text lines under the title row (6): the newest messages that fit, the oldest go off the top. | client library |
| `cl_h9_arphud_ooc_msglines` | `2` | the most lines one message takes in it | client library |
| `cl_h9_arphud_ooc_wide` | `26` | the OOC panel's width in percent of the screen's (26): the third HUD, "[OUT OF CHARACTER]", is a frame of a fixed size that never widens or grows with the text, nor | client library |
| `cl_h9_arphud_plaque` | `1` | what you look at -- a property door, an NPC, a player -- as a plaque (1): a plate of one width in the notice's place, its heading and fields in upper case, the affiliation and the status | client library |
| `cl_h9_arphud_shrink` | `1` | the first panel in a smaller size while TS's weapon select (the five columns at the top left) is open (1), its own size again when the select shuts; 0 leaves it as it is all the | client library |
| `cl_h9_arpinv` | `1` | Apollo RP's inventory, the exchange of goods and the search of a handcuffed player as windows you click and drag (1); 0 keeps the text inventory, and the game tells servers so | client library |
| `cl_h9_arpvgui` | `1` | Apollo RP's menus as panels (1); 0: its text menus, the other panels as they are. | client library |
| `cl_h9_bank_place` | (empty) | where the player put the bank window; the game writes it | client library |
| `cl_h9_bankwin` | `1` | a bank and an ATM as a window (1), where the server has it (arp_h9_bank_window); 0: their text menus. | client library |
| `cl_h9_blade_block` | `0` | how you pick the side the guard covers (0): 0 as cl_h9_blade_dir, 1 the mouse, 2 the movement keys, 3 by itself, the side the blow comes from, for more stamina (h9_blade_cost_auto). | client library |
| `cl_h9_blade_dir` | `0` | the katana's direction: 0 the way the mouse was flicked, 1 the movement keys | client library |
| `cl_h9_blade_enemymarker` | `1` | an enemy's katana: a purple arrow around the crosshair on the side to block, green once your guard is there, and a bar on him while he guards (1). | client library |
| `cl_h9_blade_marker` | `1` | the marker of your katana's direction at the crosshair (1). | client library |
| `cl_h9_body` | `1` | your own legs and lower body when you look down in first person (1); 0: none, as in TS 3.0. | client library |
| `cl_h9_body_back` | `16` | how far behind your eyes your first-person body stands (16) | client library |
| `cl_h9_body_cut` | `14` | how far under your eyes your first-person body begins (14) | client library |
| `cl_h9_body_front` | `1` | kicking legs are drawn in front of walls and players (1); 0: in the world | client library |
| `cl_h9_breath` | `1` | breath in the cold (1). | client library |
| `cl_h9_buyauto` | `1` | the equipment menu comes up by itself when the server opens a buy window (1), in the freeze of a round under tsm_loadoutrework 1; 0: only the buy key (bind one to "buy") | client library |
| `cl_h9_charnames` | `1` | the scoreboard on roleplay and adventure maps: the name of the character (1), the player's name behind it as well (2), the player's name only (0). | client library |
| `cl_h9_ctxmenu` | `1` | the menu of the use key (E) on a player (1): a list of what you can do to him, with a cursor, in place of the exchange offer; greyed rows say why they cannot be chosen. | client library |
| `cl_h9_entmod_ui` | (empty) | the EntMod maps' own switch for a day (1.75), h9_customvgui now: a 0 saved then becomes h9_customvgui 2, once | client library |
| `cl_h9_faction_place` | (empty) | "": in the middle, as large as at first | client library |
| `cl_h9_factionwin` | `1` | /faction as a window (1), where the server has it (arp_h9_faction_window); 0: its text menus. | client library |
| `cl_h9_footprints` | `1` | prints of feet (1): in snow and in sand, both renderers; wet ones for about 10 steps after a rain puddle, a little green from acid rain, carried indoors, dry in about a minute; bloody boots print blood instead. A vehicle worn as a player model (cm_, v_ or veh_ in its name, or no mesh on its feet) leaves none. Not under cl_h9_gore | client library |
| `cl_h9_footprints_debug` | `0` | 1: every two seconds, why steps leave no print (what the ground code knows, and what the steps since came to); 2: and a line for every step. For bug reports; not saved | client library |
| `cl_h9_freekeys` | `0` | which newer commands have been given their key where it was free: 1 ts_stats (P), 2 arp_storegun (O), 4 ms_ability grenade (J, on any map). | client library |
| `cl_h9_gatetravel` | `1` | your game goes through the gate of a city into an adventure match of its own (1), and follows the leader you are tagged to into his own game; 0: it stays on this server. | client library |
| `cl_h9_gestures` | `1` | the arm moves players' models show with the red laser MG42 (1): on a reload the left hand goes down to the drum and back, then up to the cover and back; when the bipod unfolds or | client library |
| `cl_h9_gore` | `2` | what you see of a server's gore (2): 0 nothing, 1 blood alone, 2 limbs too. | client library |
| `cl_h9_gore_bodyblood` | `1` | blood on bodies at all (1): where they were hit, splashed on bystanders, on boots and on your own hands, in both renderers; 0 none, the pools, sprays and prints stay | client library |
| `cl_h9_gore_dm` | `50` | how long the blood lasts on a map of TS's own deathmatch (its name begins ts_), in percent of its time elsewhere (50: marks and pools 22 seconds, lumps 15). | client library |
| `cl_h9_gore_footprints` | `1` | feet that stepped in blood leave prints, left and right, each fainter than the last, for about 22 steps in the blood's own colour (1); running smears them, crouching keeps them | client library |
| `cl_h9_gore_gibscale` | `0.5` | the size of those gibs (0.5; 1 as Half-Life has them). | client library |
| `cl_h9_gore_hands` | `1` | blood on your own first-person hands (1). | client library |
| `cl_h9_gore_headgibs` | `8` | the gibs a burst head throws besides its own pieces (8): a skull, bones and meat. | client library |
| `cl_h9_gore_log` | `0` | each of its messages in the console (0) | client library |
| `cl_h9_gore_splash` | `1` | blood from others' wounds, gibs and lost limbs on whoever stands near, as scattered drops on the side facing it (1). | client library |
| `cl_h9_gore_spurts` | `1` | a hit spurts from the wound: a few drops, a spray and a mist out of it, more with a harder hit (capped), a heavy one in two or three weaker pulses over a second (1). | client library |
| `cl_h9_gore_stains` | `150` | seconds blood stays on the living (150), fading only at the end; 0 until washed off or death; rain, water and coming back clean it; shorter under cl_h9_gore_dm | client library |
| `cl_h9_gore_stains_cover` | `35` | the most of one part of a body the blood may cover, percent (35); 5 the least | client library |
| `cl_h9_gore_trails` | `1` | the wounded drip as they move, more when badly hurt and moving fast, the worst leaving a thin smeared trail; a dragged or crawling body smears (1). | client library |
| `cl_h9_gore_wade` | `1` | a fresh pool is something to step in (1): a quiet squelch, a few drops kicked up, bloody feet and a smear through it; with h9_newrenderer 1 the pools are drawn as liquid | client library |
| `cl_h9_heli_chase` | `1` | Strategy's helicopter: 1 your view from behind it, 0 from your seat's eye (R in a helicopter switches it). | client library |
| `cl_h9_heli_sounds` | `1` | Strategy's helicopters: 1 the turbine, a hurt engine and the crew's warning tone, 0 the blades alone. | client library |
| `cl_h9_implantfx` | `1` | how strong the implants' screen effects are for you (the Sandevistan's green tint and the trail at the screen's edges): 1 full, 0 off, between them fainter | client library |
| `cl_h9_implantpose` | `1` | H9: the left hand's gesture when an implant is used, mine and the others' (0 off) | client library |
| `cl_h9_keyhelp` | `1` | 1 (default): that list comes up by itself the first time you play an adventure map, and the first time you play a roleplay map, after the game was started. | client library |
| `cl_h9_keys_rally` | `rally` | The key layout while driving: the file ts\h9\keys\&lt;name&gt;.txt. | client library |
| `cl_h9_linkicons` | `1` | the scoreboard's link icons (1): a green chain on a proven havoc9.org account, a red broken one on anyone else, H9's grey helmet on a bot; 0 leaves them out. | client library |
| `cl_h9_log_keys` | `1` | PgUp and PgDn look back through the event log at the bottom left (1): PgUp shows older lines a page at a time (the first press brings back the newest if they had faded), PgDn newer ones, and PgDn at the | client library |
| `cl_h9_marks` | `1` | the marks a server shows through the walls (1): Assault's capture points, Capture the Uplink's zones and uplink, Capture the Flag's flags and pads, drawn on the screen | client library |
| `cl_h9_marks_strip` | `1` | the row of those marks under the top notices (1) | client library |
| `cl_h9_match_ui` | `1` | the match modes (Team Elimination, Siege, Uplink, Assault, Capture the Flag, Wave Survival, Mech Warrior, every h9_tdm_ map) and the race and rally maps wear the dark | client library |
| `cl_h9_menu_doubleclick` | `0` | 1: a click there only marks the choice, and a second one picks it; 0: one click picks (0). | client library |
| `cl_h9_minimize` | `1` | the "_" and "^" on ARP windows and menus, and the tabs of minimized windows (0: none) | client library |
| `cl_h9_minimized` | (empty) | what is kept rolled up, closed or minimized, on every server and in later games: HUD panels by title, windows by kind and title; empty keeps nothing. | client library |
| `cl_h9_muzzlecrack` | `1` | the crack of a weapon fired towards you (1) | client library |
| `cl_h9_muzzlecrack_dist` | `768` | the distance at which the crack of a weapon fired towards you is gone (768) | client library |
| `cl_h9_nearmiss` | `1` | rounds that pass close to you whizz on their path (1); 0: TS's own sound | client library |
| `cl_h9_npc_cursor` | `1` | a menu that asks for the mouse (an ARP salesman's, arp_npc_cursor) brings the cursor up while it is open (1); 0 keeps it keys-only. | client library |
| `cl_h9_npc_gait` | `1` | a creature in a TS player model that walks with a weapon holds it with its upper body (0: as the server plays it) | client library |
| `cl_h9_ownweapons` | `1` | your own weapon models: with a server's custom hands on (h9_customhands), a models\v_*.mdl of your own that is not the stock file is drawn in place of the server's hands copy (1, saved); | client library |
| `cl_h9_quickthrow_view` | `1` | 1: the key J's grenade toss by the left arm in the view; 0: not | client library |
| `cl_h9_racefx` | `1` | 0: none of the cars' effects below are drawn. | client library |
| `cl_h9_racefx_debug` | `0` | 1: once a second the console says what the effects see (cars, marks, sprites); for finding why an effect is missing (0; not saved) | client library |
| `cl_h9_racefx_lights` | `1` | The lights of a car. | client library |
| `cl_h9_racefx_marks` | `1` | Tyre marks on the ground. | client library |
| `cl_h9_racefx_shadow` | `1` | The shadow under a car. | client library |
| `cl_h9_racefx_spray` | `1` | Dust, snow, splashes and smoke behind the wheels. | client library |
| `cl_h9_racehud` | `1` | the race HUD (lap, place, times, the results board) drawn by this game (1); 0 gives the server's text lines instead. | client library |
| `cl_h9_raceweather` | `0` | snow or rain drawn over the map outside rally mode: 0 none (the default), 1 snow, 2 rain; a map's config sets it, not saved | client library |
| `cl_h9_ragdoll` | `1` | the bodies of dead players, bots and monsters of human shape fall, slump and come to rest as bodies do (ragdolls), seen by your game alone; the server's body stays where it lies, within | client library |
| `cl_h9_ragdoll_max` | `8` | how many fall at once (8); the others wait where they are. | client library |
| `cl_h9_rage` | `1` | how strong Spice's red rage haze and the flicker of its withdrawal are for you: 1 full, 0 off, between them fainter | client library |
| `cl_h9_rally_chrome` | `1` | the windscreen's overlay in the interior view (1), HL Rally's rally_chrome | client library |
| `cl_h9_rally_log` | `0` | 1: the input model's frames (keys, throttle, steering) are written to rallylog/cl_&lt;map&gt;_&lt;date-time&gt;.txt in the game folder (0) | client library |
| `cl_h9_rally_manual` | `0` | the driver shifts the gears himself with h9_gearup and h9_geardown (0), HL Rally's rally_manual | client library |
| `cl_h9_rally_mouse` | `1.0` | the mouse's steering is multiplied by this (1.0) | client library |
| `cl_h9_rally_rearview` | `1` | the mirror in the interior view (1), HL Rally's rally_rearview | client library |
| `cl_h9_rallycam_dist` | `40` | how far behind the car the chase camera is (40), HL Rally's cam_wishdist | client library |
| `cl_h9_rallycam_fov` | `90` | the field of view while driving (90); 0 leaves the player's own | client library |
| `cl_h9_rallycam_pitch` | `15` | how far down the chase camera looks, on top of the slope of the car's velocity (15) | client library |
| `cl_h9_rallycam_pivot` | `10` | the height above the car's origin the chase camera pivots on (10) | client library |
| `cl_h9_rallyfx_shadowdiv` | `4` | the subdivisions of a rally car's shadow (4), HL Rally's rally_shadows; a value under 1 draws no shadow | client library |
| `cl_h9_rallyfx_skidtime` | `45` | how long a rally car's skid mark stays on the ground (45), HL Rally's rally_skidmarktime | client library |
| `cl_h9_rallysnd_3dchannels` | `4` | how many other cars at most have their engine heard from where they are (4), HL Rally's rally_sound_3dchannels | client library |
| `cl_h9_rallyview` | `4` | the camera on a rally car: 0 chase, 1 TV, 2 bonnet, 3 side, 4 interior (the default is 4; a new map sets it back to 4); not saved. | client library |
| `cl_h9_rank_place` | (empty) | where the player put the rank window; the game writes it | client library |
| `cl_h9_rankwin` | `1` | a recruiter's "Ranks and promotion" as a window (1), where the server has it (arp_h9_ranks_window); 0: its menu, as with h9_customvgui 0. | client library |
| `cl_h9_rarity_sheen` | `1` | a rolled weapon's brief pass of light in its grade's colour, now and then (0 none, up to 3 stronger) | client library |
| `cl_h9_scoreboard_scroll` | `1` | a scoreboard column too long for the board even at its shortest rows scrolls (1): the mouse wheel, or PgUp/PgDn, while the board is held open -- the column under the pointer, | client library |
| `cl_h9_shield` | `1` | combat shielding: 1 the shells round players are drawn, 0 not. | client library |
| `cl_h9_shield_own` | `1` | how strongly you see your own shell in first person (1); 0 the weapon bar's figure alone. | client library |
| `cl_h9_shiptravel` | `1` | your game goes along when the ship you are aboard flies to another server or to open space (1); 0: it stays on this server | client library |
| `cl_h9_shovepose` | `1` | a shove or a press (h9_shovemod) moves the player's arms, in your own view and on every player you see (1); 0: no arm moves for either. | client library |
| `cl_h9_show_reinforce` | `1` | the line that counts down this side's next respawn wave (1); 0 hides it, whatever the server's tsm_show_reinforce says | client library |
| `cl_h9_splashes` | `1` | a foot in a rain puddle splashes (1): drops that arc out and fall, a ring and a quiet wet step, more at a run and from a landing, hardly any crouched; a foot in a fresh pool of blood | client library |
| `cl_h9_st_aim_sens` | `1` | the mouse while aiming: 1 slowed as much as the view is closer, less slower. | client library |
| `cl_h9_st_aim_toggle` | `0` | Strategy, aiming its own guns: 0 hold attack2, 1 press it to aim and again to stop. | client library |
| `cl_h9_st_blast` | `1` | Strategy: 1 the fire of a blast is short and its smoke thin and grey, 0 as TS's. | client library |
| `cl_h9_st_callouts` | `0.8` | Strategy: how loud the side's voice on the radio is (0.8); 0 off. | client library |
| `cl_h9_st_cam_dist` | `5000` | the commander's view: the camera's distance as it opens (5000); the wheel changes it. | client library |
| `cl_h9_st_cam_edge` | `1` | the commander's view: 1 the cursor at the screen's edge pans; 0 not. | client library |
| `cl_h9_st_cam_pitch` | `60` | Strategy's commander's view: how far down the camera looks (60; 90 straight down). | client library |
| `cl_h9_st_cam_speed` | `1` | the commander's view: how fast it pans (1). | client library |
| `cl_h9_st_chatsound` | `1` | Strategy: a soft sound when another player writes in chat (1); 2 for team chat only; 0 the game's own sound. | client library |
| `cl_h9_st_chatsound_volume` | `0.5` | how loud it is (0.5). | client library |
| `cl_h9_st_farfire` | `1` | Strategy: guns and explosions far away have a dull, late sound of their own: its volume (1), 0 off. | client library |
| `cl_h9_st_gunfx` | `1` | Strategy's own ten guns: a larger muzzle flash, and tracers: 1 on, 0 as TS's guns. | client library |
| `cl_h9_st_gunsway` | `1` | Strategy: how much the army guns trail a turn, lean into a sidestep and dip on landing in one's own hands; less while aiming, 0 none. | client library |
| `cl_h9_st_hints` | `1` | Strategy's hints (1): a card with the keys the first times you take a seat, stand in a zone and so on; 0 none. | client library |
| `cl_h9_st_hints_seen` | (empty) | how often you have seen each hint; the game keeps it. | client library |
| `cl_h9_st_hitlines` | `0` | Strategy maps: "You hit the ... for 21 damage" and "... hits you" at the bottom left (1), or not (0; the hit marker says it). | client library |
| `cl_h9_st_hitmark` | `1` | Strategy: a marker at the crosshair and a quiet sound when your shot hurts an enemy: white a man, gold his head, amber corners a machine, grey nothing done, red the last | client library |
| `cl_h9_st_hitmark_volume` | `0.7` | how loud that sound is (0.7); 0 the marker alone. | client library |
| `cl_h9_st_impacts` | `1` | Strategy: a round sounds like what it strikes (earth, stone, metal, wood), sparks on machines and buildings, and snaps past when it was fired from afar: 1 on, 0 as TS. | client library |
| `cl_h9_st_markers` | `1` | Strategy's world markers, 1 the glow and the icons, 2 the icons alone, 0 off | client library |
| `cl_h9_st_mix` | `1` | Strategy's sound mix: the loud sounds share a budget, the radio gets room, steps stand out: 1 on, 0 the engine's plain sum, 2 on and its state in the console twice a second. | client library |
| `cl_h9_st_motd` | `0` | Strategy maps: the server's welcome text comes by itself at a join, before the window to pick a side (1), or not (0; the motd command shows it any time). | client library |
| `cl_h9_st_notices` | `1` | Strategy's notices as popups (1): the side's news (a vehicle or building lost, a zone taken, research done, the commander, the Lance...) as toasts under the radar at the | client library |
| `cl_h9_st_notices_max` | `3` | the notices on show at once (3; at most 2 for a plain soldier, cl_h9_st_simple 1); more wait in one "more notices" toast and the history. | client library |
| `cl_h9_st_notices_sound` | `1` | a soft sound for each new notice, by its priority (1); 0 silent. | client library |
| `cl_h9_st_plates` | `1` | Strategy: name and health over teammates and your side's vehicles, more under the crosshair (1); 0 the old green names and dots. | client library |
| `cl_h9_st_radar` | `1` | Strategy's round radar at the top right (1): nodes, zones in their holders' colours, your side's players, vehicles, truck and buildings, the enemies your side has spotted and the | client library |
| `cl_h9_st_radar_range` | `4000` | the radar's radius in units: 2000, 4000 or 8000 | client library |
| `cl_h9_st_radar_rotate` | `1` | 1: the radar turns with your view, what is ahead is up; 0: north is up. | client library |
| `cl_h9_st_radar_size` | `22` | the radar's diameter in percent of the screen's height (22). | client library |
| `cl_h9_st_sidemark` | `1` | Strategy: soldiers wear a cloth in their side's colour: the first side a band on each upper arm, the second a sash across the body, neutral defenders a belt (1); 0 none. | client library |
| `cl_h9_st_simple` | `1` | a plain soldier's screen (1): no next wave clock while you live, no dots for the AI units' ways, only the ore nodes near you, and the commander's calm notices only in the | client library |
| `cl_h9_st_teamcolors` | `1` | Strategy: vehicles and buildings of a side whose colour is not the shipped blue or red (st_side1_color to st_side4_color) wear that colour and its emblem (1); 0 as the models | client library |
| `cl_h9_st_ui` | `1` | the new look of Strategy's HUD, command view, scoreboard and E menus (1); 0: the look of before. | client library |
| `cl_h9_st_uiscale` | `1` | the size of Strategy's screens and HUD (1). | client library |
| `cl_h9_sttab` | `1` | Strategy's window on the menu key (1); 0: the server's text menu. | client library |
| `cl_h9_teamchat` | `1` | the team chat window (1): say_team in a window of its own, a copy of ARP's OOC panel (its size is cl_h9_arphud_ooc_wide, _lines and _msglines), titled [TEAM]; your say_team | client library |
| `cl_h9_teamchat_global` | `1` | 1: global chat is shown in the team chat window too, "[ALL]" before it, each name in its team's colour, and not in the chat area; 0: the window holds team chat only and global | client library |
| `cl_h9_tts` | `1` | Text to speech: 1 the players' chat and the game's lines are spoken (docs\TEXT_TO_SPEECH.txt); 0 never. | client library |
| `cl_h9_tts_engine` | `system` | which voices speak (saved) | client library |
| `cl_h9_tts_individual` | `1` | 1 gives a speaker who asked for no voice of his own one from his slot: another voice of his kind and a small step off its pitch (1), so a room of players does not sound alike. | client library |
| `cl_h9_tts_maxvoices` | `4` | the most voices that speak at once | client library |
| `cl_h9_tts_muffle` | `1.0` | how strongly a gas mask muffles the voices you hear (1); 0 not at all, 2 heavy. | client library |
| `cl_h9_tts_mydepth` | `0` | how deep (below 0) or high (above 0) others hear you (0). | client library |
| `cl_h9_tts_myvoice` | `0` | the voice others hear from you: the n-th voice of your kind on THEIR machine, wrapping round (0: each listener's game chooses; a new player is given one at random, once). | client library |
| `cl_h9_tts_npc_engine` | `auto` | as cl_h9_tts_engine, for what NPCs say | client library |
| `cl_h9_tts_pan` | `1` | 1 puts each voice in the ear it comes from (1; Windows, in stereo), 0 plays them all in the middle. | client library |
| `cl_h9_tts_robot` | `1` | a Mech's and a bot's voice through a robot filter (1); Windows only, the browser has no audio to filter. | client library |
| `cl_h9_tts_threads` | `0` | the threads the Kokoro helper synthesises with, 0 leaving it to the game | client library |
| `cl_h9_tts_voice_bot` | `0` | which of the voices in cl_h9_tts_voices a bot's voice is; 0 leaves it to the game | client library |
| `cl_h9_tts_voice_man` | `0` | which of the voices in cl_h9_tts_voices a man's voice is; 0 leaves it to the game | client library |
| `cl_h9_tts_voice_mech` | `0` | which of the voices in cl_h9_tts_voices a Mech's voice is; 0 leaves it to the game | client library |
| `cl_h9_tts_voice_set` | `0` | 1 once this player has a voice of their own, chosen or given at random the first time | client library |
| `cl_h9_tts_voice_woman` | `0` | which of the voices in cl_h9_tts_voices a woman's voice is; 0 leaves it to the game | client library |
| `cl_h9_tts_volume` | `1.0` | how loud the voices are, up to the ceiling the game sets | client library |
| `cl_h9_ui_opacity` | `1` | how solid the panels of the HUD and the windows are (1; Customize, Game options); text, icons and bars stay as they are. | client library |
| `cl_h9_uinfo_pack` | `1` | 1 (default): H9's one-flag userinfo keys (_h9corpse, _h9wx, _msabil, ...) go to a server that reads it as ONE key, _h9f, which leaves room in the userinfo for TS's team key; 0 sends | client library |
| `cl_h9_usehint` | `1` | beside the crosshair stands what your use key does with what you look at, "Press E to use" (1); 0: only the server's own texts say it. | client library |
| `cl_h9_veh_chase` | `0` | Strategy's vehicles, in a seat that lays a gun: 0 the view is its sight, 1 from behind the vehicle (R in such a seat switches it). | client library |
| `cl_h9_veh_chase_drive` | `1` | the same for the driver and the passengers: 1 (the default) from behind the vehicle, 0 the seat's eye. | client library |
| `cl_h9_veh_crew` | `1` | the people in a vehicle's open seats: 1 each player's own model, his hands on the gun or the wheel; 0 nobody (the buggy keeps its own figures). | client library |
| `cl_h9_veh_debug` | `0` | Strategy's vehicles: 1 writes the state of the driver's prediction on his HUD. | client library |
| `cl_h9_veh_dust` | `2` | what a vehicle's wheels and tracks throw up: snow, sand or dirt in the ground's own colour, spray on wet ground (2); 1 half as much, 0 none. | client library |
| `cl_h9_veh_flash` | `1` | the fire, light and smoke at the muzzle of a vehicle's gun: 1 on, 0 off. | client library |
| `cl_h9_veh_follow` | `1` | 1: the driver's and passengers' view turns with the vehicle, and comes round behind it when the mouse is left alone; 0 it stays where it looked. | client library |
| `cl_h9_veh_fx` | `1` | exhaust from every vehicle in view, and what its wheels throw up: 1 on, 0 off. | client library |
| `cl_h9_veh_hud` | `1` | the vehicle crew's HUD (hull, armour by facing, guns, seats, the crosshair and where the gun points): 1 on, 0 off. | client library |
| `cl_h9_veh_lerp` | `1` | Strategy's vehicles: 1 another player's vehicle is drawn between its packets, so that it moves evenly; 0 where the last packet had it. | client library |
| `cl_h9_veh_marks` | `1` | Strategy's vehicles: 1 track and tyre marks on the ground behind every vehicle in view (a tank's links, the wheels' ribbons), 0 none. | client library |
| `cl_h9_veh_marks_life` | `30` | how long a track or tyre mark lasts before it fades away (2 to 300; 30). | client library |
| `cl_h9_veh_predict` | `1` | Strategy's vehicles: 1 your own vehicle moves on your screen the moment you press a key, and the server corrects it, eased; 0 it waits for the server. | client library |
| `cl_h9_veh_sens` | `1` | the mouse at a vehicle's gun, times (1 as on foot). | client library |
| `cl_h9_vgui` | `1` | a server's panels (1): the side and class menus and Apollo RP's menus on H9's purple art, in the game's fonts, their number keys as ever; ESC closes one. | client library |
| `cl_h9_vgui_b` | `196` | the blue part (0 to 255) of the colour of H9's panels | client library |
| `cl_h9_vgui_g` | `66` | the green part (0 to 255) of the colour of H9's panels | client library |
| `cl_h9_vgui_mouse` | `1` | while the cursor is up (M, I, an ARP salesman's menu), a click on a menu's choice or a panel's button picks it as its number key would (1). | client library |
| `cl_h9_vgui_r` | `138` | the red part (0 to 255) of the colour of H9's panels, the chat boxes and the typing bubble over heads, the line you type in and the console too; 138 66 196 is the default purple | client library |
| `cl_h9_vgui_scale` | `1` | the panels' size (1; the panels are a quarter smaller than they were before 2026-11-05, and 1.33 is that size again) | client library |
| `cl_h9_vgui_top` | `0` | how far down panels may start, from the top of the screen: 0 for 1.5% of the height (16 px at 1080); TS's own notices stand beneath the panels at the top (0) | client library |
| `cl_h9_viewdist` | `0` | your own view distance (0, default: as far as the server lets you; else 4096 and up): the haze is pulled in to end there and nothing is drawn past it; it can only shorten the | client library |
| `cl_h9_viewlog` | `0` | 1: the console logs the view model against the camera when they part; 2: every tenth of a second. | client library |
| `cl_h9_watersounds` | `1` | splashes, blasts in water, and the whizz under water (1) | client library |
| `cl_h9_watertrails` | `1` | bubbles behind rounds and grenades under water (1) | client library |
| `cl_h9_weather` | `2` | how much falls (2): 0 no rain or snow, 1 a third of it, 2 all. | client library |
| `cl_h9_weather_notice` | `1` | as the weather turns, a line in the event log ("A storm is brewing.") and a short blue flash of the screen when rain or snow begins, sand coloured for a sandstorm, green for acid rain | client library |
| `cl_h9_weather_rain` | `1` | how bright and thick the rain's streaks are, 0.5 to 1.5 (1); they take a light or a darker tone to show on dark and bright skies alike; in a match the storm's extra is left out. | client library |
| `cl_h9_weather_screen` | `1` | what lands on the lens of your view while it is out under the open sky, in first and third person alike: 1 subtle, the default; 2 more; 0 none. | client library |
| `cl_h9_weather_volume` | `0.8` | how loud rain, wind, sand and thunder are (0.8). | client library |
| `cl_h9_windows` | (empty) | "": every window in its own place | client library |
| `cl_h9_wrist` | `1` | your left wrist comes up with its light, and you hear it, while a window or menu of Apollo RP is open (1); 0: your own view stays as it is, the others still see it on you. | client library |
| `h9_armyguns` | `63` | the highest weapon id of Strategy's own guns the game library has (54 to 63); set by the library, read by the plugins: leave it | server library |
| `h9_arp_radar` | `1` | the radar of Roleplay and Adventure at the top left, where the server has one (1). | client library |
| `h9_arp_radar_range` | `1500` | units from the middle to the rim, 300 to 8000 | client library |
| `h9_arp_radar_rotate` | `1` | 1: it turns with you, ahead is up (1); 0: north is up. | client library |
| `h9_arp_radar_size` | `20` | its size, in percent of the screen's height (20). | client library |
| `h9_attach_answer` | (empty) | The game library's answer to h9_attach (the held weapon's attachments), read by the plugin h9_attachments: ok and the weapon's attachments, or why not (off, noplayer, dead, nogun, busy). | server library |
| `h9_blade` | `1` | 1: the katana cuts and guards in four directions (left, right, overhead, thrust), in every mode, Roleplay and Adventure too, and the knives guard in | server library |
| `h9_blade_arc` | `120` | degrees in front of him a guard covers, half of them to each side | server library |
| `h9_blade_arc_duel` | `180` | the same in the Duel mode: 180 is everything in front of him and nothing behind | server library |
| `h9_blade_bot_catch` | `50` | percent of the blades thrown at a bot that it tries to strike down. | server library |
| `h9_blade_bot_feint` | `20` | percent of its cuts that it only shows: its guard goes up instead, and it cuts from another side. | server library |
| `h9_blade_bot_parry` | `65` | percent of the blades raised at a bot that it guards against on the right side, when it guards | server library |
| `h9_blade_bot_perfect` | `30` | percent of its guards that it holds back until the cut comes down, to block just in time | server library |
| `h9_blade_bot_quick` | `30` | percent of a bot's cuts that are quick ones | server library |
| `h9_blade_bot_throw` | `4` | percent a second that a bot in a sword fight throws its blade at an enemy 160 to 500 units off: its guard goes up first. | server library |
| `h9_blade_bot_windup` | `0.3` | seconds a bot's blade is up at the least before it cuts, so that its side can be seen | server library |
| `h9_blade_charge` | `1.6` | times the katana's damage that one does, and the sweep behind you, in every mode | server library |
| `h9_blade_cost_auto` | `1.5` | times the price of a block whose side the player's game picked (cl_h9_blade_block 3) | server library |
| `h9_blade_cost_block` | `4` | blocking a quick cut or a knife | server library |
| `h9_blade_cost_block_charged` | `7` | blocking a held cut | server library |
| `h9_blade_cost_blocked` | `33` | to him whose cut was blocked, instead of the cut's own price | server library |
| `h9_blade_cost_charged` | `15` | stamina a held cut costs | server library |
| `h9_blade_cost_clash` | `0` | to each of two whose cuts met, instead of the cut's own price | server library |
| `h9_blade_cost_feint` | `20` | turning a raised cut into a guard | server library |
| `h9_blade_cost_guard` | `3` | stamina raising the guard costs | server library |
| `h9_blade_cost_hold` | `5` | holding it, for each second | server library |
| `h9_blade_cost_perfect` | `-25` | blocking just in time; below 0 it gives stamina back | server library |
| `h9_blade_cost_quick` | `8` | stamina (of 100) a quick cut costs | server library |
| `h9_blade_cost_tire` | `15` | holding a cut too long (h9_blade_tire), for each second | server library |
| `h9_blade_full` | `0.6` | seconds the key is held for the hardest cut | server library |
| `h9_blade_kick_wait` | `3` | seconds from one jump kick that hits to the next, with a katana or a knife in the hands and h9_blade 1. | server library |
| `h9_blade_kill` | `100` | stamina a kill gives back in the Duel mode, at most up to full. | server library |
| `h9_blade_log` | `0` | 1: every cut, block, clash and disarm in the server console | server library |
| `h9_blade_mirror` | `0` | 1: in the Duel mode the opposite guard blocks too, and is a perfect block when it is just in time: a cut from above or below is stopped up or down, one from a side left or right. | server library |
| `h9_blade_perfect` | `0.25` | a guard raised no longer ago than this blocks for h9_blade_cost_perfect | server library |
| `h9_blade_quick` | `0.2` | held no longer than this it is a quick cut | server library |
| `h9_blade_quick_damage` | `0.15` | times the katana's damage a quick cut does; it grows from there with the time held | server library |
| `h9_blade_refill_run` | `0` | and while he runs. | server library |
| `h9_blade_refill_walk` | `2` | times the 15 a second while he walks | server library |
| `h9_blade_rest` | `0.6` | seconds after a cut before the stamina refills (15 a second, TS's own) | server library |
| `h9_blade_strike` | `0.15` | seconds from letting go of the attack key to the hit; two who cut within it of each other clash and neither is hurt | server library |
| `h9_blade_tire` | `1.5` | seconds a cut can be held at its hardest. | server library |
| `h9_blade_walk` | `1` | stamina comes back faster to whoever walks, stands or crouches, and not at all to whoever runs or jumps: 1 in the Duel mode, 2 in every mode, 0 never | server library |
| `h9_bot_torch` | `1` | 1: Strategy's bots build and repair with the Sapper's Torch in their hands, and take the weapon they held back when they are done or an enemy comes; 0: with whatever they hold | server library |
| `h9_buildkit` | `1` | the same for Strategy's construction kit (weapon 48): h9_st_ maps only; st_loadout gives it to the commander and the Combat Engineers (st_kit_weapon). | server library |
| `h9_corpse` | `15` | the same on every other map (TS's own was 10); at least 1. | server library |
| `h9_corpse_dm` | `10` | the seconds a dead player's body lies on a map of TS's own deathmatch (its name begins ts_), fading over the last two thirds; at least 1. | server library |
| `h9_ctxanim` | `1` | Says that this game library has the contextual animations; ARP_H9Anim looks for it. | server library |
| `h9_customvgui` | `1` | how the game's menus and HUD look: 1 H9's dark look in every mode, 2 H9's purple with the HUD, menus and scoreboard of before, 0 The Specialists 3.0's own. | client library |
| `h9_customweapons` | `1` | 1: the weapons H9 adds to TS (the PPSh-41, the laser rifle, the Mech's rocket launcher, the red laser MG42, and any it adds later) are in play. | server library |
| `h9_duel_indicators` | `1` | 0: no player's game shows the directions of cuts and guards, his own or an enemy's, on any map | server library |
| `h9_duel_stamina` | `1` | your stamina as an orange liquid in a purple tube at the right edge of the screen, on every map while you hold a katana or a combat knife (1). | client library |
| `h9_entmover_answer` | (empty) | The answer to the last h9_entmover: held, gone, or why not (noplayer, dead, bot, nomodels, refused). | server library |
| `h9_factions` | `1` | the game library's half: 0 makes everybody on team 4 teammates | server library |
| `h9_fieldgear` | `1` | Strategy's maps: the frag, the katana, the knife and the rocket launcher wear H9's own models, names and pictures; 0: TS's. | server library |
| `h9_flashlight` | `1` | the same for the held flashlight (weapon 46), Apollo RP's Flashlight item in the hand. | server library |
| `h9_gore` | `1` | 1: a killing blow, or hits on a body, can take off a head, an arm or a leg, of players, bots and the adventure's monsters. | server library |
| `h9_gore_blade` | `40` | percent for a limb to come off by a killing blow of a blade, at the damage of h9_gore_blade_damage; a harder blow has more | server library |
| `h9_gore_blade_damage` | `25` | the damage at which h9_gore_blade holds | server library |
| `h9_gore_blast` | `50` | grenades, rockets and other explosions; less | server library |
| `h9_gore_blast_damage` | `50` | the damage at which h9_gore_blast holds | server library |
| `h9_gore_blast_parts` | `3` | at most so many parts of one body by one blast | server library |
| `h9_gore_chance` | `1` | times every chance below | server library |
| `h9_gore_corpse` | `50` | percent of the chances above for a body on the ground | server library |
| `h9_gore_corpse_fist` | `35` | percent of a punch's, kick's or pistol whip's damage on a body (also one that lies as a ragdoll) that counts towards the two above: a limb or the head comes off after many of them | server library |
| `h9_gore_corpse_limb` | `100` | after this much damage a part of a body comes off for certain. | server library |
| `h9_gore_corpse_most` | `25` | and at most this many percent for one hit | server library |
| `h9_gore_corpse_parts` | `5` | parts that can come off after the death | server library |
| `h9_gore_corpse_pile` | `500` | after this much damage a body is a pile of gore, searched like the body. | server library |
| `h9_gore_drips` | `30` | a player with this much health or less leaves drops of blood. | server library |
| `h9_gore_droid` | `2` | times every chance for a droid (oil, no blood). | server library |
| `h9_gore_fall` | `25` | a fall that kills takes a leg off at the knee | server library |
| `h9_gore_fall_damage` | `100` | the damage it needs (h9_realfall gives 100 at 15 m); a harder fall has more, and from twice the damage both legs may go. | server library |
| `h9_gore_head` | `15` | a killing shot in the head bursts it | server library |
| `h9_gore_head_damage` | `30` | the damage at which h9_gore_head holds | server library |
| `h9_gore_heavy` | `30` | percent for a limb to come off by a killing shot of a heavy calibre, at the damage of h9_gore_heavy_damage; more damage has more | server library |
| `h9_gore_heavy_damage` | `45` | the damage at which h9_gore_heavy holds | server library |
| `h9_gore_heavy_from` | `60` | a gun whose bullet does this much damage is one | server library |
| `h9_gore_log` | `0` | 1: every decision in the server's console | server library |
| `h9_gore_other` | `5` | percent for a limb to come off by a killing shot of any other gun, up to the damage of h9_gore_other_damage; more above it | server library |
| `h9_gore_other_damage` | `30` | the damage at which h9_gore_other holds | server library |
| `h9_gore_shotgun` | `35` | a shotgun close up | server library |
| `h9_gore_shotgun_damage` | `40` | the damage at which h9_gore_shotgun holds | server library |
| `h9_gore_shotgun_range` | `300` | units that count as close up | server library |
| `h9_grenade_enemiesonly` | `1` | server: on roleplay and adventure maps (msscript's), TS's grenade, thrown by hand or by the key J, hurts enemies only (1, default): never the thrower, a player of his | server library |
| `h9_healfx` | `1` | the light and the crosses about a player who is being healed; 0: none | server library |
| `h9_heli_ceiling` | `0` | the height (z) above which a Strategy helicopter's lift thins, so that it tops out about 1,000 higher; 0: 1,300 under the sky over where each spawned (docs\STRATEGY.txt 8.11) | server library |
| `h9_heli_fence` | `1` | 1: a Strategy helicopter is held inside the players' clip round the map (docs\STRATEGY.txt 8.11.2); 0: it flies on past it | server library |
| `h9_heli_pilot` | `1` | 1: AI pilots fly Strategy's helicopters and gunships (docs\STRATEGY.txt 8.11.8); 0: they stay where they are | server library |
| `h9_laserrifle` | `1` | the same for the laser rifle (weapon 40) | server library |
| `h9_matchkits` | `0` | set by ts_matchmode as a map of the match mode loads (not one for you to set): its Engineers hold the turret and the pads as weapons 50 and 53 there; on a roleplay or | server library |
| `h9_mechrocket` | `1` | present and 1 when the game library has the Mech rocket launcher (weapon 41), so a plugin can give a library without it another gun. | server library |
| `h9_mechrocket_clip` | `4` | rockets in a clip (1 to 30): one salvo | server library |
| `h9_mechrocket_damage` | `200` | damage at the middle of one rocket's blast (full out to a quarter of the radius, then falling to nothing at the radius; armour takes none of it). | server library |
| `h9_mechrocket_lift` | `250` | how much it throws them up, in units a second, with the same falloff | server library |
| `h9_mechrocket_nodrop` | `1` | 1: a Mech's launcher is deleted where a drop would have made a gun on the floor (death, the drop key, a disarm); anyone else drops it like any gun. | server library |
| `h9_mechrocket_push` | `400` | how hard a blast pushes the players it leaves alive, in units a second along the ground, away from the middle; it falls off like the damage. | server library |
| `h9_mechrocket_radius` | `260` | radius of the blast, in units | server library |
| `h9_mechrocket_rate` | `1.5` | seconds from the last rocket of a salvo to the next pull (never under 0.1). | server library |
| `h9_mechrocket_reload` | `3.0` | seconds a reload takes (0.5 to 30): the length of the launcher's reload animation | server library |
| `h9_mechrocket_salvo` | `4` | rockets one trigger pull launches in burst mode (1 to 8); a clip with fewer launches what it holds. | server library |
| `h9_mechrocket_selfdamage` | `0` | 1: a rocket's blast hurts the player who fired it, and pushes him | server library |
| `h9_mechrocket_side` | `-12` | how far from the middle of the Mech a rocket leaves it, in units: negative is its left arm, where the launcher is; 0 the middle | server library |
| `h9_mechrocket_speed` | `1100` | speed of the rocket, in units a second | server library |
| `h9_mechrocket_spread` | `2.5` | degrees the rockets after the first may stray from the aim (0 to 15); the first goes straight, so a salvo of one is exact | server library |
| `h9_mechrocket_stagger` | `0.12` | seconds between two rockets of a salvo (0.03 to 1). | server library |
| `h9_medpack` | `1` | the same for Strategy's medpack (weapon 49): h9_st_ maps only; st_loadout gives it to every Medic (st_medpack_weapon). | server library |
| `h9_melee_unlag` | `1` | 1: in the Duel mode, 2: on every map, blows with a katana, a knife, a fist or a foot go by what the players' screens showed; 0: by what the server has. | server library |
| `h9_melee_unlag_max` | `0.3` | seconds of ping that are made up for at the most, and the longest such a blow waits | server library |
| `h9_mg42` | `1` | the same for the red laser MG42 (weapon 42) | server library |
| `h9_mininglaser` | `1` | the same for the mining laser (weapon 45), the tool that breaks crystals. | server library |
| `h9_ppsh41` | `1` | present and 1 when the game library has the PPSh-41 (weapon 39), so a plugin can give a library without it another gun. | server library |
| `h9_push_players` | (empty) | "&lt;x y z&gt;[, &lt;x y z&gt; ...]": the func_pushable that stands over such a place when the map starts is moved by real players alone, not by bots or monsters. | server library |
| `h9_pvp_plain` | `1` | 1: a player's or a bot's blow on a player is TS's own in every mode: worn adventure gear does not lessen it, and the adventure's difficulty, armour, class and | server library |
| `h9_ragdoll` | `1` | 1: the players' games may show the bodies as ragdolls (their cl_h9_ragdoll). | server library |
| `h9_rally` | `0` | 1 to 10: every player drives, in the car of that number, on any map. | server library |
| `h9_rally_debug` | `0` | 1: each driver's movement prints a line every half second to the server's console. | server library |
| `h9_rally_log` | `0` | 1: every command of every car is written to rallylog\srv_&lt;map&gt;_&lt;time&gt;.txt. | server library |
| `h9_realfall` | `0` | 1: fall damage by the height fallen, nothing up to h9_realfall_safe metres and 100 at h9_realfall_lethal. | server library |
| `h9_realfall_curve` | `1.5` | the shape between the two: 1 grows straight with the height, above 1 the last metres hurt most. | server library |
| `h9_realfall_lethal` | `15` | metres that take 100 health (a full-health player dies from here up) | server library |
| `h9_realfall_safe` | `3` | metres a player drops unhurt | server library |
| `h9_rocket_light` | `1` | use the command of this name, not the cvar: h9_rocket_light &lt;player&gt; &lt;0/1&gt; gives him Strategy's light launcher, fills it, or takes it (server console) | server library |
| `h9_rocket_light_has` | `1` | mp.dll has the light launcher; do not change it | server library |
| `h9_sapperstorch` | `1` | the same for Strategy's Sapper's Torch, weapon 47, the build tool: made on h9_st_ maps only, in no buy menu and no class. | server library |
| `h9_satchel` | `0` | set by mp.dll at each map: 1 while the satchel's three models are there. | server library |
| `h9_sentrykit` | `1` | the same for the sentry kit in the hands (weapon 50): h9_st_ maps, and the match mode's (h9_matchkits); whoever carries sentry kits has it, its number is how | server library |
| `h9_shielding_lib` | `1` | says that this game library has combat shielding, for ARP_H9Shielding: do not change it | server library |
| `h9_shielding_violet` | `1` | read-only, set by the library: h9_shielding on takes colour 4, violet (ARP_H9Shielding sends violet as blue without it) | server library |
| `h9_ship_answer` | (empty) | What the last h9_ship_ command answered; ARP_H9Ships reads it. | server library |
| `h9_ship_devport` | `h9_tsrp_hive` | The port h9_ship_dock goes to when the ship did not come from one. | server library |
| `h9_ship_devtrip` | `0` | a development tool: 1, the local ship trip works (h9_ship_undock, h9_ship_dock, h9_ship_board, h9_ship_leave); never on a dedicated server | server library |
| `h9_smartpistol` | `1` | the same for the smart pistol (weapon 43) | server library |
| `h9_smartsmg` | `1` | the same for the smart SMG (weapon 44). | server library |
| `h9_story_jumpkick` | `1` | 1: The Specialists' own on every map: whoever holds jump with a weapon in his hands kicks who is in front of him, and a back flip (jump twice, standing) kicks who | server library |
| `h9_teleporter` | `0` | the same for the teleporter in the hands (weapon 53): h9_st_ maps, and the match mode's (h9_matchkits), 1 while its three models are on the server. | server library |
| `h9_usehint` | `1` | 1: the games are told what the use key does with a map's own doors and buttons, chargers, mounted guns and weapons on the ground ("Press E to use"). | server library |
| `h9_veh_ai_gunner` | `1` | its wheel whose turret nobody lays lays and fires it itself; AI artillery deploys and fires on its side's marks, never near its own side (STRATEGY.txt 8.10.10) | server library |
| `h9_veh_crew_bodies` | `1` | a destroyed vehicle's crew are bodies beside it, some in pieces; 0 all in pieces | server library |
| `h9_veh_hatch_open` | `1` | the gunners in the hatches of tank, APC and artillery and in the helicopters' doors can be shot; 0 not (docs\STRATEGY.txt 8.1) | server library |
| `h9_veh_pilot_debug` | `0` | 1 draws each AI-driven Strategy vehicle's way (reTS's pilot, docs\STRATEGY.txt 8.10.10) for everyone, once a second; 2 also prints where each is and how it goes in the server's console | server library |
| `h9_veh_seat_notice` | `1` | a seat's name and keys as a line at every boarding: 1 to everybody, 2 not to a game that shows them as a hint (st_guide.amxx sets this on Strategy's maps), 0 never | server library |
| `h9_veh_shell_gib` | `1` | a tank's or artillery's shell blows apart whom it strikes and kills, and most of those beside it; a rocket whom it strikes (docs\STRATEGY.txt 8.17); 0 as any blast | server library |
| `h9_veh_soldier_gun` | `1` | soldier at a turret's gun; 0: nobody | server library |
| `h9_veh_tank_reload` | `5.5` | seconds a tank's cannon takes to load the next shell (1 to 30), for people, bots and AI crews | server library |
| `mp_flashlight` | `0` | the L key (impulse 100) when there is no gun light to switch: 1 switches the player's own small light (the one that follows him) on and off, 0 does nothing. | server library |
| `mp_joinmidrace` | `1` | 1: who picks a car while a race runs joins it from lap 0. | server library |
| `mp_racelaps` | `0` | laps of a race; 0: what the map says (its race_rules entity) | server library |
| `mp_racewarmup` | `10` | Seconds before a race's countdown begins. | server library |
| `mp_teamchange_spectate` | `1` | 1: a team change puts a living player in spectate for 5 seconds, as in TS 3.0; 0: they stay in play | server library |
| `mp_teammodels_force` | `1` | 0: the server leaves player models alone; 1: it gives each player a model of their team, as TS 3.0 does; 2: a model of the player's own team list is kept, any other is put back | server library |
| `st_aim` | `1` | 1: attack2 held aims the side's own guns (not the sniper rifles, which have scopes), and running from the hip widens their cone; 0: attack2 is TS's | server library |
| `st_aim_bots` | `1` | the share of that wider cone a running bot has (it never aims); 0: none | server library |
| `st_blast_legs` | `1` | Strategy: the share of a blast's damage that a hit on the legs does (0 to 1); 0.5 is TS's rule (docs\STRATEGY.txt 10.2l) | server library |
| `st_move` | `0` | 1: on a Strategy map nobody wall jumps, climbs walls, dives, cartwheels or superjumps; +speed sprints, +alt1 lies down; 0: TS's movement | server library |
| `st_move_crawl` | `60` | units a second, lying | server library |
| `st_move_crouch` | `0.75` | times an army gun's cone and kick, crouched and still | server library |
| `st_move_pause` | `1.2` | seconds from getting up until he can lie down again | server library |
| `st_move_prone` | `0.55` | times an army gun's cone and kick, lying and still | server library |
| `st_move_rest` | `8` | seconds until all of it is back | server library |
| `st_move_run` | `260` | units a second, class speed 1.00 | server library |
| `st_move_sprint` | `365` | the same, sprinting | server library |
| `st_move_stamina` | `7` | seconds a full breath lasts; 0: no sprint | server library |
| `st_parachute` | `1` | 0: no parachutes (docs\STRATEGY.txt 8.24) | server library |
| `st_parachute_height` | `400` | units under the feet it needs to open | server library |
| `st_parachute_speed` | `200` | units a second one falls under it | server library |
| `st_reach` | `1` | Strategy: 1: sniper rifles' rounds carry 32768 units, rifles' and machine guns' 16384; 0: TS's 8192 (docs\STRATEGY.txt 10.2m) | server library |
| `st_slowmotion` | `0` | 1: a kill on a Strategy map gives TS's slow motion, blur and streak powers, as in the other modes; 0: the battle runs at one speed | server library |
| `st_tank_blast` | `1` | how strongly a Strategy tank's or artillery piece's shot lifts what lies on the ground under its muzzle (snow, puddles, sand, dust), drawn by each player's game: 1 as built, up to 2.5, 0 off (then st_vfx_ground's clouds) (docs\STRATEGY.txt 8.12) | server library |
| `st_tower_man_hp` | `100` | health of the soldier at a tower's gun | server library |
| `st_unlag` | `1` | Strategy: 1: a person's rounds meet soldiers, mutants, vehicles and players where his screen showed them; 0: the engine's way, players alone | server library |
| `st_unlag_max` | `0.4` | at most so many seconds back (docs\STRATEGY.txt 10.2n) | server library |

## Part 3: the plugins

AMX Mod X plugins. Each section is one plugin, with the config file that carries its defaults and comments.

### H9 plugins

#### h9_attachments

`src/h9_attachments.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_attachments` | `1` | 1: /attachment changes the attachments of the held weapon. |

#### h9_community

`src/h9_community.sma`. Config: `h9_community.cfg`. 5 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_community_chat` | `1` | the community's chat shows here and players may relay; 0: neither (announcements still show) |
| `h9_community_find` | `1` | /find and /where (and .find, .where) |
| `h9_community_portal_wait` | `10` | seconds before a player may travel through a portal again |
| `h9_community_prefix` | `.relay` | what a player types before a line for the whole community |
| `h9_community_travel` | `0` | 1: a portal's Go sends h9_travel to every client, also to those without _h9travel "1" (H9XASH and the web client get it anyway); leave it 0 |

#### h9_compete

`src/h9_compete.sma`. Config: `h9_compete.cfg`. 6 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_compete` | `0` | 1: this server's matches go to havoc9.org and are rated (needs h9_presence with a live key); shown in the server's rules |
| `h9_compete_ladder` | `auto` | auto: a ts_matchmode match on h9_ and tsm_ maps, deathmatch (kills only) on h9_dm_, h9_tdm_, h9_ctb_ and ctb_ maps, off on Wave Survival, roleplay and stock |
| `h9_compete_notice` | `1` | the join lines: that the server is rated, and the player's rating to everyone when they show it |
| `st_rank` | `1` | 1: Strategy matches are reported, rated in Strategy's own table with their bots left out; 0: none (h9_compete.amxx) |
| `st_rank_min_humans` | `4` | proven havoc9.org players each side needs, as a Strategy match goes live and at its end, for a rated result; havoc9.org's 4 is the floor |
| `st_rank_min_minutes` | `15` | the least length of a rated Strategy match, in minutes; havoc9.org's 15 is the floor |

#### h9_fallbackmodel

`src/h9_fallbackmodel.sma`. Config: `h9_fallbackmodel.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_fallbackmodel` | (empty) | a model folder under models\player (such as seal) drawn for a player whose own model the viewer does not have, in place of the game's Gordon. |

#### h9_link

`src/h9_link.sma`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_link_command` | `1` | .link starts linking a player's game to their havoc9.org account; 0 leaves .link alone |
| `h9_link_hint` | `0` | 1: a player whose H9XASH can link and is not linked is told about .link once, a while after joining (once per player on this server, the vault h9_link_hints) |

#### h9_motd

`src/h9_motd.sma`. Config: `h9_motd.cfg`. 5 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_motd` | `text` | text: TS's own text MOTD (the splash off); image: a picture; page: a web page |
| `h9_motd_image` | (empty) | page only: the picture shown when the page itself cannot be |
| `h9_motd_link` | (empty) | image only: the page OPEN PAGE offers |
| `h9_motd_show` | `connect` | connect: once a connection; map: at every map |
| `h9_motd_url` | (empty) | https address of the picture or the page |

#### h9_msgstats

`src/h9_msgstats.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_msgstats_on` | `1` | 1: count the messages the game sends, a few cheap forwards; 0: stop. |

#### h9_p2p

`src/h9_p2p.sma`. 11 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_p2p` | `0` | 1: this game may open a path through a relay for friends (h9_p2p_invite). |
| `h9_p2p_direct` | `1` | 1: an invite may let a friend's game and this one find each other directly (each learns the other's network address) when the command says "direct". |
| `h9_p2p_direct_public` | `0` | 1: a guest from the public list may use a direct path too (needs h9_p2p_direct 1). |
| `h9_p2p_name` | (empty) | the name on the public list; empty: the server's hostname |
| `h9_p2p_public` | `0` | 1: the game is on the relay's public list (name, map, players, password yes or no) and anybody may ask the relay for a one-use invite to join without yours. |
| `h9_p2p_relay` | `1` | 0: the relay never carries this game's packets, so friends can only connect directly. |
| `h9_p2p_require_account` | `0` | 1: every invite, and every guest from the public list, needs a havoc9.org account; the console shows which one joined |
| `h9_p2p_service` | (empty) | the relay's base URL (https:// on the internet) for a helper whose p2p.ini has no service= line; a service= in p2p.ini wins, because the token is for that relay. |
| `h9_p2p_ttl` | `600` | seconds an invite lives (60 to 900) |
| `h9_p2p_uses` | `1` | times one invite can be used (1 to 8) |
| `h9_p2p_web` | `1` | 1: friends who play in the browser can join over the path too (it needs an engine that can turn a browser's player out; without one it stays shut and the log says why). |

#### h9_presence

`src/h9_presence.sma`. Config: `h9_presence.cfg`. 16 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_authenticated` | `1` | 0: this server asks not to be authenticated or rated: havoc9.org lists it as not authenticated (the red chain in the server browser) and |
| `h9_presence_autoenroll` | `1` | a dedicated server with no hand-made key enrolls with havoc9.org by itself; a listen server (Create Game) does once its own player is in game, by that player's |
| `h9_presence_challenge` | `1` | 1: each H9XASH client proves its player id (the default); 0 proves no one, and an announced id can then be copied |
| `h9_presence_enroll` | (empty) | set by the plugin, not by hand: the code havoc9.org looks for while enrolling |
| `h9_presence_guests` | `1` | 1: havoc9.org also shows how many play here without an account, a number only; 0: it does not |
| `h9_presence_interval` | `60` | seconds between reports, 30 to 600 |
| `h9_presence_key` | (empty) | a hand-made key; never shown |
| `h9_presence_local` | (empty) | more addresses of this very machine, with spaces between: who joins from one is not counted as a guest (dedicated servers) |
| `h9_presence_names` | `0` | 1: havoc9.org names on H9 maps (needs h9_presence_challenge 1) |
| `h9_presence_server` | (empty) | a hand-made key's server: its public IPv4:port, as havoc9.org lists it |
| `h9_presence_url` | `https://game.havoc9.org/api/presence/report` | Where reports go; without its /report, also where the server enrolls and where h9_community's calls go. |
| `h9_preset` | (empty) | the game-mode preset this server runs (Assault, Siege, TeamElimination): havoc9.org judges its files against that mode's list and the shared one. |
| `h9_public` | `0` | 1: this Create Game announces itself to the H9 server list every 15 seconds, so it is listed (in everyone's Internet tab) and, on havoc9.org, public: its |
| `h9_require_account` | `0` | 1: havoc9.org accounts only. |
| `h9_require_account_grace` | `45` | seconds a game has to prove its account (10 to 300) |
| `h9_require_release` | `1` | 0: any game may join. 1: a joiner with HAVOC 9 must have the same release as this server, players of the stock game are let in. 2: every joiner must have it, so stock players are refused too. A patch letter (1.75a) does not count. |

#### h9_radio

`src/h9_radio.sma`. Config: `h9_radio.cfg`. 4 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_radio` | `0` | 1: players tune stations with .radio and the plugin plays the ambient rotation. |
| `h9_radio_ambient` | `1` | 1: the plugin drives the ambient rotation (needs h9_radio 1). |
| `h9_radio_default` | (empty) | the station tuned for a joining player |
| `h9_radio_volume` | `0` | 0: a player's own MP3Volume is left alone. |

#### h9_rank

`src/h9_rank.sma`. Config: `h9_rank.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_rank_command` | `1` | .rank answers; 0 leaves .rank alone |
| `h9_rank_cooldown` | `5` | seconds between two .rank from one player (1 to 60) |

#### H9_RpMode

`src/H9_RpMode.sma`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_legacy_vgui` | `0` | 1: Legacy's stock menus as H9 VGUI panels for a player on the H9 client whose cl_h9_arpvgui is not 0. |
| `h9_rp_legacy` | `0` | 1: Legacy Roleplay, stock Apollo RP in place of HAVOC 9's roleplay, on any map. |

#### h9_shovemod

`src/h9_shovemod.sma`. 4 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `shove_allow_inuse` | `1` | 1: the use key shoves the player in front of you, where Apollo RP's menu of the use key (arp_h9_ctxmenu) is off; 0: it does not |
| `shove_cooldown` | `10` | seconds before a player can shove again |
| `shove_force` | `7` | how hard a shove is: the distance between the two players times this is the speed the other one gets |
| `shove_press` | `1` | 1: using a button or a door with the use key, or Knock on a property door, pushes one hand out a little and back. |

#### h9_staticprops

`src/h9_staticprops.sma`. Config: `h9_staticprops.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_staticprops` | `0` | 0: off; 1: on roleplay maps (rp_, tsrp_ in the name); 2: on every map. |

#### h9_tts

`src/h9_tts.sma`. Config: `h9_tts.cfg`. 9 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_texttospeech` | `auto` | 1: what a player says in chat is spoken to the players near him, by their own game (Windows SAPI; the browser's speech in the web client). |
| `h9_tts_gap` | `1.5` | seconds a speaker waits between two spoken lines; what he says in between is only written |
| `h9_tts_global` | `0` | 1: a line is heard by every player with text to speech, wherever he is, alive or not, at full volume and from no direction (say_team: the speaker's team); never by |
| `h9_tts_maxchars` | `96` | the most characters of a line that are spoken (8 to 150); a longer one is cut |
| `h9_tts_npc_log` | `0` | 1: each line of an NPC goes to the AMX Mod X log, with its voice; 2: and who is sent it, how loudly and from which side |
| `h9_tts_npc_range` | `500` | units from an NPC out to which it is heard, half of it through a wall |
| `h9_tts_npcs` | `0` | 1: what NPCs and the soldiers on patrol say is spoken to the players near them, whatever h9_texttospeech is; h9_tts.cfg ships 1. |
| `h9_tts_range` | `800` | units from the speaker out to which a line is heard: full volume within a quarter of it, fading to nothing at the range. |
| `h9_tts_self` | `1` | 1: the speaker hears his own line too (one player alone can tell it works); 0: only the others do |

#### h9_weather

`src/h9_weather.sma`. Config: `h9_weather.cfg`. 22 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_ai_fog` | `1` | 1: bots, soldiers, towers and vehicles' gunners see no farther through haze, fog and sandstorms than a player does, on every map: no target is taken or kept beyond that, and near |
| `h9_ai_sight` | `0` | read only, the server writes it every second: how far a player can make out a man right now, in units; 0 no limit. |
| `h9_weather` | `0` | 1: weather under the open sky, by the season and the server's country. |
| `h9_weather_acid` | `0` | Acid rain: so many percent of the rain the season brings is acid rain instead (green, with a green fog), four hours of it at a time. |
| `h9_weather_acid_damage` | `1` | damage of one burn of acid rain. |
| `h9_weather_acid_interval` | `5` | seconds between two burns of acid rain for one player out in it, a third more or less; the first a second or two after he steps out. |
| `h9_weather_breath` | `1` | 1: breath is seen in the cold. |
| `h9_weather_country` | (empty) | that country of havoc9.org. |
| `h9_weather_debug` | `0` | 1: every change goes to the log |
| `h9_weather_debug_hours` | `0` | the weather's clock so many hours ahead |
| `h9_weather_debug_snow` | (empty) | the snow that lies, in percent |
| `h9_weather_debug_temp` | (empty) | the temperature, in degrees Celsius. |
| `h9_weather_debug_water` | (empty) | the water that lies, in percent |
| `h9_weather_debug_wind` | (empty) | the wind, in percent |
| `h9_weather_fade` | `3.0` | how fast snow melts and water dries on the ground: 1 as in the world, 3 three times as fast, 0 they stay; at most 60 |
| `h9_weather_fog` | `1.0` | how thick fog gets, 0 none to 1 |
| `h9_weather_force` | (empty) | one weather all the time: clear, overcast, fog, drizzle, rain, storm, lightsnow, snow, blizzard, sandstorm, acidrain. |
| `h9_weather_mapfalls` | `2` | A map with rain or snow of its own (a ts_particle or a sprite named for it): 0 the weather draws no drops of its own anywhere on it; 1 it draws its own too; 2 (the plugin's default) none only near the map's own rain emitters, its ... |
| `h9_weather_matchfog` | `1.0` | the same on the maps of the match modes |
| `h9_weather_rate` | `1.0` | how fast it changes; 10 is ten times as fast |
| `h9_weather_region` | (empty) | the place: a country ("DE") or a climate ("desert", "cold south"; both are in configs\h9_weather_regions.ini). |
| `h9_weather_stormramp` | `25` | seconds a Strategy map's sandstorm (an h9_st_ map in a match) takes to roll in and to pass |

#### st_aa

`src/st_aa.sma`. Config: `ts_strategy.cfg`. 8 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_aa` | `1` | 0: nothing locks on to a helicopter (docs\STRATEGY.txt 8.15) |
| `st_aa_damage` | `800` | a missile's damage to a helicopter |
| `st_aa_heavy_lock` | `1.5` | seconds the rocket launcher needs to lock; 0: it has no lock |
| `st_aa_lock_time` | `2.0` | seconds an anti-air tower needs |
| `st_aa_range` | `6000` | units a lock reaches |
| `st_heli_flare_time` | `20` | seconds for one to come back |
| `st_heli_flares` | `2` | charges of flares a helicopter carries |
| `st_tech_aa` | `1` | Anti-Air, once helicopters are offered |

#### st_aicmdr

`src/st_aicmdr.sma`. Config: `ts_strategy.cfg`. 36 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_ai_aggression` | `50` | 0 careful to 100 bold |
| `st_ai_assault` | `1` | 1: by tickets it goes for the enemy's truck and barracks with everybody once it is ahead |
| `st_ai_atgun` | `1` | 1: with st_atgun 1 it builds Anti-Tank Guns by the ways enemy vehicles come, once it has met some, and its bot Engineers stand a sentry by one; 0: none |
| `st_ai_classes` | `1` | 1: its bots' classes lean to the armour, men and buildings it has met; 0: fixed shares |
| `st_ai_crush` | `1` | 1: AI tank drivers go a little out of their way to run over an enemy sentry (with st_sentry_crush 1); 0: they do not |
| `st_ai_designs` | `1` | 1: its vehicles are fitted for the enemy it has met; 0: the stock designs as they are |
| `st_ai_difficulty` | `2` | 1 easy to 3 hard: how fast it thinks, what it leaves unspent, how many vehicles it keeps |
| `st_ai_difficulty1` | `0` | side 1's own; 0: st_ai_difficulty |
| `st_ai_difficulty2` | `0` | side 2's own; 0: st_ai_difficulty |
| `st_ai_difficulty3` | `0` | side 3's own; 0: st_ai_difficulty |
| `st_ai_difficulty4` | `0` | side 4's own; 0: st_ai_difficulty |
| `st_ai_foes` | `1` | 1: with three or four sides it makes war on one enemy at a time (near, weak), guards against all and leaves alone who is out; 0: the nearest one until he is out. |
| `st_ai_groups` | `1` | 1: its men who are late for an attack follow it three together; 0: one by one |
| `st_ai_gunship` | `1` | 0: its AI flies no gunship |
| `st_ai_heli` | `1` | 0: no Helipad, and its AI flies no transport helicopter (an mp.dll with the AI pilot is needed) |
| `st_ai_help` | `1` | 1: its free men go to one of its people who is outnumbered; 0: they do not |
| `st_ai_hints` | `60` | seconds between two suggestions to a player; 0 none |
| `st_ai_log` | `0` | 1: its decisions to logs\st_ai |
| `st_ai_march` | `1` | 1: its men wait for each other on a long way, turn on mutants together and go round the places where many were seen; 0: they do not |
| `st_ai_mines` | `1` | 1: it researches Mines against vehicles, its Engineer bots lay on roads and bridges first, its drivers go round mines its people saw; 0: none of it |
| `st_ai_muster` | `0` | 1: an attack from far away gathers at the barracks first |
| `st_ai_notice_every` | `25` | seconds between two lines of its plan |
| `st_ai_oldplan` | `0` | tests only: the side (3: both) that plays the plan of before |
| `st_ai_pack` | `1` | 1: the men of an attack walk in fives, it goes with 8 or more when the side has them, a fifth of the side builds at the most, and a crew leaves a vehicle that |
| `st_ai_posts` | `1` | 1: men on guard stand behind cover and face the enemy, far refineries get a guard; 0: they do not |
| `st_ai_push` | `1` | 1: ahead, or late in a match, everything that can move goes in waves until the enemy has nothing left; 0: single attacks |
| `st_ai_retake` | `0` | 1: the key zone, when the enemy holds it, is retaken all together from the side's own nearest zone; 0: as any other attack. |
| `st_ai_scout` | `1` | 1: it sends one man or a buggy to look where nobody of its side has looked for two minutes (needs st_duty 1); 0: it does not |
| `st_ai_shells` | `1` | 1: it marks targets for its artillery |
| `st_ai_smoke` | `1` | 1: its crews use smoke when hit and driving off and a flare on a lock; its tanks carry smoke; 0: flares against a missile only |
| `st_ai_spawns` | `1` | 1: its dead bots come back where they are needed, a wave saves a place; 0: at the front |
| `st_ai_tempo` | `1` | 1: an attack goes on while men are on their way to it, the reserve stands at the front, persons under fire get help first; 0: as before |
| `st_ai_veh_wait` | `40` | seconds a gunner sits in a standing vehicle with no enemy near; 0 for ever |
| `st_ai_vehicles` | `1` | 0: it orders and crews no vehicles |
| `st_ai_walker` | `1` | 1: it researches and orders the Mech walker and a bot fights in it with the attack, two men beside it; 0: walkers are people's only |
| `st_ai_walls` | `1` | 1: sandbags, barriers, tank traps and scrap walls where its buildings were attacked |

#### st_aitest

`src/st_aitest.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_ai_test` | `0` | written by st_aitest while an AI against AI match runs (amx_st_ai_match), so that st_bots leaves the match alone; not to be set by hand |

#### st_antiveh

`src/st_antiveh.sma`. Config: `ts_strategy.cfg`. 18 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_rocket_light` | `1` | 1: the light launcher is offered |
| `st_rocket_light_cost` | `100` | 1: the light rocket launcher is offered (needs mp.dll's part; on by default since 22 Dec 2026, not tried in a game; 0 turns it off). |
| `st_rocket_light_damage` | `500` | Rockets beside the loaded one (bought at the Armory), a rocket's damage to what it strikes, to a tank (by the distance to its middle, as any blast), seconds to reload (mp.dll reads these four). |
| `st_rocket_light_kit` | `1` | 1: a Heavy spawns with a launcher (light, or four-rocket once researched) |
| `st_rocket_light_kit_spare` | `2` | a Heavy's spare rockets as he spawns |
| `st_rocket_light_refill` | `40` | price of filling it |
| `st_rocket_light_reload` | `8` | Rockets beside the loaded one (bought at the Armory), a rocket's damage to what it strikes, to a tank (by the distance to its middle, as any blast), seconds to reload (mp.dll reads these four). |
| `st_rocket_light_spare` | `2` | rockets beside the loaded one |
| `st_rocket_light_tank` | `400` | its damage to a tank |
| `st_satchel` | `1` | .satchel stick or throw a satchel; an enemy Combat Engineer takes one off |
| `st_satchel_building` | `400` | to the building it sits on |
| `st_satchel_carry` | `2` | Carried by one man at once, and out at once for a side. |
| `st_satchel_cost` | `150` | 1: the satchel is offered at the Armory (on by default since 22 Dec 2026, not tried in a game; 0 turns it off). |
| `st_satchel_damage` | `700` | to the vehicle it sits on |
| `st_satchel_fuse` | `12` | seconds until it goes off |
| `st_satchel_kit` | `1` | satchels a Combat Engineer spawns with, free; 0 none |
| `st_satchel_max` | `12` | out at once, a side |
| `st_satchel_remove` | `3` | seconds to take one off |

#### st_bots

`src/st_bots.sma`. Config: `ts_strategy.cfg`. 5 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_bot_classes` | `1` | each side's bots are a mix of classes within st_class_limits, people first; 0: all as tsm_bot_class says |
| `st_bots` | `63` | (h9_st_ maps) bots the server is filled with, slots allowing: one leaves as each person joins; -1 leaves tsm_bots alone |
| `st_bots_free` | `1` | slots kept empty for people to join |
| `st_bots_join_gap` | `0.2` | seconds between bots put on their sides; 0: the match mode's own |
| `st_empty_reset` | `60` | a match with no person left is cancelled after this many seconds; 0: never |

#### st_build

`src/st_build.sma`. Config: `ts_strategy.cfg`. 82 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_aa_tower_max` | `2` | Anti-Air Towers a side |
| `st_aa_tower_reload` | `8` | seconds between their missiles |
| `st_ai_charge_gap` | `40` | seconds between two charges of one AI soldier at a building (0 none) |
| `st_atgun` | `1` | 1: the Anti-Tank Gun may be placed, and shoots (needs its model and mp.dll change 164) |
| `st_atgun_aim_time` | `1.0` | seconds from picking a target to the first shot |
| `st_atgun_damage` | `850` | what its shell does to what it strikes |
| `st_atgun_man` | `2` | 0: nobody at it; 1: a soldier; 2: and a player may take the gun |
| `st_atgun_max` | `4` | Anti-Tank Guns a side |
| `st_atgun_radius` | `120` | how far the blast goes |
| `st_atgun_range` | `3000` | how far it shoots by itself |
| `st_atgun_reload` | `5` | seconds between its shots |
| `st_atgun_splash` | `60` | what its blast does to who is near |
| `st_atgun_spread` | `0.3` | its own shots' cone, degrees (half angle) |
| `st_atgun_turn` | `40` | degrees a second it turns by itself; twice that with a player at it |
| `st_attack_warn` | `20` | seconds between "under attack" warnings |
| `st_barracks_enemy` | `300` | a barracks takes no respawns while an enemy stands this close |
| `st_barracks_guard_cost` | `50` | credits each reinforcement soldier costs from the pool (0 free) |
| `st_barracks_guards` | `2` | free AI soldiers beside a barracks when it finishes building (they do not come back by themselves) |
| `st_barracks_guards_max` | `4` | the most the commander's "Reinforce barracks guards" refills one to (8 top) |
| `st_barracks_zones` | `0` | 1: a barracks may also stand in a zone its side holds (Rustwater's map config: 1) |
| `st_barricade_max` | `60` | barricades a side may have standing |
| `st_barricade_reach` | `2000` | barricades also within this of a held zone's centre |
| `st_barricade_research_hp` | `0.5` | Reinforced Barricades: this much more health for every barricade of the side |
| `st_bdmg_bullet` | `0.10` | share of a bullet's damage a building takes (explosions all, blades none) |
| `st_bdmg_frame` | `1.5` | a frame takes this times every hit |
| `st_bdmg_monster` | `0.33` | a monster's hit on a building counts this |
| `st_boom_damage` | `150` | a destroyed building's blast |
| `st_boom_radius` | `300` | the radius of a destroyed building's blast |
| `st_build_auto` | `0.25` | a frame's own speed with nobody on it |
| `st_build_enemy_gap` | `1200` | nothing this close to an enemy building or frame |
| `st_build_eng_rate` | `2.0` | an Engineer builds and repairs this many times as fast |
| `st_build_radius_barracks` | `2500` | and round each finished barracks |
| `st_build_radius_truck` | `4000` | the build area round the truck (a base's own radius wins) |
| `st_build_slope` | `30` | the steepest ground anything stands on |
| `st_build_workers` | `4` | builders that stack on one frame |
| `st_cmd_menu_reach` | `512` | M1: the commander places base buildings and razes within this of his truck |
| `st_demo_damage` | `600` | a demolition charge's damage to the building it is on |
| `st_demo_fuse` | `8` | seconds on a demolition charge |
| `st_eng_range` | `96` | how near a builder works |
| `st_eng_turret_max` | `6` | the match mode's sentry turrets a side may have standing (tsm_turret_per_team too) |
| `st_frames_max` | `4` | unbuilt building frames a side may have |
| `st_kill_bounty` | `0.25` | share of a destroyed enemy building's cost to the destroyers' pool |
| `st_node_wreck_time` | `30` | seconds before a fallen refinery's node takes a new one |
| `st_place_cooldown` | `1.0` | seconds between one player's placements |
| `st_place_node_gap` | `256` | nothing but a refinery this close to a resource node |
| `st_place_range` | `1024` | how far the placing ghost goes |
| `st_place_spawn_gap` | `160` | nothing this close to a spawn point |
| `st_raze_hurt` | `0.5` | no refund under this share of health |
| `st_raze_refund` | `0.5` | refund for a finished building or a barricade |
| `st_raze_refund_frame` | `0.75` | refund for an unbuilt frame |
| `st_raze_time` | `10` | seconds to raze a building |
| `st_repair_pause` | `3` | seconds after a hit before repair works |
| `st_repair_rate` | `40` | hp a second one builder repairs |
| `st_research_refund` | `1.0` | refund for research cancelled before it made progress |
| `st_research_refund_partial` | `0.5` | refund for research cancelled after |
| `st_sandbag_crush` | `1` | 1: tanks (20 t and up) run over the other side's sandbag lines above 100 units a second; 0: sandbags stop them |
| `st_start_barracks` | `1` | 1: each side starts with a free, finished barracks at its base |
| `st_tech_arty` | `1` | the Lab offers Ballistics; 0: not, nor the artillery it opens (docs\STRATEGY.txt 7) |
| `st_tech_cage` | `1` | Cage Armour and its plates |
| `st_tech_gunship` | `1` | Gunship Armament, likewise |
| `st_tech_heli` | `1` | Rotor Flight: the Helipad and the transport |
| `st_tech_reactive` | `1` | Reactive Armour and its plates |
| `st_tech_smoke` | `1` | Smoke and Flares and the smoke launchers |
| `st_tech_walker` | `1` | Walker Program and the walker, likewise |
| `st_tower_aim_time` | `0.5` | seconds from picking a target to the first round |
| `st_tower_armour` | `1` | 1: tanks and other armour too, when no man is in reach (its rounds do a tenth to them, but hit whoever stands in a hatch) |
| `st_tower_classic` | `0` | 1: the old MG Tower (at once, every round true, men only, plain tracer) |
| `st_tower_damage` | `16` | the MG Tower: damage a round |
| `st_tower_man` | `1` | 1: a player may take a finished tower's gun (needs the game library's half) |
| `st_tower_man_back` | `20` | seconds a tower is silent after its own gunner is shot (same half) |
| `st_tower_range` | `1500` | the MG Tower's range |
| `st_tower_rate` | `8` | the MG Tower's rounds a second |
| `st_tower_spread` | `2.0` | a round's cone, degrees (half angle) |
| `st_tower_trail_every` | `2` | draw one round in this many |
| `st_tower_turn` | `120` | degrees a second its head turns |
| `st_tower_vehicles` | `1` | 1: it shoots manned enemy buggies, trucks and helicopters |
| `st_truck_deploy` | `10` | seconds to deploy or pack up the truck |
| `st_truck_deploy_reach` | `300` | the commander deploys or packs it up only aboard it or within this of it (0: from anywhere) |
| `st_truck_enemy_gap` | `2500` | it deploys no nearer an enemy building |
| `st_truck_slope` | `15` | nor on ground steeper than this, degrees |
| `st_truck_vehicle` | `1` | 1: the drivable h9_veh_truck (only the commander drives it; deployed it is the HQ); 0: M1's static truck |
| `st_wreck_time` | `60` | seconds a wreck stays and blocks placing |

#### st_callouts

`src/st_callouts.sma`. Config: `ts_strategy.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_callouts` | `1` | 1: zones taken and lost, the base under attack, tickets low, enemy armour near and the end are said to the side's persons (cl_h9_st_callouts); 0: not |
| `st_ticket_tick` | `1` | 1: while the side has few tickets left its persons hear each one go; 0: not |

#### st_command

`src/st_command.sma`. Config: `ts_strategy.cfg`. 5 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_cmd_unmark_reach` | `600` | a right click takes away the mark this near it |
| `st_cmd_view` | `1` | 1: the commander's top-down view works; 0: off |
| `st_cmd_view_god` | `0` | 1: he takes no damage while in the view; moot: he sits in the truck's closed command seat (an older mp.dll only) |
| `st_cmd_view_reach` | `300` | how near the truck's box he must stand to go into the view, and to stay |
| `st_cmd_view_see` | `8000` | what stands this near his camera's middle is sent to him |

#### st_designator

`src/st_designator.sma`. Config: `ts_strategy.cfg`. 4 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_designator` | `0` | the target designator works (14.15) live |
| `st_designator_bots` | `1` | 1: bots with it mark targets for the artillery, and a bot at its gun is given a mark to shell; 0: neither |
| `st_designator_key` | `1` | 1: attack2 held for a second marks; 0: only the command st_designate |
| `st_designator_log` | `0` | 1: a line in the log for every mark a bot puts down, and the numbers once a minute |

#### st_duty

`src/st_duty.sma`. Config: `ts_strategy.cfg`. 8 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_duty` | `0` | bot Medics go to the wounded, bot Engineers to what is damaged (14.14) live |
| `st_duty_lay` | `0` | with st_duty 1: bot Engineers lay mines and stand sentries (14.14) live |
| `st_duty_lift` | `1` | with st_duty 1 and st_ai_mines 1: bot Engineers lift the enemy mines their side has seen; 0: not |
| `st_duty_log` | `0` | 1: a line in the log for every duty that ends, and once a minute how long the wounded and the damaged waited |
| `st_duty_rearm` | `1` | 1: a bot whose guns are empty goes to the nearest Armory of its side for rounds and comes back; also with st_duty 0; 0: not |
| `st_duty_satchel` | `1` | with st_duty 1 and st_satchel 1: bot Engineers carry their satchel to enemy vehicles and buildings and run; 0: not |
| `st_duty_scout` | `0` | with st_duty 1: bot Recons scout (14.14) live |
| `st_duty_share` | `25` | percent of a side's bots and soldiers that may be out for this at once (at most 25) |

#### st_factory

`src/st_factory.sma`. Config: `ts_strategy.cfg`. 58 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_depot_repair` | `50` | hp a second a Repair Depot repairs a vehicle of its side on its pad |
| `st_design_max` | `16` | saved designs a side's library holds (configs\strategy\designs.ini; at most 16) |
| `st_factory` | `1` | 0: no factory work, requests or refits |
| `st_factory_cooldown` | `45` | seconds between one player's orders; 0 none |
| `st_factory_custom_approve` | `1` | 1: the commander approves an open player's custom design; 0 ordered directly |
| `st_factory_per_player` | `1` | vehicles one player may have ordered or standing (open buying); 0 no limit |
| `st_factory_reach` | `400` | units from a factory's walls an open order is made within; 0 anywhere |
| `st_factory_refit_approve` | `1` | 1: the commander approves an open player's dearer refit; 0 paid directly |
| `st_factory_who` | `0` | 0: anyone of a side orders a library design at his factory, paid from the pool; 1: the commander alone |
| `st_refit_part_time` | `2` | and this many more a changed engine, weapon or facing |
| `st_refit_refund` | `0.5` | share of a cheaper refit's difference given back to the pool |
| `st_refit_time` | `10` | seconds a refit takes |
| `st_start_air` | (empty) | aircraft that stand at the base later: words of heli, gunship, vtol, up to 2; the Strategy preset has "heli" |
| `st_start_air_time` | `480` | seconds of play until then, and until a lost one comes again |
| `st_start_vehicles` | (empty) | the vehicles each side has at its base when the match goes into play, free: design names with spaces between; the Strategy preset has "buggy buggy apc" |
| `st_truck_rebuild_cost` | `2000` | a new command truck (st_win_truck 0) |
| `st_truck_rebuild_time` | `120` | and its build seconds |
| `st_veh_abandon` | `180` | seconds an empty vehicle stands far from everybody of its side before it is taken back; 0 never |
| `st_veh_allow` | `all` | vehicle types a map offers (buggy apc light tank heavy artillery transport gunship walker vtol) |
| `st_veh_allow1` | (empty) | side 1's own list; empty: st_veh_allow |
| `st_veh_allow2` | (empty) | side 2's own list; empty: st_veh_allow |
| `st_veh_allow3` | (empty) | side 3's own list; empty: st_veh_allow |
| `st_veh_allow4` | (empty) | side 4's own list; empty: st_veh_allow |
| `st_veh_build_slot` | `3` | build seconds added for each filled weapon slot |
| `st_veh_cost_apc` | `1.0` | the price of the apc times this |
| `st_veh_cost_artillery` | `1.0` | the price of the artillery times this |
| `st_veh_cost_buggy` | `1.0` | the price of the buggy times this |
| `st_veh_cost_gunship` | `1.0` | the price of the gunship times this |
| `st_veh_cost_heavy` | `1.0` | the price of the heavy times this |
| `st_veh_cost_light` | `1.0` | the price of the light times this |
| `st_veh_cost_scale` | `1.0` | every design's price times this |
| `st_veh_cost_tank` | `1.0` | the price of the tank times this |
| `st_veh_cost_transport` | `1.0` | the price of the transport times this |
| `st_veh_cost_vtol` | `1.0` | the price of the vtol times this |
| `st_veh_cost_walker` | `1.0` | the price of the walker times this |
| `st_veh_custom` | `1` | 0: the stock designs only (8.9) |
| `st_veh_keep` | `1` | buggies at the base no bot drives off while people play on the side |
| `st_veh_max` | `12` | vehicles a side may have standing (the truck and wrecks not counted); 0 no total |
| `st_veh_max_apc` | `0` | a side's cap on the apc: 0 the game's, -1 none |
| `st_veh_max_artillery` | `0` | a side's cap on the artillery: 0 the game's, -1 none |
| `st_veh_max_buggy` | `0` | a side's cap on the buggy: 0 the game's, -1 none |
| `st_veh_max_gunship` | `0` | a side's cap on the gunship: 0 the game's, -1 none |
| `st_veh_max_heavy` | `0` | a side's cap on the heavy: 0 the game's, -1 none |
| `st_veh_max_light` | `0` | a side's cap on the light: 0 the game's, -1 none |
| `st_veh_max_tank` | `0` | a side's cap on the tank: 0 the game's, -1 none |
| `st_veh_max_tanks` | `4` | light, medium and heavy tanks a side in all; 0 no limit |
| `st_veh_max_transport` | `0` | a side's cap on the transport: 0 the game's, -1 none |
| `st_veh_max_vtol` | `0` | a side's cap on the vtol: 0 the game's, -1 none |
| `st_veh_max_walker` | `0` | a side's cap on the walker: 0 the game's, -1 none |
| `st_veh_pool` | `6` | the most of them a side has standing, at the base and in the field; 0 no limit |
| `st_veh_queue` | `3` | orders waiting in a factory besides the one it builds; 0 no limit |
| `st_veh_recycle` | `0.25` | the share of its price the pool gets (one the side paid for) |
| `st_veh_request_max` | `1` | requests one player may have waiting; 0 no limit |
| `st_veh_request_time` | `120` | seconds a request waits for the commander (0 for ever) |
| `st_veh_reserve` | `30` | seconds a requested vehicle is kept for its requester |
| `st_veh_respawn` | `45` | seconds until one of them stands there again after it was destroyed or driven off (buggies); 0 never |
| `st_veh_respawn_heavy` | `180` | the same for the other types |
| `st_veh_scale` | `4` | and this many more for every tier of tsm_scale_players |

#### st_forcewave

`src/st_forcewave.sma`. Config: `ts_strategy.cfg`. 4 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_forcewave` | `1` | the commander's .forcewave (0 off) |
| `st_forcewave_cooldown` | `180` | seconds between two of one side |
| `st_forcewave_cost` | `500` | its price from the side's pool |
| `st_forcewave_min` | `1` | players who must be waiting |

#### st_guide

`src/st_guide.sma`. Config: `ts_strategy.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_goal` | `1` | each person's next goal as a line and a marker on his screen (st_guide.amxx, docs\STRATEGY.txt 15.11); 0 none; 2 bots get one too (nothing is sent), for tests |
| `st_hints` | `1` | cards with the keys the first times something comes up; 0 none |

#### st_hitmark

`src/st_hitmark.sma`. Config: `ts_strategy.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_hitmark` | `1` | 1: a person's hits on the enemy are told to his game, which draws a marker (cl_h9_st_hitmark); 0: not |

#### st_lance

`src/st_lance.sma`. Config: `ts_strategy.cfg`. 15 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_barrage` | `1` | 1: the commander fires the Orbital Lance (the laser barrage) once research item 12 is done; 0 never |
| `st_barrage_alarm` | `3000` | units at which the Orbital Lance's warning alarm fades out |
| `st_barrage_beams` | `7` | beams in an Orbital Lance strike, 1 to 16: the first on the rim, each nearer the middle, the last in the middle |
| `st_barrage_blast` | `192` | units one Orbital Lance beam reaches |
| `st_barrage_bots` | `1` | 1: the AI units of both sides inside the Orbital Lance's ring walk out of it and back after the strike; 0 they stay |
| `st_barrage_cooldown` | `240` | seconds after an Orbital Lance strike is fired before the side can fire the next |
| `st_barrage_cost` | `600` | credits an Orbital Lance strike costs the side's pool (the respawns' reserve stays) |
| `st_barrage_damage` | `250` | damage of one Orbital Lance beam at its middle (full within a quarter of its blast, a fifth at its edge) |
| `st_barrage_own` | `0` | percent of an Orbital Lance beam's damage the firing side's own players, AI, vehicles and buildings take; 0 none |
| `st_barrage_own_gap` | `1000` | the Orbital Lance cannot strike within this many units of the side's own command truck |
| `st_barrage_radius` | `400` | units from the mark the Orbital Lance's beams land within; the ring shown is this plus st_barrage_blast |
| `st_barrage_sight` | `3000` | the Orbital Lance's point must lie this near the side's players, AI, vehicles, buildings or truck; 0 anywhere |
| `st_barrage_spread` | `3` | seconds an Orbital Lance strike's beams take, the first to the last |
| `st_barrage_structures` | `100` | percent of an Orbital Lance beam's damage vehicles and buildings (frames, barricades, turrets) take |
| `st_barrage_warn` | `6` | seconds the Orbital Lance's red ring warns both sides (alarm, ring, beam at its middle) before the first beam |

#### st_loadout

`src/st_loadout.sma`. Config: `ts_strategy.cfg`. 15 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_class_limits` | `0,6,3,4,4,4,0,4` | per side, tsm_class1..8; Officer 0 = 1 per 8 players, max 4 next |
| `st_kit_weapon` | (empty) | the construction kit the commander and the Engineers carry outside the kit, likewise; the shipped config sets 48, the kit |
| `st_loadout` | `1` | 1: the classes carry kits and the kit and spawn window runs; 0: the tsm_classN lines |
| `st_loadout_armory_range` | `256` | units from an Armory to change the kit at once and be resupplied |
| `st_loadout_block_buy` | `1` | 1: TS's buy menu is refused on a Strategy map, whatever tsm_block_buy says |
| `st_loadout_days` | `120` | days a player's stored kits are kept; 0 forever |
| `st_loadout_open_death` | `1` | 1: the window opens after a death |
| `st_loadout_open_join` | `1` | 1: the window opens on its Loadout tab as a player joins a side |
| `st_loadout_open_spawn` | `1` | 1: the window opens at a spawn |
| `st_loadout_resupply` | `30` | seconds between a player's resupplies at an Armory |
| `st_loadout_spawn_window` | `5` | seconds after a spawn in which a changed kit goes on at once |
| `st_medpack_weapon` | (empty) | the medpack every Medic carries outside the kit, likewise; the shipped config sets 49, the medpack (its heals are st_medic's) |
| `st_shield_bots` | `25` | percent of the bots' spawns that take it once the side has researched it |
| `st_tool_weapon` | (empty) | the build tool every player carries outside the kit: a weapon id or "id:count"; the shipped config sets 47, the Sapper's Torch |
| `st_weapon_file` | `weapons_strategy.txt` | how TS's guns handle on a Strategy map: a file in ts\ with each gun's accuracy, kick, damage and price; "": TS's own |

#### st_mech

`src/st_mech.sma`. Config: `ts_strategy.cfg`. 16 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_mech` | `1` | 0: no Mech walker is made, and none can be climbed into (st_mech.amxx) |
| `st_mech_fx` | `1` | 1: the walker's thruster, landing dust and a damaged walker's smoke; 0 none |
| `st_mech_health` | `300` | a walker's full health (8.5) |
| `st_mech_m60` | `200` | a new walker's M60 rounds beside the 100 in the gun |
| `st_mech_model1` | (empty) | side 1's Mech walker, read as the map loads; its name must hold mech_msr or mech_ins; "" mech_msr_bot |
| `st_mech_model2` | (empty) | the same, side 2; "" mech_ins_bot |
| `st_mech_model3` | (empty) | its Mech walker; "" the neutral one |
| `st_mech_model4` | (empty) | its Mech walker; "" the neutral one |
| `st_mech_pilot1` | (empty) | the pilot thrown from side 1's wreck; "" the first model of side 1 in tsm_class1 |
| `st_mech_pilot2` | (empty) | Side 2's dead Mech pilot's model. |
| `st_mech_pilot3` | (empty) | the pilot thrown from its wreck |
| `st_mech_pilot4` | (empty) | the pilot thrown from its wreck |
| `st_mech_reach` | `96` | how near a walker the use key climbs in |
| `st_mech_resist` | `0.25` | the share of a hit a walker takes (8.5: the Mech's 75 percent off) |
| `st_mech_rockets` | `12` | a new walker's rockets |
| `st_mech_speed` | `0.60` | a walker's speed, a share of the run speed (8.5: 198) |

#### st_medic

`src/st_medic.sma`. Config: `ts_strategy.cfg`. 12 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_medpack_bot_pct` | `70` | a bot Medic heals a teammate within reach below this percent of his health, else himself |
| `st_medpack_bots` | `1` | 1: bot Medics heal on their own (st_medic does it for them); 0 off |
| `st_medpack_break` | `20` | health a medic may lose in one tenth of a second before his channel breaks (a hard hit); 0 never |
| `st_medpack_channel` | `1.5` | seconds a heal channels (the beam, the hum, the bar) before the health lands |
| `st_medpack_charges` | `4` | charges a Medic carries: one used by each heal that lands; full at each spawn and at an Armory |
| `st_medpack_cooldown` | `4` | seconds after a heal lands before the next |
| `st_medpack_heal` | `40` | health a medpack heal gives a teammate, never past his class's own health |
| `st_medpack_leash` | `128` | units apart at which a channelling heal breaks off (nothing healed, no charge used) |
| `st_medpack_range` | `80` | most units between a medic and his patient (centre to centre) for a heal to start |
| `st_medpack_recharge` | `0` | seconds for one charge to come back on its own; 0 only the Armory and a spawn refill |
| `st_medpack_retry` | `1.5` | seconds after a broken-off heal before the next |
| `st_medpack_self` | `50` | a medic's heal of himself (the medpack's right button), in percent of a heal |

#### st_menu

`src/st_menu.sma`. Config: `ts_strategy.cfg`. 10 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_look` | `1` | Strategy: a plate about whoever the crosshair is on (one of your side: health and more; an enemy: name, class, side) |
| `st_look_enemy_range` | `1200` | units from which an enemy's plate comes up; 0: never |
| `st_map_pings` | `4` | pings a player may make on the Strategy map in ten seconds (a click on the MAP tab's map; one a second at most); 0 none |
| `st_menu` | `1` | 1: the Strategy window on the menu key and the context menus; 0: the chat commands and their menus only |
| `st_menu_ctx` | `1` | 1: the use key's context menus on Strategy's things; 0: E as it was |
| `st_menu_hold` | `0.4` | seconds of E held on a vehicle, the truck, open ground in a zone, a teammate or a unit for its menu (a tap still boards a vehicle) |
| `st_menu_range` | `160` | how far from the eye a context menu's thing may be |
| `st_menu_rate` | `12` | menu commands a player's game may send a second |
| `st_menu_tap` | `0.3` | a press of E shorter than this is a tap (on a building, a frame or a node; on a teammate or a unit any press opens it) |
| `st_menu_wrist` | `1` | 1: the wrist comes up with the window (h9_anim on for the map) |

#### st_mines

`src/st_mines.sma`. Config: `ts_strategy.cfg`. 7 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_ai_mines` | `1` | 1: it researches Mines against vehicles, its Engineer bots lay on roads and bridges first, its drivers go round mines its people saw; 0: none of it |
| `st_mine_cost` | `60` | The research and the mines; a mine's price, how many a side may have, its damage to the vehicle over it, the units the other side sees it from, the seconds to lay or lift one. |
| `st_mine_damage` | `400` | damage to the vehicle over it |
| `st_mine_max` | `10` | mines standing at once, a side |
| `st_mine_see` | `300` | units from which the other side sees it |
| `st_mine_time` | `2.5` | seconds to lay or lift one |
| `st_tech_mines` | `1` | Mines (docs\STRATEGY.txt 8.14) |

#### st_party

`src/st_party.sma`. Config: `ts_strategy.cfg`. 6 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_party` | `1` | 1: the people of a side play in squads; 0 none |
| `st_party_back` | `2` | people may come back while it is quiet there 1: beside their squad's leader; 2: a leader also beside a bot of his squad; 0: never |
| `st_party_bots` | `1` | 1: bots fill the places people leave free; 0 people only |
| `st_party_order` | `1` | 1: a leader sends his squad where he looks (attack, defend, go); 0: his bots only follow him |
| `st_party_share` | `50` | percent of a side's bots all its squads may have together |
| `st_party_size` | `5` | places a squad has (2 to 5) |

#### st_radar

`src/st_radar.sma`. Config: `st_radar.cfg`, `ts_strategy.cfg`. 18 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_chat_sound` | `1` | 0: players' games keep their chat sound (cl_h9_st_chatsound) off here |
| `st_cmd_star` | `1` | 1: a star over the side's commander, for his own side only (docs\STRATEGY.txt 15.2b) |
| `st_fog_strict` | `1` | 1: the commander's top-down view shows only the enemy players, vehicles, AI soldiers and mutants his side has spotted; 0 shows all |
| `st_markers_allow` | `1` | 1: the clients may draw the world markers; 0: the feed tells them not to |
| `st_radar` | `1` | 1: st_radar.amxx feeds the clients' radar, world markers and team chat window (the message H9StRadar, to a game whose _h9st is 1); 0: nothing is sent |
| `st_radar_allow` | `1` | 1: the clients may draw the radar; 0: the feed tells them not to |
| `st_radar_mast` | `1` | 1: a side's finished Radar Mast shows it every enemy player and vehicle within st_radar_mast_radius; 0 the mast covers nothing |
| `st_radar_mast_mutants` | `1` | 1: the mast also shows its side the mutants in its radius. |
| `st_radar_mast_radius` | `6000` | units across the ground from the mast |
| `st_radar_mast_rate` | `1.0` | seconds between two sweeps of the masts |
| `st_radar_mast_soldiers` | `1` | 1: the mast also shows its side the enemy and neutral AI soldiers in its radius |
| `st_radar_rate` | `0.5` | seconds between two sends of the units and of what changed (at least 0.2) |
| `st_radar_send_range` | `8000` | units round a player within which his side's units are sent (at most 8128) |
| `st_side1_color` | (empty) | Sides 1 and 2: colour, emblem and soldier picture (see below). |
| `st_side2_color` | (empty) | Sides 1 and 2: colour, emblem and soldier picture (see below). |
| `st_spot_hold` | `5` | seconds a spotted enemy stays on the side's radar after the last sight |
| `st_spot_range` | `3000` | an enemy is spotted while a living player or bot of the other side has a clear line to him within this many units |
| `st_spot_rate` | `1.0` | seconds a round of spotting takes (the traces are spread over it) |

#### st_seats

`src/st_seats.sma`. Config: `ts_strategy.cfg`. 6 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_veh_best_seat` | `1` | 1: E gives a person the wheel, else a gun, else a place, and a bot in a better seat changes places with him; 0: the nearest free seat |
| `st_veh_call` | `1` | 1: "Call a crew" brings bots to the free seats |
| `st_veh_call_cooldown` | `10` | seconds between two calls of one player |
| `st_veh_call_radius` | `1500` | how far a bot hears the call |
| `st_veh_passengers_out` | `1` | 1: the AI passengers of a vehicle a person is in get out where it stops for a fight; 0: only when told (T in the seat) |
| `st_veh_take_bot_seat` | `1` | 1: a person may take the seat a bot or soldier holds (st_seats.amxx, docs\STRATEGY.txt 8.18) |

#### st_sentry

`src/st_sentry.sma`. Config: `ts_strategy.cfg`. 18 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_sentry_bots` | `1` | 1: bot Engineers place sentries and pack them up when the front moves (with st_duty 1 and st_duty_lay 1; not tried in a game) |
| `st_sentry_bots_max` | `4` | sentries of a side its bots may have standing at once, of st_eng_turret_max |
| `st_sentry_carry` | `2` | sentry kits an Engineer carries, less the sentries he has standing |
| `st_sentry_commander` | `1` | 1: the commander carries and places kits too, whatever his class; 0: Combat Engineers only |
| `st_sentry_crush` | `1` | 1: vehicles run over the other side's sentries (a tank above 100 units a second, a truck, APC or artillery piece above 200; a buggy only hurts both); 0: they do not |
| `st_sentry_damage` | `16` | 1: tanks (20 t and up) run over the other side's sandbag lines from 100 units a second. |
| `st_sentry_hp` | `400` | THE ENGINEER'S SENTRY (st_sentry.amxx, docs\STRATEGY.txt 5.1): a copy of the match mode's turret under Strategy's rules. |
| `st_sentry_range` | `1200` | how far it shoots, units |
| `st_sentry_rate` | `8.0` | 1: tanks (20 t and up) run over the other side's sandbag lines from 100 units a second. |
| `st_sentry_repair` | `100` | health E, Repair gives back |
| `st_sentry_repair_cooldown` | `30` | seconds between two such repairs |
| `st_sentry_resist` | `0.5` | the share of a hit it does not take, as the match mode's turret |
| `st_sentry_respawn_restock` | `1` | 1: the kits are given at each spawn; 0: at an Armory only |
| `st_sentry_scrap_below` | `25` | percent of its health under which it cannot be picked up, only repaired or scrapped |
| `st_sentry_scrap_refund` | `15` | percent of its cost Scrap gives back to the side's pool |
| `st_sentry_spread` | `1.5` | how wide its rounds go, degrees |
| `st_sentry_torch_rate` | `40` | health a second the Sapper's Torch gives it |
| `st_sentry_with_owner` | `1` | 1: it goes down with its Engineer |

#### st_shield

`src/st_shield.sma`. Config: `ts_strategy.cfg`. 7 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_shield_cost` | `75` | credits a spawn with it takes from the side's pool; a short pool: he spawns without it |
| `st_shield_delay` | `8` | seconds without a hit before they do |
| `st_shield_points` | `150` | damage a full one takes |
| `st_shield_recharge` | `5` | points a second that come back; 0 never |
| `st_shield_toggle` | `1.0` | seconds to switch it on or off |
| `st_shield_wrist` | `1` | the left wrist comes up as it is switched |
| `st_tech_shield` | `1` | combat shielding (docs\STRATEGY.txt 10.3; st_shield.amxx): 0, its research and its option are not there |

#### st_squads

`src/st_squads.sma`. Config: `ts_strategy.cfg`. 9 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_ms_soldiers` | `0` | msscript soldiers each side gets at the countdown, beside its start Barracks (or truck), 0 to 16; its units, not a squad |
| `st_squad_bot` | `1` | 1: a bot commander orders squads itself; 0 never |
| `st_squad_cost` | `200` | credits a squad costs; 0 free |
| `st_squad_max` | `16` | squad soldiers a side may have, standing and queued; 0 none |
| `st_squad_queue` | `3` | squads a side's queue holds (1 to 8) |
| `st_squad_refund` | `50` | percent of a training squad's price a cancel gives back |
| `st_squad_size` | `4` | soldiers a squad has (1 to 6) |
| `st_squad_time` | `20` | seconds a squad trains at one Barracks |
| `st_squads` | `1` | 1: the commander orders squads at the Barracks (docs\STRATEGY.txt 14.7); 0 none |

#### st_supply

`src/st_supply.sma`. Config: `ts_strategy.cfg`. 36 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_supply` | `0` | 1: respawns and vehicles need supplies (st_supply.amxx, docs\STRATEGY.txt 8.19) |
| `st_supply_ai` | `1` | 1: a soldier drives it while no player does |
| `st_supply_barracks_cap` | `30` | most an outlying barracks holds |
| `st_supply_barracks_start` | `10` | a new outlying barracks' stock |
| `st_supply_charge_credits` | `0` | 1: a respawn costs credits as well |
| `st_supply_crate_fetch` | `2500` | an empty AI truck goes for a safe crate this near; 0 never |
| `st_supply_crate_truck` | `400` | the use key on a crate loads the own lorry this near it |
| `st_supply_depot_cap` | `200` | what a Supply Depot holds |
| `st_supply_depot_rate` | `12` | supplies a depot makes a minute |
| `st_supply_depot_reach` | `1500` | buildings this near a depot draw from it first |
| `st_supply_drop_pct` | `50` | percent of a destroyed truck's load left as crates either side's truck can take; 0 none |
| `st_supply_drop_secs` | `120` | seconds the crates lie |
| `st_supply_hand_secs` | `600` | seconds crates put down by hand lie |
| `st_supply_hand_wait` | `300` | seconds the AI lorries leave their own side's hand-placed crates alone |
| `st_supply_home_cap` | `200` | most the home stock holds |
| `st_supply_home_radius` | `2500` | a barracks this near home uses the home stock |
| `st_supply_home_start` | `200` | home stock at the start |
| `st_supply_load_rate` | `10` | supplies a second, loading and unloading |
| `st_supply_place_cap` | `60` | most an outlying factory or helipad holds |
| `st_supply_place_start` | `20` | a new outlying factory's or helipad's stock |
| `st_supply_rate` | `0` | supplies the home base makes a minute by itself (0: only depots) |
| `st_supply_truck_cap` | `60` | most the supply truck carries |
| `st_supply_truck_cost` | `150` | credits for another supply truck |
| `st_supply_truck_max` | `3` | supply trucks a side may have (at most 4) |
| `st_supply_truck_respawn` | `90` | seconds before a lost truck is given again |
| `st_supply_truck_type` | `supply` | the vehicle used as supply truck |
| `st_supply_veh_apc` | `10` | supplies an APC costs |
| `st_supply_veh_arty` | `15` | supplies an artillery piece costs |
| `st_supply_veh_buggy` | `5` | supplies a buggy costs |
| `st_supply_veh_gunship` | `25` | supplies a gunship costs |
| `st_supply_veh_heli` | `20` | supplies a helicopter costs |
| `st_supply_veh_tank` | `20` | supplies a tank costs |
| `st_supply_veh_vtol` | `30` | supplies a VTOL gunship costs |
| `st_supply_veh_walker` | `15` | supplies a mech walker costs |
| `st_supply_vehicles` | `1` | 0: vehicles cost credits only |
| `st_supply_zone_pct` | `10` | percent faster for each zone held |

#### st_tpad

`src/st_tpad.sma`. Config: `ts_strategy.cfg`. 5 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_tpad` | `1` | 1: teleporters in the hand (weapon 53); 0: only the Engineer's pad under his feet |
| `st_tpad_carry` | `2` | teleporters a player may have, carried and lying together (0 to 2) |
| `st_tpad_cost` | `60` | credits from the side's pool for one taken at an Armory |
| `st_tpad_engineer` | `1` | 1: Combat Engineers get theirs free, at each spawn and at an Armory; 0: they pay too |
| `st_tpad_torch_rate` | `40` | health a second the Sapper's Torch gives a teleporter |

#### st_units

`src/st_units.sma`. Config: `ts_strategy.cfg`. 10 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_ai_drivers` | `6` | AI drivers a side may have at once (8 in ts_strategy.cfg) (docs\STRATEGY.txt 8.10.10); 0 none. |
| `st_ai_fly_home` | `35` | an AI pilot turns back to the Helipad below this percent of his hull, or with no rockets left; 0: never |
| `st_ai_leash` | `600` | how far from its point an AI defender chases |
| `st_ai_own_orders` | `4` | AI a player may order while the AI commands (STRATEGY 14.11); 0: none |
| `st_build_help` | `3000` | free AI this near an unfinished building goes to help build it; 0: none |
| `st_mark_send` | `6` | free AI units a mark sends when nothing is selected; 0: none; 64 top |
| `st_order_queue` | `4` | orders an AI unit's queue holds (Shift, st_order +&lt;kind&gt;); 0: no queue; 8 top |
| `st_order_timeout` | `60` | seconds without progress before an AI order lapses and the unit releases itself; 0: never |
| `st_select_max` | `32` | most AI units the commander selects at once (64 top) |
| `st_units` | `1` | 1: the commander orders his side's AI (st_units.amxx); 0: no orders |

#### st_vehicles

`src/st_vehicles.sma`. Config: `ts_strategy.cfg`. 32 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_arty_damage` | `300` | an artillery shell's damage |
| `st_arty_deploy` | `6` | seconds the artillery takes to deploy its legs, and to pack them up (8.4) |
| `st_arty_drive_pack` | `1` | 1: a person at its wheel who holds W or S packs it up (not with a person at the gun) |
| `st_arty_max` | `10000` | the artillery's greatest range |
| `st_arty_min` | `2000` | the artillery's least range |
| `st_arty_radar` | `0` | 1: the commander's attack marks are no target for the artillery (8.4: they need a Radar Mast, not built yet) |
| `st_arty_radius` | `400` | an artillery shell's splash radius |
| `st_arty_rate` | `6` | seconds between two artillery shells |
| `st_arty_spread` | `150` | the most a shell lands from its mark, at the greatest range (nearer, less) |
| `st_gunship` | `1` | 0: no gunship is made (8.16) |
| `st_repair_rate_vehicle` | `25` | hp a second the Sapper's Torch repairs a vehicle of the side (8.2); an Engineer st_build_eng_rate times as fast |
| `st_veh_ai_men_reach` | `2000` | how far an AI gunner's machine gun on a vehicle shoots at men on foot (3500 at vehicles and buildings; 0: men as well) |
| `st_veh_ammo` | `1` | 0: the vehicles' guns never run dry |
| `st_veh_crew_dies` | `1` | 1: everyone aboard dies when it is destroyed (8.1); 0: put out beside it |
| `st_veh_heat` | `1` | 0: no heat and no overheating (8.9.5) |
| `st_veh_heat_warn` | `80` | the heat the crew's HUD flashes and warns at |
| `st_veh_mg_men` | `0.45` | the share of its damage a vehicle's machine gun does to men (1: all of it) |
| `st_veh_overheat_time` | `4` | seconds an overheated vehicle cannot fire or move; back with 40 heat |
| `st_veh_rearm` | `10` | percent of a full load a second on a depot's or a factory's pad |
| `st_veh_restart` | `50` | percent a turn of the starter brings a stalled engine back |
| `st_veh_stall` | `1` | 0: no engine ever stalls (8.9.2) |
| `st_veh_stall_damaged` | `15` | percent a hit into the hull stalls a vehicle under a third of its health |
| `st_veh_stall_time` | `3` | seconds a stalled engine cannot restart |
| `st_veh_steal` | `0` | 1: the enemy may climb into a side's vehicles (8.2) |
| `st_veh_throttle_heat` | `2` | heat a second full throttle makes (a Performance engine's twice) |
| `st_veh_track_fix` | `8` | seconds of the Sapper's Torch to put a track back |
| `st_veh_track_hp` | `150` | damage a track takes before it comes off |
| `st_veh_track_share` | `0.5` | share of a hit on a bare side's lower part its track takes |
| `st_veh_tracks` | `1` | 0: no track is ever shot off (8.22) |
| `st_veh_wreck` | `60` | seconds a destroyed vehicle's wreck stays (8.1) |
| `st_vehicles` | `1` | 0: the plugins spawn and track no vehicle |
| `st_vtol` | `1` | 0: no VTOL gunship is made, offered or ordered (8.11.9) |

#### st_vff

`src/st_vff.sma`. Config: `ts_strategy.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_vehicle_ff` | `0` | 1: vehicles' guns, shells and wheels hurt their own side too (st_vff.amxx, docs\STRATEGY.txt 8.13) |

#### st_vfx

`src/st_vfx.sma`. Config: `ts_strategy.cfg`. 10 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_vfx_arty` | `1` | 1: the artillery's shell draws its arc from the muzzle to the burst; a big cloud and dust at the gun |
| `st_vfx_bullets_max` | `40` | those bullets in the air at once, all vehicles |
| `st_vfx_cannon` | `1` | 1: the tank's shell gets a smoke ribbon and the barrel a cloud |
| `st_vfx_ground` | `1` | 1: the server's clouds round a firing tank; skipped while st_tank_blast is above 0 |
| `st_vfx_mg` | `1` | 1: the vehicle machine guns draw the Mech M60's bullet and ribbon |
| `st_vfx_recoil` | `1` | 1: the tank's hull rocks when its gun fires (drawn only) |
| `st_vfx_recoil_arty_pitch` | `3.5` | the artillery truck's rocking, barrel ahead |
| `st_vfx_recoil_arty_roll` | `2.5` | the artillery truck's, barrel abeam |
| `st_vfx_recoil_pitch` | `2.4` | degrees at the first peak, gun fired ahead |
| `st_vfx_recoil_roll` | `2.0` | degrees at the first peak, gun fired abeam |

#### st_vmod

`src/st_vmod.sma`. Config: `ts_strategy.cfg`. 42 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_veh_looks_apc` | (empty) | looks the designer offers for the apc |
| `st_veh_looks_arty` | (empty) | looks the designer offers for the arty |
| `st_veh_looks_buggy` | (empty) | looks the designer offers for the buggy |
| `st_veh_looks_heli` | (empty) | looks the designer offers for the heli |
| `st_veh_looks_tank` | (empty) | looks the designer offers for the tank |
| `st_veh_looks_truck` | (empty) | looks the designer offers for the truck |
| `st_veh_model_apc` | (empty) | the apc's model, both sides |
| `st_veh_model_apc1` | (empty) | the apc's model, side 1 alone |
| `st_veh_model_apc2` | (empty) | the apc's model, side 2 alone |
| `st_veh_model_arty` | (empty) | the arty's model, both sides |
| `st_veh_model_arty1` | (empty) | the arty's model, side 1 alone |
| `st_veh_model_arty2` | (empty) | the arty's model, side 2 alone |
| `st_veh_model_buggy` | (empty) | the buggy's model, both sides |
| `st_veh_model_buggy1` | (empty) | the buggy's model, side 1 alone |
| `st_veh_model_buggy2` | (empty) | the buggy's model, side 2 alone |
| `st_veh_model_heli` | (empty) | the heli's model, both sides |
| `st_veh_model_heli1` | (empty) | the heli's model, side 1 alone |
| `st_veh_model_heli2` | (empty) | the heli's model, side 2 alone |
| `st_veh_model_tank` | (empty) | the tank's model, both sides |
| `st_veh_model_tank1` | (empty) | the tank's model, side 1 alone |
| `st_veh_model_tank2` | (empty) | the tank's model, side 2 alone |
| `st_veh_model_truck` | (empty) | the truck's model, both sides |
| `st_veh_model_truck1` | (empty) | the truck's model, side 1 alone |
| `st_veh_model_truck2` | (empty) | the truck's model, side 2 alone |
| `st_veh_wreck_apc` | (empty) | the apc's wreck model, both sides |
| `st_veh_wreck_apc1` | (empty) | the apc's wreck model, side 1 alone |
| `st_veh_wreck_apc2` | (empty) | the apc's wreck model, side 2 alone |
| `st_veh_wreck_arty` | (empty) | the arty's wreck model, both sides |
| `st_veh_wreck_arty1` | (empty) | the arty's wreck model, side 1 alone |
| `st_veh_wreck_arty2` | (empty) | the arty's wreck model, side 2 alone |
| `st_veh_wreck_buggy` | (empty) | the buggy's wreck model, both sides |
| `st_veh_wreck_buggy1` | (empty) | the buggy's wreck model, side 1 alone |
| `st_veh_wreck_buggy2` | (empty) | the buggy's wreck model, side 2 alone |
| `st_veh_wreck_heli` | (empty) | the heli's wreck model, both sides |
| `st_veh_wreck_heli1` | (empty) | the heli's wreck model, side 1 alone |
| `st_veh_wreck_heli2` | (empty) | the heli's wreck model, side 2 alone |
| `st_veh_wreck_tank` | (empty) | the tank's wreck model, both sides |
| `st_veh_wreck_tank1` | (empty) | the tank's wreck model, side 1 alone |
| `st_veh_wreck_tank2` | (empty) | the tank's wreck model, side 2 alone |
| `st_veh_wreck_truck` | (empty) | the truck's wreck model, both sides |
| `st_veh_wreck_truck1` | (empty) | the truck's wreck model, side 1 alone |
| `st_veh_wreck_truck2` | (empty) | the truck's wreck model, side 2 alone |

#### st_zones

`src/st_zones.sma`. Config: `ts_strategy.cfg`. 10 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `st_zone_buildings` | `1` | a zone moves only once the enemy's buildings in it are destroyed: 1 all with defences and barricades; 2 not the barricades; 0 only in the enemy's base |
| `st_zone_capture_tickets` | `5` | the tickets mode: tickets a capture gives |
| `st_zone_links` | `1` | 1: a zone is taken only by a side holding a zone linked to it |
| `st_zone_maxcap` | `6` | capturers who count toward that speed |
| `st_zone_radius` | `512` | a zone's radius where the map gives none |
| `st_zone_score` | `5` | above 0: each capturer gets the match's zone points (tsm_score_zone); 0: none |
| `st_zone_soldiers` | `1` | 1: msscript's soldiers of a side capture |
| `st_zone_sounds` | `1` | 1: a side hears its own zone taken or lost, who takes one a tick a second; 0: a bell and a buzzer to all |
| `st_zone_speedup` | `0.5` | more speed for each further capturer |
| `st_zone_time` | `30` | seconds one player takes a neutral zone; an enemy's is worn to neutral first |

#### ts_advertise

`src/ts_advertise.sma`. Config: `ts_advertise.cfg`. 7 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `tsm_ad_channel` | (empty) | the channel the advert goes to |
| `tsm_ad_connect` | (empty) | the address in the advert's connect line |
| `tsm_ad_cooldown` | `1800` | seconds between adverts, for the whole server |
| `tsm_ad_flag` | (empty) | an admin flag needed to advertise; empty, anyone |
| `tsm_ad_minplayers` | `1` | players needed on before an advert goes |
| `tsm_ad_role` | `1559132404424380436` | The Discord role to ping, by id. |
| `tsm_ad_token` | (empty) | the Discord bot's token; never shown |

#### ts_assault

`src/ts_assault.sma`. Config: `ts_assault.cfg`. 11 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_assault_rounds` | `0` | 0: Assault has no rounds, the first round that ends is the whole match (its winner wins and is rated, a draw is a drawn match). |
| `tsm_as_capture_reinforcements` | `5` | added to a side's pool when it takes a point (0: none) |
| `tsm_as_capture_wave` | `1` | 1: the taker's fallen come back in a wave at once |
| `tsm_as_maxcap` | `6` | players who count toward that, at most |
| `tsm_as_radius` | `384` | a point's radius, unless given |
| `tsm_as_spawn_under_attack` | `0` | 0: a point's respawn set is shut while an enemy is taking it, open again when they are gone or beaten; 1: it stays open |
| `tsm_as_speedup` | `0.5` | how much faster each further player of the side taking it makes it |
| `tsm_as_time` | `20` | seconds for one player to take a point from neutral (and again to wear down the other side's hold) |
| `tsm_as_wave` | `30` | seconds between both sides' respawn waves on an assault map |
| `tsm_assault_mode` | `1` | the mode on, on every map with capture points |
| `tsm_gamedesc_assault` | `Assault` | the browser's game name while it runs |

#### ts_ctf

`src/ts_ctf.sma`. Config: `ts_ctf.cfg`. 10 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `h9_ctf_rounds` | `0` | 0: Capture the Flag has no rounds, the first round that ends is the whole match (its winner wins and is rated). |
| `tsm_cf_bots` | `0` | 1: a bot takes and returns flags even with tsm_bot_objectives 0 (one that walks over a flag); 0: only while tsm_bot_objectives is 1 |
| `tsm_cf_caps` | `3` | captures that win the round |
| `tsm_cf_capture_wave` | `1` | 1: the capturing side's fallen come back in a wave at once |
| `tsm_cf_needhome` | `1` | 1: a carrier scores only while his own flag is at its pad; 0: whatever has become of it |
| `tsm_cf_pad_radius` | `72` | how near its pad a carrier must be, units |
| `tsm_cf_return` | `20` | seconds before a dropped flag flies home (0: it stays where it lies) |
| `tsm_cf_wave` | `20` | seconds between both sides' respawn waves on a flag map |
| `tsm_ctf_mode` | `1` | the mode on, on every map with both pads |
| `tsm_gamedesc_ctf` | `Capture the Flag` | What the server browser, the server-list bot, the adverts and the Discord card call the game while the mode runs. |

#### ts_duel

`src/ts_duel.sma`. 10 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `duel_auto` | `0` | how many duels the bots keep going among themselves, each in an instance of its own (20 at most). |
| `duel_bot_scores` | `0` | 1: a duel with a bot in it counts on the scoreboard too. |
| `duel_bots` | `1` | how many bots RCBot keeps on a Duel map while somebody plays |
| `duel_bounds` | `0` | 1: a duel has bounds, the map's square: who leaves it brings both back to their marks. |
| `duel_brawlers` | `0` | how many more bots live in the group room, with "[No Duel]" before their names. |
| `duel_countdown` | `10` | seconds from the yes to the fight |
| `duel_enabled` | `1` | 1: Duel on the maps called ts_duel_&lt;name&gt;, 2: on every map, 0: never. |
| `duel_limit` | `180` | seconds after which a duel is a draw, 0 never |
| `duel_powerups` | `0` | 1: players may use The Specialists' powerups on a Duel map. |
| `duel_sparring` | `0` | how many more bots duel players only, with "[Players Only]" before their names. |

#### ts_floatchat

`src/ts_floatchat.sma`. Config: `game.cfg`. 18 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `fc_blue` | `255` | the blue part (0 to 255) of the colour of the words over a head, for a game that does not draw them itself |
| `fc_enabled` | `1` | float chat on: typing bubbles and words over heads; 0 off for everyone |
| `fc_green` | `215` | the green part (0 to 255) of the colour of the words over a head, for a game that does not draw them itself |
| `fc_hold` | `5.0` | seconds a line stays over a head, and 0.04 more for each character of it |
| `fc_range` | `1100` | how far away a talker's words still show: a line is hidden past it, whatever is left of its hold; a shout (Apollo RP's /shout) twice as far |
| `fc_red` | `150` | the red part (0 to 255) of the colour of the words over a head, for a game that does not draw them itself |
| `fc_rise` | `24.0` | how far above the eyes the bubble sits (it follows a duck, prone or a dive) |
| `fc_scale` | `0.20` | the size of the bubble over a head |
| `fc_self` | `0` | 1: every player is sent his own words too (an H9 game draws them over his own head, another gets them centred near the top of his screen), whatever his game |
| `fc_y_tweak` | `1.0` | the hudmessage words' height on a screen that is not 4:3 |
| `h9_floatchat_bubble` | `1` | 1: a client that draws the words itself (cl_h9_chatbubble 1) is sent each line once, as H9Say, in place of the hudmessage; 0: every client gets the hudmessage |
| `h9_floatchat_bubble_hold` | `0` | seconds a line stays for those clients (1 to 30); 0: fc_hold and 0.04 more for each character, as the hudmessage |
| `h9_floatchat_bubble_maxchars` | `96` | the most characters of a line sent to them (12 to 150); a longer one ends in "..."; the client breaks it into lines itself |
| `h9_floatchat_bubble_team` | `1` | 1: a say_team line goes to the speaker's team only; 0: to everyone, as say goes (the hudmessage has no team test) |
| `h9_floatchat_hud` | `1` | 0: a client that cannot draw the words itself is sent none |
| `h9_floatchat_maxchars` | `48` | the most characters of a line shown over a head by the hudmessage (12 to 100); a longer one is cut and ends in "...". |
| `h9_floatchat_typing` | `1` | 0: the typing bubble sprite is never shown |
| `h9_floatchat_words` | `1` | 0: no words over heads for any client (the typing bubble has its own switch) On a roleplay map Apollo RP's /me &lt;action&gt; is drawn over the speaker's head in RED, as |

#### ts_matchmode

`src/ts_matchmode.sma`. Config: `ts_matchmode.cfg`. 291 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `amx_tsm_forcedoor` | `0` | 1 lets an admin's tsm_opendoor work |
| `arp_h9_hidenames` | `1` | on a roleplay map (Apollo RP in use) an H9 game draws none of the names TS puts over the player the crosshair is on (red for anyone there, there being no sides); 0: TS's names as before. |
| `arp_h9_hideteamdots` | `1` | on a roleplay map (Apollo RP in use, where the teams follow the jobs) an H9 game leaves out the small green dot TS draws over each teammate's head; 0: TS's dots as before. |
| `h9_customhands` | `1` | custom first-person hands and kicking legs: 1 the generated hands: every player's hands, sleeves and kick pants and boots made from the texture of the player |
| `h9_fog_b` | `0` | the blue part of the fog the engine draws; set by the plugin from tsm_sudden_fog_b, not by hand |
| `h9_fog_density` | `0` | how thick the fog the engine draws is (0 to 255), 0 no fog; set by the plugin from tsm_sudden_fog_density, not by hand |
| `h9_fog_g` | `0` | the green part of the fog the engine draws; set by the plugin from tsm_sudden_fog_g, not by hand |
| `h9_fog_r` | `0` | the red part of the fog the engine draws; set by the plugin from tsm_sudden_fog_r, not by hand |
| `sv_visiblemaxplayers` | `-1` | a stand-in made on Xash only, for AMXX's adminslots plugin |
| `tsm_addtime` | `150` | the most one fall puts back, in seconds |
| `tsm_alarm` | `1` | the siren from the first attack on (a charge set on an objective, or a door a Breacher forces; a forced door starts it only on a map with siege objectives) |
| `tsm_alarm_every` | `20` | an H9 game's warning line pops up under the round timer and fades away; seconds between pops, 0 keeps it up |
| `tsm_alarm_msg` | `BREACH IN PROGRESS` | The warning line itself; a pipe "/" is a row break, same as the round banners above. |
| `tsm_alarm_msg_attack` | `YOUR TEAM IS CURRENTLY SIEGING THE MAP` | The attacking side's line, in the same place, the same way. |
| `tsm_alarm_vol` | `0.3` | its volume, 0.0 to 1.0 |
| `tsm_ammo_mags` | `2` | spare magazines of every ammo type [cfg 6] |
| `tsm_arm_delay` | `2.5` | seconds between writing a loadout and the respawn that applies it; on a Strategy map a person has his gun 0.1 s after the spawn |
| `tsm_arm_order` | `0` | 1 issues the class line back to front, so the first weapon is in hand [cfg 1] |
| `tsm_autofill` | `1` | fill a short side at a round's start: 0 never, 1 from late joiners, 2 spectators too |
| `tsm_balance_gap` | `1` | the largest allowed difference in side sizes |
| `tsm_balance_mode` | `block` | off, warn, block (hold ready-up), or shuffle |
| `tsm_block_buy` | `1` | refuse TS's buy-menu commands |
| `tsm_block_spectator` | `0` | put a player the mod drifts to spectator back on their side |
| `tsm_block_teamvgui` | `1` | refuse changeteam, which opens TS's own team panel |
| `tsm_bot_blind_ff` | `1` | teammates hidden from bots' sight, so they never target one |
| `tsm_bot_class` | `0` | 0 tsm_default_class, spread, or a class number [cfg 1] |
| `tsm_bot_flow_interval` | `0` | seconds between those steps; 0: 0.35 up to 32 player slots, 0.6 above |
| `tsm_bot_flow_step` | `1` | bots put on their sides, named and classed each step of the bot flow |
| `tsm_bot_loadout` | `0` | arm bots from their class |
| `tsm_bot_name1` | `Enforcer` | side 1's bot name prefix |
| `tsm_bot_name2` | `Insurgent` | side 2's bot name prefix; empty leaves that side's names alone |
| `tsm_bot_names` | `1` | rename bots after their side |
| `tsm_bot_powerups` | `0` | 0: no bot walks to, uses or is handed a powerup, wins a kill award (slow motion, the Specialist's kung fu) or leaves a slow-motion kill bubble, while the match |
| `tsm_bot_ready` | `1` | count bots as ready |
| `tsm_bot_reload` | `5.0` | seconds between forcing a bot to reload |
| `tsm_bot_resupply` | `20.0` | seconds between topping a bot up with ammo |
| `tsm_bot_return` | `6.0` | seconds bots sit out after a match |
| `tsm_bot_stockobjectives` | `1` | 1: on a ctb_ or ctf_ map the bots play TS's own capture game -- fetch the other side's briefcase, carry it to their own base, bring their own back, escort the carrier, guard the |
| `tsm_bot_teams` | `both` | which sides bots go on: both, 1 or 2 |
| `tsm_bots` | `0` | how many bots; 0 kicks them all [cfg 10]. Set to 0 by the plugin on maps that are not H9's, but a ctb_ or ctf_ map gets tsm_briefcase_bots |
| `tsm_breach_entities` | `func_door,func_door_rotating,func_wall_toggle,func_button` | What a Breacher can force open with +USE. |
| `tsm_breach_range` | `96` | how far that reaches |
| `tsm_briefcase_bots` | `0` | how many bots a ctb_ or ctf_ map gets (the match mode stays out there); 0 none [cfg 0] |
| `tsm_class1` | `Assault;5:3,22:2;13:3,22:2;repuheavy|XCCPSoldier-wartorn,XCCPmutant;100;0;0` | Class 3's model side for the insurgents is left BLANK on purpose: a blank side falls back to that side's Assault model, so insurgent marksmen are dressed as assaults rather than as nothing. |
| `tsm_class2` | `Combat Engineer;23:3,22:2;39:3,22:2;scda_Spy02|XCCPsgts;100;0;1` | Class 3's model side for the insurgents is left BLANK on purpose: a blank side falls back to that side's Assault model, so insurgent marksmen are dressed as assaults rather than as nothing. |
| `tsm_class3` | `Marksman;18:2,22:2;18:2,22:2;;85;0;0` | Class 3's model side for the insurgents is left BLANK on purpose: a blank side falls back to that side's Assault model, so insurgent marksmen are dressed as assaults rather than as nothing. |
| `tsm_class4` | `Heavy;42:2,22:2;42:2,22:2;repuheavyw|XCCPsgg;125;50;0;0.75` | Class 3's model side for the insurgents is left BLANK on purpose: a blank side falls back to that side's Assault model, so insurgent marksmen are dressed as assaults rather than as nothing. |
| `tsm_class5` | `Breacher;4:4,22:2;4:4,22:2;;110;0;2` | Class 3's model side for the insurgents is left BLANK on purpose: a blank side falls back to that side's Assault model, so insurgent marksmen are dressed as assaults rather than as nothing. |
| `tsm_class6` | `Medic;22:4;22:4;repuheavym|ins_medic_belt;100;0;3` | Class 3's model side for the insurgents is left BLANK on purpose: a blank side falls back to that side's Assault model, so insurgent marksmen are dressed as assaults rather than as nothing. |
| `tsm_class7` | `Officer;40:3,1:4,34:0;40:3,1:4,34:0;reputengu|;100;0;4` | Class 3's model side for the insurgents is left BLANK on purpose: a blank side falls back to that side's Assault model, so insurgent marksmen are dressed as assaults rather than as nothing. |
| `tsm_class8` | `Recon;12:2,15:2,34:0;12:2,15:2,34:0;repuheavy_recon|;75;0;0;1.20` | Class 3's model side for the insurgents is left BLANK on purpose: a blank side falls back to that side's Assault model, so insurgent marksmen are dressed as assaults rather than as nothing. |
| `tsm_class9` | `Mech;32:2;32:2;repuheavy_recon|;300;0;0;0.60` | Class 9 carries perk 7, the Mech: the .rocket ability, no stim/heal, the hp watch, the nodraw and the whole mech sound suite. |
| `tsm_class_cost` | `1,1,1,1,1,1,2,1,3` | what a death of each class draws from its side's reinforcements, in class order |
| `tsm_class_icons` | `1` | a sprite above each head showing their class, visible ONLY to that player's own side |
| `tsm_class_limits` | (empty) | how many may take each class, a side [cfg 0,4,2,2,4,2,1,4,1] |
| `tsm_class_lives` | (empty) | lives for each class [cfg 2,1,1,1,1,1,1,1,1] |
| `tsm_class_retry` | `1.0` | seconds between re-offering the class menu |
| `tsm_class_scale` | `1` | apply each class's height (drawn only) |
| `tsm_classchange` | `1` | a player may ask for another class with .class at any time and has it from his next respawn (a wave's revive, else the next round's start); in the freeze countdown it |
| `tsm_classes` | `1` | the class system on |
| `tsm_clean_drops` | `0` | strip weapons dropped on death before the next round |
| `tsm_clip_bonus` | `2` | spare magazines added to every weapon [cfg 6] |
| `tsm_clip_max` | `6` | most spare magazines for one weapon [cfg 14] |
| `tsm_clip_sparepct` | `100` | how much of those magazines is held, percent |
| `tsm_cloak_cooldown` | `30.0` | seconds after a cloak ends before the next |
| `tsm_cloak_duration` | `30.0` | seconds a cloak lasts by itself |
| `tsm_cloak_enabled` | `1` | .cloak and .uncloak on |
| `tsm_cloak_opacity` | `12.0` | how solid a cloaked Recon looks, 0-255 [cfg 10.0] |
| `tsm_competitive` | `1` | the scoreboard's class column (the class icon beside each name, H9's client.dll): 1 a player sees only his own side's classes, 0 both sides' |
| `tsm_death_delay` | `10.0` | ceiling on how long a dying player is left before becoming a spectator [cfg 4] |
| `tsm_death_grace` | `2.5` | seconds an eliminated player is left alone before being taken out of play |
| `tsm_death_linger` | `3.0` | seconds a dying player is left untouched [cfg 10.5] |
| `tsm_debug_log` | `1` | 0 off, 1 logs/tsm_debug.log, 2 also the console, 3 verbose, 4 verbose to the console [cfg 0] |
| `tsm_default_class` | `1` | the class of someone who never picks |
| `tsm_default_spectator` | `1` | put a new arrival with no side on the spectator team, with the side menu |
| `tsm_disarm` | `2` | how an eliminated player is stopped: 1 buttons, 2 buttons and speed, 3 neither |
| `tsm_enabled` | `1` | the match mode on. |
| `tsm_end_watchdog` | `20` | seconds a round's or match's end may stand with nothing scheduled to leave it before everyone is put back in warmup; also ends a no-clock run (Wave Survival) that cannot end |
| `tsm_eng_clips` | `3` | magazines handed over per resupply |
| `tsm_eng_cooldown` | `30.0` | seconds between resupplies |
| `tsm_eng_door_class` | `Combat Engineer` | A map marks a door for this by giving it the targetname "tsm_eng_door" and the spawnflag 256, which is SF_DOOR_USE_ONLY in the Half-Life SDK: the door stops opening when somebody walks into it and answers +USE alone. |
| `tsm_eng_door_team` | `0` | which side's: 0 either, 1 or 2 that side's |
| `tsm_eng_entities` | (empty) | entity classnames the engineer may +USE |
| `tsm_eng_glow` | `1.5` | seconds of the yellow glow on whoever got it |
| `tsm_eng_range` | `96` | how far its +USE reaches |
| `tsm_eng_shell` | `16` | that glow's thickness |
| `tsm_eng_sound` | `items/9mmclip1.wav` | the resupply's sound |
| `tsm_force_maxspeed` | `1` | restore a released player's maxspeed when TS leaves it at 0 |
| `tsm_force_spawn` | `1` | respawn anyone still dead as a round starts |
| `tsm_force_teamlist` | `1` | set mp_teamlist again once the map is up |
| `tsm_force_teammodels` | (empty) | set mp_teammodels too, when not empty |
| `tsm_freeze_method` | `2` | how a hold freezes: 2 clamps maxspeed (the one that works), 1 FL_FROZEN |
| `tsm_freezetime` | `10` | seconds frozen at the start of each round (the match's first freeze lasts at least tsm_lr_freeze with tsm_loadoutrework 1) [cfg 6] |
| `tsm_friendlyfire` | `0` | teammates can hurt each other |
| `tsm_gamedesc` | `Match Mode` | The "Game" column in the server browser. |
| `tsm_gamedesc_siege` | `Siege` | the game name on a siege map |
| `tsm_halt_bypass` | `0` | 1 never halts, while leaving the rest of the balance settings doing their job. |
| `tsm_halt_delay` | `3.0` | seconds after a leave before the sides are counted |
| `tsm_halt_humans` | `1` | a halt counts people, not bots |
| `tsm_halt_on_leave` | `1` | stop a round whose sides went uneven, replay it, keep the score |
| `tsm_handoff` | `1` | 1: a player's use key on a bot of his own side that carries the uplink, a flag or TS's briefcase makes it let go (a bot cannot type dropflag); 0: a bot lets go only by dying [cfg: line commented out] |
| `tsm_handoff_secs` | `8` | seconds that bot keeps its hands off what it let go of, so that the player can take it (1 and up) [cfg: line commented out] |
| `tsm_hold_height` | `900` | how far above their death spot a dead player is parked with nobody to watch |
| `tsm_hover_info` | `1` | aim at a teammate to see their class and health |
| `tsm_hover_plaque` | `1` | on an H9 game the readout is a plaque (a notice over a bar of his health, in the colour of how well he is) and TS's own green name over the teammate is left out; 0: the green text as |
| `tsm_hover_range` | `640` | how far that reaches |
| `tsm_icon_height` | `52.0` | units above the player's origin |
| `tsm_icon_scale` | `0.25` | sprite scale; the sheet is 64x64 per frame |
| `tsm_kit_weapons` | `1` | the Engineer's turret and transporter pads are weapons in his hands, placed with a click, and so are Apollo RP's faction turret and transporter; 0: by .turret |
| `tsm_latejoin` | `1` | a person arriving after the match began (or leaving the spectators) may pick a side and is let in at his side's next respawn: the next respawn wave, else the start of the |
| `tsm_linear_obj` | `1` | numbered order, the default: a charge or a gunshot counts on an objective only when every lower number has fallen ("Objective 2 has to fall first.") |
| `tsm_listen_guard` | `1` | a game with maxplayers 1 is single-player, where the fire click of "Press Fire To Play" restarts the map in a loop: 1 refuses the click there and says why in chat; no |
| `tsm_live_gate` | `1` | 1 the match starts when everyone types .ready; 0 no ready-up: it starts by itself when each side has tsm_live_minplayers players or tsm_live_wait seconds have run since both |
| `tsm_live_minplayers` | (empty) | gate off: players needed on EACH side to start at once; empty or 0 = not used |
| `tsm_live_wait` | (empty) | gate off: seconds to wait; with this and tsm_live_minplayers both empty it waits 45 |
| `tsm_loadout` | `9:3,25:0` | what a player spawns holding without a class (id:clips pairs) |
| `tsm_loadoutrework` | `0` | 1: every class but the Mech and the Heavy buys its loadout with TS's equipment menu and keeps it for the match; 0: each class is handed its kit |
| `tsm_lock_teams` | `1` | refuse side changes once a match is under way |
| `tsm_logging` | `0` | the plugin's own log lines on |
| `tsm_lr_buy_seconds` | `20` | tsm_lr_lock 0 only: seconds after a respawn wave that the menu stays open, for one change (the freeze is open throughout) |
| `tsm_lr_cash` | `8500` | cash each such class has to spend: a rifle, a pistol, a knife and kevlar (1900); a class weapon of its own (the Barrett) comes on top |
| `tsm_lr_clips` | `3` | spare magazines with each bought gun |
| `tsm_lr_deny` | `32,18` | weapon ids that only a class whose own kit carries them may buy (the Barrett: the Marksman; the M60E3: nobody the rework covers); the word kevlar refuses |
| `tsm_lr_freeze` | `30` | seconds of the FIRST freeze of a match (the one the live gate opens) while the rework is on: the class pick and the last buy; later rounds are tsm_freezetime long |
| `tsm_lr_kitfallback` | `0` | 0: a player who bought nothing holds his fists. |
| `tsm_lr_lock` | `1` | 1: a player's loadout is final from the first time a round goes live for him: later freezes and respawn waves sell him nothing. |
| `tsm_lr_slotcap` | `81` | the most slots a covered class's loadout may weigh: 81 is TS's own limit, and the hand-over does not raise the room. |
| `tsm_machine_gibs` | `1` | a machine that dies in a match (a Mech, a droid) throws metal debris; 0 not |
| `tsm_mech_ammo_mult` | `2.0` | the Mech's spare rounds as a multiple of what it is armed with (the M60's 120, TS's cap for its caliber): the rest waits in an ammo bay and loads into the reserve as it is used up; |
| `tsm_mech_flash` | `1` | a large muzzle flash at the Mech's barrels on every shot |
| `tsm_mech_flash_scale` | `0.3` | its size, as a sprite scale (0.3 is about 40 units across) |
| `tsm_mech_laser_mult` | `1.15` | what the laser rifle's and the red laser MG42's damage to a Mech is multiplied by, before the Mech's armour; 1.0 off |
| `tsm_mech_nodrop` | `1` | on it lets a Mech go of no weapon (no disarm, no drop, no death scatter), and while tsm_loadoutrework is on |
| `tsm_mech_nopickup` | `1` | 1: a Mech takes no weapon from the floor, neither one another player dropped nor one lying on the map: the use key does nothing while one is within reach (he is told) and |
| `tsm_mech_pilot` | `30` | seconds a destroyed Mech's dead pilot (his faction's soldier, a ragdoll) lies by the wreck; 0 none. |
| `tsm_mech_rocket_boom` | `1` | the explosion sprite where the Mech's rocket ends: 0 off, 1 as made, more or less to scale it |
| `tsm_mech_rocket_flash` | `1` | the launcher's muzzle flash (a sprite and a light at the muzzle): 0 off, 1 the size the sprite was made for, more or less to scale it |
| `tsm_mech_rocket_smoke` | `1` | the smoke trail behind his rocket in flight: 0 off, 1 as made, more or less to scale its width |
| `tsm_mech_trail_max` | `6` | bullets of one Mech in the air at once (1 to 16) |
| `tsm_mech_trails` | `1` | a bullet and its trail flown from the barrels to where the shot lands |
| `tsm_medic_cooldown` | `15.0` | seconds between heals |
| `tsm_medic_glow` | `1.5` | seconds of the red glow on the healed |
| `tsm_medic_heal` | `50` | health per heal (not where Strategy claims the map: there the Medic heals with the medpack, st_medpack_heal) |
| `tsm_medic_range` | `96` | how far the heal reaches |
| `tsm_medic_shell` | `16` | that glow's thickness |
| `tsm_medic_sound` | `items/medshot4.wav` | The sounds the two perks play, heard by anyone nearby rather than only by the two players involved. |
| `tsm_menu_delay` | `3` | seconds after joining before the side menu is offered |
| `tsm_min_per_team` | `1` | players each side needs before ready-up can start the match |
| `tsm_model_fallback_class` | `1` | the class a blank model field borrows from |
| `tsm_model_mode` | `teamonly` | force (class models, re-asserted) or teamonly (TS's own) [cfg force] |
| `tsm_model_post` | `1` | write the class model from a POST hook, after TS |
| `tsm_model_verify` | `0` | seconds between re-checking a player's model; 0 never |
| `tsm_music_rp` | `1` | the ambient music on a roleplay map too, where the match mode is off; 0 only where the match mode plays. |
| `tsm_music_volume` | `0.5` | the background music's volume [cfg 0.6] |
| `tsm_no_powerups` | `1` | take TS's powerups out of match play |
| `tsm_no_weapons` | `0` | 1 sweeps every weapon off the map, once a second (set per map in its mapconfig) |
| `tsm_nocash` | `1` | economy on, wallet held at 0: no buying |
| `tsm_obj_class` | `Breacher` | the class that plants; empty, any class |
| `tsm_obj_fuse` | `5.0` | seconds a planted charge burns |
| `tsm_obj_markers` | `1` | a marker over each objective, each side its own colour, and each objective's glow: blue to defend, red to attack, white for no side (H9XASH draws it); 0 off |
| `tsm_obj_msg_1` | (empty) | side 1's round-start banner |
| `tsm_obj_msg_2` | (empty) | What each side reads in BIG LETTERS, upper-middle of the screen, one second after a round starts and for five seconds after. |
| `tsm_obj_range` | `96` | how far a planter can reach |
| `tsm_obj_slay` | `1` | the last objective's fall kills everyone left |
| `tsm_obj_team` | `2` | the side that attacks the objectives |
| `tsm_obj_time` | `10.0` | seconds to hold +USE to plant |
| `tsm_officerslain_sound` | `1` | both sides hear it when an Officer falls (not in Capture the Flag or Assault: a death there is a wait for a wave) |
| `tsm_officerspawn` | `0` | 1 brings a respawn wave back beside the side's living Officer instead of its spawn points |
| `tsm_pool_base` | `16` | a side's reinforcements as the round goes live: this, and |
| `tsm_pool_perplayer` | `4` | this for every player on the side, bots included |
| `tsm_pres_alive1` | (empty) | for the Discord card, set by the plugin: how many of side 1 are alive |
| `tsm_pres_alive2` | (empty) | for the Discord card, set by the plugin: how many of side 2 are alive |
| `tsm_pres_attack` | (empty) | for the Discord card, set by the plugin: the side that attacks on a siege map (1 or 2); empty elsewhere |
| `tsm_pres_mode` | (empty) | the claimed mode's key, for the Discord card |
| `tsm_pres_prog` | (empty) | the claimed mode's progress, as it last said it |
| `tsm_pres_side1` | (empty) | for the Discord card, set by the plugin: how many play on side 1 |
| `tsm_pres_side2` | (empty) | for the Discord card, set by the plugin: how many play on side 2 |
| `tsm_pres_siege` | (empty) | for the Discord card, set by the plugin: the objectives taken on a siege map, as 2/5; empty elsewhere |
| `tsm_regen_amount` | `10` | health back each tick |
| `tsm_regen_interval` | `15.0` | seconds between ticks |
| `tsm_regen_pause` | `15.0` | seconds unhurt before it starts again |
| `tsm_reinforce_cooldown` | `120.0` | seconds between an Officer's .reinforce calls [cfg 120] |
| `tsm_report_hp` | `1` | with the killer's health and armour left |
| `tsm_report_kills` | `1` | team-scoped elimination messages |
| `tsm_reset_delay` | `1.0` | accepted and ignored |
| `tsm_reset_loadout` | `0` | removed; accepted and ignored |
| `tsm_respawn_seconds` | `5.0` | seconds dead before a wave can take someone [cfg 5] |
| `tsm_respawn_sudden` | `0` | 1 runs waves in sudden death too |
| `tsm_respawn_wave` | `60.0` | seconds between a side's waves [cfg 60] |
| `tsm_respawns` | `1` | classes with lives come back in waves; 0 makes every elimination final |
| `tsm_roundend_delay` | `4.0` | seconds from the last enemy dying to the round ending |
| `tsm_rounds` | `9` | best of: 9 is first to 5 |
| `tsm_roundtime` | `300` | the round's time limit, in seconds |
| `tsm_rp_hands` | `1` | 1: on a roleplay map the first-person hands follow the model a player wears; 0: the default hands only (a change takes a map change) |
| `tsm_rp_hands_droid` | `1` | 1 a droid wears the metal arms of its type (insdroid_bot the insurgent droid's, any other droid the msr droid's); 0 every droid the msr droid's, and 21 MB less to |
| `tsm_rp_hands_ins` | `xccp,ins_` | the same for the insurgent hands |
| `tsm_rp_hands_msr` | `repu,rh_` | words (commas, any case) of a player model name that give the msr hands on a roleplay map; read at once |
| `tsm_rp_hands_prole` | `proletarian` | words (commas, any case) of a player model name that give the bare mottled brown hand of proletarian (proletarian_dirty too); read at once, and a list left empty keeps |
| `tsm_rp_hands_prolefem` | `prole_` | the same for the dark glove of prole_fem and prole_bfem |
| `tsm_rp_hands_prolehealthy` | `proletarian_healthy` | the same for the pale hand of proletarian_healthy; asked before the other two. |
| `tsm_rp_sound_range` | `1200` | how far those sounds are heard on a roleplay map, in units: quieter with the distance, gone at the range (100 at least) |
| `tsm_rp_sounds` | `1` | on a roleplay map the death sounds (a voice by model, a machine's burst) and a machine's clang when hit; 0 none. |
| `tsm_rp_weapons` | `1` | what TS's buy menu gives, unpaid at each spawn, on a roleplay map while Apollo RP runs: 1 nothing, 2 blades, 3 pistols too, 4 rifles too (2 and up let the heaviest weapons through), 0 |
| `tsm_rtv_menu_wait` | `90` | seconds the side menu waits for ts_rtv's map vote at most; 0 waits as long as it runs |
| `tsm_scale_limits` | `1` | added to every class limit, per tier: one number or a list in class order |
| `tsm_scale_lives` | `0` | a class's extra lives at a tier, times tsm_scale_lives_tiers (tsm_respawns 1): one number or a list in class order; 0 leaves a class out [cfg 1,1,1,1,1,1,1,1,0; 0 in the |
| `tsm_scale_lives_tiers` | (empty) | each tier's number for those extra lives, in tier order, the last for any tier past the list; empty: the tier itself [cfg 1,1,2] |
| `tsm_scale_players` | (empty) | player counts that start each tier of a bigger match; empty is off [cfg 24,40,56] |
| `tsm_scale_tier` | `0` | set by the plugin: the tier this round started in |
| `tsm_scan_cooldown` | `30.0` | seconds between scans |
| `tsm_scan_radius` | `1024` | how far .scan reaches |
| `tsm_scan_sound` | (empty) | the scan's sound; empty is silent [cfg scan.wav] |
| `tsm_scan_time` | `10.0` | seconds a scanned enemy stays exposed |
| `tsm_score` | `1` | a match's points are the frags, each side's its header total; 0 leaves TS's own frags |
| `tsm_score_assist` | `1` | an assist (the scoreboard's A) |
| `tsm_score_capture` | `10` | a flag carried home and captured (Capture the Flag) |
| `tsm_score_carry` | `1` | every tsm_score_carry_secs (15) seconds carrying the uplink |
| `tsm_score_carry_secs` | `15` | seconds of carrying for tsm_score_carry |
| `tsm_score_heal` | `1` | The points, each for one thing a player does in a round; a negative number takes points away. |
| `tsm_score_kill` | `2` | an enemy eliminated |
| `tsm_score_objective` | `5` | a siege objective destroyed |
| `tsm_score_plant` | `2` | the siege satchel set |
| `tsm_score_resupply` | `1` | an engineer's resupply that gave rounds |
| `tsm_score_return` | `3` | a dropped flag taken back to its pad |
| `tsm_score_teamkill` | `-3` | a teammate eliminated |
| `tsm_score_wave` | `3` | a survival wave cleared while still in play |
| `tsm_score_zone` | `5` | an uplink zone taken (Capture the Uplink) |
| `tsm_show_reinforce` | `1` | every living player, and every teammate waiting for the wave, sees his side's next respawn wave, what is left and the list of who is waiting, as the Officer always does; |
| `tsm_show_timer` | `1` | the round clock on screen |
| `tsm_siege_extratime` | `1` | the clock runs back toward a full tsm_roundtime, by at most tsm_addtime seconds (150, 2:30) a fall, never past the round time. |
| `tsm_siege_rewardlives` | `1` | everyone's lives SET to their class's count again -- never added to, so a full count stays as it is -- and everyone eliminated, out of lives or already waiting, comes back with their |
| `tsm_spawn_health` | `100` | health given at the start of each round |
| `tsm_spawn_mode` | `auto` | auto (the map's spawn cfg, else its entities), config, or entity |
| `tsm_spawn_prune` | `1` | keep the map's own spawn points out of the custom set |
| `tsm_spawn_prune_dist` | `64` | how near a map spawn must be to count as one |
| `tsm_spawnprotect` | `1` | a player who goes live (a round's start, a respawn wave) is unhurt, a little translucent and lit with a white glow for tsm_spawnprotect_dur seconds |
| `tsm_spawnprotect_dur` | `3` | the seconds of that protection |
| `tsm_spectate_index` | `3` | that team's place in mp_teamlist |
| `tsm_spectator_model` | `Invisible` | the model a spectator wears |
| `tsm_spectator_team` | `spectator` | the real third TS team for people not playing |
| `tsm_spectator_team_h9` | `Spectator` | the same on H9XASH |
| `tsm_squad_dist` | `280` | how close a squad bot keeps; inside it, rcbot steers [cfg 160] |
| `tsm_squad_leash` | `50` | how far out counts as lost: 3 seconds out there and the bot is brought back |
| `tsm_squad_speed` | `240` | how fast squad bots are steered |
| `tsm_squad_steer` | `1` | 1: bots that follow an Officer (.follow) are steered to him when they fall behind; 0: they are not |
| `tsm_squad_warp` | `1200` | beyond this a bot is warped to the Officer at once |
| `tsm_startsound` | `1` | each side's own stinger one second into a round |
| `tsm_stim` | `1` | 1: everyone but the Mech has one stimpack a round; 0: no stimpacks |
| `tsm_stim_glow` | `1.5` | seconds of its red glow |
| `tsm_stim_max` | `50` | most health a stimpack gives; never above the class's own health |
| `tsm_stim_min` | `25` | least health it gives |
| `tsm_stim_shell` | `16` | that glow's thickness |
| `tsm_sudden_death` | `60` | the last N seconds of a round go "sudden"; 0 is off |
| `tsm_sudden_fog_b` | `45` | While sudden death is on, the round goes louder and greener on the H9XASH engine: 1. |
| `tsm_sudden_fog_density` | `90` | its strength, 0-255 |
| `tsm_sudden_fog_g` | `140` | While sudden death is on, the round goes louder and greener on the H9XASH engine: 1. |
| `tsm_sudden_fog_r` | `40` | the fog's red, 0-255 |
| `tsm_sudden_sound` | `xom_laugh.wav` | played to everyone as it starts |
| `tsm_sudden_xray` | `1` | enemies through walls on H9XASH |
| `tsm_sweep_drops` | `1` | remove what players dropped, at each round's start |
| `tsm_team1_label` | `the Middle Sea Republic` | Long names shown in the "Pick a side" menu. |
| `tsm_team1_name` | (empty) | side 1's TS team name on the GoldSrc package, 15 characters at most [cfg msr] |
| `tsm_team1_name_h9` | `Middle Sea Republic` | side 1's team name on H9XASH, 31 characters at most; it must match mp_teamlist in ts\game.cfg |
| `tsm_team1_short` | (empty) | side 1's short name on the score line [cfg MSR] |
| `tsm_team2_label` | `the Insurrectionists` | Long names shown in the "Pick a side" menu. |
| `tsm_team2_name` | (empty) | side 2's [cfg insurgents] |
| `tsm_team2_name_h9` | `Insurrectionists` | side 2's on H9XASH Each pair matches its platform's mp_teamlist in ts\game.cfg: "msr;insurgents;spectator" on the GoldSrc package, "Middle Sea Republic; |
| `tsm_team2_short` | (empty) | side 2's [cfg INS] |
| `tsm_team_mode` | `auto` | how the two sides are learned: auto, name, or number |
| `tsm_test_solo` | `0` | 1 lets a match run with one side filled, to test alone |
| `tsm_transporter` | `1` | the Combat Engineer's transporter pads (.transporter) |
| `tsm_transporter_cooldown` | `3.0` | seconds before a player rides a pad again |
| `tsm_transporter_hp` | `200` | a pad's health: the other side's fire destroys it |
| `tsm_transporter_per_engineer` | `2` | pads an engineer may set up a round |
| `tsm_transporter_resist` | `0.5` | the share of each hit its armour turns aside |
| `tsm_turret` | `1` | .turret (or turret in the console) stands one on the floor in front of a Combat Engineer in a live round. |
| `tsm_turret_damage` | `16` | Damage a round, rounds a second, and its spread in degrees. |
| `tsm_turret_hp` | `400` | Its health, the share of every hit its armour turns aside (0.5: it takes half), and how far it sees and shoots, in units. |
| `tsm_turret_per_team` | `2` | standing at once per side |
| `tsm_turret_range` | `1000` | how far it sees and shoots |
| `tsm_turret_rate` | `8.0` | Damage a round, rounds a second, and its spread in degrees. |
| `tsm_turret_repair` | `100` | health one +USE repair puts back |
| `tsm_turret_repair_cooldown` | `30` | seconds between repairs of one turret |
| `tsm_turret_resist` | `0.5` | share of each hit its armour turns aside |
| `tsm_turret_spread` | `1.5` | Damage a round, rounds a second, and its spread in degrees. |
| `tsm_verbosity` | `0` | 0: no "[MATCH]" chat line at all; the centre texts stay (CHAT AND CENTRE TEXTS) |
| `tsm_warmup_hide` | `1` | hide players in warmup as well as freezing, and from a match's end until warmup |
| `tsm_warmup_hold` | `1` | hold everyone, frozen and unhurt, through warmup and ready-up, and from a match's end until warmup |
| `tsm_weapon_mode` | `2` | 2 hands out the class weapons; 0 none |
| `tsm_welcome_sound` | `welcome.wav` | played to a player who has just joined |
| `tsm_wpn_extra` | `0` | attachments on every class weapon (bitmask: 1 silencer, 2 laser, 4 light, 8 scope) |

#### ts_mechwarrior

`src/ts_mechwarrior.sma`. Config: `ts_mechwarrior.cfg`. 12 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `tsm_gamedesc_mechwarrior` | `Mech Warrior` | What the server browser, the server-list bot, the adverts and the Discord card call the game while the mode runs. |
| `tsm_mech_smoke` | `33` | under this percent a Mech sparks, smokes and crackles; 0 never. |
| `tsm_mech_wear` | `66` | under this percent of his class's health a Mech wears the damaged skin, under half of it the wrecked one; 0 always whole. |
| `tsm_mechwarrior_mode` | `1` | the mode on, on every h9_mw_ map |
| `tsm_mw_engineer` | `1` | the Combat Engineer is played too, at his class's limit and lives; 0 not |
| `tsm_mw_landdust` | `1` | a Mech landing from a fall raises dust under it; 0 not |
| `tsm_mw_mech_lives` | `3` | Mechs a side (0: no limit), and the lives each one has. |
| `tsm_mw_mechs` | `0` | Mechs a side; 0 no limit |
| `tsm_mw_officer_lives` | `2` | each Officer's lives |
| `tsm_mw_officers` | `1` | Officers a side; 0 no Officer |
| `tsm_mw_thruster` | `1` | a stunting Mech gets a thruster at its back and a thrust sound; 0 not |
| `tsm_mw_thruster_max` | `6` | thrusters drawn in one pass, so a round of bot Mechs cannot flood it; 0 no cap |

#### ts_rtv

`src/ts_rtv.sma`. Config: `ts_rtv.cfg`. 5 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `tsm_rtv_auto` | `1` | a vote 10 seconds after a match is played to its end; a vote nobody answers then picks a map |
| `tsm_rtv_in_match` | `0` | 1 lets .rtv start a vote while a match is in progress |
| `tsm_rtv_maps` | `6` | maps on a vote, 2 to 8 |
| `tsm_rtv_nominations` | `4` | nominations a vote takes, at most tsm_rtv_maps; 0 turns .nominate off |
| `tsm_rtv_roleplay` | `0` | 1 lets a roleplay map be voted away from; 0: no .rtv, .nominate or vote on one |

#### ts_strategy

`src/ts_strategy.sma`. Config: `ts_strategy.cfg`. 92 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_guard_foes` | (empty) | set by ARP_H9Guards for msscript, not by hand: for each side, the players and bots its guards and hunters shoot at |
| `st_acidrain_every` | `0` | minutes between acid rains (h9_weather_set acidrain), never during a sandstorm or in the minute before one; 0: none. |
| `st_acidrain_for` | `3` | minutes each acid rain falls |
| `st_ai_commander` | `1` | the AI commander (3.8): 1 when voted in, when nobody stood and on a side with no human; 2 not when nobody stood; 0 never |
| `st_base_respawn` | `1` | 1: before play a side respawns at its base, barracks or not, free |
| `st_class_cost` | `1,1,1,2,1,1,2,1` | class weights for a respawn, tsm_class1..8 next |
| `st_countdown` | `10` | seconds from the vote to the play |
| `st_credit_cap` | `20000` | the most credits a pool holds |
| `st_dev_h9admin` | `1` | 1: the test commands (amx_st_vehicle, amx_st_credits ...) are for havoc9.org's own admins and the server's console alone; 0: for the server's own admins (users.ini) |
| `st_enabled` | `1` | 1: every h9_st_ map plays Strategy; 0: off everywhere; 2 (a map's mapconfig): this map plays it whatever its name |
| `st_end_time` | `15` | seconds a decided match is held, the win shown, before the match mode ends it; 0: at once (at most 120) |
| `st_faction3` | (empty) | Side 3's faction file, configs\strategy\factions\&lt;this&gt;.ini: its class models, soldiers, men at the guns, pilot, card and emblem. |
| `st_faction4` | (empty) | Side 4's, the same |
| `st_foes` | `1` | 1: publish arp_h9_guard_foes from the players' teams for msscript and RCBot |
| `st_gamedesc` | `Strategy` | the browser's game name while it runs |
| `st_hud` | `1` | 1: each player's credits, commander, zones, votes and holds on screen |
| `st_info_lines` | `0` | 1: AMXX's timed information line (amx_imessage in amxx.cfg, "Welcome to ...") comes up on Strategy maps too; read as the map is claimed |
| `st_key_zone` | (empty) | by tickets: the letter of the zone that counts more for that loss (a map's mapconfig names it; Rustwater's is E); "" none |
| `st_key_zone_weight` | `2` | how many zones it counts for |
| `st_lobby_min_side` | `1` | players each side needs to end the lobby, its bots counting as fill; never below 1 |
| `st_lobby_soon` | `20` | seconds of it left at the most once every human on the server has a side; 0 never cut short |
| `st_lobby_time` | `90` | seconds of lobby (warmup) before a match; it begins once this is up, each side has its players and a human is on a side (.ready does not start it) |
| `st_mark_life` | `0` | seconds a commander's mark stays; 0: until taken away or a new match |
| `st_mark_merge` | `512` | a new mark this near one of its kind moves that one |
| `st_match_bleed` | `2` | by tickets: lost a minute for each zone a side holds fewer than the other |
| `st_match_bleed_after` | `180` | by tickets: seconds of play before that |
| `st_match_death` | `1` | by tickets: what a death costs |
| `st_match_tickets` | `60` | by tickets: what each side begins with |
| `st_match_tickets_perplayer` | `4` | by tickets: more for each player of the fuller side |
| `st_match_time` | `30` | by tickets: minutes until the side with more wins; 0: no limit |
| `st_mutant_every` | `20` | seconds between two of them, on average |
| `st_mutant_max` | `12` | roaming mutants alive at once, 32 at most |
| `st_mutants` | `1` | 1: msscript's mutants roam and attack anyone (msscript_mutants_match from st_mutant_max); 0: none roam. |
| `st_mutiny` | `1` | 1: a side may vote its commander out |
| `st_mutiny_bar` | `1` | 1: a commander voted out cannot stand in the next vote |
| `st_mutiny_cooldown` | `180` | seconds after a failed mutiny before the side may start another |
| `st_mutiny_grace` | `120` | seconds into a term before a mutiny |
| `st_mutiny_min_humans` | `2` | humans on the side, the commander included, for a mutiny |
| `st_mutiny_player_cooldown` | `300` | seconds before the same player may start another |
| `st_mutiny_ratio` | `0.5` | Yes must be more than this share of the side's humans, the commander not counted |
| `st_mutiny_time` | `30` | seconds a mutiny vote is open |
| `st_neutral_defenders` | `6` | neutral defenders holding each field zone at the countdown; 0: none |
| `st_neutral_gun` | `ripsaw halcyon jackal kestrel` | Their rifles, one a post in turn (TS's numbers or the names of p_ models; "": pistols only). |
| `st_neutral_kind` | `soldiers` | soldiers, mutants or mixed (half and half, rounded towards soldiers) |
| `st_neutral_model` | `soldier` | the defenders' player model (precached by the map's arp\maps\&lt;map&gt;\guards.ini) |
| `st_neutral_respawn` | `0` | 0: cleared defenders never come back; else seconds a neutral zone stays empty of players before they do. |
| `st_refinery_amount` | `25` | credits a paying refinery adds each tick, times its node's richness |
| `st_refinery_tick` | `10` | seconds between refinery and truck ticks |
| `st_refinery_ticket_tick` | `20` | the tickets mode: seconds between those |
| `st_refinery_tickets` | `1` | the tickets mode: tickets a paying refinery adds each ticket tick |
| `st_respawn_cost` | `10` | credits a respawn costs, times the class's weight; 0: free |
| `st_respawn_mode` | `credits` | how a respawn is paid: credits, tickets or free (read as the map loads) |
| `st_respawn_reserve` | `150` | the commander's purchases cannot take the pool below this |
| `st_respawn_wave` | `25` | seconds between a side's respawn waves while it has a barracks (and credits) |
| `st_revote_time` | `20` | a replacement vote: seconds of voting |
| `st_revote_volunteer` | `10` | a replacement vote: seconds to stand |
| `st_sandstorm_every` | `20` | minutes between sandstorms; 0: the weather is left alone |
| `st_sandstorm_first` | `3` | minutes from the map's start to the first sandstorm; 0: the first after st_sandstorm_every |
| `st_sandstorm_for` | `4` | minutes each sandstorm blows |
| `st_side1_model` | (empty) | the model of side 1's squads' and barracks soldiers: a folder of models\player or a path to a .mdl, which msscript's list of the side |
| `st_side2_model` | (empty) | the same, side 2 (arp_h9_models_ins) |
| `st_side3_model` | (empty) | its squads' and barracks soldiers |
| `st_side4_model` | (empty) | its squads' and barracks soldiers |
| `st_sides` | `2` | sides a match may have, 2 to 4, with a base on the map for each; read as the map loads. |
| `st_sides_play` | `2` | written by the plugin: the sides in play |
| `st_start_credits` | `1500` | each side's credits at the countdown |
| `st_summary` | `1` | 1: the match's summary on every H9 screen as it ends |
| `st_tickets_base` | `300` | the tickets mode: tickets at the countdown |
| `st_tickets_cap` | `2000` | the tickets mode: the most tickets |
| `st_tickets_perplayer` | `5` | the tickets mode: more for each player |
| `st_timelimit` | `0` | minutes; then more goals, zones, paying refineries, value standing; 0: no limit |
| `st_truck_income` | `5` | credits a deployed truck adds each tick |
| `st_viewdist` | `60000` | The farthest a Strategy map is seen, units (docs\STRATEGY.txt 20.4): sv_zmax comes down to this / 1.73 when the map's own far clip is farther, and the haze ends there; 0 the map's own. |
| `st_vote_alone` | `12` | the most of it on a side where only the AI commander stands; 0 = the whole of it |
| `st_vote_draft_time` | `15` | seconds of the draft when nobody stood; 0: no draft, the chair stays empty |
| `st_vote_majority` | `0.5` | more than this share of the side's humans wins the vote at once; 0: never |
| `st_vote_time` | `30` | seconds of the commander vote |
| `st_win_buildings` | `1` | goal: every enemy building and frame gone |
| `st_win_hold` | `60` | seconds every goal that is on must stay met before the match is won |
| `st_win_mode` | `0` | how a match is won: 1 by tickets (the enemy's run out, his truck and barracks destroyed, or more of them at the time limit); 0 total victory, the goals below |
| `st_win_nodes` | `1` | goal: every node refined by the side and paying |
| `st_win_truck` | `1` | goal: the enemy truck destroyed |
| `st_win_wipe` | `0` | the tickets mode: 1, a side with no tickets and nobody alive loses at once |
| `st_win_zones` | `1` | goal: every zone held |
| `st_zone_spawns` | `1` | 1: bots led by an AI commander may come back at a zone their side holds (quiet, held 20 seconds) when it is nearer to the fight; their barracks is needed and pays as ever; |
| `st_zone_spawns_people` | `1` | 1: people may pick such a zone themselves, on the respawn cards or the Spawn tab (docs\STRATEGY.txt 11.3); 0: bots only |
| `st_zone_ticket_tick` | `30` | the tickets mode: seconds between those |
| `st_zone_tickets` | `1` | the tickets mode: tickets a held zone adds each zone tick |
| `tsm_team1_tag_h9` | (empty) | Side 1's short tag, which stands where there is no room for its name. |
| `tsm_team2_tag_h9` | (empty) | side 2's short tag, as side 1's tsm_team1_tag_h9; "" the capitals of its name, or its first four letters. |
| `tsm_team3_name` | (empty) | used when the line above is empty |
| `tsm_team4_name` | (empty) | used when the line above is empty |

#### ts_survival

`src/ts_survival.sma`. Config: `ts_survival.cfg`. 17 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `tsm_gamedesc_survival` | `Wave Survival` | What the server browser, the server-list bot, the adverts and the Discord card call the game while the mode runs. |
| `tsm_mutants_mode` | `1` | the mode on, on every h9_ws_ map |
| `tsm_ws_class` | `1` | the class every mutant plays |
| `tsm_ws_gun_odds` | `1:40,16:60,25:100` | the chance of a gun, by wave |
| `tsm_ws_guns` | `13:3,3:3,7:3,20:3` | the guns, one at random |
| `tsm_ws_hp_per_wave` | `5` | percent more health each wave |
| `tsm_ws_human_side` | `1` | the side the people play, 1 or 2; the mutants are the bots of the other (read when the map is claimed); the map's spawn areas follow the roles, not the number |
| `tsm_ws_kungfu_after` | `30` | the kung fu powerup after this wave |
| `tsm_ws_mech_after` | `25` | from this wave on, a mutant may play the Mech class |
| `tsm_ws_mech_per_wave` | `1` | percent chance of that, times (wave - after + 1), 100 at most. |
| `tsm_ws_melee` | `25,34,35,0` | the blades, one at random |
| `tsm_ws_overtime` | `225` | seconds a wave may run before overtime; the mutants then lose health until it is cleared. |
| `tsm_ws_overtime_fog` | `1` | 1: the sudden-death fog while overtime lasts |
| `tsm_ws_overtime_hp` | `2` | health each living mutant loses a second in overtime |
| `tsm_ws_stall` | `120` | seconds with three or fewer mutants left and none falling before the wave is cleared |
| `tsm_ws_wave` | `30` | the breather between waves, in seconds |
| `tsm_ws_wave_sound` | `xom_laugh.wav` | played to everyone as a wave comes |

#### ts_uplink

`src/ts_uplink.sma`. Config: `ts_uplink.cfg`. 7 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `tsm_cap_radius` | `128` | a zone's radius, unless given |
| `tsm_cap_time` | `15` | seconds the carrier must hold a zone |
| `tsm_gamedesc_uplink` | `Capture the Uplink` | What the server browser, the server-list bot, the adverts and the Discord card call the game while the mode runs. |
| `tsm_uplink_mode` | `1` | the mode on, on every map with control zones |
| `tsm_uplink_return` | `20` | seconds a dropped uplink lies before going home |
| `tsm_uplink_rewardlives` | `1` | what a taken zone gives back: 1 the taking side's lives and fallen at once, 2 both sides', 0 nothing |
| `tsm_uplink_wave` | `30` | seconds between both sides' respawn waves on an uplink map |

#### tsrp_roambots

`src/tsrp_roambots.sma`. Config: `tsrp_roambots.cfg`. 59 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `tsrp_rb_forget_cmd` | `0` | 0: nothing beyond RCBot's own rules; 1: "rcbot roamforget &lt;player&gt;" when a hostility ends (needs a build that has it); 2: the citizens that were hostile |
| `tsrp_rb_forgive_seconds` | `0` | 0: tsrp_roambots_defend_time is left as it is; N: it is set to N (seconds after his last blow, RCBot lets him go) |
| `tsrp_roambots` | `0` | 1: citizens on this roleplay map [h9_tsrp_newbyzantium and h9_tsrp_hive 1] |
| `tsrp_roambots_active` | `0` | set by the plugin, not by hand: 1 while citizens run (RCBot reads it) |
| `tsrp_roambots_admin_flag` | `h` | the admin flags .insurgency and .civilians need; empty: anyone |
| `tsrp_roambots_by_towns` | `1` | 1: those two follow who holds the towns: a faction that holds none while the other holds one has no bots out (its hunters still come); |
| `tsrp_roambots_commands` | `1` | 0: .insurgency and .civilians do nothing on this map (for a mapconfig) |
| `tsrp_roambots_count` | `12` | how many at most; fewer when real players need the slots [h9_tsrp_newbyzantium and h9_tsrp_hive 32] |
| `tsrp_roambots_debug` | `0` | 1: log placements, refused pickups and dropped weapons |
| `tsrp_roambots_defend` | `1` | 1: a citizen someone hurts fights that one back, with its hands, until he dies or leaves (RCBot reads it) |
| `tsrp_roambots_defend_time` | `30` | seconds it goes on without being hurt again before it lets him be (RCBot reads it) |
| `tsrp_roambots_factions` | (empty) | set by the plugin, not by hand: each faction's bot as "slot:hostile:towns" (RCBot reads it) |
| `tsrp_roambots_follow` | (empty) | Set by tsrp_roambots for RCBot: which soldier goes with which player, as bot:player. |
| `tsrp_roambots_god` | `0` | 1: citizens cannot be hurt |
| `tsrp_roambots_halt` | `0` | the chance in percent, in each second, that a bot of the Republic near you stops and searches you; 0: no searches |
| `tsrp_roambots_halt_again` | `300` | seconds before the same player is stopped for a search again |
| `tsrp_roambots_halt_range` | `220` | how near a bot of the Republic is when it stops a player for a search, in units |
| `tsrp_roambots_halt_time` | `5` | seconds a player stands still for a search, after 2 to come to a stand; who walks away is attacked |
| `tsrp_roambots_ins_count` | `0` | bots of the Insurrection, the same [cfg 3] |
| `tsrp_roambots_ins_models` | `XCCPRurik:m;XCCPRurik_scuffed:m;XCCPsgts:m;XCCPsgts_helmet_off:m;XCCPSoldier-wartorn:m;ins_proletarian:m;ins_prole_helm:m;ins_prole_fem:f;ins_prole_bfem:f` | Their faces while Apollo RP does not force the factions' models (arp_h9_forcemodel 0), as tsrp_roambots_models: ";" between, each with its gender. |
| `tsrp_roambots_ins_name` | (empty) | the name of the Insurrection's bots, numbered (Insurgent 1); empty: names of the citizens' lists |
| `tsrp_roambots_insurgency` | `0` | 1: the citizens are insurgents; set by .insurgency and .civilians, or by a mapconfig (RCBot reads it); 2: they fight for the two sides of a siege, set by |
| `tsrp_roambots_insurgent_drop` | `1` | what a dying insurgent leaves on the ground: 1 the gun in its hands, 0 nothing |
| `tsrp_roambots_insurgent_models` | `proletarian_healthy:ins_prole_helm;proletarian:ins_proletarian;prole_fem:ins_prole_fem;prole_bfem:ins_prole_bfem` | "civilian:insurgent" pairs of faces, ";" between them. |
| `tsrp_roambots_insurgent_team` | `0` | 0: insurgents are set on every player who is not a bot; with team play on every player and every bot that is not on their own team; a team number: only |
| `tsrp_roambots_insurgent_weapons` | `13:3,22:2` | The insurgents' weapons: "TS weapon id:spare magazines", "," between them, as the match mode's class lines (13 the AK47, 22 the Glock 20; a grenade's or a knife's figure is how many). |
| `tsrp_roambots_join_pace` | `0.5` | seconds between one new citizen's changes and the next, for all the bots together: a bot that joins gets its name when its turn comes, its face a step |
| `tsrp_roambots_models` | `proletarian_healthy:m;proletarian:m;prole_fem:f;prole_bfem:f` | The faces they wear, ";" between model names (ts\models\player\&lt;name&gt;\&lt;name&gt;.mdl), each with its gender after a colon: ":f" a woman, ":m" a man; a model without one is neither. |
| `tsrp_roambots_msr_count` | `0` | bots of the Middle Sea Republic always out while team play runs, before the citizens in the same slots [cfg 3] |
| `tsrp_roambots_msr_models` | `RepuTengu:m;reputengu_dust:m;reputengu_soot:m;reputengu_mud:m;repuheavy_pack:m;RepuHeavyM:m;repuheavy_fem:f;repuheavy_fem_pack:f` | Their faces while Apollo RP does not force the factions' models (arp_h9_forcemodel 0), as tsrp_roambots_models: ";" between, each with its gender. |
| `tsrp_roambots_msr_name` | (empty) | the name of the Republic's bots, numbered (Enforcer 1); empty: names of the citizens' lists [cfg Enforcer] |
| `tsrp_roambots_msr_weapons` | `5:3,22:2` | the Republic's bots' weapons, as tsrp_roambots_insurgent_weapons (M4A1, Glock 20), which the Insurrection's bots carry |
| `tsrp_roambots_names` | (empty) | names for a face with no gender; empty: the plugin's own 16 |
| `tsrp_roambots_names_f` | (empty) | women's names, ";" between; empty: the plugin's own 40 |
| `tsrp_roambots_names_m` | (empty) | men's names; empty: the plugin's own 40 |
| `tsrp_roambots_next_face` | (empty) | set by the plugin for RCBot, not by hand: the player model of the bot that joins next |
| `tsrp_roambots_next_name` | (empty) | set by the plugin for RCBot, not by hand: the name of the bot that joins next |
| `tsrp_roambots_next_team` | (empty) | set by the plugin for RCBot, not by hand: the team of the bot that joins next |
| `tsrp_roambots_pace` | `1.0` | seconds between one citizen's taking up arms (.insurgency) or standing down (.civilians) and the next's, at least 0.1 (0.25 was the fixed step before): |
| `tsrp_roambots_patrol` | `1` | 1: a faction's bot keeps to the towns its faction holds (siege.ini, zones.ini); 0: anywhere |
| `tsrp_roambots_pause` | `40` | percent chance of a pause before each walk (RCBot reads it) |
| `tsrp_roambots_reload` | `5` | seconds between two reloads an armed bot is made to start; a full gun ignores it; 0: never |
| `tsrp_roambots_reserve` | `2` | slots always kept free for real players (at least 1) |
| `tsrp_roambots_resupply` | `20` | seconds between two refills of an armed bot's spare rounds; 0: never |
| `tsrp_roambots_seize` | `0` | 1: a bot of the Republic that sees a Proletarian hold a weapon he has no licence for walks up, cuffs him, takes it, fines him and lets him go [cfg 1] |
| `tsrp_roambots_seize_range` | `700` | how far off a bot of the Republic sees an unlicensed weapon in a Proletarian's hands, in units |
| `tsrp_roambots_shove` | `0` | 1: a bot you shove attacks you, unless it is of your own faction; two Proletarians count as strangers; 0: never [cfg 1] |
| `tsrp_roambots_shoves` | `2` | so many shoves of the same player within a minute until it attacks him; those before only push it. |
| `tsrp_roambots_sides` | (empty) | set by the plugin, not by hand: the side of everybody on the player-made factions' team, "slot:side" (RCBot reads it) |
| `tsrp_roambots_speed` | `120` | the walk, units a second (RCBot reads it) |
| `tsrp_roambots_talk` | `40` | percent chance that two citizens who meet stop to talk; 0: never |
| `tsrp_roambots_talk_range` | `150` | how close two citizens are when they stop to talk (units) |
| `tsrp_roambots_targets` | (empty) | set by the plugin for RCBot, not by hand: which bot is set on which player, as bot:player |
| `tsrp_roambots_town_boxes` | (empty) | set by the plugin, not by hand: the towns' boxes, "x1 y1 z1 x2 y2 z2", ";" between (RCBot reads it) |
| `tsrp_roambots_use` | `1` | 1: +use (E) on a citizen gets a murmur from it, and it faces you a moment |
| `tsrp_roambots_use_cooldown` | `8` | seconds before that citizen, or that player, has another |
| `tsrp_roambots_walkup` | (empty) | set by the plugin for RCBot, not by hand: which bot is on its way to which player, as bot:player |
| `tsrp_roambots_wanted` | `0` | 1: a bot of the Republic or the Insurrection attacks a player its faction wants on sight (ARP_H9Wanted), whatever his team, his own faction's included, until he is |
| `tsrp_roambots_weapons` | `0` | 0: unarmed, and nothing picked up; 1: armed by RCBot as usual; it fights only with its hands [h9_tsrp_newbyzantium 0] |

### Apollo RP

#### ARP_ClaimantRank

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_ClaimantRank.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_claimant_job` | (empty) | The claimant of a town the Proletarians hold is their highest authority (ARP_ClaimantRank; docs\ARP_SIEGE.txt, section 7): he holds this job and these hiring letters for as long as they hold a town he claimed, and becomes ... |
| `arp_h9_claimant_right` | (empty) | The claimant of a town the Proletarians hold is their highest authority (ARP_ClaimantRank; docs\ARP_SIEGE.txt, section 7): he holds this job and these hiring letters for as long as they hold a town he claimed, and becomes ... |

#### ARP_Commands

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_Commands.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_key_lock` | `1` | ARP_Commands: anybody with a key to a property locks and unlocks its doors with /lock and the door menu; 0: stock ARP, the owner alone. |

#### ARP_Config

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_Config.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_sql_backup_db` | `backup` | Database to use for backups |

#### ARP_Core

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_Core.sma`. Config: `arp.cfg`. 49 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_account_wait` | `30` | 30 live, at each join |
| `arp_falldamage` | `1` | Whether or not to enable fall damage |
| `arp_gamename` | (empty) | the text of the server browser's Game column; empty leaves the game's own |
| `arp_goddoors` | `1` | 1: doors cannot be broken; 0: they can, where the map lets them |
| `arp_godwindows` | `0` | God windows: 1 makes EVERY func_breakable unbreakable (manhole covers, vents, glass, crates); doors are protected by arp_goddoors |
| `arp_h9_adventure` | `0` | Apollo RP on adventure maps (adv_...), 1: the character has his wallet, bank, items, trading and ships there too. |
| `arp_h9_adventure_on` | `0` | set by the plugin, not by hand: 1 while Apollo RP runs on an adventure map |
| `arp_h9_bot_jobs` | (empty) | The job a bot's plaque names by its team (bots have no job of their own): the Middle Sea Republic's, the Insurrection's, the Proletarians', split by ";". |
| `arp_h9_doorlock` | `0` | 1: a property's locked door that the map lets be used by hand opens with the use key only for who may open it (the owner, a key, the property's letters). |
| `arp_h9_factions` | `0` | Factions that players make (ARP_H9Factions, docs/ARP_FACTIONS.txt): 1: /faction founds and runs one; they share the fourth team, take towns and use ships together. |
| `arp_h9_itemglow` | `1` | 0 no pulse is sent and the beat stops at its next turn. |
| `arp_h9_itemglow_color` | `180 60 255` | the colour of the light of a dropped pack: red green blue, 0 to 255 each |
| `arp_h9_itemglow_radius` | `200` | how far the light of a dropped pack reaches, in units (40 to 600) |
| `arp_h9_itemglow_time` | `12` | seconds a dropped pack glows (0 to 600); 0 gives none |
| `arp_h9_itemhover` | `1` | 1: a dropped item that a player looks toward says what it is and how many (Soda x3), and how to pick it up from close by; 0: stock ARP, which says nothing of it |
| `arp_h9_itemicon` | `1` | 1 0 live; 1 needs a map change |
| `arp_h9_itemicon_max` | `64` | 64 live, for the next pack |
| `arp_h9_itemicon_scale` | `0.6` | 0.6 live, for the next pack |
| `arp_h9_itemmodels` | `0` | 1 0 live, 1 at the next map |
| `arp_h9_npc_reach` | `0` | How far the use key reaches a salesman or any other NPC over his counter, in units (stock ARP: 100). |
| `arp_h9_panels` | `0` | 1: a key panel (a func_door of a hand's size that shuts by itself, as the MSR Gate's) moves its gate once a press. |
| `arp_h9_payday` | `0` | Minutes from one payday to the next, 1 to 1440, real minutes: the HUD's "Payday: 60m" counts them. |
| `arp_h9_payday_clock` | `0` | 1: paydays fall on the real clock (every arp_h9_payday minutes from midnight UTC), the same moment on every HAVOC 9 server, so the countdown follows a player wherever he goes. |
| `arp_h9_plaque` | `1` | 1: what a player looks at (a property door, an NPC, a player) says what it is and whose side it is on; 0: stock Apollo RP's text |
| `arp_h9_plaque_level` | `0` | 1: a player's plaque also has the level and the title of his adventure character ("12 Gunslinger"), on roleplay and on adventure maps. |
| `arp_h9_starter_items` | `Flashlight` | What a new character has in the bag, one of each; several names are separated by ; and "" is nothing. |
| `arp_h9_toast` | `1` | Apollo RP's [ARP] chat lines as popups over the crosshair, for games that draw H9's panels: 0 chat only, 1 the popup in place of the chat line, 2 both |
| `arp_h9_usehint` | `1` | 1: beside the crosshair stands what the use key does with the door, terminal, person or thing a player looks at ("Press E to use", with his own key; "Locked"), and nothing where the key does nothing. |
| `arp_h9_zone_face` | `0` | A terminal without a body (a ship's terminal, its fuel port) is named with "Press use", and used, only while the player faces it within this many degrees of where he looks (50), so one in sight through a doorway beside or behind ... |
| `arp_h9_zone_hint` | `0` | 1: a terminal without a body (a zone NPC: a ship's terminal and fuel port) is named, with "Press use", only within the use key's reach (100 units). |
| `arp_hover_message` | `1` | 1: looking at a player shows who he is; 0: it does not |
| `arp_hud4_type` | `1` | Auxilary HUD This HUD is used for messages such as telling a user they have loaded up on ammo, they can't target something, etc. |
| `arp_hud_panel` | `1` | 1: Apollo RP's HUD goes as panels to the games that draw them; 0: everyone gets the text HUD |
| `arp_hud_refresh` | `10` | seconds before a HUD panel that has not changed is sent again (5 to 60) |
| `arp_items_per_page` | `30` | how many lines the console lists (arp_help and the admins' lists) show at a time |
| `arp_lights` | `q` | the light of a roleplay map, a (darkest) to z (brightest), q normal |
| `arp_log` | `1` | where Apollo RP logs: 0 nowhere, 1 the AMXX log, 2 logs/arp/mm-dd-YY.log, 3 logs/arp/pluginname.log |
| `arp_mapsql_autoload` | `1` | Whether a map's own SQL file, configs/arp/maps/&lt;map&gt;/&lt;map&gt;.sql, is run by itself when the map loads (1) or only when an ARP admin runs it by hand (0: console arp_config, entry 3, Load Map SQL Data). |
| `arp_menu_cursor` | `1` | 1: the mouse cursor comes up with a menu the player asked for himself: the key M's, what he chooses in it, and the Adventure Gate's. |
| `arp_npc_cursor` | `1` | 1: a salesman's (any NPC's) menu brings an H9 player's cursor up while it is open, so a choice can be double-clicked; the number keys work as ever. |
| `arp_performance` | `100` | Performance level: leave at 100 unless you have problems with the core even when it is running on its own (i.e. with no other ARP plugins) |
| `arp_save_interval` | `30` | How often all data is saved in seconds - use 0 to disable saving (not recommended, it will not lag the server due to the way it is done) |
| `arp_startmoney` | `500` | How much money you start with if you have never joined the server before |
| `arp_teamplay` | `0` | 1 map change, from the files only |
| `arp_teamplay_on` | `0` | set by the plugin, not by hand: 1 while TS runs Apollo RP's teams on this map |
| `arp_wallet_death` | `1` | Whether or not when you die you lose the money in your wallet |
| `arp_welcome_msg1` | `This server is running Apollo RP (http://ApolloRP.org).` | the first line a player reads on joining; "" none |
| `arp_welcome_msg2` | `Type ^` | Welcome messages Each line is broken up into a separate cvar Use "" to disable |
| `arp_welcome_msg3` | (empty) | Welcome messages Each line is broken up into a separate cvar Use "" to disable |

#### ARP_CS

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_CS.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_respawn_time` | `2` | seconds a dead player waits before he can come back (ARP_CS: before he is brought back) |

#### ARP_FactionMarks

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_FactionMarks.sma`. Config: `arp.cfg`. 6 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_marks` | `0` | A red mark over the head of a player of a hostile faction, seen only by his enemies (ARP_FactionMarks; docs\ARP_SIEGE.txt, section 9): the Middle Sea Republic and the Insurrection mark each other always, and every faction marks ... |
| `arp_h9_marks_height` | `52` | The mark's height over a player's origin (his hull's centre), in units, and its size. |
| `arp_h9_marks_npcs` | `0` | 1: msscript's faction soldiers (arp_h9_guards) carry the red mark too, seen by whoever they shoot at. |
| `arp_h9_marks_scale` | `0.25` | The mark's height over a player's origin (his hull's centre), in units, and its size. |
| `arp_h9_marks_stars` | `0` | 1: the stars over a wanted player's head, for the members of the faction that wants him; arp.cfg has 1 |
| `arp_h9_marks_wanted` | `0` | 1: and the red mark over one it wants on sight (four stars or more), a teammate too; needs arp_h9_marks_stars; arp.cfg has 1 |

#### ARP_ForceModel

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_ForceModel.sma`. Config: `arp.cfg`. 6 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_forcemodel` | `0` | the faction models are in force |
| `arp_h9_models_ins` | `XCCPSoldier-wartorn;XCCPmutant;XCCPsgts_helmet_off;ins_proletarian;ins_prole_helm;XCCPsgts;XCCPsgg;ins_medic_belt;ins_medic_fem;XCCPRurik;XCCPRurik_battle-worn;XCCPRurik_scuffed;XCCPRurik_wrecked;ins_prole_fem;ins_prole_bfem;ins_medic;XCCPsgts_arctic;XCCPsgts_desert;XCCPsgts_mask_only;XCCPsgts_woodland;XCCPsgts_wrecked` | The lists, model names (the folders of models\player) split by ";": every side model of the match modes' classes, with all their variants, for the Middle Sea Republic and the Insurrection (the Mech and the droids left out), the ... |
| `arp_h9_models_msr` | `repuheavy_pack;repuheavy_fem_pack;repuheavy_soot_blood;repuheavy_blooded;RepuHeavyGld;RepuHeavyGld_dust;RepuHeavyGld_soot;RepuHeavyGld_mud;RepuHeavyGld_blooded;RepuHeavyGld_stripped;RepuHeavyGld_sootbld;RepuHeavyGld_smashed;repughillie;repughillie_dust;repughillie_soot;repughillie_mud;repughillie_blooded;repughillie_stripped;repughillie_soot_blood;repughillie_smashed;HeavyTengu;RepuHeavyW;RepuHeavyW_dust;RepuHeavyW_soot;RepuHeavyW_mud;RepuHeavyW_blooded;RepuHeavyW_stripped;RepuHeavyW_soot_blood;RepuHeavyW_smashed;RepuHeavyM;RepuHeavyM_dust;RepuHeavyM_soot;RepuHeavyM_mud;RepuHeavyM_blooded;RepuHeavyM_stripped;RepuHeavyM_soot_blood;RepuHeavyM_smashed;RepuTengu;RepuTengu_dust;RepuTengu_soot;RepuTengu_mud;RepuTengu_blooded;RepuTengu_soot_blood;RepuTengu_smashed;RepuTengu_stripped;repuheavy_recon;reputengu_dust;reputengu_soot;reputengu_mud;reputengu_blooded;reputengu_soot_blood;reputengu_smashed;reputengu_stripped;RepuTenguCH;RepuTenguG;RepuTenguMR;RepuTenguO;RepuTenguR;RepuTenguW;RepuTenguW2;RepuTenguY` | The lists, model names (the folders of models\player) split by ";": every side model of the match modes' classes, with all their variants, for the Middle Sea Republic and the Insurrection (the Mech and the droids left out), the ... |
| `arp_h9_models_pro` | `proletarian;proletarian_healthy;proletarian_dirty;prole_fem;prole_bfem` | The claimant of a town the Proletarians hold is their highest authority (ARP_ClaimantRank; docs\ARP_SIEGE.txt, section 7): he holds this job and these hiring letters for as long as they hold a town he claimed, and becomes ... |
| `arp_h9_uniforms_only` | `0` | 1 live, within a second |
| `arp_h9_wears` | (empty) | whose model is kept from here, for msscript |

#### ARP_H9Admin

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Admin.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_admin_hold_max` | `30` | The minutes a hold lasts at most when no admin lets the player go. |
| `arp_h9_admin_tools` | `1` | 1: the same admins bring a player to their side, go to his, send him back, and hold him in place with a blue glow (ARP_H9Admin, docs\ARP_CENTRAL_ADM_COMMANDS.txt): arp_bring, arp_goto, arp_sendback, arp_hold, arp_release, or in ... |

#### ARP_H9Afk

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Afk.sma`. Config: `arp.cfg`, and the room in `maps/<map>/afk.ini` (docs\ARP_AFK.txt). 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_afk` | `0` | 1: /afk takes a player to the map's sealed AFK room, on a map that has an afk.ini (h9_tsrp_hive). arp.cfg ships 1. Refused while he is wanted. 0: no /afk; the room's guards still work. |
| `arp_h9_afk_wait` | `-1` | the seconds in the transporter's light before the room; -1: as long as leaving the server (arp_h9_logout_wait), 0: at once |

#### ARP_H9Air

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Air.sma`. Config: `arp.cfg`, and the rooms and airlocks in `maps/<map>/air.ini` (docs\ARP_AIR.txt). 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_air` | `0` | 1: rooms with air and airlocks that cycle, where a map has an air.ini. arp.cfg ships 1. 0: no air anywhere on a vacuum map, and the locks' doors are plain doors. |
| `arp_h9_air_cycle` | `4` | the seconds a lock pumps, where its air.ini gives no cycle |

#### ARP_H9Anim

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Anim.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_wrist` | `0` | 1: while a window or menu of Apollo RP is open for a player (the inventory, a search, a trade, a shop, a terminal, any item's menu) his left wrist comes up as if to look at a watch, the fist closed and a purple light on it; he ... |

#### ARP_H9Beam

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Beam.sma`. Config: `arp.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_beamfx` | `0` | the transporter's light and sounds. |
| `arp_h9_beamfx_npc` | `0` | msscript's citizens, soldiers and salesmen, and a strike's monsters, arrive in it too. |
| `arp_h9_beamfx_spawn` | `0` | whoever comes into the world arrives in that light. |

#### ARP_H9Carry

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Carry.sma`. Config: `arp.cfg`, and the weights in `weights.ini` (docs\ARP_CARRY.txt). 21 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_carry` | `0` | 1: carry weight (ARP_H9Carry, docs\ARP_CARRY.txt): what a player carries weighs (weights.ini; what he wears nothing) and he can carry so much, shown in the Needs panel and the inventory window's title; a heavy load slows him, lowers his jumps, stops stunts, makes falls hurt more and rattles, and a full one takes nothing more. arp.cfg ships 1. The backpacks need a map change. |
| `arp_h9_carry_backpack_large` | `20` | kg the Large Backpack adds (only the best backpack counts) |
| `arp_h9_carry_backpack_small` | `10` | kg the Small Backpack adds |
| `arp_h9_carry_base` | `50` | kg everybody can carry |
| `arp_h9_carry_default` | `0.3` | kg of an item weights.ini does not name |
| `arp_h9_carry_fall` | `75` | the load (percent of what he can carry) from which falls hurt more |
| `arp_h9_carry_fall_max` | `150` | how much a fall hurts at a full load, percent; arp_falldamage 0 still means none |
| `arp_h9_carry_hud` | `1` | 1: the row "Carry x/y kg" in the Needs panel |
| `arp_h9_carry_jump` | `90` | the load from which his jumps are lower (gravity is not touched) |
| `arp_h9_carry_jump_min` | `80` | the upward speed of a jump at a full load, percent |
| `arp_h9_carry_limit` | `1` | 1: at a full load nothing more is taken (pick-ups, shops before payment, trades, containers, crafting); 0: the load only slows him |
| `arp_h9_carry_noise` | `90` | the load from which his gear rattles while he moves, heard by everybody near (101: never) |
| `arp_h9_carry_noise_volume` | `60` | how loud, percent; a fuller load is louder, up to this |
| `arp_h9_carry_slow` | `75` | the load (percent) from which he is slower; the inventory window's line is yellow from it |
| `arp_h9_carry_slow_min` | `80` | his speed at a full load, percent |
| `arp_h9_carry_spice` | `20` | percent more of all he can carry while on Spice |
| `arp_h9_carry_strength` | `1` | kg for each point of his msscript character's Strength (roleplay and adventure maps) |
| `arp_h9_carry_strength_max` | `20` | the most Strength adds, kg |
| `arp_h9_carry_stunts` | `95` | the load from which no stunt starts (needs mp.dll change 69 for the wheel flip; 101: always stunts) |
| `arp_h9_carry_suit` | `10` | kg the space suit worn adds |
| `arp_h9_carry_uniform` | `5` | kg a faction uniform worn adds |

#### ARP_H9Central

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Central.sma`. Config: `arp.cfg`. 15 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_central` | `1` | use the central database (the default) |
| `arp_h9_central_ck` | `0` | set by the plugin, not by hand: 1 while HAVOC 9's central database has permanent death on |
| `arp_h9_central_debug` | `0` | more lines in the server console |
| `arp_h9_central_grace` | `300` | seconds havoc9.org may refuse this server in the middle of a map before the players go on with their local characters |
| `arp_h9_central_leavetime` | `30` | How many seconds somebody stands still before he leaves his character for another by the menu of /characters on a server without the adventure plugin. |
| `arp_h9_central_local` | `1` | while havoc9.org cannot be reached, the players go on with characters of this server's own database after a wait (the default) |
| `arp_h9_central_names` | `0` | While a central character is in play its name is the player's name on the server: admin commands, the scoreboard and the console find him by it. |
| `arp_h9_central_notice` | `0` | A banner at the top centre of the screen when a character comes into play: whether it is in HAVOC 9's central database or kept on this server only. |
| `arp_h9_central_unsafe_notice` | `0` | When a character's last session ended unsafely (his game crashed or timed out, or he quit without the logout countdown), he is told once as it comes into play: a banner after the "connected" one, and a chat line. Leaving aboard a ship he may board, or in open space, is safe. |
| `arp_h9_ck_notice` | `0` | With permanent death on (tools\central_debug, The dead): everybody in the server reads in red at the top of the screen whose character is dead for good and who or what killed it, and hears a short sound (sound\h9\ck\toll.wav). |
| `arp_h9_cloning` | `0` | Cloning Insurance (ARP_Items, ARP_NPCs, ARP_H9Central; docs\ARP_CENTRAL.txt, Cloning Insurance). |
| `arp_h9_cloning_spot` | (empty) | Where a character it saved comes back: "&lt;map&gt; &lt;x&gt; &lt;y&gt; &lt;z&gt; [&lt;yaw&gt;]", the place of a standing player on that map. |
| `arp_h9_opendoor` | `0` | 1: arp_opendoor (typed in the console, or bound to a key) opens or shuts the door one looks at, locked or not. |
| `arp_h9_webnote` | `0` | A player of the browser game is told once, when his character is in play, that roleplay and adventure are made for the full game (havoc9.org/downloads) and that the other modes play in the browser. |
| `h9_ck_reusename` | `0` | The name of a character that died for good. |

#### ARP_H9Chars

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Chars.sma`. Config: `arp.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_char_got` | `0` | the answer to arp_h9_char for msscript, not a setting: 1 the character's record is loaded, 0 not yet |
| `arp_h9_char_why` | (empty) | the answer to arp_h9_char_del for msscript, not a setting: why a character cannot be deleted |
| `arp_h9_chars` | `0` | A record for each character (ARP_H9Chars). |

#### ARP_H9Cloak

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Cloak.sma`. Config: `arp.cfg`. 9 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_cloak` | `0` | 1 item: map change; off: live |
| `arp_h9_cloak_opacity` | `10` | how much of you is seen, 1 to 255 (the Recon's, tsm_cloak_opacity, ships 10 too) |
| `arp_h9_cloak_time` | `30` | seconds it lasts; 0: until it is switched off |
| `arp_h9_cloak_wait` | `30` | seconds before it can be switched on again |
| `arp_h9_scan` | `0` | The Scanning Device (ARP_H9Cloak, docs/ARP_CLOAK.txt): the Officer's .scan of the match modes as an item, sold by black markets (npcs.ini). |
| `arp_h9_scan_radius` | `1024` | How far a scan reaches, in units (the Officer's tsm_scan_radius is 1024 too). |
| `arp_h9_scan_time` | `10` | seconds a scan shows somebody up |
| `arp_h9_scan_wait` | `30` | seconds before it can scan again |
| `arp_h9_wanted_spare` | (empty) | set by the plugin for RCBot, not by hand: the players no bot attacks, because they are cuffed or in jail |

#### ARP_H9CombatLog

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9CombatLog.sma`. Config: `arp.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_combatlog` | `0` | Leaving in a fight (ARP_H9CombatLog; central characters). |
| `arp_h9_combatlog_bank` | `10` | 10 live, when it is paid |
| `arp_h9_combatlog_skills` | `3` | 3 live, when it is paid |

#### ARP_H9Craft

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Craft.sma`. Config: `arp.cfg`, and the recipes in `crafting.ini` and `crafting_<bench>.ini` (docs\ARP_CRAFTING.txt). 15 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_craft` | `0` | 1: crafting benches. arp.cfg ships 1. A change needs a map change. |
| `arp_h9_craft_apart` | `128` | the least units between two benches |
| `arp_h9_craft_best` | `3` | the best grade a bench makes of worse things: 0 Worn to 4 Singular |
| `arp_h9_craft_destroy` | `1` | a player's bench with nothing left: 1 gone for good while its owner is on the server, else out of order; 0 always out of order; 2 always gone |
| `arp_h9_craft_health` | `1000` | the damage that breaks a whole bench, 0: nothing hurts one |
| `arp_h9_craft_map` | `24` | benches on a map in all |
| `arp_h9_craft_own` | `1` | benches of each kind of one character on a map |
| `arp_h9_craft_reach` | `110` | how far from the bench somebody may be who crafts at it |
| `arp_h9_craft_repair_price` | `5000` | what repairing a bench from nothing costs; a less damaged one costs less |
| `arp_h9_craft_repair_time` | `20` | the seconds repairing a bench from nothing takes; a less damaged one takes less |
| `arp_h9_craft_skill_bonus` | `1` | percent more chance for each Crafting level above what a recipe asks |
| `arp_h9_craft_skill_grade` | `5` | hundredths of a grade more for each such level |
| `arp_h9_craft_smoke` | `33` | percent of a bench left under which it sparks and smokes; 0: never |
| `arp_h9_craft_wear` | `66` | percent left under which it looks damaged, and under half of which wrecked; 0: only when broken |
| `arp_h9_craft_xp_fade` | `15` | percent less experience for each such level, down to a tenth |

#### ARP_H9Ctx

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Ctx.sma`. Config: `arp.cfg`. 11 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_ctx_cuff` | `1` | The entries that no other switch is behind: Cuff (and Free), Fine and Give money. |
| `arp_h9_ctx_doors` | `0` | The menu of the use key on a property's door (ARP_H9Ctx; docs\ARP_INVENTORY.txt, 10), for the same players as the menu on a player (it needs arp_h9_ctxmenu 1): Knock, Buy, Lock or Unlock, Put up for sale and Take off sale, Pay tax (the owner) or Tax owed (an officer of the town's holder), Lockpick and Electric Lockpick (when he carries one), and Seize property (an officer of the town's holder alone). |
| `arp_h9_ctx_fine` | `1` | The entries that no other switch is behind: Cuff (and Free), Fine and Give money. |
| `arp_h9_ctx_fine_amounts` | `50 100 250 500 1000` | "50 100 250 500 1000" live |
| `arp_h9_ctx_give` | `1` | The entries that no other switch is behind: Cuff (and Free), Fine and Give money. |
| `arp_h9_ctx_give_amounts` | `10 50 100 500 1000` | "10 50 100 500 1000" live |
| `arp_h9_ctx_npc` | `0` | The menu of the use key on msscript's NPCs (ARP_H9Ctx; docs\ARP_INVENTORY.txt, 10), for the same players (it needs arp_h9_ctxmenu 1): Speak, Heal, Shove and a free faction soldier's orders. `arp.cfg` ships 1. 0: the use key on them is what it was. |
| `arp_h9_ctx_range` | `150` | The distance, in units, beyond which the menu closes by itself. |
| `arp_h9_ctxmenu` | `0` | the menu that Greet is in |
| `arp_h9_heal` | `0` | Heal in that menu: 1 lets a player offer to treat the one he looks at, who accepts or declines. |
| `arp_h9_heal_medic` | `100` | How much of the full health a medic gives back at a time, in percent. |

#### ARP_H9Factions

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Factions.sma`. Config: `arp.cfg`. 6 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_faction_models` | (empty) | the models a leader can choose from, read when a map loads; "": no such setting, and what was chosen is kept Names of folders in models\player split by ";", at most 24, each of at most 31 letters, digits, "_" and "-". |
| `arp_h9_faction_window` | `0` | 1: /faction opens the faction window (members, ranks and what each may do). |
| `arp_h9_factions` | `0` | Factions that players make (ARP_H9Factions, docs/ARP_FACTIONS.txt): 1: /faction founds and runs one; they share the fourth team, take towns and use ships together. |
| `arp_h9_factions_fee` | `100000` | what creating one costs |
| `arp_h9_factions_pay` | `0` | the most a rank can be paid on a payday; 0: no rank is paid, and what was set is kept |
| `arp_h9_factions_relations` | `0` | 1: factions can be at war or friends; 0: no tab, no effect, and what was set is kept |

#### ARP_H9Fountains

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Fountains.sma`. Config: `arp.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_fountain_drink` | `20` | How much thirst one drink takes away, of 100. |
| `arp_h9_fountain_pause` | `3` | The seconds a player waits between two drinks. |
| `arp_h9_fountains` | `0` | 1 at the map's start; 0 live |

#### ARP_H9Gate

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Gate.sma`. Config: `arp.cfg`. 5 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_autospawn` | `0` | 1: on roleplay and adventure maps nobody presses Fire to play: he is brought into play as soon as his character is (TS's respawn gate first; not in a round-based mode's wait, not for bots). |
| `arp_h9_gate` | `0` | 1: the gate works on a map that has a gates.ini. |
| `arp_h9_gate_home` | (empty) | the hive server of the gate's "Return to the hive" when havoc9.org lists none open: an IPv4 address and port (a.b.c.d:port) that havoc9.org authenticates. |
| `arp_h9_gate_wait` | `10` | seconds to stand still before the game leaves |
| `arp_h9_logoff_spot` | `0` | 1: a character that logs off alive comes back on the same map where it stood (7 days; the gate's arrival and a ship come first), in the frame it comes into the world, never where it cannot stand. |

#### ARP_H9Greet

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Greet.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_greet` | `0` | 0: every name is known, as in stock Apollo RP. |

#### ARP_H9Guards

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Guards.sma`. Config: `arp.cfg`. 20 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_civilians` | `0` | Citizens on foot (msscript): this many walk the map's roam spots, stop to talk to each other and run from a fight; hurting or killing one is a crime against the Proletarians. |
| `arp_h9_factionai` | `0` | Faction AI (ARP_H9Guards, docs/ARP_GUARDS.txt 3): the base the guards stand on. |
| `arp_h9_factionai_defend` | `0` | 1: holding fire, it fights back at an enemy who hurt it or its commander (arp.cfg 1) |
| `arp_h9_factionai_follow_far` | `800` | a follower this far behind is put behind its leader |
| `arp_h9_factionai_help` | `20` | seconds a member's attacker stays a foe |
| `arp_h9_guard_chase` | `900` | how far from the post they follow a foe |
| `arp_h9_guard_damage` | `14` | The damage of one of a guard's bullets |
| `arp_h9_guard_damage_mode` | `0` | 0 a player's shot, 1 a monster's blow (adventure maps: always 1) |
| `arp_h9_guard_foes` | (empty) | set by ARP_H9Guards for msscript, not by hand: for each side, the players and bots its guards and hunters shoot at |
| `arp_h9_guard_gun` | `models/p_ak47.mdl` | The gun model the guards carry (read when a map starts) |
| `arp_h9_guard_gunmodel` | `1` | a gun model in the hand |
| `arp_h9_guard_range` | `1200` | how far they see and shoot |
| `arp_h9_guard_respawn` | `300` | seconds before a killed guard is back |
| `arp_h9_guards` | `0` | Faction guards (ARP_H9Guards, docs/ARP_GUARDS.txt): msscript's soldiers stand beside each recruiting office and at the posts of the map's guards.ini, for the side that holds the place (a siege flip changes it). |
| `arp_h9_guards_auto` | `1` | guards beside each recruiting office, 0: none |
| `arp_h9_npc_footing` | `0` | 1: no citizen or soldier comes at a place in water; msscript's citizens and soldiers walk the map's net of points and never step into water or off a ledge, and a roam bot (tsrp_roambots) that stands in deep water is put elsewhere ... |
| `arp_h9_npc_spread` | `0` | 1: the citizens (msscript's and tsrp_roambots') are dealt out over the towns evenly, and the roam citizens are moved, unseen, from the fullest town to the emptiest. |
| `arp_h9_patrols` | `0` | soldiers of the holder in each town (arp.cfg 2) |
| `arp_h9_patrols_every` | `60` | seconds between two looks for fallen patrol soldiers |
| `arp_h9_patrols_towns` | `0` | 1: each town has its own patrol, arp_h9_patrols soldiers of the side that holds it, who walk the roam spots of that town only; when the town changes hands they walk off and the new holder's come. |

#### ARP_H9Guns

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Guns.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_guns` | `0` | Weapons keep what is in them (ARP_H9Guns). |
| `arp_h9_guns_held` | `0` | Apollo RP's guns stay in their cells while they are in the hands, marked wielded (section 14; ARP_H9Guns, needs arp_h9_guns 1; the plugin's own default is 0, arp.cfg ships 1) |

#### ARP_H9Homes

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Homes.sma`. Config: `arp.cfg`. 7 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_homes` | `0` | Home storage (ARP_H9Homes). |
| `arp_h9_homes_glow` | `1` | 1: the owner and key holders see their container in the adventure gate's violet field, with a purple glow and a small light; nobody else sees it. |
| `arp_h9_homes_raid` | `0` | 1: whoever gets into the building (an open door, a lockpick) opens its container and takes from it as a key holder does, 0: only the owner and key holders; arp.cfg ships 1 |
| `arp_h9_homes_raid_alarm` | `0` | 1: an alarm (ARP's robbery alarm) sounds from the container when somebody without a key opens it, for whoever is near (once in 30 seconds a container); nobody is sent a message. |
| `arp_h9_homes_raid_online` | `1` | 1: a break-in only while the property's owner is on the server; else the container stays locked to all but key holders. |
| `arp_h9_homes_slots` | `48` | The cells of one container. |
| `arp_h9_homes_unowned` | `1` | 1: when nobody owns the property (a tax eviction, a CK, a sale) and something is still in its container, the container stays, open to anyone, until it is empty. |

#### ARP_H9Lockpick

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Lockpick.sma`. Config: `arp.cfg`. 4 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_elockpick` | `0` | The Electronic Lockpick (ARP_H9Lockpick, docs/APOLLO_RP.txt): an item that forces open any door one looks at, sold by black markets (npcs.ini). |
| `arp_h9_elockpick_price` | `100000` | What it costs at every salesman who sells it, in credits. |
| `arp_h9_elockpick_stars` | `4` | The stars, 1 to 5, the town's holder wants him with after it (with the bounty they take, ARP_H9Wanted); he keeps more when he has more. |
| `arp_h9_elockpick_time` | `10` | The seconds the drilling takes. |

#### ARP_H9Logout

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Logout.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_logout_wait` | `0` | Seconds a player stands still in the transporter's light before a disconnect leaves the server (ARP_H9Logout), as before the character screen. |

#### ARP_H9Mech

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Mech.sma`. Config: `arp.cfg`. 32 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_mech` | `0` | 1: pilotable mechs (ARP_H9Mech, docs\ARP_MECH.txt), items of the inventory. |
| `arp_h9_mech_ammo_rockets` | `4` | rockets one special ammunition loads |
| `arp_h9_mech_ammo_rounds` | `120` | M60 rounds one special ammunition loads |
| `arp_h9_mech_ammo_time` | `30` | the seconds loading special ammunition into it takes; 0 at once |
| `arp_h9_mech_bay` | `240` | a new mech's ammo bay |
| `arp_h9_mech_buyback` | `50000` | what a dealer pays for a packed side's mech |
| `arp_h9_mech_buyback_bm` | `125000` | what a dealer pays for a packed plain Mech |
| `arp_h9_mech_cooldown` | `180` | seconds after his mech is destroyed before a character sets down another; 0: none |
| `arp_h9_mech_dealers` | `Black Market` | the dealers: an NPC whose name holds this |
| `arp_h9_mech_fx` | `1` | the thruster and the landing dust |
| `arp_h9_mech_health` | `300` | Mech: its full health (its own pool, kept standing and piloted), the share of a hit it takes (0.25: the Mech class's 75 percent off), its speed as a share of sv_maxspeed |
| `arp_h9_mech_laser_mult` | `1.15` | a laser's hit on a mech, multiplied |
| `arp_h9_mech_m60_reserve` | `120` | the M60's spare rounds, and the level the bay keeps them at |
| `arp_h9_mech_model_free` | `mech_bm_bot` | Mech: the model of each kind (a folder of models\player, worn by the pilot and drawn as the standing mech), read when a map loads |
| `arp_h9_mech_model_ins` | `mech_ins_bot` | Mech: the model of each kind (a folder of models\player, worn by the pilot and drawn as the standing mech), read when a map loads |
| `arp_h9_mech_model_msr` | `mech_msr_bot` | the models (folders of models\player), read when a map loads |
| `arp_h9_mech_pilot` | `30` | seconds the dead pilot thrown from a mech destroyed with him in it lies; 0 none |
| `arp_h9_mech_price` | `100000` | a side's mech at its recruiter |
| `arp_h9_mech_price_bm` | `250000` | a Mech of no side at a Black Market dealer |
| `arp_h9_mech_reach` | `120` | how far E reaches a standing mech |
| `arp_h9_mech_rejoin` | `120` | seconds a parked pilot has to come back into it |
| `arp_h9_mech_repair_price` | `10000` | the price of a repair, paid at its end |
| `arp_h9_mech_repair_time` | `30` | the seconds a repair takes |
| `arp_h9_mech_resist` | `0.25` | the share of a hit the mech takes, piloted or standing |
| `arp_h9_mech_rockets` | `12` | a new mech's rockets |
| `arp_h9_mech_save` | `30` | seconds between two writes of the file while a mech is piloted or changed |
| `arp_h9_mech_silent` | `5` | seconds with no command from a pilot's game before his mech parks; 0: never |
| `arp_h9_mech_smoke` | `100` | under this much health it sparks and smokes; 0 never |
| `arp_h9_mech_sounds` | `1` | the power sequences |
| `arp_h9_mech_speed` | `0.60` | its speed, a share of sv_maxspeed (330 at most) |
| `arp_h9_mech_wear` | `0` | under this percent of full health the damaged skin, under half of it the wrecked one; 0 always whole (arp.cfg: 66) |
| `tsm_mech_nodrop` | `1` | 1: the game library lets a marked Mech (a pilot here) drop no weapon, by no route; ts_matchmode registers it where it runs |

#### ARP_H9Mining

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Mining.sma`. Config: `arp.cfg`, and the kinds in `crystals.ini`, the places in `maps/<map>/crystals.ini` (docs\ARP_MINING.txt). 25 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_mining` | `0` | 1: the crystals and Spice (ARP_H9Mining): the items, and the crystals that only the Mining Laser breaks where a map's crystals.ini puts them. arp.cfg ships 1. A change needs a map change. |
| `arp_h9_mining_keep` | `15` | seconds the work on a crystal waits after the beam lets go, before it goes back |
| `arp_h9_mining_light` | `1` | 1: the beam lights the crystal's surroundings in its colour |
| `arp_h9_spice_addict_dose` | `10` | addiction a dose adds (0 to 100) |
| `arp_h9_spice_addict_min` | `20` | the addiction from which a craving builds |
| `arp_h9_spice_addiction` | `0` | 1: Spice is addictive: addiction, craving, withdrawal, the cure. arp.cfg ships 1. Its sounds need a map change. |
| `arp_h9_spice_afk` | `120` | seconds without a key or a turn of the view after which a player is away, and no craving builds |
| `arp_h9_spice_crave_time` | `1800` | seconds of play without a dose before withdrawal, at addiction 100; longer at less (50: twice) |
| `arp_h9_spice_cure_got` | `0` | the answer of arp_h9_spice_cure for msscript, not a setting: 1 cured, 0 nothing to cure, -1 he cannot pay, -2 no addiction on this server, -3 no such player |
| `arp_h9_spice_cure_price` | `25000` | what a doctor (an NPC's, the Cloning Officer, the adventure's field doctor) takes to cure the addiction |
| `arp_h9_spice_damage` | `2` | percent more damage a player on Spice deals to players |
| `arp_h9_spice_fine` | `1000` | Spice: a search's fine for each unit found, the whole stack counted, in place of arp_h9_law_fine (the smuggled crystals' fine is in crystals.ini) |
| `arp_h9_spice_fit_max` | `120` | withdrawal: the most seconds between two fits (a red flicker and a jolt of the screen) |
| `arp_h9_spice_fit_min` | `45` | withdrawal: the fewest seconds between two fits (a red flicker and a jolt of the screen) |
| `arp_h9_spice_glow` | `1` | 1: a player on Spice glows beige-orange for everybody (not over a cloak or another glow) |
| `arp_h9_spice_growl_max` | `90` | withdrawal: the most seconds between two growls the players near him hear |
| `arp_h9_spice_growl_min` | `30` | withdrawal: the fewest seconds between two growls the players near him hear |
| `arp_h9_spice_growl_volume` | `80` | how loud a growl is, percent |
| `arp_h9_spice_haze` | `70` | the alpha (0 to 160) of the red rage haze of a dose; withdrawal's flicker is half as strong again |
| `arp_h9_spice_health` | `5` | percent more health and most health while on Spice |
| `arp_h9_spice_resist` | `5` | percent less damage taken while on Spice |
| `arp_h9_spice_roar` | `90` | how loud the rage roar of a dose is, that everybody near hears (a deeper withdrawal growl); 0: none |
| `arp_h9_spice_time` | `120` | seconds a dose of Spice lasts; another dose starts it again |
| `arp_h9_spice_withdraw_health` | `10` | withdrawal: percent less most health |
| `arp_h9_spice_withdraw_hunger` | `150` | withdrawal: hunger grows at this percent of its rate |

#### ARP_H9NpcVoices

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9NpcVoices.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_npcvoice` | `0` | Spoken lines of the salesmen, bankers, doctors and recruiters (ARP_H9NpcVoices; docs\TEXT_TO_SPEECH.txt). |
| `arp_h9_npcvoice_idle` | `150` | Spoken lines of the salesmen, bankers, doctors and recruiters (ARP_H9NpcVoices; docs\TEXT_TO_SPEECH.txt). |

#### ARP_H9PiecePay

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9PiecePay.sma`. Config: `arp.cfg`, and the rates in `piecepay.ini` (docs\ARP_FACTORY_PAY.txt). 4 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_piecepay` | `0` | 1: the jobs of arp_h9_piecepay_jobs are paid for their work at the payday (configs\arp\piecepay.ini), not by the minute (ARP_H9PiecePay). arp.cfg ships 1. |
| `arp_h9_piecepay_afk` | `120` | seconds without a key, a turn of the view, a click in a window or a pick in a menu after which work is not paid; 0: always paid |
| `arp_h9_piecepay_cap` | `2500` | the most a character earns by work in a payday's time, per character per payday on every server together (arp_h9_payday_clock 1); 0: no limit. On a central server havoc9.org sets it (the central setting piecepayCap) |
| `arp_h9_piecepay_jobs` | `Unemployed;Laborer` | the jobs paid by work, by their names as arp_joblist lists them, ; between two |

#### ARP_H9Radar

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Radar.sma`. Config: `arp.cfg`. 8 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_radar` | `0` | The radar at the top left of the screen (ARP_H9Radar; docs\ARP_RADAR.txt). |
| `arp_h9_radar_known` | `1` | arp_h9_radar_known_range 1200 |
| `arp_h9_radar_known_range` | `1200` | Whom it shows, each 1 or 0, and how far away in units (40 are about a metre): the player's squad and faction, anywhere on the map; monsters and mutants; people he has greeted; strangers and enemies, only with nothing in between. |
| `arp_h9_radar_mates` | `1` | Whom it shows, each 1 or 0, and how far away in units (40 are about a metre): the player's squad and faction, anywhere on the map; monsters and mutants; people he has greeted; strangers and enemies, only with nothing in between. |
| `arp_h9_radar_monsters` | `1` | arp_h9_radar_monsters_range 1500 |
| `arp_h9_radar_monsters_range` | `1500` | Whom it shows, each 1 or 0, and how far away in units (40 are about a metre): the player's squad and faction, anywhere on the map; monsters and mutants; people he has greeted; strangers and enemies, only with nothing in between. |
| `arp_h9_radar_strangers` | `1` | arp_h9_radar_strangers_range 800 strangers and enemies |
| `arp_h9_radar_strangers_range` | `800` | Whom it shows, each 1 or 0, and how far away in units (40 are about a metre): the player's squad and faction, anywhere on the map; monsters and mutants; people he has greeted; strangers and enemies, only with nothing in between. |

#### ARP_H9Radio

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Radio.sma`. Config: `arp.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_radio` | `0` | 1 item: map change |
| `arp_h9_radio_ins` | `233.1` | the Insurrection's |
| `arp_h9_radio_msr` | `417.5` | the Republic's channel. |

#### ARP_H9Ranks

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Ranks.sma`. Config: `arp.cfg`. 25 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_forgive` | `0` | 1: the victim of a team kill is asked whether he forgives it (section 1); arp.cfg has 1 |
| `arp_h9_forgive_adventure` | `1` | 1: the question is asked on adventure maps (adv_) too, mining maps among them, where the sides of team play are (arp_h9_adventure_teams). |
| `arp_h9_forgive_stars` | `5` | the stars a team kill that is not forgiven costs, 1 to 5 |
| `arp_h9_forgive_time` | `60` | the seconds the question waits, 10 to 600 |
| `arp_h9_forgive_timeout` | `0` | no answer, or the victim left: 0 forgiven, 1 not forgiven |
| `arp_h9_kill_xp` | `0` | The experience a character gets for killing another player, on roleplay and adventure maps alike, in the skill of the weapon (msscript's skills): this much, and arp_h9_kill_xp_level more for each level of the victim. |
| `arp_h9_kill_xp_again` | `30` | The experience a character gets for killing another player, on roleplay and adventure maps alike, in the skill of the weapon (msscript's skills): this much, and arp_h9_kill_xp_level more for each level of the victim. |
| `arp_h9_kill_xp_level` | `50` | The experience a character gets for killing another player, on roleplay and adventure maps alike, in the skill of the weapon (msscript's skills): this much, and arp_h9_kill_xp_level more for each level of the victim. |
| `arp_h9_ranks` | `0` | 1 live; a character is read at his next join |
| `arp_h9_ranks_again` | `1440` | The same player's death counts once in this many minutes. |
| `arp_h9_ranks_boss` | `0` | How many mutants a player kills for that reputation: 25 gives it at every 25th. |
| `arp_h9_ranks_days` | `3` | Innocents: a Proletarian, player or bot, whom the side does not want, in a town it holds that is not in siege. |
| `arp_h9_ranks_enemy` | `5` | The experience a character gets for killing another player, on roleplay and adventure maps alike, in the skill of the weapon (msscript's skills): this much, and arp_h9_kill_xp_level more for each level of the victim. |
| `arp_h9_ranks_fine` | `0` | the percent of his bank that a demotion costs (arp.cfg has 5); 0: none |
| `arp_h9_ranks_innocent` | `5` | Innocents: a Proletarian, player or bot, whom the side does not want, in a town it holds that is not in siege. |
| `arp_h9_ranks_mutant` | `0` | The reputation for killing a mutant (one of msscript's monsters that are enemies of players), and for a boss: a mini-boss gives it to its killer, the final boss to everyone in play. |
| `arp_h9_ranks_mutant_kills` | `1` | 25 live; the count starts again on every map |
| `arp_h9_ranks_officers` | `0` | 1: an officer of the Republic or the Insurrection, whose rank is above every one that a recruiter gives (from the Republic's Captain and the Insurrection's Raid Captain on), promotes a member below him to any rank below his own ... |
| `arp_h9_ranks_prole_kills` | `1` | 1: a Proletarian PLAYER killed as an innocent costs reputation and counts towards a demotion, as a citizen of msscript does; 0: he does not. |
| `arp_h9_ranks_remove` | `0` | 1: in the menu of the use key on a player (arp_h9_ctxmenu 1) a member of the Republic or the Insurrection can remove one of a lower rank from their side, after one question. |
| `arp_h9_ranks_removed` | `7` | the days in which the side's recruiters do not take a removed member back; 0: at once |
| `arp_h9_ranks_soldier` | `1` | The experience a character gets for killing another player, on roleplay and adventure maps alike, in the skill of the weapon (msscript's skills): this much, and arp_h9_kill_xp_level more for each level of the victim. |
| `arp_h9_ranks_strikes` | `3` | Innocents: a Proletarian, player or bot, whom the side does not want, in a town it holds that is not in siege. |
| `arp_h9_ranks_wanted` | `5` | The reputation for killing a player the side wants, a player of a faction it is at war with, and a soldier (bot) of one. |
| `arp_h9_ranks_window` | `0` | 1 live, at each use |

#### ARP_H9Shielding

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Shielding.sma`. Config: `arp.cfg`. 9 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_shielding` | `0` | 1 items: map change; off: live |
| `arp_h9_shielding_blue` | `350` | 350 live, when one is switched on |
| `arp_h9_shielding_delay` | `12` | 12 live, when one is switched on |
| `arp_h9_shielding_fall` | `0` | 0 live, when one is switched on |
| `arp_h9_shielding_green` | `200` | 200 live, when one is switched on |
| `arp_h9_shielding_price` | `20000` | The price of the green one at the recruiters. |
| `arp_h9_shielding_recharge` | `5` | 5 live, when one is switched on |
| `arp_h9_shielding_violet` | `500` | the points of a full violet one (made of Voidstone), live, when one is switched on |
| `arp_h9_shielding_yellow` | `100` | 100 live, when one is switched on |

#### ARP_H9Ships

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Ships.sma`. Config: `arp.cfg`. 37 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `_h9_shippw` | (empty) | The password of a player's own game while it runs his ship (ARP_H9Ships); havoc9.org gives it only to those it lets in. |
| `_h9_shippw_was` | (empty) | The password the game had before it ran a ship; it comes back as soon as the game plays any other map. |
| `arp_h9_ships` | `1` | Ships that players own (ARP_H9Ships, docs/ARP_SHIPS.txt): 1: on. |
| `arp_h9_ships_ambience` | `0` | The quiet air of open space aboard (sounds\h9\space_ambience.wav), everywhere on that map: its volume in percent. |
| `arp_h9_ships_announce` | `1` | who is told of landings, departures and scuttled ships: 0 nobody, 1 everybody, 2 people near |
| `arp_h9_ships_autostash` | `30` | minutes without owner and people aboard until a docked ship is stashed, 0 never |
| `arp_h9_ships_cells_price` | `750` | dollars for a pack of its Mining Cells |
| `arp_h9_ships_clear` | `10` | seconds people have to leave a pad or a ship |
| `arp_h9_ships_cruise` | `0` | A flight through open space (ARP_H9Ships, docs\ARP_SHIPS.txt): for so many seconds the engines burn, the ship shakes a little and the stars rush past, and no map changes; at its end the thrusters cut out with a jolt, and the ship ... |
| `arp_h9_ships_deed_fee` | `5000` | dollars for a new deed |
| `arp_h9_ships_flight` | `12` | seconds a landing and a take-off last |
| `arp_h9_ships_flight_sounds` | `0` | 1: a take-off and a landing that fly play their own sound once, from the ship (sound\h9\ship_takeoff.wav and ship_landing.wav), as far as arp_h9_ships_sound_reach carries the engines. |
| `arp_h9_ships_from_sky` | `0` | 1: where a bay is under the sky, a landing comes down through the sky and a take-off goes up into it, the whole ship over the sky's brush. |
| `arp_h9_ships_fuel_price` | `250` | dollars for a canister |
| `arp_h9_ships_fuel_unit` | `10` | fuel in a canister |
| `arp_h9_ships_impound` | `25000` | dollars for the release of an impounded ship. |
| `arp_h9_ships_keep_course` | `0` | 1: the central books keep where a ship in open space waits (over an adventure, or the server Join random found) or the course it is on with the time its cruise ends; when it is boarded again it is back there, and a course flies ... |
| `arp_h9_ships_laser_price` | `15000` | dollars for the Mining Laser, where the Dock Master sells mining gear |
| `arp_h9_ships_near` | `3000` | how near that is, in units from a port NPC or a bay |
| `arp_h9_ships_own_game` | `0` | 1: in a player's own game the terminal says that "Fly to a port" lands at a map of his own game, as no server is open for it, and everybody is told when that landing loads the map. |
| `arp_h9_ships_password` | `0` | 1: a player's own game that runs his ship in open space gets a password of its own, 16 letters and digits, which havoc9.org gives only to those it lets in through its relay (crew, guests, squad, those who follow him); the ... |
| `arp_h9_ships_ramp` | `0` | Seconds the ramp of a ship that has come down (what its BSP places only while docked, a fixed wall) takes to slide out of the hull onto the pad, with the sound of a door; it is solid once it is out, and whoever stands there is ... |
| `arp_h9_ships_recall_fee` | `5000` | dollars for a recall |
| `arp_h9_ships_recall_wait` | `180` | seconds until a recalled ship is stashed |
| `arp_h9_ships_return` | `30` | seconds to stand still for "Return to ship". |
| `arp_h9_ships_room_wait` | `300` | seconds of warning before an empty ship is stashed to make room, 0 never |
| `arp_h9_ships_scuttle` | `1` | 0 nothing, 1 money for the owner, 2 scrap in the bay |
| `arp_h9_ships_scuttle_pct` | `10` | per cent of the price that was paid (for 1) |
| `arp_h9_ships_scuttle_scrap` | `20` | pieces of Ship Scrap (for 2) |
| `arp_h9_ships_shake` | `100` | How hard the ship shakes while this plugin runs its engines (the countdown before a take-off, the cruise, the slow-down after it) and in the jolt at the end of a cruise, in percent of the game DLL's. |
| `arp_h9_ships_smuggle` | `1` | the transponder and the police's inspections. |
| `arp_h9_ships_sound_reach` | `0` | How far a ship's engines are heard, in units: while it lands and takes off, the countdown before a take-off, the cruise and the slow-down after it, and the thrusters cutting out at the end of a cruise. |
| `arp_h9_ships_space_fuel` | `-1` | The fuel of a trip to open space alone, as landing from orbit takes none (a cruise on to a port or an adventure takes arp_h9_ships_trip_fuel). |
| `arp_h9_ships_stash_space` | `0` | 1: the Dock Master stashes a ship that is in open space or in orbit at once, for nothing, when nobody uses it; a ship of the central books that this server does not have is fetched first. |
| `arp_h9_ships_travel` | `1` | ships fly: 0 nowhere, 1 in a player's own game, 2 on a dedicated server too. |
| `arp_h9_ships_trip_fuel` | `20` | Fuel for a trip, and the seconds from "Leave" to the departure. |
| `arp_h9_ships_trip_wait` | `10` | seconds from "Leave" to the departure |

#### ARP_H9Sit

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Sit.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_sit` | `0` | /sit: the player sits down where he stands (crouched, held by the server) with "* &lt;name&gt; sits down.", and /sit again gets him up with "* &lt;name&gt; gets up." Not while dead, cuffed, in jail or piloting a mech. |

#### ARP_H9SpawnGuard

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9SpawnGuard.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_spawnprotect` | `0` | The seconds nobody can hurt a player after he has come into the world: a death, a join, a map change (ARP_H9SpawnGuard). |

#### ARP_H9Stalls

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Stalls.sma`. Config: `arp.cfg`, and the markets in `maps/<map>/stalls.ini` (docs\ARP_STALLS.txt). 7 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_stalls` | `0` | 1: market stalls (ARP_H9Stalls): players set them down in a market and sell from them, into their bank. arp.cfg ships 1. A change needs a map change. |
| `arp_h9_stalls_apart` | `96` | the least units between two stalls |
| `arp_h9_stalls_map` | `24` | stalls on a map in all (32 at most) |
| `arp_h9_stalls_model` | `models/arp/craftbench.mdl` | what a stall looks like (read when the map loads). |
| `arp_h9_stalls_own` | `1` | stalls one character may have, on all maps together |
| `arp_h9_stalls_reach` | `110` | how far from the stall somebody may be who buys, stocks or picks it up |
| `arp_h9_stalls_tax` | `5` | the stall tax in percent, 0 to 50, of a town's holder that has set none at its treasury console (docs\ARP_TREASURY.txt), and of every map without ARP_H9Treasury; 0: none |

#### ARP_H9Stories

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Stories.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_stories` | `0` | Stories (ARP_H9Stories): the NPCs and quests made with the dialog maker (docs\MSSCRIPT.txt, 8). |
| `arp_h9_story_got` | `0` | the answer of arp_h9_story_ask, for the stories' scripts: nothing to set |

#### ARP_H9Stuck

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Stuck.sma`. Config: `arp.cfg`. 4 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_stuck` | `0` | 1: /stuck (ARP_H9Stuck), for a player who is stuck, inside a property or a wall where his last place was put back: he stands arp_h9_stuck_time seconds in the transporter's light and is then put on a safe place, the nearest free ... |
| `arp_h9_stuck_combat` | `15` | /stuck: refused this many seconds after he was hurt by somebody or attacked (a player, a bot or a monster; falls and hunger do not count) |
| `arp_h9_stuck_cooldown` | `300` | /stuck: the seconds after it took him away before it works for him again, kept over a reconnect |
| `arp_h9_stuck_time` | `30` | /stuck: the seconds he stands in the transporter's light before it takes him. |

#### ARP_H9Switch

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Switch.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9` | `1` | 1 0 live for most; 1 from the next map |

#### ARP_H9Tags

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Tags.sma`. Config: `arp.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_tags` | `0` | H9: tags (ARP_H9Tags, docs\ARP_TAGS.txt). |
| `arp_h9_tags_ask` | `30` | the seconds the question waits |
| `arp_h9_tags_max` | `7` | players tagged to one leader |

#### ARP_H9Transporter

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Transporter.sma`. Config: `arp.cfg`, and the pads in `maps/<map>/transporters.ini` (docs\ARP_TRANSPORTERS.txt). 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_transporter` | `0` | 1: transporter pads, where a map has a transporters.ini: E on a pad's console takes whoever pressed it and those on the pad to the other end of the map. arp.cfg ships 1. 0: the consoles do nothing. |

#### ARP_H9Trash

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Trash.sma`. Config: `arp.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_trash` | `0` | Trash cans and dumpsters (ARP_H9Trash). |
| `arp_h9_trash_empty` | `45` | 45 live, when a can is filled |
| `arp_h9_trash_refill` | `900` | 900 live, when a can is filled |

#### ARP_H9Travel

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Travel.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_travel_got` | `-1` | 1 everything is written, 0 not yet, 2 nobody can travel now |

#### ARP_H9Treasury

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Treasury.sma`. Config: `arp.cfg`. 6 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_treasury` | `0` | 1: the treasury console of each town and the towns' sales and pay taxes (docs\ARP_TREASURY.txt); arp.cfg ships 1. 0: no console, no sales or pay tax. |
| `arp_h9_treasury_pay` | `5` | The pay tax, in per cent, of a holder whose officers have set none. |
| `arp_h9_treasury_pay_max` | `30` | The most an officer may set the pay tax to (0 to 100). |
| `arp_h9_treasury_sales` | `5` | The sales tax, in per cent, of a holder whose officers have set none. |
| `arp_h9_treasury_sales_max` | `25` | The most an officer may set the sales tax to (0 to 100). |
| `arp_h9_treasury_stall_max` | `50` | The most an officer may set the stall tax to (0 to 50). |

#### ARP_H9Turrets

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Turrets.sma`. Config: `arp.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_turret_pad_price` | `5000` | The price of one transporter pad there (a pair is two). |
| `arp_h9_turret_price` | `10000` | Its price at the recruiters |
| `arp_h9_turrets` | `0` | 1 item: map change; off: live |

#### ARP_H9Vault

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Vault.sma`. Config: `arp.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_vault` | `0` | Bank storage (ARP_H9Vault). |
| `arp_h9_vault_cells` | `0` | 1: every stack stays on the cell it was put or moved to, after a reconnect and on another server (the central database or ARP's own keeps the cells). |
| `arp_h9_vault_slots` | `32` | 32 live, when it is opened |

#### ARP_H9Wanted

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Wanted.sma`. Config: `arp.cfg`. 44 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_accident` | `1` | 1: a player's first light blow at a bot, a citizen, a trader or a guard who is no enemy of his does nothing: no harm, no fight, no bounty, and he is told. |
| `arp_h9_accident_most` | `60` | 1: a player's first light blow at a bot, a citizen, a trader or a guard who is no enemy of his does nothing: no harm, no fight, no bounty, and he is told. |
| `arp_h9_adventure_prole_kills` | `0` | 1: a Proletarian player killed on an adventure map by the Republic or the Insurrection is an innocent (section 1); arp.cfg has 1 |
| `arp_h9_adventure_prole_stars` | `0` | 1: on an adventure map the Republic puts arp_h9_wanted_civil on whoever else kills a Proletarian (section 1); arp.cfg has 1 |
| `arp_h9_follow` | `0` | 1: .follow, .unfollow and .unstick command the soldiers of one's own faction; arp.cfg has 1 |
| `arp_h9_hunters` | `0` | how many soldiers at once hunt a player at five stars; 0: none; arp.cfg has 3 |
| `arp_h9_hunters_again` | `300` | seconds from a beaten wave to the next one |
| `arp_h9_hunters_all` | `6` | the most on the whole server |
| `arp_h9_hunters_far` | `2000` | The way from where one appears to him, in units: at least and at most. |
| `arp_h9_hunters_kind` | `1` | 1 bots, 2 msscript's soldiers, 3 both (arp.cfg 3) |
| `arp_h9_hunters_ms_share` | `50` | with 3: the percent of a wave that is msscript's |
| `arp_h9_hunters_near` | `800` | The way from where one appears to him, in units: at least and at most. |
| `arp_h9_hunters_wait` | `60` | seconds before a hunt, at five stars again or back on his feet |
| `arp_h9_law_contraband` | `Smuggler;M61 Grenade;Combat Shielding (Blue);Combat Shielding (Violet)` | more contraband: pieces of item names, ; between them ("Smuggler" holds the Smuggler's Transponder, which a Dock Master installs in a ship: docs\ARP_SHIPS.txt, "THE TRANSPONDER, STEP BY STEP") |
| `arp_h9_law_contraband_stars` | `0` | Stars of a bounty with the town's holder when a search finds contraband: a patrol's, an NPC cop's, or a search by a member of the side that holds the town where he stands (once a minute at most). |
| `arp_h9_law_dealers` | `Black Market` | the dealers whose goods are contraband: a piece of their names |
| `arp_h9_law_fine` | `500` | the fine for each thing |
| `arp_h9_law_maps` | (empty) | the maps whose shops and dealers count on every map, ; between them; arp.cfg has "h9_tsrp_hive" |
| `arp_h9_law_player_seize` | `0` | 1: a search by a member of the side that holds the town fines and takes what a patrol's would, as it opens. |
| `arp_h9_law_take` | `0` | 1: the search takes what it fines for; arp.cfg has 1 |
| `arp_h9_law_tools` | `Mining Laser;Flashlight` | tools, not weapons: pieces of item names, ; between them. Such a weapon needs no licence: a search never fines or takes it, and a patrol never stops anybody for holding it. Listed in arp_h9_law_contraband too, it is contraband. |
| `arp_h9_mining_ffa` | `0` | 1: the maps of configs\arp\mining_maps.ini are free for all (section 1, MINING MAPS); arp.cfg has 1 |
| `arp_h9_mining_ffa_ranks` | `msr` | the sides whose members still pay for innocents there: msr, ins, f, space between; "" none |
| `arp_h9_mining_ffa_teamkill` | `1` | 1: on a mining map a blow or a kill within one side (the Republic, the Insurrection, one faction of players) keeps its rules: the bounty with the own side, and the question whether the victim forgives a team kill ... |
| `arp_h9_selfdefence` | `1` | 1: killing a Proletarian that struck first, or that fights for a shove, costs nothing (section 1); 0: as any other |
| `arp_h9_town_law` | `0` | 1: the faction that holds a town is the law there (section 1); arp.cfg has 1 |
| `arp_h9_wanted` | `0` | 1: the factions keep bounties |
| `arp_h9_wanted_again` | `7` | the days until the same killer is paid for the same player again; 0: every time |
| `arp_h9_wanted_attack` | `1000` | from here on its bots attack on sight; 0: never |
| `arp_h9_wanted_civil` | `0` | for killing a Proletarian bot in a town the faction holds; 0: it is no crime; arp.cfg has 750 |
| `arp_h9_wanted_civil_people` | `0` | 1: the same for killing a Proletarian player in a town, unless somebody wanted him when he died (then the killer collects the bounty as ever). |
| `arp_h9_wanted_crime` | `100` | for each of the other crimes of section 1; 0: they are none; arp.cfg has 200 |
| `arp_h9_wanted_for` | (empty) | set by the plugin for RCBot, not by hand: the players whom the bots of the Republic or the Insurrection attack on sight |
| `arp_h9_wanted_hit` | `25` | for hurting, at most once a second; arp.cfg has 40 |
| `arp_h9_wanted_kill` | `500` | for killing; arp.cfg has 750 |
| `arp_h9_wanted_max` | `10000` | the highest bounty of one faction |
| `arp_h9_wanted_own` | `1` | 1: hurting one's own faction counts as well; 0: it does not |
| `arp_h9_wanted_pay` | `100` | what paying costs, in percent of the bounty |
| `arp_h9_wanted_payee` | `1` | 1: the player who is paid gets the money; 0: nobody does |
| `arp_h9_wanted_payoff` | `0` | 1: a Black Market dealer sells the pay-off of every bounty; arp.cfg has 1 |
| `arp_h9_wanted_payoff_pct` | `20` | what the pay-off costs above the sum of the bounties, in percent |
| `arp_h9_wanted_reward` | `0` | what the killer of a wanted player gets, in percent of all the bounties on him; arp.cfg has 100 |
| `arp_h9_wanted_sink` | `100` | how much each sinks a minute; 0: never |
| `arp_h9_wanted_spare` | (empty) | set by the plugin for RCBot, not by hand: the players no bot attacks, because they are cuffed or in jail |

#### ARP_HUD

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_HUD.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_hud_title` | `? #hostname# ?` | HUD display title, use #hostname# to insert the server's hostname in that spot Use "\n" to indicate a line break |

#### ARP_HungerMod

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_HungerMod.sma`. Config: `arp.cfg`. 9 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_starve` | `0` | 1 live; its sounds at the map's start |
| `arp_h9_starve_damage` | `2` | The damage, and the seconds between two. |
| `arp_h9_starve_every` | `5` | The damage, and the seconds between two. |
| `arp_h9_starve_noise_max` | `45` | The seconds between two noises: a random time from the first to the second. |
| `arp_h9_starve_noise_min` | `25` | The seconds between two noises: a random time from the first to the second. |
| `arp_h9_thirst_keep` | `1` | 1 live, at each load and save |
| `arp_h9_water` | `0` | 1 at the map's start |
| `arp_hunger_enabled` | `1` | Whether or not hunger is enabled |
| `arp_thirst_enabled` | `1` | Whether or not thirst is enabled: a second need beside hunger, quenched only by drinks (Soda, Milk, the Water Bottle and the fountains) |

#### ARP_Inventory

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_Inventory.sma`. Config: `arp.cfg`. 21 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_additem_got` | `0` | the answer to arp_h9_additem for other plugins, not a setting: how many of the items were given |
| `arp_h9_botloot` | `0` | 1: a killed bot leaves a body that can be searched, as a player's: some credits (from _min to _max), and in _chance of a hundred one thing of _items (split by ;). |
| `arp_h9_botloot_chance` | `25` | 1: a killed bot leaves a body that can be searched, as a player's: some credits (from _min to _max), and in _chance of a hundred one thing of _items (split by ;). |
| `arp_h9_botloot_items` | `Cigarette;Lighter;Soda;Beer;Hotdog;Hamburger;Flashlight;Phone Prepaid Card` | 1: a killed bot leaves a body that can be searched, as a player's: some credits (from _min to _max), and in _chance of a hundred one thing of _items (split by ;). |
| `arp_h9_botloot_max` | `60` | 1: a killed bot leaves a body that can be searched, as a player's: some credits (from _min to _max), and in _chance of a hundred one thing of _items (split by ;). |
| `arp_h9_botloot_min` | `10` | 1: a killed bot leaves a body that can be searched, as a player's: some credits (from _min to _max), and in _chance of a hundred one thing of _items (split by ;). |
| `arp_h9_boxglow` | `1` | 1: containers that stay (a home's storage, a ship's crates) have a soft light in the colour above, drawn by an up-to-date HAVOC 9 game. |
| `arp_h9_credits` | `1` | What the money is called in the inventory and exchange windows and in the messages ARP_Inventory prints: 1 is credits (1,250 credits), 0 is cash ($1,250). |
| `arp_h9_deathloot` | `1` | The bodies of the dead: 1 leaves everything a player carried, and the wallet that arp_wallet_death empties, in his body, where anyone can take it with the use key. |
| `arp_h9_deathloot_glow` | `0` | 1: the transporter's light stays over what lies in a body, turning and glowing, until it is looted empty or goes; msscript's monster bodies that hold something too. 0: none. Needs `arp_h9_beamfx 1`. `arp.cfg` ships 1. |
| `arp_h9_deathloot_time` | `150` | The seconds a body can be searched (10 to 3600). |
| `arp_h9_inv_persist` | `1` | 1: the places a player gave his items in the inventory are kept between his visits; 0: they are packed anew at every join |
| `arp_h9_inv_slots` | `32` | 32 live, once a second |
| `arp_h9_inv_stack` | `20` | 20 live, once a second |
| `arp_h9_inv_window` | `1` | 1 gives a player whose game has the inventory window that window for /items and /inventory in place of the text menu (it needs arp_h9_vgui 1). |
| `arp_h9_search` | `1` | A player who presses the use key on a player who is handcuffed or in jail searches him: a window opens with the other player's cells beside his own and what he takes moves from the one's inventory to the other's. |
| `arp_h9_search_money` | `1` | 1: who searches a handcuffed player can take money from his wallet too, never from the bank; 0: items only |
| `arp_h9_search_range` | `150` | A player who presses the use key on a player who is handcuffed or in jail searches him: a window opens with the other player's cells beside his own and what he takes moves from the one's inventory to the other's. |
| `arp_h9_trade_range` | `250` | The exchange of goods between two players (the use key pressed on another player; ARP_Inventory): the distance, in units, at which an open exchange is cancelled. |
| `arp_h9_trade_timeout` | `120` | The seconds without a change to an offer after which an open exchange is cancelled. |
| `arp_wallet_death` | `1` | Whether or not when you die you lose the money in your wallet |

#### ARP_Items

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_Items.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_restraints` | `1` | Restraints: 1 makes Cuffs, Tape and Rope items (the shops' sell lines for them then work). |
| `arp_h9_rope_length` | `150` | The slack of a rope, in units: a tied player is pulled toward the one who holds the rope when he is further than this, and the rope snaps at four times it. |

#### ARP_JailMod

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_JailMod.sma`. Config: `arp.cfg`. 7 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_cuffsprite` | `1` | 1 0 live; 1 needs a map change |
| `arp_h9_restraints` | `1` | Restraints: 1 makes Cuffs, Tape and Rope items (the shops' sell lines for them then work). |
| `arp_jail_death` | `1` | 1: dying keeps a prisoner in jail; 0: it lets him out |
| `arp_jail_distance` | `90.0` | with arp_jail_mode 1: how near a cell he must be to be kept in it. |
| `arp_jail_mode` | `1` | 0: no jail; 1: who leaves the cell is free; 2: he is free when an officer lets him go |
| `arp_jail_reconnect` | `1` | 1: leaving the server and coming back keeps him in jail; 0: it lets him out |
| `arp_jailmod_table` | `arp_jailusers` | the table of the database that keeps who is in jail |

#### ARP_NPCs

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_NPCs.sma`. Config: `arp.cfg`. 22 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_ammofill_cost` | `50` | How much it costs to refill ammo at the gun shop |
| `arp_h9_bank_window` | `0` | 1 live, at each use |
| `arp_h9_cloning_price` | `75000` | What it costs at every salesman who sells it, in credits. |
| `arp_h9_craft_resale` | `15` | percent of its worth a salesman pays for gear from a bench (read by ARP_NPCs) |
| `arp_h9_enlist` | `0` | 30 live, at each use |
| `arp_h9_enlist_kit` | `GLOCK-20C;armor_leather#0;10mm Auto Ammo:3;First Aid Kit:3` | What is in it: items by their names, ";" between them, ":" and a number for more than one. |
| `arp_h9_implant_price` | `5000` | what the Cloning Officer asks for each implant, in credits (5000). |
| `arp_h9_market` | `0` | 1 live, within 5 seconds |
| `arp_h9_market_every` | `600` | Seconds between two steps of the drift. |
| `arp_h9_market_fixed` | `Uniform,Deed,Fuel,Transponder,License,Card,Subscription,Writ,Shielding,Cloaking` | An item whose name holds one of these words keeps npcs.ini's price. |
| `arp_h9_market_max` | `140` | The lowest and the highest level, in percent of the normal price. |
| `arp_h9_market_min` | `70` | The lowest and the highest level, in percent of the normal price. |
| `arp_h9_market_trade` | `1` | Percent points one item bought or sold moves its level. |
| `arp_h9_npcmove` | `0` | A salesman whose block of npcs.ini has spot "x y z" lines (the hive's Black Market and Scrap Dealer) does not stay in one place: the seconds he stays, 30 percent more or less each time. |
| `arp_h9_recruit` | `0` | 1 live, at each use |
| `arp_h9_recruit_wait` | `0` | 300 live, at each use |
| `arp_h9_salesmen` | `0` | Living salesmen (needs msscript): every salesman who wears a player model, but the banks, ATMs, recruiters and terminals, walks about his shop, looks at whoever comes near, runs from danger and comes back; he can be killed, and ... |
| `arp_h9_salesmen_models` | `models/player/proletarian/proletarian.mdl;models/player/proletarian_healthy/proletarian_healthy.mdl;models/player/proletarian_dirty/proletarian_dirty.mdl;models/player/prole_fem/prole_fem.mdl;models/player/prole_bfem/prole_bfem.mdl` | Living salesmen (needs msscript): every salesman who wears a player model, but the banks, ATMs, recruiters and terminals, walks about his shop, looks at whoever comes near, runs from danger and comes back; he can be killed, and ... |
| `arp_h9_salesmen_respawn` | `450` | Living salesmen (needs msscript): every salesman who wears a player model, but the banks, ATMs, recruiters and terminals, walks about his shop, looks at whoever comes near, runs from danger and comes back; he can be killed, and ... |
| `arp_h9_shop_window` | `0` | 1: a shop, a doctor and a gun shop open as one window for buying and selling. |
| `arp_h9_shopbuy` | `0` | 1 live, at each use |
| `arp_profit_fraction` | `0.25` | How much money of an item sold goes to profit |

#### ARP_PayScale

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_PayScale.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_pay_percent` | `100` | Pay (ARP_PayScale; docs\APOLLO_RP.txt, section 8). |

#### ARP_PropClip

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_PropClip.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_propclip` | `0` | 1 live, once a second |
| `arp_h9_propclip_auto` | (empty) | Props with no line of their own (ARP_PropClip, docs\APOLLO_RP.txt, section 12): every ts_model prop whose model name holds one of these words (; between words, any case) gets a solid box the size of its model on any map, with no ... |

#### ARP_PropertyTax

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_PropertyTax.sma`. Config: `arp.cfg`. 11 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_tax` | `1` | 1 live, at each toll |
| `arp_h9_tax_evict` | `0` | 1 live, at each toll |
| `arp_h9_tax_evict_debt` | `0` | 0 live, at each toll |
| `arp_h9_tax_evict_tolls` | `96` | 288 live, at each toll |
| `arp_h9_tax_flat` | `0` | 0 live, at each toll |
| `arp_h9_tax_manual` | `0` | 1 live, at each toll |
| `arp_h9_tax_minutes` | `15` | 15 live, at each toll |
| `arp_h9_tax_percent` | `1.0` | 0.10 live, at each toll |
| `arp_h9_tax_treasury` | `0` | 1: the towns have treasuries: the property tax paid, the stall, sales and pay taxes, the fines and the profit of a property taken back go there (docs\ARP_TREASURY.txt); arp.cfg ships 1 |
| `arp_h9_town_seize` | `0` | 1: a town can take back a property (ARP_PropertyTax, needs arp_h9_tax 1 and ARP_Siege; docs\ARP_SIEGE.txt, section 6). |
| `arp_h9_town_seize_refund` | `0` | The per cent (0 to 100) of a property's price that its owner gets back in his bank when a town takes it back; new money, not the treasury's. |

#### ARP_RobMod

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_RobMod.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_rob_open` | `0` | Robberies open to all but the town's own (ARP_RobMod, docs/APOLLO_RP.txt). |
| `arp_h9_rob_stars` | `5` | The stars, 1 to 5, the town's holder wants a robber with (with the bounty they take, ARP_H9Wanted); he keeps more when he has more. |

#### ARP_Siege

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_Siege.sma`. Config: `arp.cfg`. 9 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_siege` | `0` | the towns in siege now, by their keys (pc, or al xe), or all; 0 names none. Needs arp_teamplay 1 (docs\ARP_SIEGE.txt) |
| `arp_h9_siege_cmd` | `0` | 1: an ARP admin in the game (arp_admin_access) may run arp_h9_siege_start, arp_h9_siege_end and arp_h9_siege_hand. |
| `arp_h9_siege_writ` | `0` | 1: the Writ of Cassus Belli is sold, an item with which a member of a faction starts the siege of a town; 0: only administrators start sieges |
| `arp_h9_siege_writ_cost` | `100000` | What a writ costs at a recruiter, from the wallet, then from the bank. |
| `arp_h9_siege_writ_holders` | `2` | How many players of the side that holds the town must be alive in it when the writ is used; bots do not count. |
| `arp_h9_siege_writ_minutes` | `30` | the minutes the siege of a writ lasts when nobody claims the town |
| `arp_h9_siege_writ_wait` | `180` | The minutes from the use of a writ on a town until the next one can be used on the same town; 0: no wait. |
| `arp_h9_siege_writ_war` | `1` | 1: a writ works on the town of a faction that is at war with the player's own (the Republic and the Insurrection always are; a player-made faction declares war in its faction window). |
| `arp_h9_town_hand` | `0` | 1: arp_h9_siege_hand (an administrator) and the native ARP_H9_TownHand (an event of another plugin) may give a town to a faction, with or without a claimant; 0: both answer "hand-over is off". |

#### ARP_SiegeAlarm

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_SiegeAlarm.sma`. Config: `arp.cfg`. 9 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_siege_alarm` | `0` | The siege's alarm (ARP_SiegeAlarm; docs\APOLLO_RP.txt, section 10): the siege mode's siren (sound\bloblarm.wav) for as long as any town is in siege, and a banner. |
| `arp_h9_siege_alarm_every` | `20` | Seconds between two pops of the banner on a game that draws no status (it stays 5 s and fades); 0: it pops at every beat. |
| `arp_h9_siege_alarm_msg` | `SIEGE ENABLED|{town}` | the banner's rows ({town}: one row for each town in siege) |
| `arp_h9_siege_alarm_rgb` | `0 170 255` | the colour of the banner's message rows (blue) |
| `arp_h9_siege_alarm_scope` | `0` | 0: every player hears the siren; 1: only the players inside a town in siege. |
| `arp_h9_siege_alarm_town_rgb` | `255 255 255` | the colour of its town rows (white) |
| `arp_h9_siege_alarm_vol` | `0.3` | The siren's volume, 0.0 to 1.0. |
| `arp_h9_siege_bots` | `0` | 1: the roam citizens (tsrp_roambots) take up arms for the attacker and the holder of a town in siege, half each, and are put down after; needs team play and citizens out. |
| `arp_h9_siege_places` | `0` | 1: the bots of both sides of a siege are in the town in siege, at the places of the map's siege_spots.ini (docs\ARP_SIEGE.txt, section 16). |

#### ARP_SiegeClaim

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_SiegeClaim.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_claim` | `0` | The claim console of each town (ARP_SiegeClaim; docs\APOLLO_RP.txt, section 10): at the claim line of each [town] of the map's siege.ini, an invisible NPC, the Uplink device under a glow shell and an orange ring; a player whose ... |
| `arp_h9_claim_secs` | `30` | The seconds E is held on a claim console to claim its town, 5 to 600, read when a hold begins. |

#### ARP_SiegeDoors

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_SiegeDoors.sma`. Config: `arp.cfg`. 10 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_cops_pro` | `o` | The Proletarians' cop letters (the eight Labor Protection jobs of h9_tsrp_hive hold o). |
| `arp_h9_doors_autoclose` | `0` | The doors of the towns' state property (the buildings a siege claims, the Lord Minister's rooms too) and siege.ini's autoclose doors shut this many seconds after they came to rest open, unless somebody stands in them. |
| `arp_h9_holder_doors` | `0` | 1: the cop doors follow the faction that holds the town (its cop letters, its head letters, the town's claimant); under the Ministry ARP's own test decides. |
| `arp_h9_holder_hire` | `0` | 1: the claimant of a town the Proletarians hold may offer and take back the jobs of arp_h9_cops_pro while he is on team 3. |
| `arp_h9_holder_hud` | `0` | 1: "Held by: &lt;faction&gt;" (and " (siege)") on the HUD under the Location line. |
| `arp_h9_holder_names` | `0` | 1: the plaques of the cop properties and the two Xenon clerks name the faction that holds the town (siege.ini's [faction] and [names]). |
| `arp_h9_holder_recruit` | `0` | 1: a town's recruiting offices (siege.ini's [names] recruiter rows) recruit for the faction that holds the town: its name, its model and its job (siege.ini's [faction] recruit); under the Proletarians or a player-made faction ... |
| `arp_h9_siege_doors` | `0` | The doors of the towns' cop properties in a siege and under each holder (ARP_SiegeDoors; docs\APOLLO_RP.txt, section 10). |
| `arp_h9_siege_doors_close` | `0` | 1: when a siege ends, the doors of the town it left open are shut (used once, at once and 3 s and 6 s later). |
| `arp_h9_siege_doors_scope` | `0` | 0: a siege opens the doors of its own town; 1: a siege of any town opens them in every town. |

#### ARP_TalkArea

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_TalkArea.sma`. Config: `arp.cfg`. 15 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_advert` | `60` | The interval between advertisements (0 to disable) |
| `arp_capscom` | `1` | 1: COM messages are written in capitals; 0: as typed |
| `arp_chat_color` | `0` | registered by Apollo RP and read by nothing: it has no effect |
| `arp_cnn` | `120` | The interval between CNN messages (0 to disable) |
| `arp_h9_ooc_cooldown` | `0` | H9: seconds between two OOC messages of one player; one sent sooner is refused with a notice of the time left (ARP_TalkArea). |
| `arp_message_log` | `0` | Whether or not to log chats |
| `arp_message_lol` | `0` | 1, with arp_printmode 2: lol, rofl and the like become haha |
| `arp_message_range` | `1.0` | how far speech carries, times the usual; the main OOC chat has no range |
| `arp_ooc` | `2` | Whether or not OOC (i.e. (( talking like this to everyone )) ) is allowed 1 - Normal OOC (shows in chat section) 2 - HUD OOC (uses HUD 3 to separate OOC and normal chat): the box on the right of the screen, with the ... |
| `arp_ooc_hudtitle` | `[ARP OOC]` | OOC HUD title, appears above all OOC chats if arp_ooc is set to 2 |
| `arp_ooc_refresh` | `3.0` | How often the OOC HUD should refresh in seconds A refresh removes a single line of text |
| `arp_ooc_username` | `1` | 1: out of character chat (/ooc, team chat, //) says who is behind the character: "Character (username)", the name of his havoc9.org account, or without one the name he joined with. |
| `arp_printconsole` | `1` | Whether or not messages should be printed to the console (OOC and IC) |
| `arp_printmode` | `1` | the chat: 0 none of the standard lines, 1 "Hawk: text", 2 "Hawk says, text" |
| `arp_voice` | `1` | Voice talkarea Limits voice chat to the same range as normal speech |

#### ARP_TS

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_TS.sma`. Config: `arp.cfg`. 5 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_adventure_guns` | `0` | For arp_h9_gear 0. |
| `arp_h9_adventure_teams` | `0` | 1: the teams of roleplay maps play on adventure maps too: the Republic, the Insurrection, the Proletarians and the player-made factions, friendly fire included, with their bounties. |
| `arp_h9_attach_got` | (empty) | the answer to arp_h9_attach_pay for h9_attachments, not a setting: free, ok &lt;price&gt;, short or paid |
| `arp_h9_attach_price` | `0` | The price of an attachment (ARP_TS). |
| `arp_h9_team_inplay` | `0` | a living player's move keeps him in play |

#### ARP_Uniforms

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_Uniforms.sma`. Config: `arp.cfg`. 21 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_oxygen` | `0` | 1: a worn suit uses its air on a vacuum map, shown in the OXYGEN panel; with none left he chokes. |
| `arp_h9_oxygen_fill` | `100` | minutes a full suit's air lasts on a vacuum map; the percent one Oxygen Tank fills; the Dock Master's price of a tank |
| `arp_h9_oxygen_minutes` | `30` | minutes a full suit's air lasts on a vacuum map; the percent one Oxygen Tank fills; the Dock Master's price of a tank |
| `arp_h9_oxygen_tank_price` | `2500` | minutes a full suit's air lasts on a vacuum map; the percent one Oxygen Tank fills; the Dock Master's price of a tank |
| `arp_h9_softsuit_price` | `10000` | the Dock Master's price of a softsuit, the cheaper space suit with the smaller air store |
| `arp_h9_softsuit_store` | `50` | the size of a softsuit's air store as a percent of the Space Suit's (1 to 100) |
| `arp_h9_softsuit_use` | `2.0` | how fast a softsuit uses its air against the Space Suit (0.1 to 10; 2 is twice as fast). |
| `arp_h9_spacesuit` | `0` | Space suits and the vacuum (ARP_Uniforms, docs\ARP_UNIFORMS.txt, 12). |
| `arp_h9_spacesuit_price` | `25000` | the Dock Master's price of a space suit |
| `arp_h9_uniform_sounds` | `0` | 1: a uniform is heard going on and coming off (a rustle and a buckle, an unzip; sound/h9/uniform_on.wav, uniform_off.wav). |
| `arp_h9_uniforms` | `0` | 1 live, within a second |
| `arp_h9_uniforms_custom` | `0` | 1: custom clothing (the item of that name in uniforms.ini, sold by the hive's general stores): using it asks for a model's name, and that model is put on whatever the wearer's faction, as a uniform that comes off like the others. |
| `arp_h9_uniforms_custom_block` | (empty) | more models custom clothing may not put on: names (folders of models/player) split by ";". |
| `arp_h9_uniforms_disguise` | `0` | 1 live, within a second |
| `arp_h9_uniforms_hide` | `1` | 1: a disguise also hides who wears it: people see the uniform's cover name and faction, and no job, until he hurts somebody, is searched or dies. |
| `arp_h9_vacuum_damage` | `5` | the vacuum: the damage of each breath he does not get, and the seconds between them (at least 1) |
| `arp_h9_vacuum_every` | `2` | the vacuum: the damage of each breath he does not get, and the seconds between them (at least 1) |
| `arp_h9_vacuum_force` | `0` | 1: this map is a vacuum map whatever its name (a test). |
| `arp_h9_vacuum_gravity` | `1` | out of the air on a vacuum map (not in a room with air, a ship or a mech): this times the gravity for every living player, bots as well. |
| `arp_h9_vacuum_prefix` | `adv_space_` | a map whose name begins with this is a vacuum map. |
| `arp_h9_vacuum_sounds` | `0` | 1: a choking player gasps (player/breathe2.wav, player/pain1-3.wav; read at map load for the precache). |

#### ARP_Zones

`H9ApolloRP/base/addons/amxmodx/scripting/ARP_Zones.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_h9_zonefix` | `1` | 1 zones: map change; touch: live |

### Apollo RP extras

#### ARP_AdvancedArmor

`H9ApolloRP/extra/ARP_AdvancedArmor/addons/amxmodx/scripting/ARP_AdvancedArmor.sma`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_kevlar_penetration` | `0.5` | the part of the damage to head, chest and stomach that gets through an Assault Suit (0.5 is half) |
| `arp_power_penetration` | `0.1` | the part of all damage that gets through Power Armor (0.1 is a tenth) |

#### ARP_Blueprints

`H9ApolloRP/extra/ARP_Blueprints/addons/amxmodx/scripting/ARP_Blueprints.sma`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_blueprint_copy_factor` | `5.0` | how long copying a blueprint takes: the item's own time to make, times this |
| `arp_blueprint_invent_factor` | `20.0` | how long inventing a blueprint takes: the item's own time to make, times this |

#### ARP_Combat

`H9ApolloRP/extra/ARP_Combat/addons/amxmodx/scripting/ARP_Combat.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_regen_time` | `2` | seconds in which a living player below 100 health gets one point back; under 0.1 stops it until the next map |

#### ARP_DeathFix

`H9ApolloRP/extra/ARP_DeathFix/addons/amxmodx/scripting/ARP_DeathFix.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_respawn_time` | `10.0` | seconds a dead player waits before he can come back (ARP_CS: before he is brought back) |

#### ARP_DMGuard

`H9ApolloRP/extra/ARP_DMGuard/addons/amxmodx/scripting/ARP_DMGuard.sma`. 4 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_dm_bantime` | `0` | what happens at a warn level of 100: -1 a kick, 0 a ban for good, more a ban of that many minutes |
| `arp_dm_increase` | `34` | how much the warn level of a killer goes up when his victim says it was deathmatching; at 100 he is thrown out |
| `arp_dm_lower` | `10` | how much every warn level falls each arp_dm_lower_interval |
| `arp_dm_lower_interval` | `5` | seconds between two falls of the warn levels |

#### ARP_HawksList

`H9ApolloRP/extra/ARP_HawksList/addons/amxmodx/scripting/ARP_HawksList.sma`. Config: `arp.cfg`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_hawkslist_keep` | `172800` | seconds an advertisement stays on Hawk's List (172800 is two days) |
| `arp_save_interval` | `30` | How often all data is saved in seconds - use 0 to disable saving (not recommended, it will not lag the server due to the way it is done) |

#### ARP_HoverBoots

`H9ApolloRP/extra/ARP_HoverBoots/addons/amxmodx/scripting/ARP_HoverBoots.sma`. 5 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_hover_flymode` | `1` | 1: the hover boots fly; 0: they do nothing |
| `arp_hover_flyspeed` | `500` | how fast the hover boots fly, units a second |
| `arp_hover_flytrailbrightness` | `255` | how bright the trail of the hover boots is (0 to 255) |
| `arp_hover_flytrails` | `1` | 1: a white trail behind who flies with the hover boots; 0: none |
| `arp_hover_grav` | `0.001` | the gravity of who flies with the hover boots, as a part of the normal one |

#### ARP_RestrictModels

`H9ApolloRP/extra/ARP_RestrictModels/addons/amxmodx/scripting/ARP_RestrictModels.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_model_punish` | `60` | what a player with a model known to crash games gets: -1 a kick, 0 a ban for good, more a ban of that many minutes |

#### ARP_Spy

`H9ApolloRP/extra/ARP_Spy/addons/amxmodx/scripting/ARP_Spy.sma`. Config: `arp.cfg`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_message_range` | `1.0` | how far speech carries, times the usual; the main OOC chat has no range |

#### ARP_StockMod

`H9ApolloRP/extra/ARP_StockMod/addons/amxmodx/scripting/ARP_StockMod.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_stock_updatetime` | `300` | seconds between two updates of the stock prices |

#### ARP_Casino

`H9ApolloRP/extra/ARP_Casino/scripting/ARP_Casino.sma`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_casino_npc_angle` | `0` | which way the casino's NPC faces, in degrees |
| `arp_casino_npc_model` | `models/mecklenburg/chef.mdl` | the model file of the casino's NPC |
| `arp_casino_npc_origin` | `0 0 0` | where the casino's NPC stands, x y z; an x of 0 places none |

#### ARP_InGameApp

`H9ApolloRP/extra/ARP_InGameApp/scripting/ARP_InGameApp.sma`. 1 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_application_interval` | `180` | seconds between two chat lines that tell players without a job of /apply |

#### ARP_MedicalTools

`H9ApolloRP/extra/ARP_MedicalTools/scripting/ARP_MedicalTools.sma`. 6 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_medical_bleeddamage` | `10` | a hit of at least this much damage makes a player bleed |
| `arp_medical_bleedout` | `0` | 1: bleeding and pain can kill; 0: bleeding stops at 1 health |
| `arp_medical_breakdamage` | `25` | a hit of more than this much damage breaks or cripples what it hits |
| `arp_medical_hitspeed` | `220` | the running speed of a player with hurt legs or under 10 health |
| `arp_medical_maxpain` | `200` | the most pain a player can be in; beyond it he dies, with arp_medical_bleedout 1 |
| `arp_medical_painheal` | `50` | how much pain a dose of morphine takes away |

#### ARP_MultiCharacter

`H9ApolloRP/extra/ARP_MultiCharacter/scripting/ARP_MultiCharacter.sma`. 2 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_character_enforcename` | `0` | 1: a player's name in the game must be his character's; 0: any name |
| `arp_character_max` | `5` | the most characters a player can have; 0: no limit |

#### ARP_MurderMod

`H9ApolloRP/extra/ARP_MurderMod/scripting/ARP_MurderMod.sma`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_murder_deathmsg` | `1` | 1: the kill messages at the top of the screen are hidden; 0: they show |
| `arp_murder_showattacker` | `1` | 1: looking at a body names the killer as well as the victim; 0: the victim only |
| `arp_murder_time` | `60.0` | seconds a body lies there |

#### ARP_RadioMod

`H9ApolloRP/extra/ARP_RadioMod/scripting/ARP_RadioMod.sma`. Config: `arp.cfg`. 4 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `arp_capscom` | `1` | 1: COM messages are written in capitals; 0: as typed |
| `arp_message_lol` | `0` | 1, with arp_printmode 2: lol, rofl and the like become haha |
| `arp_printmode` | `1` | the chat: 0 none of the standard lines, 1 "Hawk: text", 2 "Hawk says, text" |
| `arp_radio_channels` | `10` | how many channels the radio has |

## Part 4: msscript

The Metamod plugin that runs the adventure: its monsters, items and characters, and the mutants of the other modes. All of these are
server cvars: set them in `server.cfg`. The `ms_` ones are Master Sword Classic's own, which its scripts look for.

| Cvar | Default | What it does | In |
|---|---|---|---|
| `arp_h9_ctx_live` | `0` | 1 while ARP_H9Ctx runs on the map and can take the use key of msscript's NPCs: msscript sets 0 as every map loads, ARP_H9Ctx 1 as it starts and 0 when it is paused (a map where Apollo RP stands down). | `msscript/src/plugin/guards.cpp` |
| `ms_allowdev` | `0` | Classic's, for its scripts; msscript's own code does not read it | `msscript/src/host/host.cpp` |
| `ms_central_enabled` | `0` | Classic's central server, which msscript has none of: leave it at 0 | `msscript/src/host/host.cpp` |
| `ms_debug_mem` | `0` | a test tool: above 0, the memory manager prints its count of allocations every that many seconds | `msscript/src/host/host.cpp` |
| `ms_dev_mode` | `0` | Classic's, for its scripts; msscript's own code does not read it | `msscript/src/host/host.cpp` |
| `ms_devlog` | `0` | Classic's, for its scripts; msscript's own code does not read it | `msscript/src/host/host.cpp` |
| `ms_dynamicnpc` | (empty) | the monster scripts loaded as a map starts, ; between them; empty: the adventure's five and the mutants | `msscript/src/host/host.cpp` |
| `ms_fake_hp` | `0` | a test tool: above 0, the players' total health that Classic's scripts scale by is this number | `msscript/src/host/host.cpp` |
| `ms_fake_players` | `0` | a test tool: above 0, the count of players that Classic's scripts scale by is this number | `msscript/src/host/host.cpp` |
| `ms_fxlimit` | `0` | Classic's, for its scripts; msscript's own code does not read it | `msscript/src/host/host.cpp` |
| `ms_hp_limit` | `0` | Classic's, for its scripts; msscript's own code does not read it | `msscript/src/host/host.cpp` |
| `ms_pklevel` | `0` | Classic's, for its scripts; msscript's own code does not read it | `msscript/src/host/host.cpp` |
| `ms_serverchar` | `1` | Classic's, for its scripts; msscript's own code does not read it | `msscript/src/host/host.cpp` |
| `ms_version` | `NOV2015a` | the version Classic's scripts check themselves against: do not change it | `msscript/src/host/host.cpp` |
| `msscript_body_hitbox` | `1` | a solid dead body's box over where its bones lie, low, with a margin: what a shot traces against is where it is seen | `msscript/src/plugin/chests.cpp` |
| `msscript_bodytime` | `150` | seconds the body of a dead monster lies there while something is left on it to take, at least 20 | `msscript/src/plugin/chests.cpp` |
| `msscript_boss_loot` | `1` | a strike boss's gear on an adventure map. | `msscript/src/plugin/pickups.cpp` |
| `msscript_botfight` | `1` | 1: RCBot's bots fight the monsters that fight players; 0: they leave them alone | `msscript/src/plugin/botfoes.cpp` |
| `msscript_central` | `0` | set by Apollo RP's plugin, not by hand: 1 while the characters are HAVOC 9's central ones | `msscript/src/plugin/central.cpp` |
| `msscript_central_got` | `0` | the answer to the msscript_central commands for Apollo RP's plugin, not a setting | `msscript/src/plugin/central.cpp` |
| `msscript_classes` | `0` | 1: a character of the adventure has a class (Heavy, Recon or Engineer); 0: plain characters only | `msscript/src/plugin/charwindow.cpp` |
| `msscript_cloak_unseen` | `1` | 1: a cloaked player is no target of monsters, mutants, faction soldiers, hunters or citizens; 0: they see him as anybody else | `msscript/src/plugin/cloaksight.cpp` |
| `msscript_difficulty` | `1.0` | how hard the adventure is: it multiplies the monsters' damage, health and number (0.1 to 5) | `msscript/src/plugin/difficulty.cpp` |
| `msscript_drop_draws` | `2` | a monster's rolled drop off an adventure map: the lowest grade of so many rolls; 1: the drop table's odds | `msscript/src/plugin/sheen.cpp` |
| `msscript_food` | `100` | how often food or water is found on an adventure map, in percent of the usual chance. | `msscript/src/plugin/pickups.cpp` |
| `msscript_found_tiers` | `60 28 9 3 0` | the weights of Worn, Sound, Fine, Prized and Singular for a gun picked up on a roleplay map and a bot's gun | `msscript/src/plugin/sheen.cpp` |
| `msscript_found_wear` | `3 12` | how worn a gun picked up on a roleplay map is, from and to: 0 as new, 15 broken | `msscript/src/plugin/equip.cpp` |
| `msscript_found_wear_draws` | `2` | the wear of a found gun is drawn so many times and the lowest kept; 1: every wear as likely | `msscript/src/plugin/sheen.cpp` |
| `msscript_fuel` | `100` | how often a killed monster has ship fuel on its body, in percent of the usual chance; 0: never | `msscript/src/plugin/pickups.cpp` |
| `msscript_gear` | `1` | 1: one inventory and one wallet with Apollo RP, where arp_h9_gear is 1 too; 0: the adventure keeps its own | `msscript/src/plugin/gearshare.cpp` |
| `msscript_gear_got` | (empty) | the answer to the msscript_gear commands for Apollo RP's plugin, not a setting | `msscript/src/plugin/gearshare.cpp` |
| `msscript_grenades` | `100` | how often a killed monster has M61 Grenades on its body, in percent of the usual chance; 0: never | `msscript/src/plugin/pickups.cpp` |
| `msscript_hostiles` | `0` | set by msscript, not by hand: how many monsters that fight players are alive | `msscript/src/plugin/botfoes.cpp` |
| `msscript_implant_anywhere` | `0` | 1, a player installs and removes implants anywhere, with no doctor (for tests). | `msscript/src/plugin/implants.cpp` |
| `msscript_implant_got` | (empty) | the answer of msscript_implant_open | `msscript/src/plugin/implants.cpp` |
| `msscript_implant_rp_actives` | `0` | 1, active implants (ms_implant use) work on roleplay maps too. | `msscript/src/plugin/implants.cpp` |
| `msscript_kit_guns` | `0` | 1: a new character's kit has its guns too (classes.cpp); 0: what is no gun, the knife | `msscript/src/plugin/equip.cpp` |
| `msscript_knockaway` | `2` | the chance in percent that a mutant's blow knocks the weapon out of a player's hands; 0: never | `msscript/src/plugin/knockaway.cpp` |
| `msscript_knockaway_gap` | `60` | seconds in which a mutant's blow takes a player's weapon once at most | `msscript/src/plugin/knockaway.cpp` |
| `msscript_leavetime` | `30` | seconds a player stands still before his character is saved and leaves the world; 0: at once | `msscript/src/plugin/charwindow.cpp` |
| `msscript_martial` | `1` | 1: on adventure maps a character's Martial Arts level unlocks the moves of the bare hands; 0: every move from the start | `msscript/src/plugin/martial.cpp` |
| `msscript_mode` | `auto` | which of msscript's modes a map plays: auto (by the map's name), adventure, rp, survival or off | `msscript/src/host/host.cpp` |
| `msscript_monsters_alive` | (empty) | a cvar: "tag:count;tag:count", the living ones not sent off, once a second, the tags in the order | `msscript/src/plugin/place.cpp` |
| `msscript_mutants` | `3` | how many mutants may be alive at once on roleplay maps and in the match modes (0 to 16); 0: none | `msscript/src/plugin/lurkers.cpp` |
| `msscript_mutants_all` | `1` | 1: mutants in every game mode; 0: on roleplay maps only (read as a map starts) | `msscript/src/plugin/lurkers.cpp` |
| `msscript_mutants_every` | `240` | seconds between two mutants, on average | `msscript/src/plugin/lurkers.cpp` |
| `msscript_mutants_log` | `0` | 0/1/2 (default 0) to the server's console: 1, each one that comes (what, where, for whom), dies (by whom) | `msscript/src/plugin/lurkers.cpp` |
| `msscript_mutants_match` | `6` | &lt;n&gt; a match: how many may be alive at once, 0 to 32 (default 6) | `msscript/src/plugin/lurkers.cpp` |
| `msscript_mutants_match_every` | `20` | &lt;s&gt; a match: the seconds between two of them, on average (default 20) | `msscript/src/plugin/lurkers.cpp` |
| `msscript_mutants_not` | `ts_` | &lt;words&gt; (default "ts_") none on a map whose name begins with one of these words, divided by spaces; | `msscript/src/plugin/lurkers.cpp` |
| `msscript_mutants_spot` | `1` | how many of the mutants alive may have come at the same spot; 0: no limit | `msscript/src/plugin/lurkers.cpp` |
| `msscript_mutants_strong` | `0` | that percent of them are of the strongest kinds; h9_mw_asteroid sets 50 | `msscript/src/plugin/lurkers.cpp` |
| `msscript_noclip_hide` | `1` | 1: nobody sees or hits a living player in noclip, and monsters and bots leave him alone; 0: he is seen as ever | `msscript/src/plugin/place.cpp` |
| `msscript_patrols_alive` | (empty) | The towns' patrols of soldiers that stand now, for Apollo RP's guards (ARP_H9Guards) to read. | `msscript/src/plugin/guards.cpp` |
| `msscript_probe_bots` | `0` | a test tool: 1, bots count as the adventure's players (leave it at 0 in play) | `msscript/src/plugin/monprobe.cpp` |
| `msscript_sandevistan_players` | `1` | the players the Sandevistan slows, 1 those of another team in a team game and nobody in a free-for-all, 2 every other player, 0 none. | `msscript/src/plugin/sandevistan.cpp` |
| `msscript_sheen` | `1` | the H9 games are told the grade and wear of the weapon in each player's hands, for its rarity sheen; 0: none | `msscript/src/plugin/sheen.cpp` |
| `msscript_skill_got` | `0` | the answer to msscript_skill for Apollo RP's plugin, not a setting | `msscript/src/plugin/skillset.cpp` |
| `msscript_slowmonsters` | `1` | 1: a player's slow motion slows the monsters he sees too; 0: they keep their speed | `msscript/src/host/host.cpp` |
| `msscript_soldier_disarm` | `35` | percent of the near blows of bare hands or a blade that knock its weapon away | `msscript/src/plugin/guards.cpp` |
| `msscript_soldier_melee` | `25` | the melee weapon after the guns (TS's number: 25 the knife, 34 the katana); 0: the fists | `msscript/src/plugin/guards.cpp` |
| `msscript_soldier_wars` | `0` | 1, msscript's soldiers of two sides at war fight each other on any map (two sides are at war once arp_h9_guard_foes lists, for one, somebody of the other's team). | `msscript/src/plugin/guards.cpp` |
| `msscript_soldiers_alive` | (empty) | a cvar: "side:count;side:count", the living ones, once a second | `msscript/src/plugin/guards.cpp` |
| `msscript_soundlog` | `0` | a test tool: 1, every sound a script starts or stops is said on the console | `msscript/src/host/host.cpp` |
| `msscript_soundreach` | `1` | how far monsters are heard, times the normal reach; 0: as their scripts have it | `msscript/src/host/host.cpp` |
| `msscript_soundwalls` | `0.35` | the part of that way a monster's sound goes through a wall or floor; 1: walls stop nothing, 0: nothing is heard through them | `msscript/src/host/host.cpp` |
| `msscript_stepreach` | `1` | times how far their steps alone are heard (250 units, a big one's 400); 0: no steps at all | `msscript/src/host/host.cpp` |
| `msscript_stories` | `1` | (1): 0 and there is no such NPC and no quest; 1 and they are back, both at once. | `msscript/src/plugin/quests.cpp` |
| `msscript_travel` | `1` | 1 0: no exit does anything, and none shows | `msscript/src/plugin/travel.cpp` |
| `msscript_travel_glow` | `1` | 1 0: exits do not show | `msscript/src/plugin/travel.cpp` |
| `msscript_travel_notice` | `5` | 5 seconds between the yes and the change of the map | `msscript/src/plugin/travel.cpp` |
| `msscript_travel_share` | `60` | 60 percent of the votes that have to be yes | `msscript/src/plugin/travel.cpp` |
| `msscript_travel_vote` | `20` | 20 seconds to vote | `msscript/src/plugin/travel.cpp` |
| `msscript_travel_wait` | `30` | 30 seconds before an exit asks again after a no | `msscript/src/plugin/travel.cpp` |
| `msscript_uniform_got` | (empty) | ARP_Uniforms' answer to arp_h9_uniform_of (UniformOf) | `msscript/src/plugin/charwindow.cpp` |
| `msscript_wear` | `100` | how many full clips a gun fires from new to broken; 0: nothing wears (only with the inventory shared with Apollo RP) | `msscript/src/plugin/equip.cpp` |
| `st_soldier_aside` | `1` | soldiers in one another's way step aside; 0: they walk as before | `msscript/src/plugin/guards.cpp` |
| `st_soldier_crowd` | `-1` | so many shoot at one person their best, the rest half as well; 0 all (-1: skill's) | `msscript/src/plugin/guards.cpp` |
| `st_soldier_damage` | `-1` | times arp_h9_guard_damage, on a person (-1: the skill's) | `msscript/src/plugin/guards.cpp` |
| `st_soldier_far` | `-1` | and at 1600 units (-1: the skill's) | `msscript/src/plugin/guards.cpp` |
| `st_soldier_near` | `-1` | percent of their rounds that hit a person within 300 units (-1: the skill's) | `msscript/src/plugin/guards.cpp` |
| `st_soldier_react` | `-1` | seconds from seeing a person to the first round, up to 0.4 more (-1: the skill's) | `msscript/src/plugin/guards.cpp` |
| `st_soldier_skill` | `1` | how well msscript's soldiers shoot at people on a Strategy map: 1 easy, 2 the middle, 3 as in Apollo RP (STRATEGY 14.8) | `msscript/src/plugin/guards.cpp` |
| `st_soldier_steady` | `-1` | seconds until a soldier aims its best (-1: the skill's) | `msscript/src/plugin/guards.cpp` |

## Part 5: the bots

RCBot with H9's changes (`rcbot-patch/`): the cvars those changes add. All of them are server cvars; the `rcbot_st_` ones count on Strategy's maps.

| Cvar | Default | What it does |
|---|---|---|
| `rcbot_bursts` | `1` | 1: from 768 units on bots fire automatics in short bursts, by how much each gun kicks; 0: they hold the trigger (rcbot_mm.dll) |
| `rcbot_dodge_grenades` | `1` | 1: bots on foot run from a live grenade near them, behind something if they can; not when ordered to hold; 0: they do not (rcbot_mm.dll) |
| `rcbot_kit_only` | `0` | 1: rcbot makes a bot no guns of its own choice, it carries its class's kit only. |
| `rcbot_st_aim` | `1` | 1: on Strategy's maps bots fire once their aim is on the target, and lead a moving one; 0: as soon as they see it |
| `rcbot_st_aim_error` | `0.5` | degrees a bot's hand is off a man on Strategy's maps when it first sees him; less the longer it does (rcbot_mm.dll) |
| `rcbot_st_air` | `1` | 1: bots in a Helicopter or Gunship fire their seat's gun; 0: they only ride (rcbot_mm.dll) |
| `rcbot_st_apart` | `1` | 1: the bots who follow one player keep 120 units off each other and him in a fight; 0: they bunch up (rcbot_mm.dll) |
| `rcbot_st_cover` | `1` | 1: bots behind something low kneel to load, when hit and between bursts (rcbot_mm.dll); 0: they do not |
| `rcbot_st_detour` | `1` | 1: on Strategy's maps bots walk round buildings and parked vehicles that stand in their way; 0: straight on, as before (rcbot_mm.dll) |
| `rcbot_st_follow_log` | `0` | seconds between two lines in the server's log about a bot more than 1200 units from the player it follows; 0: none (rcbot_mm.dll) |
| `rcbot_st_frags` | `0` | 1: bots throw the frags of their kit on Strategy maps (rcbot_mm.dll) |
| `rcbot_st_gunners` | `1` | 1: bot gunners of tanks, APCs, trucks and buggies lead what moves and hold fire with their own side in the line; 0: they fire at the target's middle, as before |
| `rcbot_st_halt` | `1` | 1: on Strategy's maps a bot with a gun and a man in its sights 450 units off or more stands for up to 2.4 seconds to fire, then goes on; 0: it fires as it runs |
| `rcbot_st_march` | `1` | 1: on Strategy's maps, with st_move 1, bots sprint with nobody near, crouch to fire from 600 units off and lie down where they are posted; 0: they run and stand. |
| `rcbot_st_rockets` | `1` | 1: bots on foot use the rocket launcher against vehicles and buildings, and st_antiveh gives it to them (rcbot_mm.dll) |
| `rcbot_st_sight` | `1` | 1: on Strategy maps a bot that stands keeps for 3 to 5 seconds what it saw of things and of its own people that stand too: less work a frame. |
| `rcbot_st_suppress` | `1` | 1: bots fire bursts where an enemy just went out of their sight, with others of their side near (rcbot_mm.dll); 0: they do not |
| `rcbot_st_wptfree` | `1` | 1: bots leave out waypoints that a building or a parked vehicle stands on (rcbot_mm.dll) |

