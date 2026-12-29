/***
*  ts_weapon_info.h — SHARED TS weapon data types (tsweapon_t + s_weapon_info).
*
*  The pure-data half of the TS weapon layer: the weapon roster enum, the
*  s_weapon_info struct, and get_weapon_info(). Built into BOTH the server
*  (dlls/) and the client (cl_dll/) so the predicted .sc event handlers read the
*  SAME table the server uses (the original keeps a client copy at DAT_100aa050,
*  built by a client compile_weapons_info mirror — we share one TU instead).
*
*  No engine/SDK dependencies (no extdll.h/cbase.h) so it compiles cleanly on the
*  client side. The server-only weapon helpers (Precache/Give/drop/select/…) live
*  in ts_weapons.h, which includes this.
*
*  tsweapon_t order recovered from compile_weapons_info() @0x6fe28 (the order in
*  which it calls Write_<weapon>, == the get_weapon_info() table index).
*  get_weapon_info(w) @0x6f190: returns &table[w] for w in [0,0x25], else table[0].
***/
#ifndef TS_WEAPON_INFO_H
#define TS_WEAPON_INFO_H

// The Specialists weapon roster. Indices are the real get_weapon_info() table
// indices (= each Write_<weapon>'s table slot in compile_weapons_info @0x6fe28),
// which equal the FGD tsweaponid choices (ts_groundweapon "Weapon"). NOTE these
// are NOT the order the Write_ functions are *called* in.
enum tsweapon_t
{
	TSW_MELEE = 0,
	TSW_GLOCK18 = 1,
	TSW_BERETTA = 2,         // vertical-slice reference weapon
	TSW_UZI = 3,            // "Mini Uzi"
	TSW_BENELLIM3 = 4,
	TSW_M4 = 5,
	TSW_MP5SD = 6,
	TSW_MP5K = 7,
	TSW_BERETTA_AKIMBO = 8,
	TSW_MK23 = 9,
	TSW_MK23_AKIMBO = 10,
	TSW_USAS12 = 11,
	TSW_DESERT = 12,
	TSW_AK47 = 13,
	TSW_FNH = 14,           // "FiveSeveN"
	TSW_AUG = 15,
	TSW_UZI_AKIMBO = 16,
	TSW_SKORPION = 17,
	TSW_BARRETT = 18,
	TSW_PDW = 19,
	TSW_SPAS12 = 20,
	TSW_GOLD = 21,         // "Akimbo colts"
	TSW_GLOCK22 = 22,      // "Glock 20"
	TSW_MAC10 = 23,        // "HK UMP"
	TSW_M61 = 24,          // grenade
	TSW_KNIFE = 25,
	TSW_MOSSBERG = 26,
	TSW_M16 = 27,
	TSW_RUGER = 28,
	TSW_FLAG = 29,         // CTF flag — not in compile_weapons_info (separate)
	TSW_FNH_AKIMBO = 30,
	TSW_BULL = 31,
	TSW_M60 = 32,
	TSW_SAWEDOFF = 33,
	TSW_KATANA = 34,
	TSW_SEALKNIFE = 35,
	TSW_CONTENDER = 36,
	TSW_SKORPION_AKIMBO = 37,
	TSW_UNUSED = 38,       // no weapon: TSX keeps its thrown knife's stats at 38 ("not a game id"), so no game weapon is 38
	TSW_PPSH41 = 39,       // H9 addition, not in the original roster (0..37): the PPSh-41 submachine gun
	TSW_LASERRIFLE = 40,   // H9 addition: the laser rifle, an energy weapon (plasma cells: no casings, no bullets)
	TSW_MECHROCKET = 41,   // H9 addition: the Mech's shoulder-fired rocket launcher (a rocket entity, not bullets; not in the buy menus)
	TSW_MG42 = 42,         // H9 addition: the red laser MG42, an energy machine gun, steady only mounted (bipod, red energy cells)
	TSW_SMARTPISTOL = 43,  // H9 addition: the smart pistol, the Glock-18's row (9 mm); its shots bend to Smart Link locks (TS_IsSmartWeapon)
	TSW_SMARTSMG = 44,     // H9 addition: the smart SMG, the MP7-PDW's row (5.7 mm); likewise a smart gun
	TSW_MININGLASER = 45,  // H9 addition: the mining laser, a tool (the M60's models and row): red beam, mining cells, barely hurts anyone
	TSW_FLASHLIGHT = 46,   // H9 addition: the held flashlight (Apollo RP's Flashlight item; the Glock-18's row, our own models): a light and a smack, no shot
	TSW_SAPPERSTORCH = 47, // H9 addition: the Sapper's Torch, Strategy's build tool (the UMP's row, our own models on its bones): builds up and repairs, no shot
	TSW_BUILDKIT = 48,     // H9 addition: the construction kit, Strategy's field planner (the MP5K's row, our own models): opens the build menu, no shot
	TSW_MEDPACK = 49,      // H9 addition: the medpack, Strategy's Medic tool (the Glock-18's row, our own models on its bones): heals a teammate, no shot
	TSW_SENTRYKIT = 50,    // H9 addition: the sentry kit, a packed turret in both hands (the MP5K's row, our own models): shows where it would stand and places it, no shot
	TSW_SATCHEL = 51,      // H9 addition: the satchel charge in the hand (the Glock-18's row, our own models): sticks or throws one, the right button sets them off, no shot
	TSW_ENTMOVER = 52,     // H9 addition: EntMod's entity mover, the phaser (the Glock-18's row, EntMod's models): grabs and moves the map's things, no shot; EntMod alone hands it out
	TSW_TELEPORTER = 53,   // H9 addition: the teleporter kit, a carried transporter pad in both hands (the MP5K's row, our own models): shows where it would lie and lays it, no shot
	TSW_HALCYON = 54,      // H9 addition: the HR-7 Halcyon, MSR's assault rifle in Strategy (the M4A1's row, our own models): the first of H9's own army guns
	TSW_RIPSAW = 55, // H9 addition: the KV-7 Ripsaw, the insurgents' assault rifle in Strategy (export-weapons/ripsaw)
	TSW_KESTREL = 56, // H9 addition: the HR-3 Kestrel, MSR's submachine gun in Strategy (export-weapons/kestrel)
	TSW_JACKAL = 57, // H9 addition: the KV-3 Jackal, the insurgents' submachine gun in Strategy (export-weapons/jackal)
	TSW_MONSOON = 58, // H9 addition: the HR-9 Monsoon, MSR's light machine gun in Strategy (export-weapons/monsoon)
	TSW_MAULER = 59, // H9 addition: the KV-12 Mauler, the insurgents' light machine gun in Strategy (export-weapons/mauler)
	TSW_MERIDIAN = 60, // H9 addition: the HR-11 Meridian, MSR's sniper rifle in Strategy (export-weapons/meridian)
	TSW_VULTURE = 61, // H9 addition: the KV-50 Vulture, the insurgents' sniper rifle in Strategy (export-weapons/vulture)
	TSW_WARDEN = 62, // H9 addition: the S-9 Warden, either side's sidearm in Strategy (export-weapons/warden)
	TSW_BREAKER = 63, // H9 addition: the S-12 Breaker, either side's shotgun in Strategy (export-weapons/breaker)
	TSW_COUNT = 64
};

