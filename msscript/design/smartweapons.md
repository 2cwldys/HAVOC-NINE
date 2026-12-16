# Smart weapons and the Smart Link (research SW0, 2026-12-13)

What the later tasks (SW1 to SW4) and the owner need for two new guns that work with a "Smart Link" arm implant: while
aiming, enemies in a cone lock one by one (about 0.3 s each, up to 3); a shot that would miss is bent on the server to a
locked target with less damage; the client draws curved tracers and lock brackets. Without the implant they are plain
guns. Sold at an Apollo RP salesman in the Hive and carried into the adventure like any gear.

Line numbers are of the `implants` branch as it stood on 2026-12-13. Paths are from the repository root.

## 1. How H9 adds a weapon of its own

### What H9 already did four times

TS 3.0's roster is fixed at ids 0 to 37 (38 unused). H9 added its own ids after it, in reTS's shared weapon table:

- `reTS/dlls/ts_weapon_info.h:66-70`: `TSW_PPSH41 = 39`, `TSW_LASERRIFLE = 40`, `TSW_MECHROCKET = 41`, `TSW_MG42 = 42`,
  `TSW_COUNT = 43`. `:122` `TS_IsCustomWeapon(t)` is the range from 39, so any new id is behind the server cvar
  `h9_customweapons` at once (`reTS/dlls/game.cpp:60`, `:100`; `ts_player.cpp:587` refuses a pickup with it 0).
- `reTS/dlls/ts_weapon_info.cpp:941-978` (PPSh-41), `:980-1018` (laser rifle), `:1020-1106` (Mech rocket),
  `:1108-1157` (MG42): each row starts as a **donor's whole row** (`p = g_weaponInfo[TSW_AK47];`) and then sets its own
  name, models (`models/h9/v_*.mdl`, `p_`, `w_`), sound, shell, clip, rate, fire modes, caliber, slot cost, price,
  attachments, `iAkimboType -1`, `iSingleType` itself, and `SetSpartaWeapon(id, spread, kick, recoil, damage)`.
- The models are **the donor's own models with the gun meshes swapped**: the hands, the skeleton, every sequence, the
  anim blocks, the gunbash and the events stay the donor's (comment at `ts_weapon_info.cpp:941-946`;
  `export-weapons/laserrifle/build/v2-models.mjs:1-4`, which uses SMAK's `putRigid` to put rigid gun pieces on the
  donor's bones). Only the Mech rocket has its own sequence list, so its anim block is written by hand (`:1078-1097`).

**The process is written down and checked**: `docs/ADDING_A_WEAPON.txt` (191 lines) lists every layer in order, and
`python tools/weapon_tables_check.py` fails on any table or bound that does not know every id and caliber. Its
sections, in short (file:line of that doc):

| Step | Files (ADDING_A_WEAPON.txt) |
|---|---|
| 1 id, caliber (:14-27) | `ts_weapon_info.h` enum; a new caliber touches about 15 tables (`TS_NUM_CALIBERS` 17 now) |
| 2 row (:30-43) | `ts_weapon_info.cpp` row after the MG42's; `game.cpp` a presence cvar `h9_<name>` |
| 3 game tables (:46-59) | `ts_gun.cpp` `g_iWeaponPriority` (:211), `s_drawSeq` (:605); `ts_weapons.cpp` precache; `TS_util.cpp` sounds |
| 4 client (:62-75) | `ev_ts.cpp` `s_fireSound`/`s_fireSilSound` (:55-96); `ts_buymenu.cpp` `s_weapons` (:54, PPSh row :91); `ts_weaponbar.cpp` column, row, sprite name (:42-84); `h9_ownweapons.cpp` size + FNV of the v_ model (:39-80); `view.cpp` `V_FindWeaponByWeaponModel` |
| 5 TSX (:78-91) | `AMXMODX/modules/ts/tsx/CMisc.h` (`TSWEAPON_KUNGFU_STATS` 43 now, `TSMAX_WEAPONS`), `Utils.cpp`, `NBase.cpp`, `moduleconfig.cpp`, both `tsconst.inc` |
| 6 plugins (:94-106) | `src/ts_matchmode.sma` (presence test, stand-in, `TSM_LR_*` tables, `g_hand_files`/`TSM_HANDS` :467) |
| 7 Apollo RP (:109-122) | `ApolloRP_TS.inc:7` `TS_MAX_WEAPONS`; `ARP_TS.sma` `TSWeaponNames` (:306-349), `g_GunStats`, `g_WeaponAmmo`, `g_AmmoTypes`; `ARP_NPCs.sma` `MAX_WEAPONS`, `g_WeaponAmmo` (:48-51); npcs.ini; the inventory picture (`modelling/arpicons`) |
| 8 assets (:125-135) | a folder `export-weapons/<name>/` with README and deterministic `build/`; SMAK `check --engine xash`, `strip --view first`, `motion`; `models/h9/`, `sprites/weapons/<name>.spr`, `sound/h9/<name>/`; hands copies `node modelling/team-hands.mjs --only v_<name>` |
| 9-12 gate, docs, builds, game test (:138-171) | `h9_customweapons 0` tested too; COMMANDS.txt, CVARS.md, DEVIATIONS.md, WEAPON_DAMAGES.txt; mp.dll + client.dll + TSX + build.bat under the heavy-job lock |