// The laser rifle fires plasma, not bullets: no brass is ejected and the client draws a plasma bolt and trail in
// place of a bullet's. The shot's caliber (TS_CALIBER_PLASMA, 15) is what tells the client's fire core and its
// bullet simulation, which see a caliber and not a weapon.
#define TS_CALIBER_PLASMA 15
// The red laser MG42 fires the same plasma in red, from its own reserve: the red energy cell, caliber 16.
#define TS_CALIBER_REDCELL 16
// The mining laser fires the MG42's red plasma from its own reserve: the mining cell, caliber 17.
#define TS_CALIBER_MINING 17
inline bool TS_IsEnergyWeapon(int t) { return t == TSW_LASERRIFLE || t == TSW_MG42 || t == TSW_MININGLASER; }
inline bool TS_IsEnergyCaliber(int c) { return c == TS_CALIBER_PLASMA || c == TS_CALIBER_REDCELL || c == TS_CALIBER_MINING; }
// The MG42's mount. It is the weapon's hold stance (CTSGun::m_bHoldPosition: right click deploys the bipod), taken only when
// the player lies down (the slide after a dive, landed and still) or rests the gun on cover in front of the view. Mounted,
// its spread and view kick are MG42_MOUNTED_SCALE of the M60's; a player who fires it unmounted gets MG42_UNMOUNTED_SPREAD
// and MG42_UNMOUNTED_KICK times them (a bot fires it unmounted with the M60's own). The server's verdict rides the player's iuser3, sent to the owner
// in his client data: MG42_IU3_CANMOUNT while he could mount it now, MG42_IU3_MOUNTED while it is mounted (pm_shared
// holds him still then). Beside them in a living player's iuser3 are only the two of common/h9_aim.h (2 and 4).
#define MG42_IU3_CANMOUNT 8
#define MG42_IU3_MOUNTED 16
#define MG42_IU3_BITS (MG42_IU3_CANMOUNT | MG42_IU3_MOUNTED)
#define MG42_TURN_LIMIT 45.0f   // degrees the view may turn each side of where the gun was mounted
#define MG42_DEPLOY_TIME 0.67f  // seconds the bipod's deploy and undeploy sequences take (20 frames at 30 fps)
#define MG42_MOUNTED_SCALE 0.1f   // spread and view kick while mounted
#define MG42_UNMOUNTED_SPREAD 5.0f // spread of a player's unmounted shot, times the M60's
#define MG42_UNMOUNTED_KICK 2.5f   // view kick of a player's unmounted shot, times the M60's
// The reload event (events/reload.sc, EV_TSReload) carries the bipod too: its phase (fparam1) says unfold or fold, for the
// sound to everyone but the shooter and the view model to an in-eye spectator.
#define MG42_EVENT_UNFOLD 20
#define MG42_EVENT_FOLD 21
// The Mech rocket launcher fires a rocket entity, not bullets: the client draws no brass, bullet trace or impact for it,
// and a large muzzle flash; the launch sound and the blast are the server's. Its reserve is the Barrett's caliber
// (8, 50BMG): every caliber of the ammo table is taken, and this one is the Mech's alone, for the M60E3's belt is
// caliber 13 and a reserve the two shared would hand the launcher the whole belt.
#define TS_CALIBER_MECHROCKET 8
inline bool TS_IsRocketWeapon(int t) { return t == TSW_MECHROCKET; }
// The launcher's tunables that the weapon table carries, and how they travel: SrvSett (a BYTE id and a SHORT value; a reTS addition,
// TS 3.0's client drops an id above 3). The server applies what its cvars say and sends it (TSMechRocketSyncCvars on a change,
// TSMechRocketTellClient to a joiner); the client applies what it hears, and keeps the last values to put in the row again when its
// table is built again (a new map), so that its prediction of the launcher runs the server's numbers.
enum
{
	TS_SETT_MR_CLIP = 5,    // rockets in a clip, 1 to 30
	TS_SETT_MR_RATE = 6,    // milliseconds from the last rocket of a salvo to the next pull, 100 to 30000
	TS_SETT_MR_RELOAD = 7,  // milliseconds a reload takes, 500 to 30000
	TS_SETT_MR_SALVO = 8,   // rockets one pull launches, 1 to 8
	TS_SETT_MR_STAGGER = 9, // milliseconds between two rockets of a salvo, 30 to 1000
	TS_SETT_MR_COUNT = 5
};
int TS_ClampMechRocketSetting(int id, int value);  // the nearest value a setting can take (ts_weapon_info.cpp)
void TS_ApplyMechRocketSetting(int id, int value); // clamps it, keeps it and puts it in the launcher's table row
// The weapons H9 adds to TS 3.0's roster (ids 0..38) are the ids from TSW_PPSH41 on, and every one of them is behind the
// server's h9_customweapons cvar: a weapon added later takes the next id and is gated with no change here.
inline bool TS_IsCustomWeapon(int t) { return t >= TSW_PPSH41 && t < TSW_COUNT; }
// The smart guns (msscript/design/smartweapons.md): a shot of theirs that would miss may be bent on the server to a target the
// Smart Link implant has locked. Without the implant they are plain guns. They are not in the buy menu (s_roster leaves them
// out, and BuyWeapon refuses them, so a typed tkw cannot buy one) nor in the match mode's classes: they are sold by Apollo
// RP's dealers and found on an adventure.
inline bool TS_IsSmartWeapon(int t) { return t == TSW_SMARTPISTOL || t == TSW_SMARTSMG; }
// Weapons The Specialists' buy menu never sells (s_roster leaves them out and BuyWeapon refuses them, so a typed tkw cannot buy
// one either): the smart guns, the mining laser, a tool Apollo RP's Dock Master sells and the Crafting Bench makes, the held
// flashlight, Apollo RP's Flashlight item in the hand, and Strategy's six tools.
inline bool TS_IsNotForSale(int t) { return TS_IsSmartWeapon(t) || t == TSW_MININGLASER || t == TSW_FLASHLIGHT || t == TSW_SAPPERSTORCH || t == TSW_BUILDKIT || t == TSW_MEDPACK || t == TSW_SENTRYKIT || t == TSW_SATCHEL || t == TSW_TELEPORTER || t == TSW_ENTMOVER || t >= TSW_HALCYON; }
// Strategy's held tools (docs/STRATEGY.txt 5.2; export-weapons/sapperstorch, buildkit): the Sapper's Torch every player carries and the
// construction kit of the commander and the Combat Engineers, both handed out by the plugin st_loadout (st_tool_weapon, st_kit_weapon).
// They exist only on a Strategy map (a map named h9_st_): only there are their models precached and only there does the arsenal take
// one (CTSGun::TakeWeapon); the buy menu never sells them, and they are never dropped or thrown: a dead player's are gone. Neither fires:
// each stroke or press plays events/h9_stwork.sc (TS_STWORK_*), which the client draws and the plugin st_tools reads (FM_PlaybackEvent).
// The medpack (weapon 49, export-weapons/medpack) is the third: the Medic's, handed out by st_loadout (st_medpack_weapon) and
// worked by the plugin st_medic, which owns every rule of a heal (whom, how much, the channel, the charges, the cooldown).
// The sentry kit (weapon 50, export-weapons/sentrykit) is the fourth: held by whoever carries sentry kits (st_sentry), its clip the
// kits he has. The plugins give it, count it and take it with the server command h9_sentrykit_set (h9_sentrykit.cpp); while it is held
// st_build shows the turret's ghost and places it on a click, so its triggers do nothing here.
inline bool TS_IsStrategyTool(int t) { return t == TSW_SAPPERSTORCH || t == TSW_BUILDKIT || t == TSW_MEDPACK || t == TSW_SENTRYKIT || t == TSW_SATCHEL || t == TSW_TELEPORTER; }
// EntMod's entity mover (weapon 52): the phaser as a weapon of its own, with its place on the weapon bar. Only the server command h9_entmover
// (h9_entmover.cpp), which EntMod runs for an admin who types weapon_entmover, puts one into an arsenal; nothing sells, drops or spawns it. It
// fires nothing here: EntMod reads the buttons of whoever holds it (weaponcore.cpp WeaponSync) and moves the map's things.
#define TS_ENTMOVER_SEQ_DRAW 9 // v_entmover.mdl and EntMod's v_phaser.mdl alike: 0 idle, 9 draw, 10 holster
// A tool in the hand that has no trigger, no reload and no drop of its own.
inline bool TS_IsHeldTool(int t) { return TS_IsStrategyTool(t) || t == TSW_ENTMOVER; }
// v_sentrykit.mdl's sequences: 0 idle, 1 draw, 2 holster, 3 place (lowered to the ground, ends out of sight: a draw or another weapon follows)
#define TS_SENTRYKIT_MOST 4 // st_sentry's SN_KITS
#define TS_SENTRYKIT_SEQ_DRAW 1
#define TS_SENTRYKIT_SEQ_PLACE 3
#define TS_SENTRYKIT_DRAW_TIME 1.03f  // seconds: 31 frames at 30
#define TS_SENTRYKIT_PLACE_TIME 1.33f // seconds: 41 frames at 30, a frame short so that the last one never holds
// The satchel charge (weapon 51, docs/STRATEGY.txt 8.23) is the fifth: held by whoever carries satchels (st_antiveh), its clip how many. The
// plugin gives, counts and takes it with h9_satchel_set (h9_sentrykit.cpp) and reads the buttons itself: the left one sticks or throws a
// satchel, the right one sets off his own. v_satchel.mdl's sequences: 0 idle, 1 draw, 2 holster, 3 place (pushed ahead out of sight: a draw
// or another weapon follows), 4 fire (the thumb on the detonator). Without the three models on disk the row wears the construction kit's
// and h9_satchel is 0: the plugin then keeps to its commands.
#define TS_SATCHEL_MOST 9 // st_satchel_carry's most
#define TS_SATCHEL_SEQ_DRAW 1
#define TS_SATCHEL_SEQ_PLACE 3
#define TS_SATCHEL_SEQ_FIRE 4
#define TS_SATCHEL_SEQ_IDLE_ALONE 5 // these three: the detonator alone, his last charge is out
#define TS_SATCHEL_SEQ_DRAW_ALONE 6
#define TS_SATCHEL_SEQ_FIRE_ALONE 7
#define TS_SATCHEL_DRAW_TIME 0.8f   // seconds: 24 frames at 30
#define TS_SATCHEL_PLACE_TIME 0.77f // seconds: 24 frames at 30, a frame short
#define TS_SATCHEL_FIRE_TIME 0.67f  // seconds: 20 frames at 30
#define TS_SATCHEL_DRAW_ALONE_TIME 0.6f // seconds: 18 frames at 30
// The teleporter kit (weapon 53, docs/STRATEGY.txt 5.1b) is the sixth, the sentry kit's twin: held by whoever carries teleporters (the plugin
// st_tpad), its clip how many, given, counted and taken with h9_teleporter_set (h9_sentrykit.cpp); st_build shows the pad's ghost and lays it
// on a click. v_teleporter.mdl has the sentry kit's sequences and times. Without its three models on disk the row wears the construction
// kit's and h9_teleporter is 0: the plugins then place it by .transporter as before.
#define TS_TELEPORTER_MOST 4 // the most the hand can show; the rule is st_tpad.sma: two at most (ST_TP_MOST)
inline bool TS_IsPlacedKit(int t) { return t == TSW_SENTRYKIT || t == TSW_SATCHEL || t == TSW_TELEPORTER; } // counted, and its buttons are a plugin's
// The Combat Engineer's two kits, the turret's and the pad's: on the match mode's maps too, when ts_matchmode asks for them (h9_matchkits)
inline bool TS_IsEngineerKit(int t) { return t == TSW_SENTRYKIT || t == TSW_TELEPORTER; }
// The army guns (ids from TSW_HALCYON on): H9's own weapons for the two sides of Strategy, in place of TS's (docs/STRATEGY.txt 10.2a). Real
// guns, not tools, handed out by the plugin st_loadout. Like the tools they are only on a Strategy map: no other mode pays for their models.
// (the weapon ids fill 64-bit masks here, in the script engine and in st_loadout: one more needs those widened first)
inline bool TS_IsArmyGun(int t) { return t >= TSW_HALCYON && t < TSW_COUNT; }
// The guns that are wild on the move (CTSGun::StandardFire): TS's Barrett and M60, and the army guns of their kinds
inline bool TS_IsHeavySniper(int t) { return t == TSW_BARRETT || t == TSW_MERIDIAN || t == TSW_VULTURE; }
inline bool TS_IsHeavyMG(int t) { return t == TSW_M60 || t == TSW_MONSOON || t == TSW_MAULER; }
// Whatever only a Strategy map has (TS_ToolHere says whether this map has it)
inline bool TS_IsStrategyOnly(int t) { return TS_IsStrategyTool(t) || TS_IsArmyGun(t); }
bool TS_ToolHere(int t); // this one of the tools exists on this map: its models are precached and the arsenal takes it (ts_weapons.cpp)
bool TS_StrategyToolsHere(); // the map is a Strategy map (h9_st_...): the tools' models are precached and the arsenal takes them (ts_weapons.cpp)
// events/h9_stwork.sc: iparam1 the entity the stroke touched (0: none), iparam2 what was done, origin the point it touched (the torch) or
// the player's eye (the kit), bparam1 1 when it touched something within reach.
#define TS_STWORK_TORCH 1   // a stroke of the Sapper's Torch (every TS_STWORK_TORCH_RATE seconds while the trigger is held)
#define TS_STWORK_KIT 2     // a press of the construction kit's trigger: open the build menu
#define TS_STWORK_TORCH_RATE 0.2f // seconds between two strokes of the torch (st_build counts a stroke for 0.3)
#define TS_STWORK_TORCH_REACH 96.0f // units from the eye the torch's flame reaches (st_build's st_eng_range)
// The medpack's presses (CTSGun::StrategyToolUse): iparam1 the teammate it points at (the player its trace touches within
// TS_MEDPACK_REACH of the eye; the holder himself for the right button), bparam1 1 when that is a player, bparam2 0 the left button
// (heal him) or 1 the right one (heal myself). st_medic answers with the heal's own events (TS_STWORK_HEAL_*), which only it plays:
// iparam1 the patient, entindex the medic, fparam1 the channel's seconds (START) or the health given (DONE).
#define TS_STWORK_MEDPACK 3
#define TS_STWORK_HEAL_START 4  // a heal begins: the beam from the medpack to the patient for fparam1 seconds, the hum
#define TS_STWORK_HEAL_DONE 5   // a heal lands: fparam1 health given; the chime, the patient's green flash and the number
#define TS_STWORK_HEAL_STOP 6   // a heal is broken off (the patient moved away, the medic was hit hard, one died): beam and hum stop
#define TS_STWORK_HEAL_DENIED 7 // a press refused (nobody, full health, an enemy, cooling down, no charges): the medic's buzz
#define TS_MEDPACK_REACH 96.0f  // units from the eye the medpack's press looks for a patient (st_medpack_range decides)
#define TS_MEDPACK_RATE 0.35f   // seconds between two presses
#define TS_SAPPERSTORCH_WHACK 15 // the torch's whack (the right mouse button): the bash with it (ColdCock, the UMP's bash animation), a hit
// The held flashlight's v_flashlight.mdl sequences (export-weapons/flashlight/build/models.mjs): the right mouse button and the
// flashlight key click its light (the toggle), the left one and the bash key smack with it (swing, or swing2 now and then).
#define TS_FLASHLIGHT_SEQ_IDLE 0
#define TS_FLASHLIGHT_SEQ_DRAW 1
#define TS_FLASHLIGHT_SEQ_TOGGLE 3
#define TS_FLASHLIGHT_SEQ_SWING 4
#define TS_FLASHLIGHT_SEQ_SWING2 5

// Weapon stats — a clean modern subset of the original 988-byte s_weapon_info,
// holding the fields CTSGun actually uses. Values recovered from each
// Write_<weapon> (scripts/extract_weapons.py): field offsets 0x44 name,
// 0x132 v_model, 0x172 p_model, 0x1f2 w_model, 0x232 anim-ext, 0x2c6 fire sound,
// 0x04 clip, 0x1c damage, 0x348 fire-type.
struct s_weapon_info
{
	const char *pszName;        // display name        "Beretta 92F"
	const char *pszViewModel;   // models/v_*.mdl
	const char *pszPlayerModel;    // models/p_*.mdl
	const char *pszPlayerModelMounted; // the p_ model while the weapon is mounted (the MG42's bipod down), nullptr for every other
	const char *pszPlayerModelSil; // +0x1b2 — the silenced p_ variant (Deploy picks it iff attach&1)
	const char *pszWorldModel;  // models/w_*.mdl
	const char *pszAnimExt;     // DefaultDeploy anim ext: onehanded/twohanded/akimbo
	const char *pszFireSound;   // weapons/*/fire.wav
	int   iClip;       // rounds per clip
	// ⚠⚠ SPARTA TWO-STAGE WARNING — the next four fields are OVERWRITTEN by Sparta() after every
	// Write_<weapon> (SetSpartaWeapon @0x6fa34 == client FUN_10007a50; memory
	// [[sparta-overrides-write-weapon]]). The Write_ disasm values for +0x1c/+0x28/+0x30/+0x34
	// are a DEAD EARLIER STAGE — never extract these four columns from Write_ bodies (that bit
	// us: skorpion viewkick, bull, mossberg, ...). EVERY OTHER column (clips, calibers, caps,
	// prices, anim blocks, fire types, ...) is Write_-stage truth — Sparta touches nothing else.
	float flDamage;    // +0x1c ⚠ SPARTA-OWNED — per-bullet damage (the Sparta() table is live)
	int   iFireType;   // s_weapon_info+0x348 — see TSFT_* below
	float flFireRate;  // seconds between shots (s_weapon_info+0x18) — Write_ truth (NOT Sparta)
	float flSpread;    // +0x28 ⚠ SPARTA-OWNED — base bullet spread cone
	float flRecoil;    // +0x34 ⚠ SPARTA-OWNED — per-shot spread INCREMENT (CTSGun::ScaleSpread)
	// The TS dynamic-accuracy fields (RE'd from CTSGun::StandardFire @0x824a4 + ScaleSpread @0x802a8):
	float flViewKick;  // +0x30 ⚠ SPARTA-OWNED — VKickback view-punch per shot (bull 13 NOT the
	                   // Write_ 18; barrett 10; autos 4-5 — always read the Sparta() table)
	int   bUsesSpread; // +0x2c — if set, StandardFire runs ScaleSpread (dynamic recoil); 0 = static (shotgun/melee)
	// NB: ScaleSpread accumulates spread into CBasePlayer+0x778 and the effective spread = flSpread + that
	// accumulator; the accumulator's recovery path is still being RE'd, so the accumulation isn't wired yet.
	// Akimbo pairing (recovered from Write_<weapon>): s_weapon_info+0xc8 = the akimbo
	// variant this single upgrades into when a 2nd identical gun is picked up (-1 if
	// none); +0xcc = the single-pistol base of an akimbo (= self for non-akimbo, -1
	// for the only-akimbo gold colts). Set in compile_weapons_info (see ts_weapon_info.cpp).
	int   iAkimboType; // +0xc8 — single -> akimbo upgrade target, or TSW_MELEE-sentinel -1
	int   iSingleType; // +0xcc — akimbo -> single base
	// Cold-cock (rifle-butt / pistol-whip) damage (s_weapon_info+0x10). 0 = the weapon can't
	// coldcock (the AlternateAttack gate). Per-weapon values RE'd from CTSGun::ColdCock @0x81dd0.
	int   iColdCockDamage; // +0x10 — coldcock hit damage (0 = no coldcock)
	// Thrown-blade type code (s_weapon_info+0x20): knife 6 / sealknife 7 / katana 8; 0 = not a
	// blade. Passed to CreateKnife (drives the projectile's model/gravity/pickup identity).
	int   iKnifeType;      // +0x20 — CreateKnife type code (6/7/8, 0 = none)
	// Kung-fu idle viewmodel sequence (s_weapon_info+0x252; 0 in the shipped data — kept as a
	// table read because CTSGun::CCombatIdle reads it from the TSW_MELEE row).
	int   iIdleAnim;       // +0x252 — bare-hands idle anim (0 in shipped data)
	// Blade swing viewmodel sequences — the anim block entries [15..17] (shorts at wi+0x270/
	// 0x272/0x274, disasm-read from Write_knife/sealknife/katana): the logical swing ids the
	// knife.sc/katana.sc events carry, remapped client-side to v_*.mdl sequences.
	int   iSwingAnims[3];  // +0x270/0x272/0x274 — swing ids 15/16/17 -> viewmodel sequence
	// Buy price (s_weapon_info+0xd8), disasm-read from every Write_<weapon>. The CustomWP
	// pipeline (SendWeaponParams/adjust_weapon_value) reads+writes it; the buy menu prices
	// resolve through it so a customized server re-prices live.
	int   iPrice;          // +0xd8 — buy price (cash)
	// Attachment viewmodel-body offsets (shorts at wi+0x128..0x130, disasm-read from every
	// Write_<weapon>): per-bit adds for silencer/laser/flashlight/scope + the laser+flash
	// combined body (-1 = none). GetBodyByItems composes the viewmodel body from these.
	int   iBodySilencer;   // +0x128 — mask bit 1
	int   iBodyLaser;      // +0x12a — mask bit 2
	int   iBodyFlash;      // +0x12c — mask bit 4
	int   iBodyScope;      // +0x12e — mask bit 8
	int   iBodyLaserFlash; // +0x130 — bits 2|4 together (-1 = use the separate adds)
	// Fire-mode mask (s_weapon_info+0xc): bitset of the trigger modes this weapon offers,
	// cycled by CTSGun::SwitchFireMode. Bit N set => mode N (tsfiremode_mode_t) available.
	int   iFireModes;  // +0xc — available fire-modes bitmask
	// Ammo caliber index (s_weapon_info+0x8): which of the 16 per-caliber reserves this
	// weapon draws from. 0 = none (melee/grenade). Reserves are shared across all weapons
	// of the same caliber (so akimbo berettas + a single beretta share the 9mm pool).
	int   iCaliber;    // +0x8 — ammo caliber index (0..15)
	// Bullets fired per shot (s_weapon_info+0x24): 1 for most guns, 8 for the shotguns
	// (benelli/usas/spas/mossberg/sawed-off). Drives the FireBulletsPlayer pellet count.
	int   iPellets;    // +0x24 — bullets/pellets per shot
	// Viewmodel fire-animation sequence index (the "shoot*" sequence in v_*.mdl, read
	// from the models). -1 = no standard fire anim (melee/grenade/akimbo use their own
	// paths). The original predicts it client-side through events/fire.sc (CTSGun
	// precaches m_usFire@0x964); the client event handler reads this from the shared table.
	int   iFireAnim;
	// Akimbo weapons fire one barrel at a time: iFireAnim = right-gun shoot sequence,
	// iFireAnimL = left-gun shoot sequence (both read from the v_*_akimbo.mdl). -1 for
	// non-akimbo weapons (they only use iFireAnim).
	int   iFireAnimL;
	// Viewmodel reload-animation sequence index (the "reload" sequence in v_*.mdl).
	// -1 = no reload anim (melee/grenade).
	int   iReloadAnim;
	// Hold-position (alternate stance) toggle — RE: CTSGun::SecondaryAttack@0x717a8. On a
	// non-akimbo, non-scoped weapon, right-click toggles m_pActiveItem+0x2c and re-points the
	// active anim block at the hold set (wi+0x28c) / normal set (wi+0x252), playing the model's
	// change/rechange transition; the fire anim then comes from the alternate stance's shoot seq.
	// Indices read straight from each v_*.mdl (the "b"/"c"/"2" sequence set). iHoldChange < 0 =>
	// the weapon has no hold stance (right-click does nothing for it).
	int   iHoldChange;    // normal -> hold transition anim (-1 = no hold stance)
	int   iHoldRechange;  // hold -> normal transition anim
	int   iHoldFireAnim;  // fire anim played while in the hold stance
	// Reload anim while in the hold stance (the "b" reload variant, e.g. mk23 reloadb / mossberg
	// reload1b). RE Reload__6CTSGun reads the reload seq from the active stance's anim block (item+0x28
	// +2), so reloading in the hold stance plays the held-grip reload and ENDS back in the hold pose.
	// -1 => use iReloadAnim in both stances. For pump shotguns this is the hold-stance reload1 base
	// (insert/close = +1/+2, same as iReloadAnim).
	int   iHoldReloadAnim;
	// Scope ZOOM levels (s_weapon_info+0x3c / +0x40) — the FOV values cycled by CTSGun::SecondaryAttack's
	// scoped branch (attach & 8): default FOV 0 (no zoom) -> zoomFov1 -> zoomFov2 -> back to 0. 0 = the
	// level doesn't exist (most weapons have only one zoom; ak47/m16/barrett have a second). Recovered
	// from each Write_<weapon>. Zoom hides the viewmodel when zoomFov1 < 40 (high-magnification scopes).
	int  zoomFov1;    // +0x3c — first zoom FOV (0 = no scope zoom)
	int  zoomFov2;    // +0x40 — second zoom FOV (0 = no second level)
	// Attachment masks (s_weapon_info+0xe0 / +0xe4), bits 1/2/4/8 = silencer/laser/flashlight/scope.
	// attachSupported = every attachment this weapon CAN mount; attachBuiltin = attachments it ships WITH
	// (integral — can't be bought again, and present from the moment you pick the gun up). The buyable set
	// the menu offers = attachSupported & ~attachBuiltin. Built-in examples: AUG/Barrett integral scope (8),
	// MP5SD/Ruger integral silencer (1). Recovered from each Write_<weapon> (+0xe0/+0xe4).
	int  attachSupported; // +0xe0 — attachments this weapon can mount
	int  attachBuiltin;   // +0xe4 — attachments it ships with (item.attach defaults to this on give)
	// Inventory SLOT cost (s_weapon_info+0xd0, a byte). The player has 81 slots (CBasePlayer+0x548 init
	// 0x51); each carried weapon's slotCost is deducted, and remaining capacity drives movement speed
	// (GetSpeedBySlots: maxspeed = 210 + (120/81)*remaining) — more/heavier weapons => slower. Also gates
	// floor pickups (can't pick up what won't fit). Recovered from each Write_<weapon> (+0xd0).
	int   slotCost;
	// Reload duration in seconds (s_weapon_info+0x14, disasm-read from every Write_<weapon>):
	// CTSGun::Reload passes it to ReloadWeapon as the whole-clip delay; for the pump shotguns
	// (0.3) it's the per-SHELL insert period in ShotgunReload phase 1.
	float flReloadTime;
	// STACKABLE flag (s_weapon_info+0xdc): the clip is a COUNT of carried units (knife/
	// sealknife/m61 grenade = 1). Slot cost is charged PER UNIT (PickUpWeapon multiplies
	// slotCost by the world item's clip), and MultiplyClips adds units funded by free slots.
	int   iStackable;
	// Hold-stance idle anim — the HOLD anim block's entry [0] (short at wi+0x28c); -1 = the
	// weapon has no hold stance block (65535 in the disasm). Normal-stance idle = iIdleAnim.
	int   iIdleAnimHold;
	// Shell-retained reload anim — anim block entry [8] (short at wi+0x262 / hold +0x29c):
	// Reload uses it ONLY for the sawed-off with a shell still chambered (@0x74d5c weapon 33,
	// clip > 0). -1 = none.
	int   iReloadKeepAnim;
	int   iReloadKeepAnimHold;
	// COLDCOCK viewmodel anim — anim block entry [28] (short at wi+0x28a / hold +0x2c4,
	// disasm-read; exactly the iColdCockDamage set carries one). The original plays it via the
	// coldcock.sc client handler; our stand-in SendWeaponAnims it until the ev swap lands. -1 = none.
	int   iColdCockAnim;
	int   iColdCockAnimHold;
	// The FULL viewmodel ANIM BLOCKS (29 shorts per stance: normal wi+0x252, hold wi+0x28c) —
	// the client event handlers' anim source: they play animBlock[logical index]. [0] idle,
	// [1] reload, [2] draw, [3..6] shoots, [8..14] pump-reload family, [15..18] melee swings +
	// the armed block [0x12], [19..21] grenade pin/overhand/underhand, [20] knife throw,
	// [22..27] akimbo barrels, [28] coldcock. -1 = unset. The item's live block pointer
	// (item+0x28) re-points between the two per the hold stance (WeaponIdle).
	short animBlock[29];
	short animBlockHold[29];
	// The ALT SOUND (wi+0x306, disasm-adjudicated per Write_): a triple-duty sample —
	// the -sil FIRE for silencer-capable guns, the PUMP RACK for the pump shotguns
	// (benelli AND mossberg both use m3-pump.wav; spas12 its own), and the akimbo LINKED
	// both-barrel bang (the -sil sample reused; Write_gold and Write_skorpion_akimbo store
	// none). NULL = none.
	const char *pszAltSound;   // +0x306
	// The ejected SHELL model (wi+0xe8) + the eject-port setback along fwd (wi+0x34c, int
	// units) — pump.sc / the fire core eject from attachment − fwd*setback.
	const char *pszShellModel; // +0xe8
	int iShellSetback;         // +0x34c
	// The Mech rocket launcher's salvo (TSW_MECHROCKET only, 0 in every other row): the rockets one trigger pull launches, and the
	// seconds between two rockets of one salvo. With iClip, flFireRate and flReloadTime they come from the server's h9_mechrocket_*
	// cvars (ts_mechrocket.cpp) and reach the client's copy of the table through SrvSett (TS_ApplyMechRocketSetting below), so that
	// the client's prediction of a salvo runs the server's numbers.
	int   iSalvo;
	float flStagger;
	// H9: how much of a shot's view kick the aim gives back by itself once the trigger rests, 0 to 1 (cl_dll/ts_recoil_calc.h). 0, TS's
	// own rule and every TS gun's: the kick stays until the player pulls it down. A player's alone: a bot's kick is the server's VKickback.
	float flKickReturn;
};