msscript's side (not in that doc, add it to it): `msscript/src/plugin/equip.cpp:75` `#define TSW_COUNT 43`, `:82-87`
`s_Caliber`, `:90-95` `s_GearItem` (TS weapon id to gear script: ARP's item of that weapon becomes this item on an
adventure), `:126-140` `MSEquip_Builtin`, `:149-155` `s_ViewModel`; and a `msscript/scripts/items/gun_<name>.script`
(`TS_WEAPON <id>`, `GUN_CLASS`, `GUN_ELEMENT`, `MODEL_WORLD`, `ROLL_*`: `gun_ppsh41.script`, constants explained in
`gun_ak47.script:1-12`).

### The two routes for two smart guns

**Route A: two new TS weapon ids, 43 and 44 (recommended).** `TSW_SMARTPISTOL = 43`, `TSW_SMARTSMG = 44`,
`TSW_COUNT = 45`, each a donor's row with its own models, sound, clip, rate and damage. Everything in the table above,
the msscript tables, and the TSX slot move (kung fu's stats slot goes from 43 to 45; rank data TSX keeps by slot moves:
say so in the release notes, ADDING_A_WEAPON.txt:81-83 and :180-182).

- Ammo: reuse a caliber (no caliber work): the pistol caliber 1 (9 mm, shared with Glock/Beretta/Uzi), the SMG
  caliber 7 (5.7 mm, the Five-seveN's and MP7's). A caliber of its own ("smart rounds") costs step 1's 15 tables.
- Fire rate, clip, damage, spread, kick: its own row. Sounds: its own `sound/h9/<name>/fire.wav` (stored 4x slow:
  `ev_ts.cpp:1288-1296` plays fire sounds at pitch 400) plus the donor's reload sounds from the model's events, or its
  own if the owner wants (event 5004 in the sequences).
- HUD icon: its own `sprites/weapons/<name>.spr` (128 x 48, type 2, additive: measured on ppsh41.spr, mp5k.spr) for the
  weapon bar and the buy menu; its own name in the kill feed.
- Akimbo: none (`iAkimboType -1`). The donors chosen below have no akimbo pair anyway.
- Apollo RP: two new item names in `TSWeaponNames` (index 43, 44), saved by name like every ARP item (`ARP_Core.sma:998`
  `INSERT ... '%s|%s'` authid|ItemName: a name must not change once players own it). On an adventure the item becomes
  the gear item named in `s_GearItem[43/44]` (`gun_smartpistol`, `gun_smartsmg`), saved as `<script>#<roll>-<state>`.
- The smart behaviour can be keyed on the id in reTS (`TS_IsSmartWeapon(t)`), on the server and in the client, with no
  model lookups.
- Bound and masks: msscript's `Bits()` (`equip.cpp:124`) and rets_api `BindWeapons` (`rets_api.h:156`, high mask for
  32..63) hold ids up to 63. Fine for 43 and 44.