// Per-caliber ammo: the 16 calibers, the mag/magazine size, and the max reserve (rounds),
// from compile_ammo_info (@0x6f51c). Indices match the weapon iCaliber + the FGD ts_groundammo
// magsN keyvalues (magN -> caliber N). Caliber 14 (7.62 x 25mm, the PPSh-41's), 15 (plasma cells, the
// laser rifle's), 16 (red energy cells, the MG42's) and 17 (mining cells, the mining laser's) are H9's.
#define TS_NUM_CALIBERS 18
// s_ammo_info — the per-caliber ammo table (original 0x38-byte struct; offsets are
// provenance). Built by compile_ammo_info (chained from compile_weapons_info).
struct s_ammo_info
{
	float flFactor;      // +0x00 — per-caliber factor; nothing in ts_i386.so reads it
	int   iPrice;        // +0x04 — cash per magazine (BuyAmmo)
	int   iKind;         // +0x08 — 1 pistol / 2 rifle-shotgun (falloff form selector)
	int   iMaxCarry;     // +0x0c — reserve cap; the ONLY Set_ammo_count-scaled column
	int   iRoundsPerMag; // +0x10 — the buy/refill unit
	int   iMaxTravel;    // +0x14 — 8192 for all calibers: ShootBulletsPlayer's trace length (@0x5fc2c)
	float flFactor2;     // +0x18 — the pierce decay (ShootBulletsPlayer)
	float flMult;        // +0x1c — 1.0 for all entries
	int   iRangeUnit;    // +0x20 — full-damage range unit (falloff form B)
	int   iSpeedUnit;    // +0x24 — slow-mo bullet flight speed unit (x40)
	char  szName[16];    // +0x28 — caliber display name
};
extern s_ammo_info global_ammo_info[TS_NUM_CALIBERS];
void compile_ammo_info(void);            // @0x6f51c
s_ammo_info *get_ammo_info(int cal);     // @0x6f1c4 — out-of-range/0 -> the zero entry
void Set_ammo_count(int mode);           // @0x6f2cc — the ammocount-mode max-carry column (SHARED)
void compile_range_damage(void);         // @0x6f1f4 — the falloff LUT
float get_range_multipler(int idx);      // @0x6f290 — clamped LUT read