**Route B: a re-skin of an existing id with an item and model of its own.** msscript already does this for blades:
`msscript/src/plugin/itemmodels.cpp:31-47` (the club, short sword and knife held as TS's katana/seal knife) and
`:119-134` `MSItemModels_Hold`, which every frame puts the item's own `pev->viewmodel`/`weaponmodel` on the player while
TS has the stand-in out. Extended to guns it would give, for example, a smart pistol held as the Glock-18. What it costs:

- It is the stand-in's weapon in every way the game library knows: clip, rate, damage, fire sound, HUD icon, kill
  feed name, buy menu, akimbo pairing (an MK23 or Five-seveN stand-in turns into the stock akimbo pair when a second
  one is picked up), the world model when dropped. Two items on one id cannot be held at once (TS holds one of an id),
  and `s_GearItem` (one item per id) and `MSEquip_ItemOf` would have to learn which item is in hand.
- Apollo RP's weapon items are per id (`TSWeaponNames`), so the smart gun could only be a gear item (`sell
  "gun_smartpistol#0 <price>"`, below), there only with `arp_h9_gear 1` and msscript loaded: not on a roleplay server
  without the adventure.
- The custom hands copies (`h9_customhands`, `models/matchmode/<set>/v_<file>`) would need their own copies of the
  smart model and the swap would fight `ts_matchmode`'s `fw_updateclientdata_post`.
- It saves nothing that matters: the redirect and the curved tracers need mp.dll and client.dll rebuilt anyway
  (section 3), so the reTS builds are paid on either route. Route B only skips the TSX and ARP table edits, and gets
  a weapon whose numbers and sound are another gun's.

**Conclusion: Route A.** It is H9's own documented process, done four times, checked by a tool, and the smart logic
needs reTS changes regardless. Two ids together cost about one id's work (the same files, two rows each).

Files Route A touches (SW1): `reTS/dlls/ts_weapon_info.{h,cpp}`, `game.cpp`, `ts_gun.cpp`, `ts_weapons.cpp`,
`TS_util.cpp`, `view.cpp`; `reTS/cl_dll/ev_ts.cpp` (sound tables only), `ts_buymenu.{h,cpp}`, `ts_weaponbar.cpp`,
`h9_ownweapons.cpp`; `AMXMODX/modules/ts/tsx/{CMisc.h,Utils.cpp,NBase.cpp,moduleconfig.cpp}`,
`AMXMODX/plugins/include/tsconst.inc` and `H9XASH/ts/addons/amxmodx/scripting/include/tsconst.inc`;
`src/ts_matchmode.sma` (+ .cfg, presets); `H9ApolloRP/base/addons/amxmodx/scripting/{include/ApolloRP_TS.inc,ARP_TS.sma,
ARP_NPCs.sma}`; `msscript/src/plugin/equip.cpp`, `msscript/scripts/items/gun_smartpistol.script`,
`gun_smartsmg.script`; `tools/weapon_tables_check.py` registry if it lists msscript (it does not today: add it);
docs (COMMANDS.txt, CVARS.md via the tool, DEVIATIONS.md, WEAPON_DAMAGES.txt, ADDING_A_WEAPON.txt's msscript note).

### Donors

| Gun | Donor (id) | Why | Its v_ sequences (measured, `smak info`) |
|---|---|---|---|
| Smart pistol | **Glock-18 (1)** | One-handed, no hold stance, no akimbo, no gunbash, the shortest sequence list; can be full-auto or semi | 0 idle 31f@30, 1 reload 40f@27 (events clipout @8, clipin @25, slideback @28), 2 draw 31f@30 (slideback @10), 3 shoot1 31f@30, 4 shoot2 31f@30, 5 shootempty 31f@30 |
| Smart pistol, alt. | Five-seveN (14) | Same simplicity, five sequences; has an akimbo pair in TS (not inherited by a new id) | 0 idle, 1 reload 45f@30, 2 draw 31f@50, 3 shoot 31f@40, 4 shootlast 31f@40 |
| Smart SMG | **MP7-PDW (19)** | Compact, one-handed grip in third person ("onehanded"), no stance, no gunbash, three shoot sequences | 0 idle 31f@30, 1 reload 81f@35 (clipout @19, clipin @42, slideback @60), 2 draw 31f@30, 3 shoot 21f@30, 4 shoot2 21f@30, 5 shoot3 21f@30 |
| Smart SMG, alt. | MP5K (7) | Two-handed, has a hold stance (right click: change/rechange, idleb, shoot1b/2b, reload2) | 11 sequences, reload 71f@30 |

The Glock-18's and MP7's anim blocks (`ts_weapon_info.cpp:798`, `:834`): [0] idle, [1] reload, [2] draw, [3..5] the
shoots, [6] the shot that empties the clip (Glock: shootempty 5; MP7: shoot 3), [7] empty idle = idle. The client
plays block [6] on the last round and [3 + RandomLong(0,2)] otherwise (`reTS/cl_dll/ev_ts.cpp:1228`). Avoid the UMP as a
donor: its arms rig is a different one (42 bones, `Dummy02`/`Dummy03` roots).

## 2. The model spec for the owner

### Route for the art: the gun on the donor's arms

The owner models **only the gun**. The hands, arms, skeleton and every animation come from the donor's v_ model, as
for the PPSh-41, laser rifle and MG42. A model from scratch (new arms and animations) is possible later (SMAK imports a
rigged FBX with animations, `SMAK/docs/IMPORT.md:105-115`, one bone per vertex), but it needs the TS arms rig rebuilt in
Blender first, and nothing in H9 has done that; keep it for a later, optional "own animations" pass.

No studiomdl: H9 builds its weapon models with SMAK (the repository's `SMAK/` submodule, v1.6.0), which reads and writes
`.mdl` directly. The build script of a worked example is `export-weapons/laserrifle/build/v2-models.mjs` (its paths name
`D:/Downloads/TSM/...`, the maintainer's other machine: the new scripts take their paths from arguments or the top of
the file).

### The view-model rig (shared by every standard TS v_ model)

Measured on v_glock18, v_mk23, v_fnh, v_mp5k, v_pdw, v_tmp, v_uzi and H9's v_ppsh41: 35 arm bones, then the gun's.

- `0 Bone45` root. Left arm: `1 Bone01` forearm, `2 Bone02` hand (named `manos`, the left hand, in v_tmp), fingers
  `Bone03..Bone21` (3 to 17). Right arm: `18 Bone23` forearm, `19 Bone24` hand (`manod` in v_tmp), fingers
  `Bone25..Bone43` (20 to 34).
- `35` the gun's root bone, child of the right hand (19): `pistolaz` on the Glock-18 (children `36 Bone46`, `37 Bone48`,
  `38 Bone50`: slide, magazine, trigger), `pdw` on the MP7 (`36 car` magazine, `37 ott` bolt, `38 Bone51`, `39 calc`
  stock, `40 sil` silencer). Italian names: car/caric = caricatore (magazine), ott = otturatore (bolt/slide), grill =
  grilletto (trigger), carrel = carrello (slide), cane (hammer).
- Arms mesh: 582 triangles on `arms256.bmp` (256 x 256) in every model. That texture **must keep its name**: the team
  hands (`modelling/team-hands.mjs:1-14`) and the client's generated hands (`reTS/cl_dll/h9_hands.cpp`) replace it in
  copies under `models/matchmode/<set>/h9/`.

**What the owner delivers for the v_ model:** the gun as separate objects, one per moving part, named for the donor's
bone it rides on (for the Glock-18: `frame` on `pistolaz`, `slide` on its slide bone, `mag` on its magazine bone,
`trigger`), posed where the donor's gun is at frame 0 of `idle`. SW4 makes a reference kit first (the donor's arms and
gun at idle frame 0 as an OBJ, each bone an empty) so the owner models over it in Blender at the right place and size.
A part over 2048 vertices is split into several pieces on the same bone (GoldSrc's limit a submodel; `putRigid` does
this, `v2-models.mjs:4`).

**Attachments** (the client reads them by index, on the v_ model):
- 0: the muzzle. The muzzle flash (`ev_ts.cpp:204-216`), the gun smoke (`:884-892`), a plasma bolt's start, and the
  shell: there is no shell attachment, a shell leaves from attachment 0 minus the aim times `iShellSetback`
  (`ev_ts.cpp:1120`; the Glock's setback is 6, the MP7's 13, `ts_weapon_info.cpp:891`, `:909`).
- 1: a point further forward along the barrel; 0 to 1 is the barrel's direction (the laser sight,
  `ts_attachments.cpp:234`, `:272`).
- 2, 3: the left gun of an akimbo pair: not used here, kept as the donor has them.
- The donors have four, collinear on the gun bone (Glock: 6, 12, 18, 24 units out along the barrel). SW4 moves 0 and 1
  to the new barrel's end; the owner only marks the muzzle point (an empty named `muzzle`).
- p_ models carry no attachments: another player's muzzle is the player model's own gun anchor
  (`reTS/cl_dll/ts_gunanchor.h:1-7`), so the p_ gun's barrel should lie where the donor's p_ barrel lies.

**Sequences:** the donor's, unchanged in number, order, frame count and fps (the code plays them by number;
`modelling/README.txt` rule 2: never reorder or remove). The owner makes no animation for route A. If he wants the
slide, magazine or bolt to move as the donor's do, the parts must sit on those bones (above). Also:
- No holster animation exists in TS: a switch plays kung fu's draw (`ts_gun.cpp:679-682`, `HolsterWeapon` `:632`).
- No stunt or kung fu sequences in a gun's v_ model: dives and stunts are the player model's (third person).
- Empty variant: the donor's `shootempty`/`shoot` at block [6]; no separate empty idle.
- Optional, only if the owner wants a smart-gun flourish: a new sequence appended after the last (`smak sequence-add`),
  e.g. a short "lock" twitch; it needs code to play it.

### The player-held p_ model

- 11 bones, the player skeleton's right arm chain: `Bip01`, `Bip01 Bacino`, `Bip01 Dorso`..`Dorso3`, `Bip01 Collo`,
  `Bip01 DX Clavicola`, `Bip01 DX Braccio superiore`, `Bip01 DX Avambraccio`, `Bip01 DX Mano` (p_glock18, p_mp5k,
  p_pdw, p_ppsh41 all alike). The gun is on `Bip01 DX Mano` at the donor's place (its box: p_glock18 x 22-32, z 57-64;
  p_pdw x 20-34, z 55-66). One sequence `idle`, 1 frame. SW4 builds it from the donor's p_ the same way.
- Third-person poses come from the player model by the row's anim extension: "onehanded" for both donors
  (`ts_weapon_info.cpp:363`, `:381`), so no p_ animation is needed.

### The world w_ model

- One bone `joint1`, one sequence `idle` 1 frame, lying flat on the floor at z = 0, centred (w_glock18: 10.7 x 7.8 x
  1.7 units; w_pdw 13.8 x 11.1 x 2.0; w_ppsh41 37.5 x 12 x 2.2). Usually the p_ mesh again (stock w_ and p_ have the same
  triangle count). It also makes the ARP inventory picture (`modelling/arpicons/weapons_h9.json`, ADDING_A_WEAPON.txt:117-120).

### Budgets (measured)

| Model | Stock TS guns | H9's guns | Suggested for the smart guns |
|---|---|---|---|
| v_ gun triangles (arms excluded) | Glock-18 714, Five-seveN 648, MK23 798, MP7 897, MP5K 949, UMP 1109, Uzi 762, TMP 556 | PPSh-41 2078, MG42 about 1760, laser rifle about 9500 (too heavy) | 1,200 to 2,000; at most about 2,500 |
| p_ / w_ triangles | Glock 118, MP7 384, MP5K 551 | PPSh 2078, MG42 1650 | 400 to 1,000 (a lighter copy of the v_ gun) |
| v_ textures | one 512 x 512 or two non-square (432 x 352, 400 x 304 ...) | 512 x 512 | one 512 x 512 for the gun (plus `arms256.bmp` kept) |
| p_ / w_ textures | 256 x 256 or less | 256 x 256 | 256 x 256 |

### Textures

- 8-bit indexed, at most 256 colours each (the .mdl holds a palette per texture). The owner can hand in PNG at the
  target size: SMAK cuts it to 256 colours (`indexed()`), but a picture painted with few colours survives better.
- Sizes: powers of two, 512 at most for a first-person gun, 256 for p_/w_ (`SMAK/docs/ENGINES.md:16-38`).
- Flags (`ENGINES.md:40-47`): fullbright 4 (works in Xash, which H9 is: the MG42's `mg42_glow.bmp` and the laser
  rifle's lens use it) for the smart sight's screen, LEDs and the lock lamp; additive 32 for a glow; masked 64 (hole
  colour at palette index 255); chrome 2. A glowing part goes on a texture of its own with that flag.
- Style: GoldSrc-like baked pixel paint (shading painted into the texture), not clean procedural noise.
- HD textures (`docs/HD_TEXTURES.txt`) are an optional later pass, not needed.

### Scale, origin, export

- Game units, 1 Blender unit = 1 game unit (about an inch; TS guns are drawn a little large). Model in the donor's
  place from the reference kit; do not move the origin.
- Export FBX or GLB, triangulated or not, one material per texture, textures beside it as PNG; Blender is +Z up, -Y
  forward by default, SMAK reads the file's axes (`smak import` reports them; `--up`).
- Where the files go: `export-weapons/smartpistol/` and `export-weapons/smartsmg/` (README, `build/`, `ts/` laid out as
  the game: `ts/models/h9/{v,p,w}_smartpistol.mdl`, `ts/sound/h9/smartpistol/`, `ts/sprites/weapons/smartpistol.spr`),
  shipped into `xash3d-h9-patches/overlay/ts` and `H9XASH/ts`. The source .blend/.fbx is kept out of git if large or
  licensed (as `export-weapons/laserrifle/SOURCE-NOT-INCLUDED.txt`).
- Checks before shipping (ADDING_A_WEAPON.txt:129-131): `smak check --engine xash`, `smak strip --view first --screen
  16:9` of every sequence, `smak motion`; look at the p_ in a hand and the w_ on the floor (the MG42 was held backwards,
  :186-187); then `h9_ownweapons.cpp`'s size and FNV-1a 64 of each v_ model.

### What the owner makes, as a list

1. Smart pistol: gun mesh in parts (frame, slide, magazine, trigger), one 512 texture, a fullbright part for the sight
   or lock lamp; a lighter copy for p_/w_ with one 256 texture.
2. Smart SMG: the same (frame/receiver, magazine, bolt, stock if it folds).
3. Optional: a fire sound for each (or SW4 makes them from arithmetic, as `export-weapons/laserrifle/build/make_sounds.py`).
4. Optional: the Smart Link implant's ground model (implants share the placeholder `msscript/w_bypass.mdl` now,
   `implant_scanner.script:14`).
5. No animations (route A).

### Would an AI-generated low-poly base help (Higgsfield)?

- **Concept sheets, yes:** orthographic side and top views of each gun to model over in Blender. Cheap and useful.
- **The v_ gun mesh, mostly no:** it must split into parts on the donor's bones, fit the donor's hand and stay under
  2048 vertices a piece with clean UVs on one atlas. A generated mesh needs a full retopology and re-UV, which is most
  of the work, and its texture looks generated.
- **The Smart Link implant's ground model, yes:** a small prop seen on the floor and as an icon; `smak import <glb>
  --fit <units>` turns a generated GLB into a GoldSrc prop directly (`SMAK/docs/IMPORT.md`). Possibly the p_/w_ guns as
  a blocking base if the owner wants a start for the low copy.

## 3. The shot-redirect hook

### Where a bullet is traced

- `reTS/dlls/ts_gun.cpp:1200` `CTSGun::StandardFire` (every firearm but akimbo; `ShotgunFire` `:1340` delegates to it):
  fire event at `:1265` (`PLAYBACK_EVENT_FULL(FEV_NOTHOST, ..., m_usFire, ..., flSpread, flSpread, m_weaponType,
  attach, clip==0, random_seed)`), then on the server `:1285` `m_pPlayer->ShootBulletsPlayer(pellets, vecSrc,
  vecAiming, spread, damage, iKnifeType, caliber, random_seed)`. Akimbo: `:2549`.
- `reTS/dlls/TS_combat.cpp:45` `CBasePlayer::ShootBulletsPlayer`. `:59-60` the slow-bullet gate (`realbullet` or the
  shooter slowed, `GiveSlowMul() < 0.99`). Per pellet: `:105` the direction with spread, `:106` the end, `:111`
  `UTIL_TraceLine_Expanded` (player boxes inflated 32), `:112-143` damage with falloff, `:129` `TraceAttack`, the pierce
  carry-over; `:148` the slow path hands the pellet to `g_BulletManager.FireBullet`. `:156-171` the pierce leg.
- The client draws its own copy: `reTS/cl_dll/ev_ts.cpp:419` `TS_FireCore` (called at `:1274`) traces every pellet
  with the same seed and lays the impact, decal and sparks (`EV_TSBulletHit`), or hands it to the client bullet
  simulation (`:489-492`). The shooter's own client predicts the event (FEV_NOTHOST), so it never waits for the server.

### The smallest correct hook: locks set by msscript, the bend done by reTS

msscript (a Metamod plugin) reaches reTS only through `rets_api.h` (`ReTS_GetInterface(version)`, a struct of
functions). The style of the interface is state setters, e.g. `SetHitScale` (`rets_api.h:162-164`,
`rets_api.cpp:261-266`, read in `player.cpp:340-343`): msscript's worn guns already scale damage this way. Proposal:

```
// Version 12. A smart gun's locks: the player's shots from a smart gun (TS_IsSmartWeapon) that would miss go to
// the nearest of these to the shot's line instead, for scale of the damage. n 0 clears them. Holds until set again
// or the player dies; also cleared when the slot changes hands.
void (*SetSmartLocks)(struct edict_s *player, int n, struct edict_s *const *targets, float scale);
```

and in `TS_combat.cpp` between `:111` and `:112` (the non-slow path):

```
// H9: a smart gun's miss is bent to a lock (h9_smartlink.cpp, rets_api v12 SetSmartLocks)
if (H9Smart_Bend(this, vecSrc, vecDir, tr, flDamage))   // retraces along the new line, scales the damage
	...                                                // the rest of the block runs on the new tr as it is
```

`H9Smart_Bend` (a new `reTS/dlls/h9_smartlink.{h,cpp}`) does nothing unless the active weapon is a smart id and the
player has locks. "Would miss" = `tr.flFraction == 1` or `tr.pHit` is not something that takes damage (world, a
brush with `takedamage` 0). It picks the live lock with the smallest angle to `vecDir` (a pure function in a
`h9_smartlink_calc.h`, shared with the client like the other `*_calc.h` headers), aims at its middle
(`origin + (mins + maxs) / 2`, as msscript's `Sees()` does, `implants_basic.cpp:154-164`), retraces from `vecSrc`; if
that line is blocked by world the shot stays a miss. The damage of a bent shot is `flDamage * scale`. The pierce step
then runs from the bent hit, as for any hit. One function call in a hot loop, gated on two cheap tests.

Why reTS does the bend and msscript only sets the locks:
- The bend must happen inside the pellet loop, before damage, with the shot's own source, spread and seed: only reTS
  has those. A Metamod hook on `pfnTraceLine` cannot tell a bullet's trace from the others reliably, and could not
  tell the clients.
- State setters keep `rets_api` as it is (no callbacks into a plugin from the damage path), and AMX Mod X could set
  locks later through TSX the same way.
- The lock rule (cone, 0.3 s a lock, 3 at most, who counts as an enemy, the Smart Link's tier) stays in msscript, next to
  the implants (`msscript/src/plugin/implants*.cpp`), where the scanner already finds enemies in sight.

**Versioning** (`rets_api.h:9-24`; `rets_api.cpp:466-508`): append `SetSmartLocks` at the end of the struct, bump
`RETS_INTERFACE_VERSION` to 12, add a `g_RetsInterfaceV11 = BuildInterface(11)` beside V5 to V10 and serve 11 in
`ReTS_GetInterface`. Copies: `reTS/dlls/rets_api.h` and `AMXMODX/modules/ts/tsx/rets_api.h` are identical today (same
MD5) and must stay so; `msscript/src/plugin/rets_api.h` is a copy with a two-line header, **still at version 10**
(it lacks v11's `BindWeaponsFor`): bring it to 12 with the header kept, and add 12 to the front of `Versions[]` in
`msscript/src/plugin/win32.cpp:55` (`{10, 9, 8, 6}` now). msscript must check `version >= 12` before calling it, so it
runs on an older game library without the feature.

### Curved tracers and the shooter's own prediction

The server bends; the clients must be told, and the shooter's client must not draw its predicted straight miss:

- **Others:** when a shot is bent, reTS sends a short message (a reTS user message, e.g. `TSSmart`: shooter, start,
  the bent hit, target entity) to players in the PVS; `ts_bullets.cpp` draws a curved ribbon (a quadratic curve from
  the muzzle through a control point on the original line to the hit), reusing the plasma ribbon code
  (`TSPlasma_Bolt` `:183`, `PlasmaRibbon` `:319`). mp.dll and client.dll ship together behind the join gate, so the
  message needs no userinfo gate. No impact is drawn at the original wall point for a bent pellet.
- **The shooter:** the client already gets the locks (for the brackets, below). Its fire core (`ev_ts.cpp:419`), for
  a smart id with locks, runs the same `h9_smartlink_calc.h` rule on its own straight trace and draws the curve and
  the impact on the target at once, so it never shows a miss that the server turned into a hit. The server's message
  is then skipped for the shooter (or used only to correct).
- **Brackets:** msscript owns the locks, so it sends them: a new op of MSImp (implants.md section 8) or a message of
  its own, gated on `_msimp` like the rest, drawn by a new `reTS/cl_dll/ms/smartlock.{h,cpp,_calc.h}` in the style of
  `ms/scancard.cpp` (a card placed by the target's screen position): a bracket growing in over 0.3 s while a lock
  builds, solid when locked, its count 1 to 3.

### Slow-motion bullets (SlowBullets)

- Created in `reTS/dlls/ts_bullet.cpp:93` `CBulletManager::FireBullet` (from `TS_combat.cpp:148`), a 256-slot ring of
  `TSSlowBullet` (`ts_bullet.h:13-29`: pos, start, dir not normalized, damage, caliber, kind, weaponId, slow). Moved by
  `UpdateBullet` (`:163`): `:185` `newpos = b.pos + b.dir * (speed * dt)`, trace, damage at `:234`.
- **A homing curve is possible there:** add an `EHANDLE target` (and a turn rate) to `TSSlowBullet`, set it in
  `FireBullet` when `H9Smart_Bend`'s rule picks a lock for that pellet (at fire time the pellet's straight line is
  traced once to know it would miss), and before `:185` turn `b.dir` toward the target's middle by at most N degrees
  a step, keeping its length. A slow bullet then curves visibly in slow motion, which is the most "smart" look the
  guns can have.
- The client simulates its own copy of each slow bullet (`reTS/cl_dll/ts_bullets.cpp:40-58` `TSClientBullet`, queued
  by `TSBullets_Fire` `:523`, stepped by `TSB_Step` `:558`), straight. It needs the same target (from the shooter's
  locks for his own shots, from the `TSSmart` message for others') and the same turn in `TSB_Step`, or it draws a
  straight round that the server's curving one does not match.
- Note: under the user's own Sandevistan the user is not slowed (only others are), so his bullets stay hitscan
  (`TS_combat.cpp:59`); the slow path matters for TS's slow-motion powerup and `realbullet`.

### Damage and PvP

- A straight hit keeps the gun's full damage; a bent one `scale` of it (for example 0.6, the Smart Link's tier may
  raise it). Monsters: msscript's `MSEquip_HitDamage` (`equip.cpp:1160`) still applies on top. Players:
  `g_flTSHitScale` (`player.cpp:340-343`) applies on top, only when `h9_pvp_plain` is 0.
- Locking players is a design choice (open question 5); msscript decides, reTS bends to whatever it is given.

## 4. Vendors

### Apollo RP salesmen (the Hive, `h9_tsrp_hive`)

Format (`H9ApolloRP/base/addons/amxmodx/configs/arp/maps/h9_tsrp_hive/npcs.ini:1-36`): blocks ending in `[END]`;
`type` shop, gunshop, ...; `sell "<Item_Name> <price>"` (underscores for spaces); `buy "<Item> <price>"` (he buys it
back); `addgun "<Item> <price> <0 permitted | 1 restricted | 2 a licence>"` (a gunshop); `property`; lines under 120
characters, at most 50 NPCs. The copy in `H9XASH/ts/addons/amxmodx/configs/arp/maps/` is the shipped one: change both.

Two kinds of item can be sold (`ARP_NPCs.sma:448-486`):
- **An ARP weapon item**, by its registered name (`ARP_TS.sma:306-355`: `TSWeaponNames[id] = {"Name", "Class;
  Licence; Ammunition"}`, registered with `_WeaponHandle`). Route A gives `"Smart Pistol"` / `"Smart SMG"` items. Used
  on a roleplay map the item gives the TS weapon (`GiveWeapon`, `:803-836`, which refuses ids from 39 with
  `h9_customweapons 0` and gives the item back); used on an adventure map it becomes gear (`H9_GearGun`, msscript's
  `msscript_gear_gun`, `ApolloRP_H9Gear.inc:28`) through `s_GearItem`.
- **A gear item of the adventure**, by its key: `sell "gun_smartpistol#0 <price>"` (`#0` a plain unrolled copy), as
  the ammunition counter sells `ammo_special#0` (`npcs.ini:246-249`). Needs `arp_h9_gear 1` (else "no gear", logged).
  This sells directly what the adventure equips.

Where (all in the Hive's npcs.ini): `Gear Guys Arms Dealer` gunshop (Paradise Plaza, `:142-216`), `Guns n Stuff Arms
Dealer` gunshop (Xenon concourse, `:400-477`, the Xenon City one the brief asks for), and the `Black Market` shop
(Cybernetics lane, `:267-360`), which already sells H9's own guns as Prohibited (`sell "PPSh-41 4500"`, `:296-301`; the
gunshops only buy them back, `:203-207`). A smart gun's class and licence in its `TSWeaponNames` line decide which fits:
a "Prohibited" gun goes to the Black Market (`sell`/`buy`), a "Restricted" one to the gunshops (`addgun ... 1`).

The implant itself is installed by the `Medical Division Cloning Officer` (`npcs.ini:740-747`, `implants "1"`) or a
field doctor; Smart Link is sold where the other implants will be (not decided yet: implants.md section 1).

Also needed for an ARP weapon item: its inventory picture (`modelling/arpicons/weapons_h9.json` then `bake_final.mjs`,
`make_arpicons.py`, `check_arpicons.py`: ADDING_A_WEAPON.txt:117-120), and `ARP_TS.sma`'s `g_GunStats` (attachments
0), `g_WeaponAmmo`, `g_AmmoTypes`; `ARP_NPCs.sma`'s `g_WeaponAmmo` (`:51`). `tools/gen_items.py --doc` for ARP_ITEMS.txt.

### An adventure vendor in msscript

**None today.** `msscript/src/plugin/chests.cpp:8`: "Buying and selling (a vendor's store) are not on an adventure
yet"; `msscript/src/monsters/stores.cpp:1-3` keeps only what a chest needs ("prices, sell ratios and bundles are a
vendor's, later"). `msscript/src/plugin/salesmen.cpp` gives Apollo RP's NPCs a living body on roleplay maps; it sells
nothing itself. The adventure's NPC with a menu is the field doctor (`scripts/h9/doctor.script`, `doctor.cpp`), for
implants only. So the smart guns are bought in the Hive and carried through the Adventure Gate (one shared inventory,
`ApolloRP_H9Gear.inc:1-10`), or found as loot (chests, monster drops: rolled gear like every `gun_*` item). An adventure
vendor would be its own task (a store with prices in `stores.cpp`, the search window in buy mode).

## 5. Proposed tasks

Parity (web client, Linux, ZIPs) runs once at the end of the batch (CLAUDE.md, "Parity comes last, once"). Heavy builds
one at a time under the lock. Placeholder art first: SW1 ships the guns with copies of the donors' own models under
the new names, so SW2 and SW3 can test before the owner's models exist.

| Task | What | Owns |
|---|---|---|
| **SW1** registration | Ids 43, 44 through ADDING_A_WEAPON.txt sections 1-7 and 9-10, with placeholder models (the donors' v_/p_/w_ copied as `h9/v_smartpistol.mdl` ...); `TS_IsSmartWeapon`; msscript gun items and tables; ARP items; the weapon tables checker taught msscript's tables; then mp.dll, client.dll, TSX, build.bat | `reTS/dlls/ts_weapon_info.*`, `game.cpp`, `ts_gun.cpp`, `ts_weapons.cpp`, `TS_util.cpp`, `view.cpp`; `reTS/cl_dll/ts_buymenu.*`, `ts_weaponbar.cpp`, `h9_ownweapons.cpp`, the two sound tables of `ev_ts.cpp` (:55-96 only); `AMXMODX/modules/ts/tsx/*`, both `tsconst.inc`; `src/ts_matchmode.sma`; `H9ApolloRP/.../ApolloRP_TS.inc`, `ARP_TS.sma`, `ARP_NPCs.sma`; `msscript/src/plugin/equip.cpp` tables, `msscript/scripts/items/gun_smart*.script`; `tools/weapon_tables_check.py`; docs |
| **SW2** the bend in reTS | rets_api v12 `SetSmartLocks` (three copies, version table, msscript `Versions[]`); `h9_smartlink.{h,cpp}` + `h9_smartlink_calc.h` with unit tests; the hook in `ShootBulletsPlayer`; slow-bullet homing; the `TSSmart` message; the client's curved ribbon, the shooter's own prediction in the fire core, the client slow bullet's turn; `CVARS.md` for any cvar (for example `h9_smart_scale`) | `reTS/dlls/TS_combat.cpp`, `ts_bullet.{h,cpp}`, `rets_api.{h,cpp}`, new `h9_smartlink*`; `AMXMODX/modules/ts/tsx/rets_api.h`; `msscript/src/plugin/rets_api.h`, `win32.cpp:55`; `reTS/cl_dll/ev_ts.cpp` fire core (:399-536), `ts_bullets.{h,cpp}`, new `cl_dll/h9_smarttracer*` if split out |
| **SW3** Smart Link in msscript | `implant_smartlink.script` (slot, cost, passive, effect `smartlink`, rolled stats: lock time, scale); the lock logic (cone, line of sight, 0.3 s a lock, 3 at most, enemies only; reuse `Sees()`), 10 Hz while a smart gun is in hand, `SetSmartLocks` each change; the brackets message and the client HUD `reTS/cl_dll/ms/smartlock*` with its `_test.cpp`; harness tests | `msscript/src/plugin/smartlink.cpp` (new, an effect file as implants_fx.h describes), `msscript/scripts/items/implant_smartlink.script`, `implants_fx.h` (one declaration); `reTS/cl_dll/ms/smartlock*`, one line in the HUD init |
| **SW4** art and shops | The donor reference kit for the owner (OBJ of the donor at idle frame 0 with bones as empties); when the owner's FBX/GLB arrive: `export-weapons/smart{pistol,smg}/build/` (putRigid on the donor, attachments 0/1 moved, p_ and w_), checks and strips, the hands copies (`team-hands.mjs --only`), the weapon sprites, sounds, the ARP icons, `h9_ownweapons.cpp` hashes; the npcs.ini lines (both copies) | `export-weapons/smartpistol/`, `export-weapons/smartsmg/`, `H9XASH/ts/models/h9/*smart*`, `models/matchmode/*/h9/v_smart*`, `sprites/weapons/smart*.spr`, `sound/h9/smart*/`, `modelling/arpicons/weapons_h9.json`, the Hive npcs.ini (both copies) |

Order: SW1, then SW2 and SW3 side by side (they meet only at `SetSmartLocks`, whose signature this doc fixes), SW4
whenever the owner's files are there (its reference kit first, any time). `ev_ts.cpp` is split between SW1 (the sound
tables) and SW2 (the fire core): SW1 first.

## 6. Open questions for the owner

1. **Route A** (two new weapon ids, 43 and 44) as recommended? It moves TSX's kung fu stats slot from 43 to 45.
2. **Donors:** Glock-18 for the pistol and MP7 for the SMG (simplest), or Five-seveN / MP5K (MP5K has a right-click
   two-handed stance)? This fixes the sequences and the hand pose the owner models for.
3. **"Aiming":** TS has no aim-down-sights. Locks while the smart gun is out and the target is in a cone round the
   crosshair (no key), or only while the right mouse button holds a stance, or only while the trigger is held?
4. **Which slot is the Smart Link in?** The arms slot replaces the melee weapon in implants.md and excludes mantis
   blades; a passive implant there? Its capacity cost?
5. **Who can be locked:** monsters only (adventure), or players too on roleplay or match maps?
6. **Numbers:** damage of a bent shot (60%?), cone size, lock time 0.3 s, 3 locks, clip, rate, damage of each gun.
7. **Ammunition:** existing calibers (9 mm and 5.7 mm: no extra work) or "smart rounds" of their own?
8. **Where sold:** an ARP weapon item at the Xenon gunshop with a licence, at the Black Market as Prohibited, or as
   adventure gear (`gun_smartpistol#0`) at the ammunition counters? In TS's buy menu and match-mode classes at all?
9. **Sounds:** the owner's own, or made by arithmetic like the laser rifle's?
10. **Curved tracers** seen by everyone, or by the shooter only?
11. **Any bought or downloaded base model:** its licence first (CLAUDE.md, licenses), and an `_ATTRIBUTION.txt` beside
    the models.

## 7. Owner decisions (2026-12-13)

- Route A: new ids 43 (smart pistol) and 44 (smart SMG). Donors Glock-18 and MP7.
- Locks: a cone round the crosshair while the smart gun is out, no key; 0.3 s a lock, 3 at most.
- Targets: monsters only. A bent shot never goes to a player.
- Sold at the Black Market (Prohibited), at Guns n Stuff in Xenon City (licence), and as adventure gear at the ammunition counters; also loot. Not in the TS buy menu or match-mode classes.
- Defaults kept (owner may change later): existing calibers 9 mm and 5.7 mm; Smart Link a passive in the arms slot; bent shot 60% damage; sounds made by arithmetic; curved tracers seen by everyone.