int GetBodyByItems(int type, int items); // @0x6f0a4 — attachment mask -> viewmodel body (Deploy)
int TSAmmoMax(int caliber); // max reserve (rounds) for a caliber, 0 if none
int TSRoundsPerMag(int caliber); // rounds per magazine for a caliber (CTSGroundAmmo magsN)

// Trigger fire-modes (m_pActiveItem+2): which the CURRENT mode is, cycled among the
// weapon's iFireModes mask. Orthogonal to iFireType (which picks the fire *function*):
// the mode only gates the trigger (auto/semi/burst/pump) + rate. From SwitchFireMode
// (@0x8169c) + the TakeWeapon default-mode selection (@0x80a04).
enum tsfiremode_mode_t
{
	TSFM_AUTO = 0,        // full-auto: fire while held
	TSFM_SEMI = 1,        // semi-auto: one round per trigger pull
	TSFM_BURST = 2,       // 3-round burst (2 for the MAC-10)
	TSFM_PUMP = 3,        // pump action: fire while held (shotguns)
	TSFM_AKIMBO_ALT = 4,  // akimbo, one alternating barrel per pull
	TSFM_AKIMBO_BOTH = 5, // akimbo, fire while held (both barrels)
};

// Default fire-mode for a weapon's mode mask (TakeWeapon: auto if available, else pump,
// else burst if available, else semi).
int TSDefaultFireMode(int modeMask);

// Fire-type (s_weapon_info+0x348) — drives CTSGun::PrimaryAttack dispatch.
enum tsfiretype_t
{
	TSFT_SEMI = 0,       // semi-auto single bullet (also 8)
	TSFT_PUMP = 1,       // pump shotgun (pellets, one per trigger)
	TSFT_GRENADE = 2,    // thrown grenade
	TSFT_KNIFE = 3,      // melee slash
	TSFT_AKIMBO = 4,     // dual-wield (combinable: beretta/uzi/mk23/fnh/skorpion)
	TSFT_AKIMBO_ONLY = 5,// dual-wield only (gold colts — no single counterpart)
	TSFT_AUTOSHOTGUN = 6,// full-auto (incl. auto shotguns)
	TSFT_SNIPER = 7,     // bolt/zoom single shot
	TSFT_SEMI8 = 8,      // semi-auto (pistols)
	TSFT_AUTO = 9,       // full-auto (SMGs)
	TSFT_KATANA = 10,    // melee sword
	TSFT_FLAG = 11,      // CTF flag
};

// @ get_weapon_info__F10tsweapon_t — stats for a weapon (table[0] if out of range).
// Shared: built into both hl.so (server) and client.so (client).
void compile_weapons_info(); // @0x6fe28: (re)build the table; the client reruns it per map
const s_weapon_info *get_weapon_info(tsweapon_t w);

// The base SINGLE weapon for an akimbo variant (the reverse of iAkimboType / weapon_info+0xcc),
// or (tsweapon_t)-1 if `type` isn't an akimbo. The original's CBasePlayer::DropWeapon throws TWO
// of this single when an akimbo is dropped (reference/WEAPON_SELECT.md / @DropWeapon).
tsweapon_t TSAkimboBase(tsweapon_t type);

#endif // TS_WEAPON_INFO_H
