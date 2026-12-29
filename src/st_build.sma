/*
 * st_build.sma -- STRATEGY: buildings, frames, barricades and the command truck (docs\STRATEGY.txt 3.2-3.4, 5, 6, 8.8 and 11.0), on
 * the mode's core (ts_strategy, include\st_api.inc).
 *
 * A generic buildable: the match mode's sentry turret (ts_matchmode.sma turret_place, turret_damage, turret_repair, turret_destroy)
 * made general, with Apollo RP's bench placement checks (ARP_H9Craft spot, near_what, walls_off). Every kind is a row of one table
 * (g_kname ...), its numbers cvars-like lines of configs\ts_strategy.cfg ("st_cost <kind> <cost> <health> <build seconds> <cap>").
 *
 * WHO PLACES WHAT (SETTLED by the owner). Placing is a CONSTRUCTION KIT's menu (st_build_menu; until the kit is a held weapon:
 * .build, st_build in the console). The COMMANDER places the base buildings (Barracks, Refinery, Armory) and anything else, within
 * st_cmd_menu_reach of his side's standing truck; an ENGINEER places DEFENCES only (the MG Tower and the barricades), paid from the
 * same pool. Only the commander RAZES (.raze, the menu). Everything costs the pool its whole price as it is placed, never below
 * st_respawn_reserve, and nothing while the side's chair is empty (the pool is frozen, 3.7).
 * The menu puts a GHOST at the aim point: the kind's model, see-through, its shell green where it may stand and red where it may
 * not (the reason on the screen), shown to the placer alone; 1 places it, 2 and 3 turn it, 0 cancels.
 *
 * WHERE (3.3, 6.2). Floor under every corner (no water), no steeper than st_build_slope, corners within 24 of each other; room for
 * it (no wall, body or other building in its footprint; a barricade may touch another but not overlap it); a building does not
 * shut a passage (people could walk across where it stands and find no way round its ends); not within st_place_spawn_gap of a
 * spawn point, st_place_node_gap of a resource node, nor beside a door, ladder, button or teleporter; inside the side's reach
 * (within the truck's build radius or st_build_radius_barracks of a finished barracks; a barricade also within
 * st_barricade_reach of a zone the side holds); not within st_build_enemy_gap of an enemy building or frame, inside a zone the
 * enemy holds, inside a func_st_nobuild volume (or [nobuild] of configs\strategy\<map>.ini), or on a wreck. A REFINERY goes only
 * on a free resource node (centred on it), of a zone its side holds or a neutral one whose defenders are dead and nobody takes.
 * Limits: st_frames_max unbuilt building frames, each kind's cap, st_barricade_max barricades, one placement every
 * st_place_cooldown seconds; an Armory and an MG Tower need a finished Barracks, a Barracks a standing truck.
 *
 * WORKS IN PROGRESS (SETTLED). A placed building is a FRAME at 10% health, drawn see-through in its side's colour, which can be shot
 * and destroyed. EVERY player builds it up with the build tool (st_build_work; until the tool is a held weapon: holding E on it
 * within st_eng_range), an engineer st_build_eng_rate times as fast; the fastest st_build_workers stack. With nobody on it a frame
 * builds itself at st_build_auto speed. Its health rises with the work; finished, it is solid to the eye and does its work. The same
 * tool and E repair a damaged one at st_repair_rate a second each, not within st_repair_pause seconds of a hit.
 *
 * DAMAGE (5.3). Only in play. Bullets do st_bdmg_bullet of their damage, blades and fists nothing, explosions in full; a frame takes
 * st_bdmg_frame times every hit; a monster's hit st_bdmg_monster. Its own side's fire (players, its soldiers, its towers) does
 * nothing, whatever mp_friendlyfire is. At 75, 50 and 25% it changes skin and smokes, sparking under 25%. Its side is warned at most
 * once every st_attack_warn seconds. Destroyed, it explodes (st_boom_damage within st_boom_radius), pays the destroyers' pool
 * st_kill_bounty of its cost, and leaves a wreck for st_wreck_time seconds that blocks placing. A refinery's node is free again at
 * once for the income and st_node_wreck_time later for placing.
 *
 * RAZING (3.4). A barricade goes at once and gives back st_raze_refund. A building or frame smokes and counts st_raze_time seconds
 * down (still shootable; .raze on it again cancels), then goes without an explosion: an unbuilt frame gives back
 * st_raze_refund_frame, a finished building st_raze_refund, nothing under st_raze_hurt of its health. The truck is never razed.
 *
 * THE BASE. As each match begins (the vote) every side with an info_st_base gets its COMMAND TRUCK there and, with st_start_barracks
 * 1, its free, finished start
 * BARRACKS at the base's spot (600 in front of the truck where the map gives none). Every barracks is a spawn point of the core
 * (st_spawn_add) while it is finished, closed while an enemy stands within st_barracks_enemy of it.
 *
 * THE COMMAND TRUCK (8.8; M3's second pass). It is reTS's drivable h9_veh_truck, made through st_vehicles (st_vehicle_spawn "truck";
 * st_truck_vehicle 0, or no st_vehicles, or a game library without the class: M1's static st_building truck instead), registered with
 * st_truck_register (8000 health, a win target, the radar's and the command view's), DEPLOYED at the start. Only the commander drives
 * it (h9_veh_driver keeps its driver's seat for him, nobody's while the chair is empty). He packs it up and deploys it (.deploy,
 * .undeploy, st_truck_deploy, the build menu's Command page), st_truck_deploy seconds each way: deployed it holds still and is the HQ
 * (the command view, the build area's centre, the income, st_truck_report); from the start of a pack-up until it deploys again it is
 * none of those, and frames outside every other build area of the side stop being built. It deploys only stopped, on ground within
 * st_truck_slope of level, at least st_truck_enemy_gap from enemy buildings and not in a zone the enemy holds (include\st_factory.inc).
 * It takes no damage outside play, as the buildings. With st_win_truck 0 st_factory can buy a new one (st_truck_rebuild).
 *
 * THE VEHICLE FACTORY AND THE REPAIR DEPOT (5.1, M3) are kinds of this table (placeholder models until st_factory.mdl and st_depot.mdl
 * come): the factory needs a finished Barracks and Refinery, the depot a finished factory. Their work (the queues, requests, designs,
 * refits, the depot's repair) is st_factory's. Research 6 (Heavy Chassis) and 13 (Heavy Hull, after 6) are offered from M3.
 *
 * THE MG TOWER fires st_tower_rate rounds a second of st_tower_damage at the nearest enemy (players, soldiers of the other side,
 * neutral defenders, msscript's hostile monsters) within st_tower_range in clear sight; never at a cloaked one.
 *
 * THE BOTS. Every building is an entity "st_building" (an MG Tower's "turret", which the patched rcbot already takes for an enemy
 * of the other side: rcbot-patch CHANGE 7) with team, iuser1 kind, iuser2 state, fuser1 progress (include\st_field.inc,
 * docs\BOT_OBJECTIVES.txt 2.6). Bots do not build yet: a frame on a bot-only side builds itself.
 *
 * THE MAP'S OWN PIECES. An st_barricade entity ("kind" sandbags, barrier, hedgehog or wall; "team" 0, 1 or 2) or a cycler_sprite /
 * env_model of a barricade model becomes a destructible barricade each match; an st_prop entity ("model", "skin", "body",
 * "scale", angles) is a plain model, not solid and not shootable (the map clips it). Every models/h9/strategy model the map's
 * entities name is precached.
 *
 * ONLY IN STRATEGY. Everything waits for st_active(): elsewhere nothing is precached but on an h9_st_ map, no entity is made, the
 * commands pass the line on and no other mode changes. With ts_strategy missing the native filter lets it load, inert.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt). Nothing in
 * it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <tsm_api>
#include <st_api>
#include <h9_ai_sight>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_side>
#include <st_botwork>   // a bot at work holds the torch
#include <st_tower>
#include <st_vff>
#include <st_field>
#include <st_factory>   // ST_TRUCK_* and the deploy rules (8.8)
#include <st_smoke>
#include <st_farfire>
#include <st_menu>      // the Strategy window's Build, Research and Raze tabs, and the context rows of buildings, frames, the truck and nodes
#include <h9_vgui>

#define PLUGIN  "ST Build"
#define VERSION "0.1"
#define AUTHOR  "tsm"

// Printed by amx_st_buildings, so there is never any doubt which build is loaded.
#define SB_BUILD "0.1-m3truck"

#define SB_MAX         512                // buildings, frames, barricades (the map's included) and trucks on the map
#define SB_HANDS       32                 // AI soldiers at work at once, both sides together
#define SB_WMAX        8                  // most builders counted on one frame (st_build_workers is held to it)
#define SB_TICK        0.1
#define SB_TICK_MS     100
#define SB_TASK_TICK   72601
#define SB_NOBUILD     64
#define SB_SLOTS       (MAX_PLAYERS + 1)
#define SB_MM_LIFT     64                 // the match mode's pad count while st_build places one through it (place_matchmode)

// Engine values, spelled out.
#define SB_SOLID_NOT     0
#define SB_SOLID_BBOX    2
#define SB_MT_NONE       0
#define SB_RENDER_NORMAL 0
#define SB_RENDER_TEXTURE 2
#define SB_FX_NONE       0
#define SB_FX_SHELL      19
#define SB_EF_NODRAW     128
#define SB_DMG_BULLET    2
#define SB_DMG_BLAST     64
#define SB_DMG_NEVERGIB  4096

#define SB_SPR_BOOM   "sprites/zerogxplode.spr"
#define SB_SPR_SMOKE  "sprites/steam1.spr"
#define SB_SND_BOOM   "h9/strategy/collapse.wav"         // a building coming down (tools\strategy\match_sounds.py)
#define SB_SND_FALL   "h9/strategy/collapse_small.wav"   // a barricade
#define SB_SND_METAL  "debris/metal2.wav"
#define SB_SND_HAMMER "debris/metal1.wav"
#define SB_SND_DONE   "buttons/bell1.wav"
#define SB_SND_FIRE   "turret/tu_fire1.wav"
#define SB_SND_PLACE  "buttons/button9.wav"
#define SB_KIT_VIEW   "models/h9/v_sentrykit.mdl"   // reTS's weapon 50 in a player's hands (h9_sentrykit): its ghost is the sentry's
#define SB_TPAD_VIEW  "models/h9/v_teleporter.mdl"  // and weapon 53 (h9_teleporter): the pad's
#define SB_KIT_AGAIN  1.6                           // seconds from a placing to the next ghost: the hands lower it (1.33), then hold the weapon before

// The kinds' table (include\st_field.inc ST_KIND_*, 1 .. ST_KINDS). The building models are placeholders until the art comes: each
// row's art model is used where the game has it, else the placeholder, scaled. The barricades are the art already made.
new const g_kkey[ST_KINDS + 1][] = { "", "truck", "barracks", "refinery", "armory", "tower", "sandbags", "barrier", "hedgehog", "wall", "lab", "sentry", "pad",
	"factory", "depot", "radar", "helipad", "aatower", "supplydepot", "atgun" };
// the Radar Mast's dish: its own model, turning on the mast's turntable while the mast is finished and standing
#define SB_DISH_MODEL  "models/h9/strategy/st_radar_dish.mdl"
#define SB_DISH_Z      224.0
#define SB_DISH_TURN   45.0   // degrees a second
#define SB_SPR_RING    "sprites/laserbeam.spr"
new bool:g_dish_ok, g_spr_ring;
new g_dish[SB_MAX];   // a mast's dish, by building slot
new Float:g_ring_at[SB_SLOTS];   // when a placer was last drawn the mast's ring
new const g_kname[ST_KINDS + 1][] = { "", "Command Truck", "Barracks", "Refinery", "Armory", "MG Tower", "Sandbag line", "Concrete barrier",
	"Tank trap", "Wall section", "Research Lab", "Sentry turret", "Teleporter", "Vehicle Factory", "Repair Depot", "Radar Mast", "Helipad", "Anti-Air Tower", "Supply Depot", "Anti-Tank Gun" };
new const g_kart[ST_KINDS + 1][] = { "", "models/h9/strategy/st_truck.mdl", "models/h9/strategy/st_barracks.mdl", "models/h9/strategy/st_refinery.mdl",
	"models/h9/strategy/st_armory.mdl", "models/h9/strategy/st_tower.mdl", "models/h9/strategy/st_sandbags.mdl", "models/h9/strategy/st_barrier.mdl",
	"models/h9/strategy/st_hedgehog.mdl", "models/h9/strategy/st_scrapwall.mdl", "models/h9/strategy/st_lab.mdl", "", "",
	"models/h9/strategy/st_factory.mdl", "models/h9/strategy/st_depot.mdl", "models/h9/strategy/st_radar.mdl",
	"models/h9/strategy/st_helipad.mdl", "models/h9/strategy/st_aatower.mdl", "models/h9/strategy/st_supplydepot.mdl", "models/h9/strategy/st_atgun.mdl" };
new const g_kstand[ST_KINDS + 1][] = { "", "models/h9/homebox.mdl", "models/arp/craftbench.mdl", "models/arp/smelter.mdl", "models/arp/gunbench.mdl",
	"models/tsm_turret_blue.mdl", "models/h9/homebox.mdl", "models/h9/homebox.mdl", "models/h9/homebox.mdl", "models/h9/homebox.mdl",
	"models/arp/medbench.mdl", "models/tsm_turret_blue.mdl", "models/tsm_tpad_1.mdl", "models/arp/craftbench.mdl", "models/tsm_tpad_1.mdl", "models/h9/homebox.mdl", "models/tsm_tpad_1.mdl", "models/tsm_turret_blue.mdl", "models/h9/homebox.mdl", "models/tsm_turret_blue.mdl" };
new const Float:g_kscale[ST_KINDS + 1] = { 1.0, 2.2, 3.0, 2.5, 2.0, 1.0, 0.7, 0.9, 0.7, 1.3, 2.5, 1.0, 1.0, 3.5, 3.0, 3.0, 5.0, 1.3, 3.0, 1.0 };
// Footprints: half the length (x, along the model) and width (y), and the height. The five base buildings are the art's measured
// sizes (barracks 384x256x160, refinery 126x126x96, armory 128x92x90, tower 64x60x78, lab 152x122x150), no margin. The Vehicle Factory
// is its hall with the control room and plant room either side, to the eaves (320x288x176); its apron (2.5 high, out to ST_FACTORY_PAD)
// is driven on and its crane runway is overhead (186 up), so both stand outside the box on purpose. The Repair Depot is its service
// yard (128x224x100: pumps, tanks, store, crane pedestal); its bay in front (flat, centred on ST_DEPOT_PAD) is driven on and the
// crane's jib is overhead, so they stand outside it. (export-weapons\strategy\buildings\factory.mjs, depot.mjs)
new const Float:g_khx[ST_KINDS + 1] = { 0.0, 64.0, 192.0, 63.0, 64.0, 32.0, 32.0, 48.0, 24.0, 48.0, 76.0, 16.0, 32.0, 160.0, 64.0, 48.0, 240.0, 34.0, 96.0, 49.0 };
new const Float:g_khy[ST_KINDS + 1] = { 0.0, 64.0, 128.0, 63.0, 46.0, 30.0, 9.0, 12.0, 22.0, 6.0, 61.0, 16.0, 32.0, 144.0, 112.0, 40.0, 240.0, 34.0, 96.0, 49.0 };
new const Float:g_khz[ST_KINDS + 1] = { 0.0, 100.0, 160.0, 96.0, 90.0, 78.0, 40.0, 40.0, 38.0, 72.0, 150.0, 52.0, 6.0, 176.0, 100.0, 224.0, 4.0, 108.0, 122.0, 70.0 };
// The sheet's numbers (5.1, 6.1), changed by st_cost lines.
new g_kcost[ST_KINDS + 1] = { 0, 0, 350, 300, 200, 150, 15, 25, 20, 40, 500, 0, 60, 700, 300, 400, 800, 500, 300, 300 };
new g_khp[ST_KINDS + 1] = { 0, 8000, 3000, 2500, 1500, 1000, 400, 800, 1200, 1500, 2500, 400, 200, 4000, 2000, 1500, 3000, 1200, 2000, 1000 };
new g_ktime[ST_KINDS + 1] = { 0, 0, 45, 40, 30, 20, 5, 8, 6, 12, 60, 0, 0, 75, 40, 45, 75, 30, 40, 30 };
new g_kcap[ST_KINDS + 1] = { 0, 1, 4, 0, 3, 8, 0, 0, 0, 0, 1, 6, 16, 2, 2, 1, 1, 2, 3, 4 };
// The kind the core's building table is told (st_building_register): st_api.inc's ST_BLD_* (st_loadout finds the Armories by it).
new const g_kbld[ST_KINDS + 1] = { 0, 0, ST_BLD_BARRACKS, ST_BLD_REFINERY, ST_BLD_ARMORY, ST_BLD_MG_TOWER, 0, 0, 0, 0, ST_BLD_LAB, ST_BLD_SENTRY, ST_BLD_PAD,
	ST_BLD_FACTORY, ST_BLD_DEPOT, ST_BLD_RADAR, ST_BLD_HELIPAD, ST_BLD_ROCKET_TOWER, ST_BLD_SUPPLYDEPOT, ST_BLD_ATGUN };
new g_kmodel[ST_KINDS + 1][64];   // what the precache found
new Float:g_kmscale[ST_KINDS + 1];
new bool:g_kmodel_ok[ST_KINDS + 1];

new g_hand[SB_HANDS], g_hand_ent[SB_HANDS], g_hand_rate[SB_HANDS], Float:g_hand_until[SB_HANDS];   // AI soldiers at work: on what, how fast, until when
new g_cv_rad_truck, g_cv_rad_bar, g_cv_bar_zones, g_cv_enemy_gap, g_cv_workers, g_cv_auto, g_cv_eng_rate, g_cv_repair, g_cv_repair_pause;
new g_cv_bdmg_bullet, g_cv_bdmg_frame, g_cv_bdmg_monster, g_cv_warn, g_cv_wreck, g_cv_bar_max, g_cv_bar_reach, g_cv_frames_max;
new g_cv_place_cd, g_cv_raze_time, g_cv_raze_refund, g_cv_raze_frame, g_cv_raze_hurt, g_cv_bounty, g_cv_node_wreck, g_cv_cmd_reach;
new g_cv_start_bar, g_cv_eng_range, g_cv_place_range, g_cv_slope, g_cv_spawn_gap, g_cv_node_gap, g_cv_boom_dmg, g_cv_boom_rad;
new g_cv_tower_classic, g_cv_tower_aim, g_cv_tower_turn, g_cv_tower_spread, g_cv_tower_vehicles, g_cv_tower_armour, g_cv_tower_trail, g_cv_tower_man;
new g_tw_target[SB_MAX], Float:g_tw_since[SB_MAX], Float:g_tw_seen[SB_MAX], Float:g_tw_yaw[SB_MAX], Float:g_tw_pitch[SB_MAX], Float:g_tw_step[SB_MAX];
new g_tw_round[SB_MAX];
new Float:g_far_at[SB_MAX];        // st_farfire: when those far away are told of a tower's fire again
new g_aa_target[SB_MAX], g_aa_seq[SB_MAX], Float:g_aa_look[SB_MAX];
new g_cv_aa_max, g_cv_aa_reload;
// the Anti-Tank Gun: its target is a handle of st_vehicles' table (g_tw_target), its aim leads what moves
new Float:g_at_pos[SB_MAX][3], Float:g_at_vel[SB_MAX][3], Float:g_at_when[SB_MAX], Float:g_at_look[SB_MAX], bool:g_at_seen[SB_MAX];
new Float:g_at_told[SB_SLOTS];
new g_cv_at, g_cv_at_max, g_cv_at_dmg, g_cv_at_splash, g_cv_at_radius, g_cv_at_reload, g_cv_at_range, g_cv_at_turn, g_cv_at_aim, g_cv_at_spread, g_cv_at_man;
new bool:g_tw_tall;   // the manned tower's model: the gun is 94 up, its muzzle 42 out (export-weapons ... mgtower/new/rig.json)
#define SB_TW_EYE      42.0   // the gun's height over the origin, the first model
#define SB_TW_EYE_T    94.0   // ... the manned tower's
#define SB_TW_PIVOT_T   5.0   // its pitch pivot, out from the middle
#define SB_TW_PIVOTZ_T 92.0
#define SB_TW_BORE_T   37.0   // its muzzle from the pivot, along the gun
#define SB_TW_HANDS     3.0   // a man at the gun turns it this much faster than st_tower_turn
#define SB_TW_THERE     8.0   // degrees between his look and the gun within which it fires
#define SB_TW_CLOSE   160.0   // the nearest a round's aim lies from his eye
#define SB_TW_OVER_T    2.0   // ... and over it
new g_cv_tower_dmg, g_cv_tower_rate, g_cv_tower_range, g_cv_bar_enemy;
new g_cv_res_refund, g_cv_res_partial, g_cv_bar_res_hp, g_cv_demo_fuse, g_cv_demo_damage, g_cv_eng_turrets;

// The match mode's own pieces an Engineer placed from the kit (ts_matchmode's sentry turret and transporter pad): watched, so the core
// hears when they go (destroyed, packed up, cleared by the match mode).
#define SB_ADOPT_MAX 128
new g_ad_ent[SB_ADOPT_MAX];
new g_ad_kind[SB_ADOPT_MAX];
new g_ad_side[SB_ADOPT_MAX];
new g_ad_handle[SB_ADOPT_MAX];

// RESEARCH (7): one item at a time a side, at a finished Research Lab, paid in full as it starts. What is finished is st_loadout's to
// keep (st_research_set). An item with a cvar in g_res_cvar is offered while that is not 0 (14, 18 and 19: their plugins register them).
#define SB_RES_ITEMS 20
#define SB_RES_PAGE 8        // of them on one page of the window
new const g_res_name[SB_RES_ITEMS + 1][] = { "", "Field Armour", "Improved Arms", "Anti-Armour Rockets", "Demolitions",
	"Reinforced Barricades", "Heavy Chassis", "Ballistics", "Walker Program", "Rotor Flight", "Gunship Armament", "Energy Weapons",
	"Orbital Lance", "Heavy Hull", "Combat Shielding",
	"Smoke and Flares", "Reactive Armour", "Cage Armour", "Mines", "Anti-Air", "Logistics Management" };
new const g_res_cost[SB_RES_ITEMS + 1] = { 0, 300, 400, 400, 350, 250, 700, 600, 800, 900, 900, 600, 1200, 500, 1500, 400, 500, 250, 400, 400, 500 };
new const g_res_time[SB_RES_ITEMS + 1] = { 0, 60, 90, 90, 60, 60, 120, 120, 150, 150, 150, 120, 180, 90, 240, 90, 90, 60, 90, 90, 60 };
// M3: Heavy Chassis and Heavy Hull (the tanks); M4: Orbital Lance after Energy Weapons (st_lance.amxx; the Radar Mast is not built yet)
new const g_res_need[SB_RES_ITEMS + 1] = { 0, 0, 0, 0, 0, 0, 0, 6, 6, 0, 9, 2, 11, 6, 11, 3, 4, 3, 4, 3, 0 };
new const g_res_cvar[SB_RES_ITEMS + 1][] = { "", "", "", "", "", "", "", "st_tech_arty", "st_tech_walker", "st_tech_heli", "st_tech_gunship", "",
	"", "", "st_tech_shield", "st_tech_smoke", "st_tech_reactive", "st_tech_cage", "st_tech_mines", "st_tech_aa",
	"st_supply" };
new g_res_item[ST_SIDES + 1];
new g_res_work[ST_SIDES + 1];
new g_res_full[ST_SIDES + 1];
new g_res_paid[ST_SIDES + 1];
new g_res_keys[SB_SLOTS][10];

// DEMOLITION CHARGES (the Breacher's kit gadget, st_kit_gadget): planted on an enemy building, they go off st_demo_fuse later.
#define SB_DEMO_MAX 32
#define SB_DEMO_HERE 3   // the AI's charges on one building at a time
#define SB_DEMO_MDL "models/h9/strategy/st_charge.mdl"
new g_demo_ent[SB_DEMO_MAX];
new g_demo_slot[SB_DEMO_MAX];
new g_demo_by[SB_DEMO_MAX];
new Float:g_demo_at[SB_DEMO_MAX];
new g_demo_used[SB_SLOTS];
new g_demo_veh[SB_DEMO_MAX];              // on a command truck: its entity, no slot
new g_cv_ai_charge;
new Float:g_unit_charge[4097];             // by entity: when that soldier last planted one
new bool:g_demo_mdl;

new bool:g_have_core = true;
new bool:g_strategy_map;
new bool:g_loaded;           // the map's nobuild volumes are read
new g_maxplayers;
new g_spr_boom, g_spr_smoke;
new g_ticks;

// The buildings, by slot.
new g_ent[SB_MAX];
new g_kind[SB_MAX];
new g_side[SB_MAX];
new g_state[SB_MAX];
new g_prev[SB_MAX];          // the state a raze will go back to if it is cancelled
new Float:g_hp[SB_MAX];
new Float:g_maxhp[SB_MAX];
new g_work[SB_MAX];
new g_full[SB_MAX];
new g_cost[SB_MAX];
new g_handle[SB_MAX];        // the core's building handle (0: a barricade or the truck)
new g_spawn[SB_MAX];         // the core's spawn point (a barracks)
new bool:g_spawn_open[SB_MAX];
new g_node[SB_MAX];          // a refinery's node
new Float:g_yaw[SB_MAX];
new Float:g_last_hit[SB_MAX];
new Float:g_warn_at[SB_MAX];
new Float:g_until[SB_MAX];   // a raze's end, a wreck's end
new Float:g_shot_at[SB_MAX];
new g_stage[SB_MAX];
new bool:g_outside[SB_MAX];  // a frame outside every build area of its side (the truck packed up, 8.8): it is not built up
new g_wcount[SB_MAX];
new g_wrate[SB_MAX][SB_WMAX];
new g_truck_slot[ST_SIDES + 1];         // the M1 static truck's slot (st_truck_vehicle 0, or no vehicle could be made), -1 none
// THE DRIVABLE COMMAND TRUCK (M3, 8.8): reTS's h9_veh_truck, made through st_vehicles. It is the side's st_truck (the core's win
// target, the radar's, the view's), deploys and undeploys (ST_TRUCK_*), and only the commander drives it (h9_veh_driver).
new g_truck_veh[ST_SIDES + 1];          // its entity, 0 none
new g_truck_state[ST_SIDES + 1];        // ST_TRUCK_*
new Float:g_truck_until[ST_SIDES + 1];  // when a deploy or undeploy ends
new g_truck_driver[ST_SIDES + 1];       // the h9_veh_driver value last set (who may drive: the commander; -1 nobody)
new bool:g_truck_dead[ST_SIDES + 1];    // its destruction was told
new bool:g_have_veh = true;  // st_vehicles is loaded (st_vehicle_spawn); cleared by the native filter
new bool:g_have_sentry = true;   // st_sentry is loaded (st_sentry_place); cleared by the native filter
new bool:g_have_tpad = true;     // st_tpad is loaded (st_tpad_place); likewise
new g_cv_truck_veh, g_cv_truck_deploy, g_cv_truck_gap, g_cv_truck_slope, g_cv_truck_reach;
#define SB_GUARD_MAX 8
new g_guard[SB_MAX][SB_GUARD_MAX];   // a barracks' guards: msscript soldier entities (they stay when it falls, and do not come back)
new g_cv_guards, g_cv_guards_max, g_cv_guard_cost;

// The players: the ghost of what they place, the build tool's last word, what they last placed.
new g_ghost[SB_SLOTS];
new g_gkind[SB_SLOTS];
new g_gturn[SB_SLOTS];
new bool:g_gclick[SB_SLOTS];      // a ghost placed by the mouse (place_start): left click places, right click or reload turns, E cancels
new g_gmiss[SB_SLOTS];             // of those buttons, the ones the last command came without (fw_cmdstart)
new bool:g_ghold[SB_SLOTS];       // the ghost of the sentry kit in his hands (weapon 50, h9_sentrykit): out while he holds it; E is his own then
new Float:g_hold_at[SB_SLOTS];    // no such ghost before this: the placing and the next kit's draw run
new g_gheld[SB_SLOTS];             // of those presses, the ones still held: kept from the game until he lets go, also once the ghost is gone
new g_gbtn[SB_SLOTS];              // his buttons at the last command while such a ghost stands (a press is a button new since)
new g_gwhy[SB_SLOTS];
new g_gnode[SB_SLOTS];
new Float:g_gorg[SB_SLOTS][3];
new Float:g_gyaw[SB_SLOTS];
new Float:g_place_at[SB_SLOTS];
new g_ai_side;                 // place_check's side while the AI commander asks (no player: the block at the end); 0 a player's
new Float:g_ai_place_at[ST_SIDES + 1];    // its placing cooldown, a side
new g_ai_driver[ST_SIDES + 1];            // the bot it lets drive the command truck
new g_tool_ent[SB_SLOTS];
new g_tool_rate[SB_SLOTS];
new Float:g_tool_until[SB_SLOTS];
new g_raze_slot[SB_SLOTS];
new g_menu_kinds[SB_SLOTS][10];   // what each key of the open build menu places (0 none)
new bool:g_menu_bars[SB_SLOTS];   // the barricades' page is open
new Float:g_bar_told[SB_SLOTS];
new g_fw_pack;                    // FM_AddToFullPack while a ghost stands
// The commander's top-down view (st_command.amxx): his ghost stands at the point under his cursor, not at his aim.
new bool:g_rts[SB_SLOTS];
new Float:g_rts_at[SB_SLOTS][3];
new Float:g_rts_yaw[SB_SLOTS];    // the camera's yaw: a ghost faces the camera as it faces a placer

// func_st_nobuild volumes and [nobuild] lines.
new g_nb_n;
new Float:g_nb_min[SB_NOBUILD][3];
new Float:g_nb_max[SB_NOBUILD][3];

// The map's own barricades (st_barricade entities, and the barricade models a map stands as cycler_sprite props), made again each match.
#define SB_MAPBAR 256
new g_mb_n;
new g_mb_kind[SB_MAPBAR];
new g_mb_side[SB_MAPBAR];
new Float:g_mb_org[SB_MAPBAR][3];
new Float:g_mb_yaw[SB_MAPBAR];

// The map's static props (st_prop: a model, not solid, not shootable; the map clips it itself), stood as the map loads.
#define SB_PROP_MAX 512
new g_pr_n;
new g_pr_model[SB_PROP_MAX][64];
new Float:g_pr_org[SB_PROP_MAX][3];
new Float:g_pr_ang[SB_PROP_MAX][3];
new g_pr_skin[SB_PROP_MAX];
new g_pr_body[SB_PROP_MAX];
new Float:g_pr_scale[SB_PROP_MAX];

new g_menu_build, g_menu_raze;

new const g_reason[ST_PLACE_COUNT][] = {
	"It can stand here.", "No room here.", "No floor here.", "The ground is too steep.", "The ground is too uneven.",
	"It would shut a passage.", "Too near a spawn point.", "Too near a resource node.", "Beside a door, ladder or button.",
	"Outside your side's build area.", "Too near an enemy building.", "Inside a zone the enemy holds.", "Nothing may be built here.",
	"A wreck is in the way.", "Too many unbuilt frames.", "Your side has as many as it may.", "It needs a finished building first.",
	"The pool cannot pay for it.", "A refinery goes on a free resource node.", "The node's zone is still defended.",
	"The node's zone is being taken.", "Wait a moment.", "Your side has no command truck.", "Go to your command truck to build."
};

/* ---- start ------------------------------------------------------------------------------------- */

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_build");
	register_native("st_build_menu", "nat_build_menu");
	register_native("st_ai_place", "nat_ai_place");
	register_native("st_ai_raze", "nat_ai_raze");
	register_native("st_ai_research", "nat_ai_research");
	register_native("st_ai_truck", "nat_ai_truck");
	register_native("st_ai_truck_driver", "nat_ai_truck_driver");
	register_native("st_build_kind", "nat_build_kind");
	register_native("st_build_count", "nat_build_count");
	register_native("st_research_item", "nat_research_item");
	register_native("st_build_work", "nat_build_work");
	register_native("st_barracks_guard", "nat_barracks_guard");
	register_native("st_build_charge", "nat_build_charge");
	// the commander's top-down view (st_command.amxx; st_api.inc's block of st_build's natives)
	register_native("st_build_aim", "nat_build_aim");
	register_native("st_build_place", "nat_build_place");
	register_native("st_build_cancel", "nat_build_cancel");
	register_native("st_build_turn", "nat_build_turn");
	register_native("st_build_ghost", "nat_build_ghost");
	register_native("st_build_raze_at", "nat_build_raze_at");
	register_native("st_build_research", "nat_build_research");
	register_native("st_truck_state", "nat_truck_state");
	register_native("st_truck_rebuild", "nat_truck_rebuild");
}

public native_filter(const name[], index, trap)
{
	if (!trap || equal(name, "st_menu_", 8))
	{
		return PLUGIN_HANDLED;   // st_menu missing: the menus of this plugin stand (every call is behind st_menu_live)
	}
	if (equal(name, "st_vfx_", 7))
	{
		return PLUGIN_HANDLED;   // st_vfx missing: the tower's rounds keep the engine's tracer
	}
	if (equal(name, "st_vehicle_", 11))
	{
		g_have_veh = false;   // st_vehicles missing: the M1 static truck stands in
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_sentry_", 10))
	{
		g_have_sentry = false;   // st_sentry missing: no sentry is placed
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_tpad_", 8))
	{
		g_have_tpad = false;   // st_tpad missing: a pad is the match mode's, under its Engineer's feet
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3) || equal(name, "tsm_", 4))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

bool:strategy_map()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (equali(map, "h9_st_", 6))
	{
		return true;
	}
	new dir[64], path[128];
	get_configsdir(dir, charsmax(dir));
	formatex(path, charsmax(path), "%s/strategy/%s.ini", dir, map);
	return file_exists(path) != 0;
}

public plugin_precache()
{
	h9vgui_precache();
	g_strategy_map = strategy_map();
	if (!g_strategy_map)
	{
		return;
	}
	map_models();
	for (new k = 1; k <= ST_KINDS; k++)
	{
		if (g_kart[k][0] && file_exists(g_kart[k], true))
		{
			copy(g_kmodel[k], charsmax(g_kmodel[]), g_kart[k]);
			g_kmscale[k] = 1.0;
		}
		else
		{
			copy(g_kmodel[k], charsmax(g_kmodel[]), g_kstand[k]);
			g_kmscale[k] = g_kscale[k];
		}
		g_kmodel_ok[k] = file_exists(g_kmodel[k], true) != 0;
		if (k == ST_KIND_TOWER && g_kmodel_ok[k] && equal(g_kmodel[k], g_kart[k]))
		{
			g_tw_tall = model_has_attachments(g_kmodel[k]);
		}
		if (g_kmodel_ok[k])
		{
			precache_model(g_kmodel[k]);
		}
	}
	if (file_exists("models/tsm_turret_red.mdl", true))
	{
		precache_model("models/tsm_turret_red.mdl");
	}
	if (file_exists("models/tsm_tpad_2.mdl", true))
	{
		precache_model("models/tsm_tpad_2.mdl");
	}
	g_spr_boom = precache_model(SB_SPR_BOOM);
	g_dish_ok = file_exists(SB_DISH_MODEL, true) != 0;
	if (g_dish_ok)
	{
		precache_model(SB_DISH_MODEL);
	}
	g_spr_ring = precache_model(SB_SPR_RING);
	g_spr_smoke = precache_model(SB_SPR_SMOKE);
	precache_sound(SB_SND_BOOM);
	precache_sound(SB_SND_FALL);
	precache_sound(SB_SND_METAL);
	precache_sound(SB_SND_HAMMER);
	precache_sound(SB_SND_DONE);
	precache_sound(SB_SND_FIRE);
	precache_sound(SB_SND_PLACE);
	precache_sound("buttons/blip1.wav");
	g_demo_mdl = file_exists(SB_DEMO_MDL, true) != 0;
	if (g_demo_mdl)
	{
		precache_model(SB_DEMO_MDL);
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_cv_rad_truck    = register_cvar("st_build_radius_truck",    "4000");   // build area round the truck (a base's radius wins)
	g_cv_rad_bar      = register_cvar("st_build_radius_barracks", "2500");   // and round each finished barracks
	g_cv_enemy_gap    = register_cvar("st_build_enemy_gap",       "1200");   // nothing this close to an enemy building or frame
	g_cv_workers      = register_cvar("st_build_workers",         "4");      // builders that stack on one frame (at most 8)
	g_cv_auto         = register_cvar("st_build_auto",            "0.25");   // a frame's own speed with nobody on it (0 none)
	g_cv_eng_rate     = register_cvar("st_build_eng_rate",        "2.0");    // an engineer builds and repairs this many times as fast
	g_cv_repair       = register_cvar("st_repair_rate",           "40");     // hp a second one builder repairs
	g_cv_repair_pause = register_cvar("st_repair_pause",          "3");      // seconds after a hit before repair works
	g_cv_bdmg_bullet  = register_cvar("st_bdmg_bullet",           "0.10");   // share of bullet damage a building takes
	g_cv_bdmg_frame   = register_cvar("st_bdmg_frame",            "1.5");    // a frame takes this times every hit
	g_cv_bdmg_monster = register_cvar("st_bdmg_monster",          "0.33");   // a monster's (defender's, mutant's) hit counts this much
	g_cv_warn         = register_cvar("st_attack_warn",           "20");     // seconds between "under attack" warnings per building
	g_cv_wreck        = register_cvar("st_wreck_time",            "60");     // seconds a wreck stays
	g_cv_bar_max      = register_cvar("st_barricade_max",         "60");     // barricades per side, frames included
	g_cv_bar_zones    = register_cvar("st_barracks_zones",        "0");      // 1: a barracks may also stand in a zone its side holds
	g_cv_bar_reach    = register_cvar("st_barricade_reach",       "2000");   // barricades also within this of a held zone's centre
	g_cv_frames_max   = register_cvar("st_frames_max",            "4");      // unbuilt building frames at once
	g_cv_place_cd     = register_cvar("st_place_cooldown",        "1.0");    // seconds between one player's placements
	g_cv_raze_time    = register_cvar("st_raze_time",             "10");     // seconds to raze a building
	g_cv_raze_refund  = register_cvar("st_raze_refund",           "0.5");    // refund: a finished building or a barricade
	g_cv_raze_frame   = register_cvar("st_raze_refund_frame",     "0.75");   // refund: an unbuilt frame
	g_cv_raze_hurt    = register_cvar("st_raze_hurt",             "0.5");    // no refund under this share of health
	g_cv_bounty       = register_cvar("st_kill_bounty",           "0.25");   // share of a destroyed enemy building's cost to the pool
	g_cv_node_wreck   = register_cvar("st_node_wreck_time",       "30");     // seconds before a destroyed refinery's node takes a new one
	g_cv_cmd_reach    = register_cvar("st_cmd_menu_reach",        "512");    // M1: the commander builds within this of his truck
	g_cv_start_bar    = register_cvar("st_start_barracks",        "1");      // each side starts with a free, finished barracks
	g_cv_eng_range    = register_cvar("st_eng_range",             "96");     // how near a builder works (E, the tool)
	g_cv_place_range  = register_cvar("st_place_range",           "1024");   // how far the ghost goes from the placer's eyes
	g_cv_slope        = register_cvar("st_build_slope",           "30");     // the steepest ground anything stands on, degrees
	g_cv_spawn_gap    = register_cvar("st_place_spawn_gap",       "160");    // nothing this close to a spawn point
	g_cv_node_gap     = register_cvar("st_place_node_gap",        "256");    // nothing but a refinery this close to a node
	g_cv_boom_dmg     = register_cvar("st_boom_damage",           "150");    // a destroyed building's blast
	g_cv_boom_rad     = register_cvar("st_boom_radius",           "300");
	g_cv_tower_dmg    = register_cvar("st_tower_damage",          "16");     // the MG Tower: damage a round
	g_cv_tower_rate   = register_cvar("st_tower_rate",            "8");      // rounds a second
	g_cv_tower_range  = register_cvar("st_tower_range",           "1500");
	g_cv_tower_classic = register_cvar("st_tower_classic",        "0");      // 1: the old tower (at once, every round true, plain tracer)
	g_cv_tower_aim    = register_cvar("st_tower_aim_time",        "0.5");    // seconds from picking a target to the first round
	g_cv_tower_turn   = register_cvar("st_tower_turn",            "120");    // degrees a second the head turns
	g_cv_tower_spread = register_cvar("st_tower_spread",          "2.0");    // degrees: a round's cone, half angle
	g_cv_tower_vehicles = register_cvar("st_tower_vehicles",      "1");      // 1: it shoots manned enemy buggies, trucks, helicopters
	g_cv_tower_armour = register_cvar("st_tower_armour",          "1");      // 1: tanks and other armour too (a tenth of a round gets through, a man in a hatch is hit whole)
	g_cv_tower_trail  = register_cvar("st_tower_trail_every",     "2");      // draw the M60's bullet for every Nth round
	g_cv_tower_man    = register_cvar("st_tower_man",             "1");      // 1: a player may take the gun (mp.dll reads it)
	g_cv_aa_max = register_cvar("st_aa_tower_max", "2");                     // Anti-Air Towers a side
	g_cv_aa_reload = register_cvar("st_aa_tower_reload", "8");               // seconds between its missiles
	g_cv_at        = register_cvar("st_atgun",            "1");      // 1: the Anti-Tank Gun may be placed, and shoots
	g_cv_at_max    = register_cvar("st_atgun_max",        "4");      // Anti-Tank Guns a side
	g_cv_at_dmg    = register_cvar("st_atgun_damage",     "850");    // what its shell does to what it strikes
	g_cv_at_splash = register_cvar("st_atgun_splash",     "60");     // and the blast to who is near it
	g_cv_at_radius = register_cvar("st_atgun_radius",     "120");    // how far the blast goes
	g_cv_at_reload = register_cvar("st_atgun_reload",     "5");      // seconds between its shots
	g_cv_at_range  = register_cvar("st_atgun_range",      "3000");
	g_cv_at_turn   = register_cvar("st_atgun_turn",       "40");     // degrees a second it turns by itself; twice that with a player at it
	g_cv_at_aim    = register_cvar("st_atgun_aim_time",   "1.0");    // seconds from picking a target to the first shot
	g_cv_at_spread = register_cvar("st_atgun_spread",     "0.3");    // degrees: its own shots' cone, half angle
	g_cv_at_man    = register_cvar("st_atgun_man",        "2");      // 0: nobody sits at it; 1: a soldier; 2: and a player may take it (mp.dll reads it)
	register_cvar("st_tower_man_back",        "20");                         // seconds until a shot gunner's place is filled (mp.dll reads it)
	g_cv_bar_enemy    = register_cvar("st_barracks_enemy",        "300");    // a barracks takes nobody while an enemy is this close
	g_cv_res_refund   = register_cvar("st_research_refund",       "1.0");    // a cancelled research item before progress gives this back
	g_cv_res_partial  = register_cvar("st_research_refund_partial", "0.5");  // and after
	register_cvar("st_tech_arty",     "1");   // research 7, Ballistics: 0 not offered in the Lab, and what only it opens is gone
	register_cvar("st_tech_walker",   "1");   // 8, Walker Program
	register_cvar("st_tech_heli",     "1");   // 9, Rotor Flight: the Helipad and the transport helicopter
	register_cvar("st_tech_gunship",  "1");   // 10, Gunship Armament: the gunship, at the Helipad
	register_cvar("st_tech_smoke",    "1");   // 15, Smoke and Flares
	register_cvar("st_tech_reactive", "1");   // 16, Reactive Armour
	register_cvar("st_tech_cage",     "1");   // 17, Cage Armour
	g_cv_bar_res_hp   = register_cvar("st_barricade_research_hp", "0.5");    // Reinforced Barricades: this much more health
	g_cv_demo_fuse    = register_cvar("st_demo_fuse",             "8");      // seconds on a demolition charge
	g_cv_ai_charge    = register_cvar("st_ai_charge_gap",         "40");     // seconds between two charges of one AI soldier; 0 none
	g_cv_demo_damage  = register_cvar("st_demo_damage",           "600");    // its damage to the building it is on
	g_cv_eng_turrets  = register_cvar("st_eng_turret_max",        "6");      // the match mode's sentry turrets a side may have
	g_cv_guards       = register_cvar("st_barracks_guards",       "2");      // free soldiers beside a barracks when it finishes building
	g_cv_guards_max   = register_cvar("st_barracks_guards_max",   "4");      // the most the commander can refill a barracks' guard to (at most 8)
	g_cv_guard_cost   = register_cvar("st_barracks_guard_cost",   "50");     // credits a reinforcement soldier costs (0 free)
	g_cv_truck_veh    = register_cvar("st_truck_vehicle",         "1");      // 1: the command truck is the drivable h9_veh_truck; 0: M1's static one
	g_cv_truck_deploy = register_cvar("st_truck_deploy",          "10");     // seconds to deploy or undeploy the command truck (8.8)
	g_cv_truck_gap    = register_cvar("st_truck_enemy_gap",       "2500");   // it deploys no nearer an enemy building than this
	g_cv_truck_slope  = register_cvar("st_truck_slope",           "15");     // and on ground no steeper than this, degrees
	g_cv_truck_reach  = register_cvar("st_truck_deploy_reach",    "300");    // the commander deploys or packs it up aboard, or within this of it (0: anywhere)

	register_srvcmd("st_cost", "srv_cost", -1, "<kind> <cost> <health> <build seconds> <cap> - STRATEGY: a building's numbers");
	register_clcmd("say .build", "cmd_build");
	register_clcmd("say_team .build", "cmd_build");
	register_clcmd("st_build", "cmd_build");
	register_clcmd("say .raze", "cmd_raze");
	register_clcmd("say_team .raze", "cmd_raze");
	register_clcmd("st_raze", "cmd_raze");
	register_clcmd("say .research", "cmd_research");
	register_clcmd("say_team .research", "cmd_research");
	register_clcmd("st_research", "cmd_research");
	register_clcmd("say .demo", "cmd_demo");
	register_clcmd("say_team .demo", "cmd_demo");
	register_clcmd("st_demo", "cmd_demo");
	// The match mode's own .turret and .transporter go through the kit on a Strategy map (paid, capped, registered): st_build loads
	// before ts_matchmode, so these are asked first; elsewhere they pass the line on and the match mode has it as before.
	register_clcmd("say .turret", "cmd_kit_turret");
	register_clcmd("say_team .turret", "cmd_kit_turret");
	register_clcmd("turret", "cmd_kit_turret");
	register_clcmd("say .transporter", "cmd_kit_pad");
	register_clcmd("say_team .transporter", "cmd_kit_pad");
	register_clcmd("transporter", "cmd_kit_pad");
	register_clcmd("say .teleporter", "cmd_kit_pad");
	register_clcmd("say_team .teleporter", "cmd_kit_pad");
	register_clcmd("teleporter", "cmd_kit_pad");
	register_concmd("amx_st_buildings", "cmd_status", ADMIN_KICK, "- STRATEGY: every building, frame and barricade");
	register_clcmd("say .deploy", "cmd_deploy");
	register_clcmd("say_team .deploy", "cmd_deploy");
	register_clcmd("say .undeploy", "cmd_deploy");
	register_clcmd("say_team .undeploy", "cmd_deploy");
	register_clcmd("st_truck_deploy", "cmd_deploy");

	g_menu_build = register_menuid("ST Build");
	g_menu_raze = register_menuid("ST Raze");
	register_menucmd(g_menu_build, 1023, "menu_build");
	register_menucmd(g_menu_raze, 1023, "menu_raze");
	register_menucmd(register_menuid("ST Research"), 1023, "menu_research");
	register_menucmd(register_menuid("ST More"), 1023, "menu_more");
	RegisterHam(Ham_Spawn, "player", "fw_spawn", 1);
	register_forward(FM_CmdStart, "fw_cmdstart", 0);   // a ghost placed by the mouse (place_start); one check a command otherwise

	RegisterHam(Ham_TakeDamage, "func_breakable", "fw_damage", 0);
	register_cvar("st_sandbag_crush", "1");   // 1: tanks (20 t and up) run over the other side's sandbag lines (mp.dll reads it, h9_vehicle.cpp RunsOverBags); 0: they stop them
	if (g_strategy_map)
	{
		// the drivable truck takes no damage outside play (2.1), as the buildings: only where reTS has the vehicle class
		new probe = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "h9_veh_truck"));
		if (probe > 0 && pev_valid(probe))
		{
			engfunc(EngFunc_RemoveEntity, probe);
			RegisterHam(Ham_TakeDamage, "h9_veh_truck", "fw_truck_damage", 0);
		}
	}
	h9vgui_init("stb");
	g_maxplayers = get_maxplayers();
	for (new s = 0; s < SB_MAX; s++)
	{
		g_ent[s] = 0;
	}
}

/// "st_cost <kind> <cost> <health> <build seconds> <cap>": a kind's numbers (configs\ts_strategy.cfg).
public srv_cost()
{
	new key[16], arg[16];
	read_argv(1, key, charsmax(key));
	for (new k = 1; k <= ST_KINDS; k++)
	{
		if (!equali(key, g_kkey[k]))
		{
			continue;
		}
		read_argv(2, arg, charsmax(arg));
		if (arg[0])
		{
			g_kcost[k] = max(str_to_num(arg), 0);
		}
		read_argv(3, arg, charsmax(arg));
		if (arg[0])
		{
			g_khp[k] = max(str_to_num(arg), 1);
		}
		read_argv(4, arg, charsmax(arg));
		if (arg[0])
		{
			g_ktime[k] = max(str_to_num(arg), 0);
		}
		read_argv(5, arg, charsmax(arg));
		if (arg[0])
		{
			g_kcap[k] = max(str_to_num(arg), 0);
		}
		return PLUGIN_HANDLED;
	}
	server_print("[STRATEGY] st_cost: no kind %s (truck barracks refinery armory tower sandbags barrier hedgehog wall ... helipad aatower).", key);
	return PLUGIN_HANDLED;
}

bool:active()
{
	return g_have_core && st_active();
}

/* ---- the match's phases ------------------------------------------------------------------------ */

public st_phase_changed(old, now)
{
	#pragma unused old
	if (!active())
	{
		return;
	}
	if (!g_loaded)
	{
		g_loaded = true;
		load_nobuild();
		adopt_props();
	}
	if (!task_exists(SB_TASK_TICK))
	{
		set_task(SB_TICK, "task_tick", SB_TASK_TICK, "", 0, "b");
	}
	if (now == ST_PHASE_END)
	{
		for (new id = 1; id < SB_SLOTS; id++)
		{
			ghost_off(id);   // nothing is placed any more
		}
	}
	if (now == ST_PHASE_LOBBY || now == ST_PHASE_VOTE)
	{
		// A new match: the core has cleared its buildings, trucks and spawn points; the base set stands again (registered from the vote on).
		clear_all();
		side_men();
		base_set(now == ST_PHASE_VOTE);
		for (new side = 1; side <= St_Sides(); side++)
		{
			g_res_item[side] = 0;
		}
	}
}

/// Every building goes, silently, and every ghost.
clear_all()
{
	for (new s = 0; s < SB_MAX; s++)
	{
		if (g_ent[s])
		{
			if (pev_valid(g_ent[s]))
			{
				engfunc(EngFunc_RemoveEntity, g_ent[s]);
			}
			g_ent[s] = 0;
			dish_drop(s);
		}
	}
	arrayset(g_truck_slot, -1, sizeof g_truck_slot);
	for (new side = 1; side <= St_Sides(); side++)
	{
		if (g_truck_veh[side] && pev_valid(g_truck_veh[side]))
		{
			st_vehicle_despawn(g_truck_veh[side]);
		}
		g_truck_veh[side] = 0;
		g_truck_state[side] = ST_TRUCK_DRIVING;
		g_truck_dead[side] = false;
		g_truck_driver[side] = 0;
	}
	for (new c = 0; c < SB_DEMO_MAX; c++)
	{
		demo_drop(c);
	}
	for (new a = 0; a < SB_ADOPT_MAX; a++)
	{
		g_ad_ent[a] = 0;
		g_ad_handle[a] = 0;
	}
	for (new id = 1; id < SB_SLOTS; id++)
	{
		ghost_off(id);
		g_raze_slot[id] = -1;
		g_tool_ent[id] = 0;
	}
}

/// Each side's truck at its base and its free start barracks.
base_set(bool:report)
{
	for (new side = 1; side <= St_Sides(); side++)
	{
		new Float:org[3], Float:yaw, Float:bar[4], Float:radius;
		new has = st_base_info(side, org, yaw, bar, radius);
		if (!has)
		{
			continue;
		}
		new Float:at[3];
		floor_under(org, at);
		if (!truck_vehicle(side, at, yaw, report))
		{
			new t = make(ST_KIND_TRUCK, side, at, yaw, true, 0, 0, report);
			g_truck_slot[side] = t;
		}
		if (!get_pcvar_num(g_cv_start_bar))
		{
			continue;
		}
		new Float:spot[3], Float:byaw = yaw;
		if (has == 2)
		{
			spot[0] = bar[0];
			spot[1] = bar[1];
			spot[2] = bar[2];
			byaw = bar[3];
		}
		else
		{
			spot[0] = org[0] + floatcos(yaw, degrees) * 600.0;
			spot[1] = org[1] + floatsin(yaw, degrees) * 600.0;
			spot[2] = org[2];
		}
		floor_under(spot, at);
		make(ST_KIND_BARRACKS, side, at, byaw, true, 0, 0, report);
	}
	for (new i = 0; i < g_mb_n; i++)
	{
		new Float:at[3];
		floor_under(g_mb_org[i], at);
		make(g_mb_kind[i], g_mb_side[i], at, g_mb_yaw[i], true, 0, 0, false);
	}
}

/* ---- making and losing a building ----------------------------------------------------------------- */

free_slot()
{
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s])
		{
			return s;
		}
	}
	return -1;
}

slot_of(ent)
{
	if (ent <= g_maxplayers)
	{
		return -1;
	}
	for (new s = 0; s < SB_MAX; s++)
	{
		if (g_ent[s] == ent)
		{
			return s;
		}
	}
	return -1;
}

/// The box a footprint of half sizes hx, hy turned by yaw covers.
rot_box(Float:hx, Float:hy, Float:yaw, &Float:ex, &Float:ey)
{
	new Float:c = floatabs(floatcos(yaw, degrees));
	new Float:s = floatabs(floatsin(yaw, degrees));
	ex = c * hx + s * hy;
	ey = s * hx + c * hy;
}

kind_model(kind, side, out[], len)
{
	copy(out, len, g_kmodel[kind]);
	if ((kind == ST_KIND_TOWER || kind == ST_KIND_SENTRY) && (side == 2 || side == 4) && equal(out, "models/tsm_turret_blue.mdl") && file_exists("models/tsm_turret_red.mdl", true))
	{
		copy(out, len, "models/tsm_turret_red.mdl");
	}
	if (kind == ST_KIND_PAD && (side == 2 || side == 4) && file_exists("models/tsm_tpad_2.mdl", true))
	{
		copy(out, len, "models/tsm_tpad_2.mdl");
	}
}

/// A building of a kind for a side, on the floor at org facing yaw: a frame (finished false) or finished. Returns its slot, -1 when none.
make(kind, side, const Float:org[3], Float:yaw, bool:finished, cost, node, bool:report)
{
	new s = free_slot();
	if (s < 0 || !g_kmodel_ok[kind])
	{
		return -1;
	}
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "func_breakable"));
	if (!pev_valid(ent))
	{
		return -1;
	}
	// A CBreakable the plugin never spawns, as the match mode's sentry: TS's gunfire and grenades reach its TakeDamage, which fw_damage
	// takes over. Its classname is what TS names a kill by, and what the bots and st_zones read.
	set_pev(ent, pev_classname, (kind == ST_KIND_TOWER || kind == ST_KIND_ATGUN) ? "turret" : "st_building");
	set_pev(ent, pev_team, side);
	set_pev(ent, pev_iuser1, kind);
	new model[64];
	kind_model(kind, side, model, charsmax(model));
	engfunc(EngFunc_SetModel, ent, model);
	set_pev(ent, pev_scale, g_kmscale[kind]);
	new Float:ang[3];
	ang[1] = yaw;
	set_pev(ent, pev_angles, ang);
	set_pev(ent, pev_movetype, SB_MT_NONE);
	new Float:ex, Float:ey;
	rot_box(g_khx[kind], g_khy[kind], yaw, ex, ey);
	new Float:mins[3], Float:maxs[3];
	mins[0] = -ex;
	mins[1] = -ey;
	maxs[0] = ex;
	maxs[1] = ey;
	maxs[2] = g_khz[kind];
	engfunc(EngFunc_SetSize, ent, mins, maxs);
	engfunc(EngFunc_SetOrigin, ent, org);
	set_pev(ent, pev_takedamage, 1.0);
	// its footprint along its own yaw (half x, half y, height), for reTS's oriented boxes (the vehicles' and the helicopter's step):
	// mins and maxs are the box round the turned footprint, larger than the building at a yaw off the four axes
	new Float:foot[3];
	foot[0] = g_khx[kind];
	foot[1] = g_khy[kind];
	foot[2] = g_khz[kind];
	set_pev(ent, pev_vuser1, foot);
	if (kind == ST_KIND_TOWER || kind == ST_KIND_ATGUN)
	{
		set_pev(ent, pev_controller_0, 0);
		set_pev(ent, pev_controller_1, 128);
	}

	g_ent[s] = ent;
	g_kind[s] = kind;
	g_side[s] = side;
	g_cost[s] = cost;
	g_node[s] = node;
	g_yaw[s] = yaw;
	g_maxhp[s] = float(g_khp[kind]);
	if (St_KindBarricade(kind) && St_IsSide(side) && st_research_done(side, ST_RES_BARRICADES))
	{
		g_maxhp[s] *= 1.0 + get_pcvar_float(g_cv_bar_res_hp);   // Reinforced Barricades (6.1)
	}
	g_full[s] = St_BuildFull(g_ktime[kind]);
	g_work[s] = finished ? g_full[s] : 0;
	g_hp[s] = finished ? g_maxhp[s] : g_maxhp[s] * float(St_FrameHealthPct(0, g_full[s], 10)) / 100.0;
	g_state[s] = ST_BSTATE_FRAME;
	g_prev[s] = ST_BSTATE_FRAME;
	g_last_hit[s] = 0.0;
	g_warn_at[s] = 0.0;
	g_until[s] = 0.0;
	g_shot_at[s] = 0.0;
	g_tw_target[s] = 0;
	g_aa_target[s] = 0;
	g_aa_seq[s] = -1;
	g_tw_yaw[s] = yaw;
	g_tw_pitch[s] = 0.0;
	g_tw_step[s] = 0.0;
	g_at_look[s] = 0.0;
	g_at_seen[s] = false;
	g_stage[s] = 0;
	g_outside[s] = false;
	g_wcount[s] = 0;
	g_handle[s] = 0;
	g_spawn[s] = 0;
	g_spawn_open[s] = false;
	arrayset(g_guard[s], 0, SB_GUARD_MAX);
	set_pev(ent, pev_max_health, g_maxhp[s]);
	set_pev(ent, pev_health, g_hp[s]);

	if (report)
	{
		if (kind == ST_KIND_TRUCK)
		{
			st_truck_register(side, ent, true);
		}
		else if (!St_KindBarricade(kind))
		{
			g_handle[s] = st_building_register(side, ent, g_kbld[kind], cost);
		}
		if (kind == ST_KIND_REFINERY && node && !finished)
		{
			st_node_report(node, 0, side);   // a refinery frame of this side stands on the node
		}
		if (kind == ST_KIND_BARRACKS)
		{
			new Float:at[3];
			spawn_spot(s, at);
			g_spawn[s] = st_spawn_add(side, ST_SPAWN_BARRACKS, at, yaw, ent);
		}
	}
	if (finished)
	{
		finish(s, false);
	}
	else
	{
		look(s);
	}
	return s;
}

/// Where a barracks puts a player: before its door, standing.
spawn_spot(s, Float:at[3])
{
	new Float:org[3];
	pev(g_ent[s], pev_origin, org);
	new Float:d = g_khx[g_kind[s]] + 48.0;
	at[0] = org[0] + floatcos(g_yaw[s], degrees) * d;
	at[1] = org[1] + floatsin(g_yaw[s], degrees) * d;
	at[2] = org[2] + 40.0;
}

/// The glow of a side's unfinished building: sides 1 and 2 the blue and red they have, or st_side1_color / st_side2_color where a host set
/// one; sides 3 and 4 their own colour (st_side.inc).
side_tint(side, Float:tint[3])
{
	new rgb[3];
	if (side > 2)
	{
		st_side_colour(side, rgb);
	}
	else
	{
		rgb[0] = (side == 1) ? 0 : 255;
		rgb[1] = (side == 1) ? 120 : 70;
		rgb[2] = (side == 1) ? 255 : 40;
		new key[24], text[32], word[3][8];
		formatex(key, charsmax(key), "st_side%d_color", side);
		new cv = (side == 1 || side == 2) ? get_cvar_pointer(key) : 0;
		if (cv)
		{
			get_pcvar_string(cv, text, charsmax(text));
			if (parse(text, word[0], 7, word[1], 7, word[2], 7) == 3)
			{
				for (new i = 0; i < 3; i++)
				{
					rgb[i] = clamp(str_to_num(word[i]), 0, 255);
				}
			}
		}
	}
	for (new i = 0; i < 3; i++)
	{
		tint[i] = float(rgb[i]);
	}
}

/// Sides 3 and 4: the soldier mp.dll shows at their guns and seats (h9_veh_soldier; it knows the first two sides' by mp_teammodels). st_sideN_model,
/// else the faction file's soldier, else the first model of its Assault class (ts_strategy has it precached); none: mp.dll takes side 1's or 2's.
side_men()
{
	for (new side = 3; side <= St_Sides(); side++)
	{
		new word[64], path[160];
		st_side_soldier_model(side, word, charsmax(word));
		if (!word[0] && st_faction_path(side, path, charsmax(path)))
		{
			new f = fopen(path, "rt");
			if (f)
			{
				new line[256], key[16], cls[32], list[64];
				while (!word[0] && !feof(f))
				{
					fgets(f, line, charsmax(line));
					trim(line);
					list[0] = EOS;
					parse(line, key, charsmax(key), cls, charsmax(cls), list, charsmax(list));
					if (equali(key, "class") && equali(cls, "Assault"))
					{
						new comma = contain(list, ",");
						if (comma >= 0)
						{
							list[comma] = EOS;
						}
						copy(word, charsmax(word), list);
					}
				}
				fclose(f);
			}
		}
		if (contain(word, ";") < 0 && contain(word, "^"") < 0)
		{
			server_cmd("h9_veh_soldier %d ^"%s^"", side, word);
		}
	}
}

/// The skin of a building at a stage: the five base buildings' art has nine skins (3 * side + stage: nobody's, side 1's, side 2's); a third or
/// fourth side's is nobody's, and its colour is the client's. The Anti-Tank Gun's art has fifteen, with yellow and green for sides 3 and 4. The
/// barricades and the rest: the stage alone (their models have three).
build_skin(s, stage)
{
	new k = g_kind[s];
	new bool:nine = (k == ST_KIND_BARRACKS || k == ST_KIND_REFINERY || k == ST_KIND_ARMORY || k == ST_KIND_TOWER || k == ST_KIND_LAB ||
		k == ST_KIND_FACTORY || k == ST_KIND_DEPOT || k == ST_KIND_RADAR || k == ST_KIND_HELIPAD || k == ST_KIND_AATOWER || k == ST_KIND_SUPPLYDEPOT || k == ST_KIND_ATGUN)
		&& equal(g_kmodel[k], g_kart[k]);
	if (nine && (g_side[s] == 1 || g_side[s] == 2 || (k == ST_KIND_ATGUN && (g_side[s] == 3 || g_side[s] == 4))))
	{
		return 3 * g_side[s] + St_StageSkin(stage);
	}
	return St_StageSkin(stage);
}

/// A building's solidity, and the engine told of it. The engine files an entity among the solid ones only as it is LINKED (SetOrigin,
/// SetSize: SV_LinkEdict), and leaves a SOLID_NOT one out of them: an st_building is made SOLID_NOT and linked, so setting its solid
/// later without linking it again left every building, frame and barricade out of every trace and every body's way (the torch's stroke
/// touched nothing, bullets and players went through). So a change of solid is linked again here, where it is made; and a wreck
/// going SOLID_NOT is taken out of the solid list the same way.
set_solid(ent, solid)
{
	if (pev(ent, pev_solid) == solid)
	{
		return;
	}
	set_pev(ent, pev_solid, solid);
	new Float:org[3];
	pev(ent, pev_origin, org);
	engfunc(EngFunc_SetOrigin, ent, org);
}

/// A Radar Mast's dish: there while the mast is finished and standing (being razed from finished too), in its skin.
dish_sync(s)
{
	new bool:want = g_dish_ok && g_kind[s] == ST_KIND_RADAR && equal(g_kmodel[ST_KIND_RADAR], g_kart[ST_KIND_RADAR])
		&& (g_state[s] == ST_BSTATE_DONE || (g_state[s] == ST_BSTATE_RAZING && g_prev[s] == ST_BSTATE_DONE));
	if (!want)
	{
		dish_drop(s);
		return;
	}
	if (!g_dish[s] || !pev_valid(g_dish[s]))
	{
		new dish = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
		if (!dish || !pev_valid(dish))
		{
			return;
		}
		set_pev(dish, pev_classname, "st_radar_dish");
		engfunc(EngFunc_SetModel, dish, SB_DISH_MODEL);
		set_pev(dish, pev_solid, SOLID_NOT);
		set_pev(dish, pev_movetype, MOVETYPE_NOCLIP);
		new Float:at[3], Float:turn[3];
		pev(g_ent[s], pev_origin, at);
		at[2] += SB_DISH_Z;
		engfunc(EngFunc_SetOrigin, dish, at);
		turn[1] = SB_DISH_TURN;
		set_pev(dish, pev_avelocity, turn);
		g_dish[s] = dish;
	}
	set_pev(g_dish[s], pev_team, g_side[s]);   // the client paints its side's colour by it
	set_pev(g_dish[s], pev_skin, build_skin(s, g_stage[s]));
}

dish_drop(s)
{
	if (g_dish[s] && pev_valid(g_dish[s]))
	{
		engfunc(EngFunc_RemoveEntity, g_dish[s]);
	}
	g_dish[s] = 0;
}

/// The mast being placed: the ring of what it will cover, drawn to the one placing it.
radar_ring(id)
{
	new Float:r = get_cvar_pointer("st_radar_mast_radius") ? get_cvar_float("st_radar_mast_radius") : 0.0;
	if (r <= 0.0 || !g_spr_ring || !g_ghost[id] || !pev_valid(g_ghost[id]) || get_gametime() < g_ring_at[id])
	{
		return;
	}
	g_ring_at[id] = get_gametime() + 1.0;
	new Float:o[3], Float:a[3], Float:b[3];
	pev(g_ghost[id], pev_origin, o);
	for (new i = 0; i < 32; i++)
	{
		a[0] = o[0] + r * floatcos(float(i) * 11.25, degrees);
		a[1] = o[1] + r * floatsin(float(i) * 11.25, degrees);
		b[0] = o[0] + r * floatcos(float(i + 1) * 11.25, degrees);
		b[1] = o[1] + r * floatsin(float(i + 1) * 11.25, degrees);
		engfunc(EngFunc_MessageBegin, MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, Float:{0.0, 0.0, 0.0}, id);
		write_byte(TE_BEAMPOINTS);
		engfunc(EngFunc_WriteCoord, a[0]);
		engfunc(EngFunc_WriteCoord, a[1]);
		engfunc(EngFunc_WriteCoord, o[2] + 40.0);
		engfunc(EngFunc_WriteCoord, b[0]);
		engfunc(EngFunc_WriteCoord, b[1]);
		engfunc(EngFunc_WriteCoord, o[2] + 40.0);
		write_short(g_spr_ring);
		write_byte(0);     // first frame
		write_byte(0);     // frame rate
		write_byte(11);    // life, tenths
		write_byte(40);    // width
		write_byte(0);     // noise
		write_byte(60);    // r
		write_byte(220);   // g
		write_byte(120);   // b
		write_byte(160);   // brightness
		write_byte(0);     // scroll
		message_end();
	}
}

/// How a building looks: a frame (or a frame being razed) see-through in its side's colour; finished, solid; a wreck, its wrecked skin.
look(s)
{
	new ent = g_ent[s];
	dish_sync(s);
	new bool:frame = (g_state[s] == ST_BSTATE_FRAME || (g_state[s] == ST_BSTATE_RAZING && g_prev[s] == ST_BSTATE_FRAME));
	if (g_state[s] == ST_BSTATE_WRECK)
	{
		set_pev(ent, pev_rendermode, SB_RENDER_NORMAL);
		set_pev(ent, pev_renderfx, SB_FX_NONE);
		set_pev(ent, pev_renderamt, 255.0);
		set_pev(ent, pev_skin, build_skin(s, 3));
		set_solid(ent, SB_SOLID_NOT);
		return;
	}
	// A tank trap stops vehicles, not men (6.1): men walk through it, and only blasts reach it.
	set_solid(ent, g_kind[s] == ST_KIND_HEDGEHOG ? SB_SOLID_NOT : SB_SOLID_BBOX);
	if (frame)
	{
		// blended, not added: added to sunlit ground a frame was a white glare from close by, with nothing of it to be made out
		set_pev(ent, pev_rendermode, SB_RENDER_TEXTURE);
		set_pev(ent, pev_renderamt, 150.0);
		set_pev(ent, pev_renderfx, SB_FX_SHELL);
		new Float:tint[3];
		side_tint(g_side[s], tint);
		set_pev(ent, pev_rendercolor, tint);
	}
	else
	{
		set_pev(ent, pev_rendermode, SB_RENDER_NORMAL);
		set_pev(ent, pev_renderfx, SB_FX_NONE);
		set_pev(ent, pev_renderamt, 255.0);
	}
	set_pev(ent, pev_skin, build_skin(s, g_stage[s]));
	set_pev(ent, pev_iuser2, g_state[s]);
	set_pev(ent, pev_fuser1, g_full[s] > 0 ? float(g_work[s]) / float(g_full[s]) : 1.0);
	set_pev(ent, pev_health, g_hp[s] > 1.0 ? g_hp[s] : 1.0);
}

/// A frame is built up (or the base set stands finished): it does its work from now.
finish(s, bool:tell)
{
	g_state[s] = ST_BSTATE_DONE;
	g_prev[s] = ST_BSTATE_DONE;
	g_work[s] = g_full[s];
	look(s);
	if (g_handle[s])
	{
		st_building_ready(g_handle[s], true);   // a frame no more (unbound, and nothing, until the core registers it)
	}
	if (g_kind[s] == ST_KIND_BARRACKS && g_spawn[s])
	{
		g_spawn_open[s] = true;
		st_spawn_report(g_spawn[s], true);
	}
	if (g_kind[s] == ST_KIND_REFINERY && g_node[s])
	{
		st_node_report(g_node[s], g_side[s]);
	}
	if (tell)
	{
		emit_sound(g_ent[s], CHAN_AUTO, SB_SND_DONE, VOL_NORM, ATTN_NORM, 0, PITCH_NORM);
		st_notify(ST_TO_SIDE(g_side[s]), ST_NK_BUILDING, ST_NF_GOOD, g_side[s], "Building finished", "# buildings finished", "%s finished.", g_kname[g_kind[s]]);
		if (g_kind[s] == ST_KIND_BARRACKS)
		{
			new n = guards_spawn(s, guard_cap(get_pcvar_num(g_cv_guards)), 0);
			if (n > 0)
			{
				st_notify(ST_TO_SIDE(g_side[s]), ST_NK_SQUAD, ST_NF_GOOD, g_side[s], "Barracks guard", "", "%d soldiers guard the new Barracks.", n);
			}
		}
	}
}

/* ---- barracks guards ------------------------------------------------------------------------------------- */

guard_cap(n)
{
	return clamp(n, 0, SB_GUARD_MAX);
}

/// Whether an entity is a living msscript faction soldier of a side.
bool:guard_alive(ent, side)
{
	if (ent < 1 || !pev_valid(ent))
	{
		return false;
	}
	new mark[16];
	pev(ent, pev_noise1, mark, charsmax(mark));
	new Float:hp;
	pev(ent, pev_health, hp);
	return equal(mark, "ms_guard") && pev(ent, pev_team) == side && hp > 0.0;
}

/// The living guards of a barracks (the dead are dropped from its list).
guards_living(s)
{
	new n = 0;
	for (new i = 0; i < SB_GUARD_MAX; i++)
	{
		if (g_guard[s][i] && !guard_alive(g_guard[s][i], g_side[s]))
		{
			g_guard[s][i] = 0;
		}
		if (g_guard[s][i])
		{
			n++;
		}
	}
	return n;
}

/// st_barracks_guard(ent): whether a soldier guards a barracks that stands (one whose barracks fell is an ordinary soldier, 14.6).
public nat_barracks_guard(plugin, params)
{
	new ent = get_param(1);
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_kind[s] != ST_KIND_BARRACKS)
		{
			continue;
		}
		for (new i = 0; i < SB_GUARD_MAX; i++)
		{
			if (g_guard[s][i] == ent && ent > 0)
			{
				return guard_alive(ent, g_side[s]) ? 1 : 0;
			}
		}
	}
	return 0;
}

/// Up to want faction soldiers of the barracks' side on clear floor beside it, held at it; each costs cost credits from the pool (0: free,
/// the pool unchecked). Returns how many came.
guards_spawn(s, want, cost)
{
	new side = g_side[s];
	new Float:bo[3];
	pev(g_ent[s], pev_origin, bo);
	new Float:dist = floatmax(g_khx[ST_KIND_BARRACKS], g_khy[ST_KIND_BARRACKS]) + 64.0;
	new made = 0, k = 0;
	while (made < want && k < 12)
	{
		new slot = -1;
		for (new i = 0; i < SB_GUARD_MAX; i++)
		{
			if (!g_guard[s][i])
			{
				slot = i;
				break;
			}
		}
		if (slot < 0)
		{
			break;
		}
		new Float:at[3], Float:feet[3];
		new Float:a = g_yaw[s] + 90.0 + float(k) * 30.0;
		k++;
		at[0] = bo[0] + floatcos(a, degrees) * dist;
		at[1] = bo[1] + floatsin(a, degrees) * dist;
		at[2] = bo[2] + 8.0;
		floor_under(at, feet);
		if (!body_fits(feet, g_ent[s]))
		{
			continue;
		}
		if (cost > 0)
		{
			if (!pool_can_pay(side, cost))
			{
				break;
			}
			st_pool_add(side, -cost);
		}
		new marg[96];
		st_side_soldier_arg(side, marg, charsmax(marg));
		server_cmd("msscript_soldier %d %d %d %d 1%s", side, floatround(feet[0]), floatround(feet[1]), floatround(feet[2]) + 4, marg);
		server_exec();
		new ent = 0, found = 0;
		while ((ent = st_sphere_next(ent, feet, 96.0)) > 0)
		{
			if (!guard_alive(ent, side) || pev(ent, pev_iuser3) != -1)
			{
				continue;
			}
			new bool:own = false;
			for (new i = 0; i < SB_GUARD_MAX; i++)
			{
				own = own || g_guard[s][i] == ent;
			}
			if (!own)
			{
				found = ent;
				break;
			}
		}
		if (!found)
		{
			if (cost > 0)
			{
				st_pool_add(side, cost);   // none came: no charge
			}
			continue;
		}
		g_guard[s][slot] = found;
		server_cmd("msscript_soldier_order %d defend %d %d %d 600", found, floatround(bo[0]), floatround(bo[1]), floatround(bo[2]));
		made++;
	}
	return made;
}

/// The commander's order: refill the guard of the finished barracks nearest him up to st_barracks_guards_max, each at st_barracks_guard_cost.
guards_reinforce(id)
{
	new side = st_side(id);
	if (!st_is_commander(id) || (!St_IsSide(side)))
	{
		return;
	}
	new Float:p[3], Float:o[3], best = -1, Float:bd = 0.0;
	pev(id, pev_origin, p);
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_kind[s] != ST_KIND_BARRACKS || g_side[s] != side || g_state[s] != ST_BSTATE_DONE)
		{
			continue;
		}
		pev(g_ent[s], pev_origin, o);
		new Float:d = get_distance_f(p, o);
		if (best < 0 || d < bd)
		{
			best = s;
			bd = d;
		}
	}
	if (best < 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "No barracks", "", "You have no finished Barracks.");
		return;
	}
	new cost = max(get_pcvar_num(g_cv_guard_cost), 0);
	new need = guard_cap(get_pcvar_num(g_cv_guards_max)) - guards_living(best);
	if (need <= 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Guard full", "", "The nearest Barracks has its full guard.");
		return;
	}
	new n = guards_spawn(best, need, cost);
	if (n < 1)
	{
		st_notify(id, ST_NK_CREDITS, ST_NL_WARN | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Not enough credits", "", "%s", g_reason[ST_PLACE_CREDITS]);
		return;
	}
	st_notify(ST_TO_SIDE(side), ST_NK_SQUAD, ST_NL_INFO, side, "Guard reinforced", "", "The commander reinforced the Barracks guard: %d soldiers (%d credits).", n, n * cost);
}

/// What a building's loss undoes at the core: its spawn point, its node, its count, the truck.
unreport(s)
{
	if (g_kind[s] == ST_KIND_TRUCK)
	{
		st_truck_report(g_side[s], false, false);
	}
	if (g_handle[s])
	{
		st_building_report(g_handle[s], false);
		g_handle[s] = 0;
	}
	if (g_spawn[s])
	{
		st_spawn_remove(g_spawn[s]);
		g_spawn[s] = 0;
	}
	if (g_kind[s] == ST_KIND_REFINERY && g_node[s])
	{
		st_node_report(g_node[s], 0, 0);   // the refinery, finished or a frame, is gone from the node
	}
}

/// Destroyed (5.3): the blast, the bounty, the wreck.
destroy(s, attacker)
{
	new ent = g_ent[s];
	new Float:org[3];
	pev(ent, pev_origin, org);
	org[2] += g_khz[g_kind[s]] * 0.5;
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, org);
	write_byte(TE_EXPLOSION);
	write_coord(floatround(org[0]));
	write_coord(floatround(org[1]));
	write_coord(floatround(org[2]));
	write_short(g_spr_boom);
	write_byte(St_KindBarricade(g_kind[s]) ? 25 : 50);   // scale, tenths
	write_byte(15);
	write_byte(4);   // without the engine's own bang: the building's fall has its sound
	message_end();
	// a building falling is heard some 2800 units away, a barricade 1250; the building itself is gone in a moment, so the place has the sound
	if (St_KindBarricade(g_kind[s]))
	{
		engfunc(EngFunc_EmitAmbientSound, 0, org, SB_SND_FALL, VOL_NORM, ATTN_NORM, 0, random_num(92, 108));
	}
	else
	{
		engfunc(EngFunc_EmitAmbientSound, 0, org, SB_SND_BOOM, VOL_NORM, 0.35, 0, random_num(94, 104));
	}
	if (!St_KindBarricade(g_kind[s]))
	{
		blast(ent, org);
	}
	unreport(s);
	new side = g_side[s];
	new by = (attacker >= 1 && attacker <= g_maxplayers) ? st_side(attacker) : 0;
	if (St_IsFoe(side, by))
	{
		new bounty = St_Share(g_cost[s], pct(g_cv_bounty));
		if (bounty > 0)
		{
			st_pool_add(by, bounty);
		}
	}
	// the side hears of each loss, a barricade's too (they merge: "3 of our buildings destroyed"); the enemy of a building's, not a barricade's
	if (g_kind[s] == ST_KIND_TRUCK)
	{
		st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_ALERT, side, "Truck destroyed", "", "Our command truck was destroyed.");
		for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
		{
			st_notify(ST_TO_SIDE(foe), ST_NK_TRUCK, ST_NL_WARN | ST_NF_GOOD, side, "Enemy truck destroyed", "", "The enemy's command truck was destroyed.");
		}
	}
	else
	{
		st_notify(ST_TO_SIDE(side), ST_NK_BUILDING, ST_NL_WARN, side, "Building lost", "# of our buildings destroyed", "Your %s was destroyed.", g_kname[g_kind[s]]);
		if (!St_KindBarricade(g_kind[s]))
		{
			for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
			{
				st_notify(ST_TO_SIDE(foe), ST_NK_BUILDING, ST_NL_INFO | ST_NF_GOOD, side, "Enemy building destroyed", "# enemy buildings destroyed",
					"The enemy's %s was destroyed.", g_kname[g_kind[s]]);
			}
		}
	}
	g_state[s] = ST_BSTATE_WRECK;
	g_hp[s] = 0.0;
	set_pev(ent, pev_takedamage, 0.0);
	set_pev(ent, pev_iuser2, ST_BSTATE_WRECK);
	set_pev(ent, pev_fuser4, 0.0);
	look(s);
	g_until[s] = get_gametime() + floatmax(get_pcvar_float(g_cv_wreck), 1.0);
}

/// A destroyed building's blast on the bodies round it (5.3: st_boom_damage within st_boom_radius), less with distance.
blast(ent, const Float:org[3])
{
	new Float:radius = get_pcvar_float(g_cv_boom_rad), Float:damage = get_pcvar_float(g_cv_boom_dmg);
	if (radius <= 0.0 || damage <= 0.0)
	{
		return;
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_alive(id))
		{
			continue;
		}
		new Float:at[3];
		pev(id, pev_origin, at);
		new Float:d = get_distance_f(org, at);
		if (d < radius)
		{
			ExecuteHamB(Ham_TakeDamage, id, ent, ent, damage * (1.0 - d / radius), SB_DMG_BLAST);
		}
	}
}

/// A slot's entity goes and the slot is free again.
drop(s)
{
	if (g_ent[s] && pev_valid(g_ent[s]))
	{
		engfunc(EngFunc_RemoveEntity, g_ent[s]);
	}
	g_ent[s] = 0;
	dish_drop(s);
	for (new side = 1; side <= St_Sides(); side++)
	{
		if (g_truck_slot[side] == s)
		{
			g_truck_slot[side] = -1;
		}
	}
}

/* ---- damage ------------------------------------------------------------------------------------- */

/// The side an attacker fights for: a player's match side, else the entity's team (a building, a tower, a soldier; 99 the neutrals).
attacker_side(attacker)
{
	if (attacker >= 1 && attacker <= g_maxplayers)
	{
		return st_side(attacker);
	}
	if (attacker > g_maxplayers && pev_valid(attacker))
	{
		return pev(attacker, pev_team);
	}
	return 0;
}

public fw_damage(ent, inflictor, attacker, Float:damage, bits)
{
	new s = slot_of(ent);
	if (s < 0)
	{
		return HAM_IGNORED;
	}
	// The building keeps its own health: CBreakable never sees the wound.
	if (!active() || st_phase() != ST_PHASE_PLAY || g_state[s] == ST_BSTATE_WRECK || damage <= 0.0)
	{
		return HAM_SUPERCEDE;
	}
	new who = attacker;
	if ((who < 1 || !pev_valid(who)) && inflictor > 0 && pev_valid(inflictor))
	{
		who = pev(inflictor, pev_owner);
	}
	new side = attacker_side(who);
	new vff = St_VffHit(ent, g_side[s], inflictor, attacker, bits);   // a vehicle's fire: st_vehicle_ff, by the side it was fired for
	if (vff == ST_VFF_BLOCK || (vff != ST_VFF_THROUGH && side == g_side[s]))
	{
		return HAM_SUPERCEDE;   // its own side's fire does nothing
	}
	new bool:frame = (g_state[s] == ST_BSTATE_FRAME || (g_state[s] == ST_BSTATE_RAZING && g_prev[s] == ST_BSTATE_FRAME));
	new share = St_DmgShare(St_DmgKind(bits), pct(g_cv_bdmg_bullet), frame, pct(g_cv_bdmg_frame), false);
	new Float:hit = damage * float(share) / 10000.0;
	if (who > g_maxplayers && pev_valid(who) && !(pev(who, pev_flags) & FL_MONSTER) && pev(who, pev_owner) > g_maxplayers)
	{
		who = pev(who, pev_owner);   // what a monster threw is its own
	}
	if (who > g_maxplayers && pev_valid(who) && (pev(who, pev_flags) & FL_MONSTER))
	{
		// mutants and defenders, roaming or placed (msscript's monsters): a third of their damage (12.5, 16)
		hit *= get_pcvar_float(g_cv_bdmg_monster);
	}
	if (hit <= 0.0)
	{
		return HAM_SUPERCEDE;
	}
	new Float:now = get_gametime();
	g_hp[s] -= hit;
	g_last_hit[s] = now;
	set_pev(ent, pev_fuser2, now);   // the mark of the last hit, for the bots (docs\BOT_OBJECTIVES.txt 2.6)
	if (random(4) == 0)
	{
		emit_sound(ent, CHAN_BODY, SB_SND_METAL, 0.7, ATTN_NORM, 0, PITCH_NORM);
	}
	if (now >= g_warn_at[s])
	{
		g_warn_at[s] = now + floatmax(get_pcvar_float(g_cv_warn), 1.0);
		st_notify(ST_TO_SIDE(g_side[s]), ST_NK_ATTACK, ST_NL_ALERT, g_side[s], "Base under attack", "# of our buildings under attack", "Your %s is under attack.", g_kname[g_kind[s]]);
	}
	if (g_hp[s] <= 0.0)
	{
		destroy(s, who);
		return HAM_SUPERCEDE;
	}
	stage_update(s);
	set_pev(ent, pev_health, g_hp[s]);
	return HAM_SUPERCEDE;
}

/// The skin follows the health (5.3).
stage_update(s)
{
	new stage = St_DamageStage(floatround(g_hp[s]), floatround(g_maxhp[s]));
	if (stage != g_stage[s])
	{
		g_stage[s] = stage;
		look(s);
	}
}

/* ---- the tick --------------------------------------------------------------------------------------- */

public task_tick()
{
	if (!active())
	{
		return;
	}
	g_ticks++;
	new Float:now = get_gametime();
	new bool:play = (st_phase() == ST_PHASE_PLAY);
	for (new s = 0; s < SB_MAX; s++)
	{
		g_wcount[s] = 0;
	}
	if (play)
	{
		gather_builders(now);
		gather_soldiers(now);
	}
	new bool:second = (g_ticks % 10 == 0);
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s])
		{
			continue;
		}
		if (!pev_valid(g_ent[s]))
		{
			g_ent[s] = 0;
			continue;
		}
		switch (g_state[s])
		{
			case ST_BSTATE_WRECK:
			{
				if (now >= g_until[s])
				{
					drop(s);
				}
				continue;
			}
			case ST_BSTATE_RAZING:
			{
				if (now >= g_until[s])
				{
					raze_end(s);
					continue;
				}
				if (second)
				{
					smoke(s, 3);
				}
				continue;
			}
		}
		if (!play)
		{
			continue;
		}
		new sum = worker_sum(s);
		if (g_state[s] == ST_BSTATE_FRAME)
		{
			if (second)
			{
				g_outside[s] = frame_outside(s);
			}
			if (!g_outside[s])
			{
				build_step(s, sum);
			}
		}
		else if (g_wcount[s] > 0 && g_hp[s] < g_maxhp[s])
		{
			new per = St_RepairPerSecond(sum, get_pcvar_num(g_cv_repair), now < g_last_hit[s] + get_pcvar_float(g_cv_repair_pause));
			if (per > 0)
			{
				g_hp[s] = floatmin(g_hp[s] + float(per) * SB_TICK, g_maxhp[s]);
				set_pev(g_ent[s], pev_health, g_hp[s]);
				stage_update(s);
			}
		}
		if (g_state[s] == ST_BSTATE_DONE && g_kind[s] == ST_KIND_TOWER)
		{
			tower_tick(s, now);
			set_pev(g_ent[s], pev_fuser3, g_hp[s] < g_maxhp[s] ? 1.0 : 0.0);   // damaged: a held E repairs it (st_menu)
		}
		if (g_kind[s] == ST_KIND_AATOWER)
		{
			aa_tick(s, now);
		}
		if (g_state[s] == ST_BSTATE_DONE && g_kind[s] == ST_KIND_ATGUN)
		{
			at_tick(s, now);
			set_pev(g_ent[s], pev_fuser3, g_hp[s] < g_maxhp[s] ? 1.0 : 0.0);   // as the MG Tower's: a held E repairs it
		}
		if (second)
		{
			if (g_stage[s] > 0)
			{
				smoke(s, g_stage[s]);
			}
			if (g_kind[s] == ST_KIND_BARRACKS)
			{
				barracks_gate(s);
			}
		}
	}
	if (play)
	{
		research_tick();
		demo_tick(now);
	}
	if (second)
	{
		adopted_tick();
	}
	truck_tick();
	ghosts_tick();
}

/// Whether a frame stands outside every build area of its side now (8.8: with the truck packed up, frames outside the barracks' areas
/// stop being built). A refinery (it goes on any node) and the match mode's pieces are never outside.
bool:frame_outside(s)
{
	new k = g_kind[s];
	if (k == ST_KIND_REFINERY || k == ST_KIND_SENTRY || k == ST_KIND_PAD || !St_IsSide(g_side[s]))
	{
		return false;
	}
	new Float:org[3];
	pev(g_ent[s], pev_origin, org);
	return !in_reach(g_side[s], k, org);
}

/// Who builds what this tick: each living player of a side holding E on, or working with the tool on, a building of his side.
gather_builders(Float:now)
{
	new Float:engpct = get_pcvar_float(g_cv_eng_rate) * 100.0;
	new eng_class = tsm_class_of_perk(TSM_PERK_ENGINEER);
	new most = clamp(get_pcvar_num(g_cv_workers), 1, SB_WMAX);
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_alive(id))
		{
			continue;
		}
		new side = st_side(id);
		if (!St_IsSide(side))
		{
			continue;
		}
		new s = -1, toolrate = 0;
		if (g_tool_ent[id] && now < g_tool_until[id])
		{
			s = slot_of(g_tool_ent[id]);
			toolrate = g_tool_rate[id];
		}
		else if (pev(id, pev_button) & IN_USE)
		{
			s = aim_slot(id, get_pcvar_float(g_cv_eng_range), side);
		}
		if (s < 0 || g_side[s] != side || g_state[s] == ST_BSTATE_WRECK || g_state[s] == ST_BSTATE_RAZING)
		{
			continue;
		}
		if (g_state[s] == ST_BSTATE_DONE && g_hp[s] >= g_maxhp[s])
		{
			continue;
		}
		new bool:eng = eng_class > 0 && tsm_class_of(id) == eng_class;
		add_worker(s, St_WorkerRate(eng, floatround(engpct), toolrate), most);
		if (!is_user_bot(id) && now >= g_bar_told[id])
		{
			g_bar_told[id] = now + 0.3;
			work_bar(id, s);
		}
	}
}

/// The side's AI soldiers told to build or mend (st_build_work): an ordinary builder's speed each, counted among the st_build_workers.
gather_soldiers(Float:now)
{
	new most = clamp(get_pcvar_num(g_cv_workers), 1, SB_WMAX);
	for (new i = 0; i < SB_HANDS; i++)
	{
		if (!g_hand[i])
		{
			continue;
		}
		new s = now < g_hand_until[i] ? slot_of(g_hand_ent[i]) : -1;
		if (s < 0 || !guard_alive(g_hand[i], g_side[s]))
		{
			g_hand[i] = 0;
			continue;
		}
		if (g_state[s] == ST_BSTATE_WRECK || g_state[s] == ST_BSTATE_RAZING || (g_state[s] == ST_BSTATE_DONE && g_hp[s] >= g_maxhp[s]))
		{
			continue;
		}
		add_worker(s, St_WorkerRate(false, 100, g_hand_rate[i]), most);
	}
}

/// A builder joins a frame's count: among the fastest most (St_WorkerCounts), taking a slower one's place when it is full.
add_worker(s, rate, most)
{
	new n = g_wcount[s];
	new slowest = 0, at = 0;
	for (new i = 0; i < n; i++)
	{
		if (i == 0 || g_wrate[s][i] < slowest)
		{
			slowest = g_wrate[s][i];
			at = i;
		}
	}
	if (!St_WorkerCounts(rate, n, most, slowest))
	{
		return;
	}
	if (n < most)
	{
		g_wrate[s][n] = rate;
		g_wcount[s] = n + 1;
		return;
	}
	g_wrate[s][at] = rate;
}

worker_sum(s)
{
	new sum = 0;
	for (new i = 0; i < g_wcount[s]; i++)
	{
		sum += g_wrate[s][i];
	}
	return sum;
}

/// One tick of a frame's building up (5.2): its builders' speed, or its own with nobody on it; its health rises with the work.
build_step(s, sum)
{
	new rate = St_BuildRate(sum, g_wcount[s], pct(g_cv_auto));
	if (rate <= 0)
	{
		return;
	}
	new before = St_FrameHealthPct(g_work[s], g_full[s], 10);
	g_work[s] = min(g_work[s] + rate * SB_TICK_MS, g_full[s]);
	new after = St_FrameHealthPct(g_work[s], g_full[s], 10);
	g_hp[s] = floatmin(g_hp[s] + g_maxhp[s] * float(after - before) / 100.0, g_maxhp[s]);
	if (g_wcount[s] > 0 && g_ticks % 8 == 0)
	{
		emit_sound(g_ent[s], CHAN_ITEM, SB_SND_HAMMER, 0.6, ATTN_NORM, 0, random_num(90, 110));
	}
	if (g_work[s] >= g_full[s])
	{
		finish(s, true);
		return;
	}
	set_pev(g_ent[s], pev_fuser1, float(g_work[s]) / float(g_full[s]));
	set_pev(g_ent[s], pev_health, g_hp[s]);
}

/// A builder sees what he works on.
work_bar(id, s)
{
	new text[64];
	new permille;
	if (g_state[s] == ST_BSTATE_FRAME)
	{
		permille = g_full[s] > 0 ? (g_work[s] / max(g_full[s] / 1000, 1)) : 1000;
		formatex(text, charsmax(text), "Building the %s", g_kname[g_kind[s]]);
	}
	else
	{
		permille = floatround(g_hp[s] * 1000.0 / g_maxhp[s]);
		formatex(text, charsmax(text), "Repairing the %s  %.0f / %.0f", g_kname[g_kind[s]], g_hp[s], g_maxhp[s]);
	}
	// an H9 game's live bar under the crosshair (STRATEGY.txt 15.10), else the old banner or HUD text
	if (st_notify_progress(id, ST_LIVE_BUILD, ST_NK_BUILDING, ST_NL_INFO, clamp(permille, 0, 1000), 0.5, "%s", text))
	{
		return;
	}
	strtoupper(text);
	if (h9vgui_supported(id))
	{
		h9vgui_notice_bar(id, "stb.work", text, clamp(permille, 0, 1000), 0.5, 255, 200, 80);
	}
	else
	{
		set_hudmessage(255, 200, 80, -1.0, 0.55, 0, 0.0, 0.5, 0.05, 0.2, 3);
		show_hudmessage(id, "%s  %d%%", text, clamp(permille, 0, 1000) / 10);
	}
}

/// Smoke from a hurt or razed building, more the worse it is; sparks under a quarter.
smoke(s, how)
{
	new Float:org[3];
	pev(g_ent[s], pev_origin, org);
	org[2] += g_khz[g_kind[s]];
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, org);
	write_byte(TE_SMOKE);
	write_coord(floatround(org[0] + random_float(-16.0, 16.0)));
	write_coord(floatround(org[1] + random_float(-16.0, 16.0)));
	write_coord(floatround(org[2]));
	write_short(g_spr_smoke);
	write_byte(10 + how * 8);   // scale, tenths
	write_byte(12);
	message_end();
	if (how >= 3)
	{
		message_begin_f(MSG_PVS, SVC_TEMPENTITY, org);
		write_byte(TE_SPARKS);
		write_coord(floatround(org[0] + random_float(-24.0, 24.0)));
		write_coord(floatround(org[1] + random_float(-24.0, 24.0)));
		write_coord(floatround(org[2] - random_float(0.0, g_khz[g_kind[s]] * 0.5)));
		message_end();
	}
}

/// A finished barracks takes respawns, but not while an enemy stands within st_barracks_enemy of it (11.2).
barracks_gate(s)
{
	if (!g_spawn[s] || g_state[s] != ST_BSTATE_DONE)
	{
		return;
	}
	new Float:org[3];
	pev(g_ent[s], pev_origin, org);
	new Float:gap = get_pcvar_float(g_cv_bar_enemy);
	new bool:enemy = false;
	for (new id = 1; id <= g_maxplayers && !enemy; id++)
	{
		if (!is_user_alive(id) || !St_IsFoe(g_side[s], st_side(id)))
		{
			continue;
		}
		new Float:at[3];
		pev(id, pev_origin, at);
		enemy = get_distance_f(org, at) <= gap;
	}
	if (enemy == g_spawn_open[s])
	{
		g_spawn_open[s] = !enemy;
		st_spawn_report(g_spawn[s], !enemy);
	}
}

/* ---- the MG Tower ---------------------------------------------------------------------------------- */

bool:tower_may_shoot(s, target, const Float:muzzle[3], Float:at[3])
{
	new side = g_side[s];
	if (target <= g_maxplayers)
	{
		if (!is_user_alive(target) || !St_IsFoe(side, st_side(target)) || !tsm_in_play(target))
		{
			return false;
		}
		// never at a cloaked Recon (the match mode's cloak hides him or fades him out)
		if ((pev(target, pev_effects) & SB_EF_NODRAW) || (pev(target, pev_rendermode) != SB_RENDER_NORMAL && entity_amt(target) < 80.0))
		{
			return false;
		}
		pev(target, pev_origin, at);
		at[2] += 8.0;
	}
	else
	{
		if (!pev_valid(target) || !(pev(target, pev_flags) & FL_MONSTER) || pev(target, pev_deadflag) != DEAD_NO)
		{
			return false;
		}
		new Float:hp;
		pev(target, pev_health, hp);
		if (hp <= 0.0)
		{
			return false;
		}
		new mark[16];
		pev(target, pev_noise3, mark, charsmax(mark));
		new team = pev(target, pev_team);
		new bool:foe = equal(mark, "ms_hostile") || (team != 0 && team != side);
		if (!foe)
		{
			return false;
		}
		new Float:mins[3], Float:maxs[3];
		pev(target, pev_absmin, mins);
		pev(target, pev_absmax, maxs);
		for (new k = 0; k < 3; k++)
		{
			at[k] = (mins[k] + maxs[k]) / 2.0;
		}
	}
	if (get_distance_f(muzzle, at) > get_pcvar_float(g_cv_tower_range) || !H9_SightReach(H9_SightOf(), get_distance_f(muzzle, at))
		|| St_SmokeHides(muzzle, at))
	{
		return false;   // too far, not made out, or in or behind a vehicle's smoke
	}
	engfunc(EngFunc_TraceLine, muzzle, at, DONT_IGNORE_MONSTERS, g_ent[s], 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	return frac >= 1.0 || get_tr2(0, TR_pHit) == target;
}

Float:entity_amt(ent)
{
	new Float:amt;
	pev(ent, pev_renderamt, amt);
	return amt;
}

/// The player the game has put at this tower's gun (its pev euser1, mp.dll's), 0 nobody.
tower_man(s)
{
	new man = pev(g_ent[s], pev_euser1);
	return (get_pcvar_num(g_cv_tower_man) && man >= 1 && man <= g_maxplayers && is_user_alive(man)) ? man : 0;
}

/// A manned tower: the head follows his look at the tower's own speed, and it fires along the head while he holds attack.
tower_manned(s, man, Float:now)
{
	g_tw_target[s] = 0;
	new Float:dt = (g_tw_step[s] > 0.0) ? floatclamp(now - g_tw_step[s], 0.0, 0.2) : 0.0;
	g_tw_step[s] = now;
	new Float:look[3];
	pev(man, pev_v_angle, look);
	new Float:want_pitch = floatclamp(-look[0], -ST_TW_PITCH, ST_TW_PITCH);   // a view's pitch is + down
	new Float:step = floatmax(get_pcvar_float(g_cv_tower_turn), 10.0) * SB_TW_HANDS * dt;
	g_tw_yaw[s] = St_TowerTurn(g_tw_yaw[s], look[1], step);
	g_tw_pitch[s] += floatclamp(want_pitch - g_tw_pitch[s], -step, step);
	tower_head(s, g_tw_yaw[s], g_tw_pitch[s]);
	new Float:rate = get_pcvar_float(g_cv_tower_rate);
	if (rate <= 0.0 || now < g_shot_at[s] || !(pev(man, pev_button) & IN_ATTACK)
		|| St_TowerOff(g_tw_yaw[s], look[1]) > SB_TW_THERE || floatabs(g_tw_pitch[s] - want_pitch) > SB_TW_THERE)
	{
		return;
	}
	g_shot_at[s] = now + 1.0 / rate;
	// the round leaves the muzzle for what he sees behind his crosshair (his eye is over the barrel); a thing right before the gun counts as
	// SB_TW_CLOSE away, so that no round goes sideways
	new Float:muzzle[3], Float:aim[3], Float:eye[3], Float:ofs[3], Float:dir[3];
	pev(man, pev_origin, eye);
	pev(man, pev_view_ofs, ofs);
	dir[0] = floatcos(look[1], degrees) * floatcos(want_pitch, degrees);
	dir[1] = floatsin(look[1], degrees) * floatcos(want_pitch, degrees);
	dir[2] = floatsin(want_pitch, degrees);
	for (new k = 0; k < 3; k++)
	{
		eye[k] += ofs[k];
		aim[k] = eye[k] + dir[k] * (get_pcvar_float(g_cv_tower_range) + 400.0);
	}
	engfunc(EngFunc_TraceLine, eye, aim, DONT_IGNORE_MONSTERS, g_ent[s], 0);
	get_tr2(0, TR_vecEndPos, aim);
	if (get_distance_f(eye, aim) < SB_TW_CLOSE)
	{
		for (new k = 0; k < 3; k++)
		{
			aim[k] = eye[k] + dir[k] * SB_TW_CLOSE;
		}
	}
	tower_muzzle(s, muzzle);
	tower_round(s, muzzle, aim, man);
}

/* ---- the Anti-Air Tower ------------------------------------------------------------------------------------------------------- */

#define SB_AA_FLARES   32      // a vehicle's vuser2.y bit: in its own flares or smoke (mp.dll)
#define SB_AA_LARGE    1.3     // a helicopter is made out this much farther than a man (st_aa)
#define SB_AA_EYE      66.0    // the launchers' pivot over the origin (export-weapons ... aatower/shape.mjs)
#define SB_AA_MUZZLE   33.0    // ... and their mouths from it, along the look
#define SB_AA_TURN     90.0    // degrees a second the head turns

/// Whether Anti-Air Towers are part of the match: st_aa on and its research offered (st_aa.amxx registers both).
bool:aa_offered()
{
	return cvar_exists("st_tech_aa") && get_cvar_num("st_tech_aa") != 0 && get_cvar_num("st_aa") != 0;
}

/// A helicopter the tower may lock: an enemy's, whole, out of its flares, in range, made out, in clear sight. mid: its middle.
bool:aa_sees(s, ent, const Float:eye[3], Float:mid[3])
{
	if (!pev_valid(ent) || pev(ent, pev_iuser3) || !St_IsEnemy(g_side[s], pev(ent, pev_team)))
	{
		return false;
	}
	new class[24];
	pev(ent, pev_classname, class, charsmax(class));
	if (!equal(class, "h9_veh_heli") && !equal(class, "h9_veh_gunship") && !equal(class, "h9_veh_vtol"))
	{
		return false;
	}
	new Float:v[3];
	pev(ent, pev_vuser2, v);
	if (floatround(v[1]) & SB_AA_FLARES)
	{
		return false;
	}
	pev(ent, pev_origin, mid);
	mid[2] += 75.0;
	new Float:far = get_distance_f(eye, mid);
	if (far > get_cvar_float("st_aa_range") || !H9_SightReach(H9_SightOf() * SB_AA_LARGE, far))
	{
		return false;
	}
	engfunc(EngFunc_TraceLine, eye, mid, DONT_IGNORE_MONSTERS, g_ent[s], 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	return frac >= 1.0 || get_tr2(0, TR_pHit) == ent;
}

aa_sequence(s, seq)
{
	if (g_aa_seq[s] == seq)
	{
		return;
	}
	g_aa_seq[s] = seq;
	set_pev(g_ent[s], pev_sequence, seq);   // 0 the search radar turns, 1 fire, 2 no power
	set_pev(g_ent[s], pev_frame, 0.0);
	set_pev(g_ent[s], pev_animtime, get_gametime());
	set_pev(g_ent[s], pev_framerate, 1.0);
}

/// An unfinished tower is off. A finished one takes the nearest enemy helicopter it can see, turns to it, locks for st_aa_lock_time
/// (its crew is warned as it grows) and fires a guided missile (mp.dll), then another every st_aa_tower_reload seconds while it holds.
aa_tick(s, Float:now)
{
	if (g_state[s] != ST_BSTATE_DONE || get_cvar_num("st_aa") == 0)
	{
		g_aa_target[s] = 0;
		aa_sequence(s, 2);
		return;
	}
	new Float:eye[3], Float:mid[3];
	pev(g_ent[s], pev_origin, eye);
	eye[2] += SB_AA_EYE + 46.0;   // over the tower's own box
	new Float:dt = (g_tw_step[s] > 0.0) ? floatclamp(now - g_tw_step[s], 0.0, 0.2) : 0.0;
	g_tw_step[s] = now;
	new target = g_aa_target[s];
	if (target && !aa_sees(s, target, eye, mid))
	{
		target = g_aa_target[s] = 0;
	}
	if (!target)
	{
		if (now >= g_aa_look[s])
		{
			g_aa_look[s] = now + 0.5;
			new Float:best = 999999.0, Float:at[3], other = -1;
			while ((other = st_sphere_next(other, eye, get_cvar_float("st_aa_range"))) > 0)
			{
				if (aa_sees(s, other, eye, at) && get_distance_f(eye, at) < best)
				{
					best = get_distance_f(eye, at);
					target = other;
					mid = at;
				}
			}
		}
		if (!target)
		{
			if (now >= g_shot_at[s] - get_pcvar_float(g_cv_aa_reload) + 0.8)
			{
				aa_sequence(s, 0);
			}
			return;
		}
		g_aa_target[s] = target;
		g_tw_since[s] = now;
	}
	new Float:dx = mid[0] - eye[0], Float:dy = mid[1] - eye[1];
	new Float:want_yaw = floatatan2(dy, dx, degrees);
	new Float:want_pitch = floatclamp(floatatan2(mid[2] - eye[2], floatsqroot(dx * dx + dy * dy), degrees), -5.0, 75.0);
	new Float:step = SB_AA_TURN * dt;
	g_tw_yaw[s] = St_TowerTurn(g_tw_yaw[s], want_yaw, step);
	g_tw_pitch[s] += floatclamp(want_pitch - g_tw_pitch[s], -step, step);
	new Float:rel = g_tw_yaw[s] - g_yaw[s];
	while (rel < -180.0)
	{
		rel += 360.0;
	}
	while (rel >= 180.0)
	{
		rel -= 360.0;
	}
	set_pev(g_ent[s], pev_controller_0, clamp(floatround((rel + 180.0) * 255.0 / 360.0), 0, 255));
	set_pev(g_ent[s], pev_controller_1, floatround((g_tw_pitch[s] + 5.0) * 255.0 / 80.0));
	new Float:need = floatmax(get_cvar_float("st_aa_lock_time"), 0.1) * H9_SightBlur(H9_SightOf() * SB_AA_LARGE, get_distance_f(eye, mid));
	new Float:share = floatmin((now - g_tw_since[s]) / need, 1.0);
	server_cmd("h9_veh_lock %d %.2f", target, share);
	if (share < 1.0 || now < g_shot_at[s] || St_TowerOff(g_tw_yaw[s], want_yaw) > 5.0)
	{
		return;
	}
	g_shot_at[s] = now + floatmax(get_pcvar_float(g_cv_aa_reload), 1.0);
	new Float:from[3];
	pev(g_ent[s], pev_origin, from);
	from[0] += floatcos(g_tw_yaw[s], degrees) * floatcos(g_tw_pitch[s], degrees) * SB_AA_MUZZLE;
	from[1] += floatsin(g_tw_yaw[s], degrees) * floatcos(g_tw_pitch[s], degrees) * SB_AA_MUZZLE;
	from[2] += SB_AA_EYE + floatsin(g_tw_pitch[s], degrees) * SB_AA_MUZZLE + 45.0;   // clear of its own box
	server_cmd("h9_veh_missile %d %.0f %.0f %.0f %d", target, from[0], from[1], from[2], g_ent[s]);
	aa_sequence(s, 1);
}

/* ---- the Anti-Tank Gun -------------------------------------------------------------------------------------------------------- */

// Its measures: export-weapons\strategy\buildings\atgun\rig.json, as mp.dll's h9_vehicle_calc.h TowerGun has them for its man.
#define SB_AT_PIN      3.0     // the gun's pin, ahead of the middle
#define SB_AT_PINZ     44.0    // ... and over the floor it stands on
#define SB_AT_BORE     115.0   // the muzzle from the pin, along the gun
#define SB_AT_OVER     2.0     // ... and over it
#define SB_AT_LOW      20.0    // how far down it is laid, degrees
#define SB_AT_HIGH     25.0    // ... and up
#define SB_AT_EYE      50.0    // what it sees over: its shield's slit
#define SB_AT_SPEED    4500.0  // its shell, mp.dll's h9_veh_shot: units a second
#define SB_AT_FALL     200.0   // ... and what it falls by, units a second each second
#define SB_AT_ON       1.5     // laid this near its aim it fires, degrees
#define SB_AT_LOOK     0.25    // seconds between two looks at its target
#define SB_AT_SEEK     0.5     // ... and for one
#define SB_AT_HANDS    2.0     // a man at it turns it this much faster than st_atgun_turn
#define SB_AT_KICK     1.3     // seconds the barrel kicks and runs out (the sequence "fire")

/// Whether Anti-Tank Guns are part of the match: st_atgun 1, and the game has its model.
bool:at_offered()
{
	return get_pcvar_num(g_cv_at) != 0 && g_kmodel_ok[ST_KIND_ATGUN] && equal(g_kmodel[ST_KIND_ATGUN], g_kart[ST_KIND_ATGUN]);
}

/// How much a vehicle of the table is this gun's (St_AtRank), 0 none: standing, the other side's, somebody aboard. body: what is to be hit.
at_rank(s, h, &body)
{
	new type, side, bool:alive, crew, Float:hp, Float:hpmax;
	if (!st_vehicle_info(h, body, type, side, alive, crew, hp, hpmax) || !alive || body <= 0 || !pev_valid(body) || !St_IsFoe(g_side[s], side))
	{
		return 0;
	}
	new rank = St_AtRank(type);
	if (!rank)
	{
		return 0;
	}
	if (type == ST_VEH_WALKER)
	{
		body = pev(body, pev_euser1);   // the walker is its pilot while he wears it
		return (crew > 0 && body >= 1 && body <= g_maxplayers && is_user_alive(body)) ? rank : 0;
	}
	if (crew <= 0)
	{
		new Float:pilot[3];
		pev(body, pev_vuser4, pilot);
		if (pilot[1] <= 0.0)
		{
			return 0;   // empty and nobody at the wheel
		}
	}
	return rank;
}

at_middle(body, Float:mid[3])
{
	new Float:mins[3], Float:maxs[3];
	pev(body, pev_absmin, mins);
	pev(body, pev_absmax, maxs);
	for (new k = 0; k < 3; k++)
	{
		mid[k] = (mins[k] + maxs[k]) / 2.0;
	}
}

/// Whether the gun can shoot at it from eye: in range, made out, within its pitch, in no smoke, and nothing in between.
bool:at_clear(s, body, const Float:eye[3], const Float:mid[3])
{
	new Float:far = get_distance_f(eye, mid);
	if (far > get_pcvar_float(g_cv_at_range) || !H9_SightReach(H9_SightOf(), far))
	{
		return false;
	}
	new Float:dx = mid[0] - eye[0], Float:dy = mid[1] - eye[1];
	new Float:pitch = floatatan2(mid[2] - eye[2], floatsqroot(dx * dx + dy * dy), degrees);
	if (pitch < -SB_AT_LOW || pitch > SB_AT_HIGH || St_SmokeHides(eye, mid))
	{
		return false;
	}
	engfunc(EngFunc_TraceLine, eye, mid, DONT_IGNORE_MONSTERS, g_ent[s], 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	return frac >= 1.0 || get_tr2(0, TR_pHit) == body;
}

/// A new target: armour before what is soft, the nearest of them. Its handle, 0 none.
at_pick(s, const Float:eye[3])
{
	new best = 0, bestrank = 0, Float:bestd = 999999.0;
	new most = st_vehicle_max(), body, Float:mid[3];
	for (new h = 1; h <= most; h++)
	{
		new rank = at_rank(s, h, body);
		if (rank < max(bestrank, 1))
		{
			continue;
		}
		at_middle(body, mid);
		new Float:d = get_distance_f(eye, mid);
		if ((rank > bestrank || d < bestd) && at_clear(s, body, eye, mid))
		{
			best = h;
			bestrank = rank;
			bestd = d;
		}
	}
	return best;
}

/// It turns to where it is to be laid, step degrees at the most each way.
at_turn(s, Float:want_yaw, Float:want_pitch, Float:step)
{
	g_tw_yaw[s] = St_TowerTurn(g_tw_yaw[s], want_yaw, step);
	g_tw_pitch[s] += floatclamp(want_pitch - g_tw_pitch[s], -step, step);
	tower_head(s, g_tw_yaw[s], g_tw_pitch[s]);
}

/// The barrel's end as it is laid now.
at_muzzle(s, Float:at[3])
{
	new Float:cp = floatcos(g_tw_pitch[s], degrees), Float:sp = floatsin(g_tw_pitch[s], degrees);
	new Float:out = SB_AT_PIN + SB_AT_BORE * cp - SB_AT_OVER * sp;
	pev(g_ent[s], pev_origin, at);
	at[0] += floatcos(g_tw_yaw[s], degrees) * out;
	at[1] += floatsin(g_tw_yaw[s], degrees) * out;
	at[2] += SB_AT_PINZ + SB_AT_BORE * sp + SB_AT_OVER * cp;
}

/// One shell from the muzzle toward a point, spread degrees off it at the most: mp.dll's (h9_veh_shot). by: the player at the gun, 0 none.
at_fire(s, const Float:aim[3], Float:spread, by, Float:now)
{
	new Float:muzzle[3], Float:dir[3], Float:len = 0.0;
	at_muzzle(s, muzzle);
	for (new k = 0; k < 3; k++)
	{
		dir[k] = aim[k] - muzzle[k];
		len += dir[k] * dir[k];
	}
	len = floatsqroot(len);
	if (len < 1.0)
	{
		return;
	}
	new Float:off = floattan(floatclamp(spread, 0.0, 10.0), degrees);
	for (new k = 0; k < 3; k++)
	{
		dir[k] = dir[k] / len + random_float(-off, off);
	}
	g_shot_at[s] = now + floatmax(get_pcvar_float(g_cv_at_reload), 0.5);
	server_cmd("h9_veh_shot %d %.1f %.1f %.1f %.5f %.5f %.5f %.0f %.0f %.0f %d", g_ent[s], muzzle[0], muzzle[1], muzzle[2], dir[0], dir[1], dir[2],
		get_pcvar_float(g_cv_at_dmg), get_pcvar_float(g_cv_at_radius), get_pcvar_float(g_cv_at_splash), by);
	g_aa_seq[s] = -1;
	aa_sequence(s, 1);
	g_at_when[s] = now + SB_AT_KICK;
}

/// The player at its gun: it follows his look, slower than an MG, and fires while he holds attack, once it is loaded.
at_manned(s, man, Float:now, Float:dt)
{
	g_tw_target[s] = 0;
	new Float:look[3];
	pev(man, pev_v_angle, look);
	new Float:pitch = floatclamp(-look[0], -SB_AT_LOW, SB_AT_HIGH);   // a view's pitch is + down
	at_turn(s, look[1], pitch, floatmax(get_pcvar_float(g_cv_at_turn), 5.0) * SB_AT_HANDS * dt);
	new Float:reload = floatmax(get_pcvar_float(g_cv_at_reload), 0.5);
	if (now < g_shot_at[s])
	{
		if (!is_user_bot(man) && now >= g_at_told[man])
		{
			g_at_told[man] = now + 0.3;
			st_notify_progress(man, ST_LIVE_BUILD, ST_NK_BUILDING, ST_NL_INFO, clamp(floatround((1.0 - (g_shot_at[s] - now) / reload) * 1000.0), 0, 1000), 0.5, "Loading");
		}
		return;
	}
	if (!(pev(man, pev_button) & IN_ATTACK) || St_TowerOff(g_tw_yaw[s], look[1]) > SB_AT_ON || floatabs(g_tw_pitch[s] - pitch) > SB_AT_ON)
	{
		return;
	}
	// to what he sees behind his crosshair (his eye is beside the barrel), and over it by what the shell falls on the way
	new Float:eye[3], Float:ofs[3], Float:dir[3], Float:aim[3], Float:muzzle[3], Float:still[3];
	pev(man, pev_origin, eye);
	pev(man, pev_view_ofs, ofs);
	dir[0] = floatcos(look[1], degrees) * floatcos(pitch, degrees);
	dir[1] = floatsin(look[1], degrees) * floatcos(pitch, degrees);
	dir[2] = floatsin(pitch, degrees);
	for (new k = 0; k < 3; k++)
	{
		eye[k] += ofs[k];
		aim[k] = eye[k] + dir[k] * 8000.0;
	}
	engfunc(EngFunc_TraceLine, eye, aim, DONT_IGNORE_MONSTERS, g_ent[s], 0);
	get_tr2(0, TR_vecEndPos, aim);
	if (get_distance_f(eye, aim) < 300.0)
	{
		for (new k = 0; k < 3; k++)
		{
			aim[k] = eye[k] + dir[k] * 300.0;   // a thing right before the gun: no shell goes sideways
		}
	}
	at_muzzle(s, muzzle);
	new Float:laid[3];
	St_AtLay(muzzle, aim, still, SB_AT_SPEED, SB_AT_FALL, laid);
	at_fire(s, laid, 0.0, man, now);
}

/// Ten times a second for a finished gun. By itself it looks for a vehicle twice a second, at its target four times, and is laid ahead of what
/// moves; a wall, a friend or smoke in between holds its fire. With its gunner shot it is silent until the next one is there.
at_tick(s, Float:now)
{
	new Float:dt = (g_tw_step[s] > 0.0) ? floatclamp(now - g_tw_step[s], 0.0, 0.2) : 0.0;
	g_tw_step[s] = now;
	if (g_aa_seq[s] == 1 && now >= g_at_when[s])
	{
		aa_sequence(s, 0);
	}
	if (!at_offered())
	{
		g_tw_target[s] = 0;
		return;
	}
	new man = pev(g_ent[s], pev_euser1);
	if (get_pcvar_num(g_cv_at_man) >= 2 && man >= 1 && man <= g_maxplayers && is_user_alive(man))
	{
		at_manned(s, man, now, dt);
		return;
	}
	new Float:back;
	pev(g_ent[s], pev_fuser4, back);   // mp.dll: its gunner was shot
	if (back > now && get_pcvar_num(g_cv_at_man) >= 1)
	{
		g_tw_target[s] = 0;
		return;
	}
	new Float:eye[3], Float:mid[3], body, h = g_tw_target[s];
	pev(g_ent[s], pev_origin, eye);
	eye[2] += SB_AT_EYE;
	if (h && !at_rank(s, h, body))
	{
		h = g_tw_target[s] = 0;
	}
	if (h && now >= g_at_look[s])
	{
		g_at_look[s] = now + SB_AT_LOOK;
		at_middle(body, mid);
		g_at_seen[s] = at_clear(s, body, eye, mid);
		if (g_at_seen[s])
		{
			g_tw_seen[s] = now;
		}
		else if (now - g_tw_seen[s] > ST_TW_GRACE)
		{
			h = g_tw_target[s] = 0;
		}
	}
	if (!h)
	{
		if (now < g_at_look[s])
		{
			return;
		}
		g_at_look[s] = now + SB_AT_SEEK;
		h = g_tw_target[s] = at_pick(s, eye);
		if (!h || !at_rank(s, h, body))
		{
			return;
		}
		g_at_seen[s] = true;
		g_tw_since[s] = now;
		g_tw_seen[s] = now;
		at_middle(body, g_at_pos[s]);
		g_at_vel[s][0] = g_at_vel[s][1] = g_at_vel[s][2] = 0.0;
		dt = 0.0;
	}
	at_middle(body, mid);
	if (dt > 0.01)
	{
		for (new k = 0; k < 3; k++)
		{
			g_at_vel[s][k] = g_at_vel[s][k] * 0.6 + (mid[k] - g_at_pos[s][k]) / dt * 0.4;   // how it goes, evened out over its last steps
		}
	}
	g_at_pos[s] = mid;
	new Float:pin[3], Float:aim[3];
	pev(g_ent[s], pev_origin, pin);
	pin[2] += SB_AT_PINZ + SB_AT_OVER;
	St_AtLay(pin, mid, g_at_vel[s], SB_AT_SPEED, SB_AT_FALL, aim);
	new Float:dx = aim[0] - pin[0], Float:dy = aim[1] - pin[1];
	new Float:want_yaw = floatatan2(dy, dx, degrees);
	new Float:want_pitch = floatclamp(floatatan2(aim[2] - pin[2], floatsqroot(dx * dx + dy * dy), degrees), -SB_AT_LOW, SB_AT_HIGH);
	at_turn(s, want_yaw, want_pitch, floatmax(get_pcvar_float(g_cv_at_turn), 5.0) * dt);
	new Float:blur = H9_SightBlur(H9_SightOf(), get_distance_f(eye, mid));
	if (!g_at_seen[s] || now < g_shot_at[s] || now - g_tw_since[s] < get_pcvar_float(g_cv_at_aim) * blur
		|| St_TowerOff(g_tw_yaw[s], want_yaw) > SB_AT_ON || floatabs(g_tw_pitch[s] - want_pitch) > SB_AT_ON)
	{
		return;
	}
	at_fire(s, aim, get_pcvar_float(g_cv_at_spread) * blur, 0, now);
}

/// The point the tower sees from, over its origin.
tower_eye(s, Float:at[3])
{
	pev(g_ent[s], pev_origin, at);
	at[2] += g_tw_tall ? SB_TW_EYE_T : SB_TW_EYE;
}

/// Where a round leaves: the barrel's end as the head stands now (the first model: the point it sees from).
tower_muzzle(s, Float:at[3])
{
	if (!g_tw_tall)
	{
		tower_eye(s, at);
		return;
	}
	new Float:cp = floatcos(g_tw_pitch[s], degrees), Float:sp = floatsin(g_tw_pitch[s], degrees);
	new Float:out = SB_TW_PIVOT_T + SB_TW_BORE_T * cp - SB_TW_OVER_T * sp;
	pev(g_ent[s], pev_origin, at);
	at[0] += floatcos(g_tw_yaw[s], degrees) * out;
	at[1] += floatsin(g_tw_yaw[s], degrees) * out;
	at[2] += SB_TW_PIVOTZ_T + SB_TW_BORE_T * sp + SB_TW_OVER_T * cp;
}

tower_tick(s, Float:now)
{
	new man = tower_man(s);
	if (man)
	{
		tower_manned(s, man, now);
		return;
	}
	new Float:back;
	pev(g_ent[s], pev_fuser4, back);   // mp.dll: its gunner was shot; the gun stands silent until the next man is there
	if (back > get_gametime())
	{
		g_tw_target[s] = 0;
		return;
	}
	if (get_pcvar_num(g_cv_tower_classic))
	{
		tower_classic(s, now);
		return;
	}
	new Float:muzzle[3], Float:aim[3];
	tower_eye(s, muzzle);
	new Float:dt = (g_tw_step[s] > 0.0) ? floatclamp(now - g_tw_step[s], 0.0, 0.2) : 0.0;
	g_tw_step[s] = now;
	// it keeps its target while that stays one; out of sight a moment it keeps the aim that was running
	new target = g_tw_target[s];
	new bool:visible = target && tower_target_at(s, target, muzzle, aim);
	if (visible)
	{
		g_tw_seen[s] = now;
	}
	else if (target && now - g_tw_seen[s] > ST_TW_GRACE)
	{
		target = g_tw_target[s] = 0;
	}
	if (!target || (!visible && !pev_valid(target)))
	{
		target = g_tw_target[s] = tower_pick(s, muzzle, aim);
		if (!target)
		{
			return;
		}
		visible = true;
		g_tw_since[s] = now;
		g_tw_seen[s] = now;
	}
	if (!visible)
	{
		return;
	}
	new Float:dir[3];
	for (new k = 0; k < 3; k++)
	{
		dir[k] = aim[k] - muzzle[k];
	}
	new Float:want_yaw = floatatan2(dir[1], dir[0], degrees);
	new Float:want_pitch = floatatan2(dir[2], floatsqroot(dir[0] * dir[0] + dir[1] * dir[1]), degrees);
	new Float:step = floatmax(get_pcvar_float(g_cv_tower_turn), 10.0) * dt;
	g_tw_yaw[s] = St_TowerTurn(g_tw_yaw[s], want_yaw, step);
	g_tw_pitch[s] += floatclamp(want_pitch - g_tw_pitch[s], -step, step);
	tower_head(s, g_tw_yaw[s], g_tw_pitch[s]);
	new Float:rate = get_pcvar_float(g_cv_tower_rate);
	if (rate <= 0.0 || now < g_shot_at[s]
		|| !St_TowerReady(now - g_tw_since[s], get_pcvar_float(g_cv_tower_aim) * H9_SightBlur(H9_SightOf(), get_distance_f(muzzle, aim)), St_TowerOff(g_tw_yaw[s], want_yaw), floatabs(g_tw_pitch[s] - want_pitch)))
	{
		return;
	}
	g_shot_at[s] = now + 1.0 / rate;
	tower_muzzle(s, muzzle);
	tower_round(s, muzzle, aim, g_ent[s]);
}

/// The head turns: controller 0 the yaw about the body, 1 the pitch (-60 to 60).
tower_head(s, Float:world_yaw, Float:pitch)
{
	new Float:yaw = world_yaw - g_yaw[s];
	while (yaw < 0.0)
	{
		yaw += 360.0;
	}
	while (yaw >= 360.0)
	{
		yaw -= 360.0;
	}
	set_pev(g_ent[s], pev_controller_0, floatround(yaw * 255.0 / 360.0));
	set_pev(g_ent[s], pev_controller_1, floatround((floatclamp(pitch, -60.0, 60.0) + 60.0) * 255.0 / 120.0));
}

/// The vehicle handle of an entity that is a vehicle of the other side this tower may shoot: manned, and soft (armour by cvar). 0 else.
tower_vehicle(s, target)
{
	if (!get_pcvar_num(g_cv_tower_vehicles))
	{
		return 0;
	}
	new h = st_vehicle_of(target);
	if (!h)
	{
		return 0;
	}
	new ent, type, side, bool:alive, crew, Float:hp, Float:hpmax;
	if (!st_vehicle_info(h, ent, type, side, alive, crew, hp, hpmax) || !alive || ent != target || !St_IsFoe(g_side[s], side))
	{
		return 0;
	}
	new Float:pilot[3];
	pev(target, pev_vuser4, pilot);
	if (crew <= 0 && pilot[1] <= 0.0)
	{
		return 0;   // empty and nobody at the wheel
	}
	if (type != ST_VEH_BUGGY && type != ST_VEH_TRUCK && type != ST_VEH_HELI && type != ST_VEH_GUNSHIP && type != ST_VEH_VTOL && !get_pcvar_num(g_cv_tower_armour))
	{
		return 0;
	}
	return h;
}

/// Whether the tower may shoot this target now, and the point it aims at: in range, in clear sight, within the head's pitch.
bool:tower_target_at(s, target, const Float:muzzle[3], Float:at[3])
{
	if (target > g_maxplayers && pev_valid(target) && !(pev(target, pev_flags) & FL_MONSTER))
	{
		if (!tower_vehicle(s, target))
		{
			return false;
		}
		new Float:mins[3], Float:maxs[3];
		pev(target, pev_absmin, mins);
		pev(target, pev_absmax, maxs);
		for (new k = 0; k < 3; k++)
		{
			at[k] = (mins[k] + maxs[k]) / 2.0;
		}
		if (get_distance_f(muzzle, at) > get_pcvar_float(g_cv_tower_range) || !H9_SightReach(H9_SightOf(), get_distance_f(muzzle, at))
			|| St_SmokeHides(muzzle, at))
		{
			return false;
		}
		engfunc(EngFunc_TraceLine, muzzle, at, DONT_IGNORE_MONSTERS, g_ent[s], 0);
		new Float:frac;
		get_tr2(0, TR_flFraction, frac);
		if (frac < 1.0 && get_tr2(0, TR_pHit) != target)
		{
			return false;
		}
	}
	else if (!tower_may_shoot(s, target, muzzle, at))
	{
		return false;
	}
	new Float:dx = at[0] - muzzle[0], Float:dy = at[1] - muzzle[1];
	return floatabs(floatatan2(at[2] - muzzle[2], floatsqroot(dx * dx + dy * dy), degrees)) <= ST_TW_PITCH;
}

/// A new target: the nearest man, soldier or monster; no man in reach, the nearest vehicle. 0 none.
tower_pick(s, const Float:muzzle[3], Float:aim[3])
{
	new best = 0, Float:bestd = 999999.0, Float:at[3];
	new other = -1;
	while ((other = st_sphere_next(other, muzzle, get_pcvar_float(g_cv_tower_range))) > 0)
	{
		if (!pev_valid(other) || (other > g_maxplayers && !(pev(other, pev_flags) & FL_MONSTER)) || !tower_target_at(s, other, muzzle, at))
		{
			continue;
		}
		new Float:d = get_distance_f(muzzle, at);
		if (d < bestd)
		{
			bestd = d;
			best = other;
			aim = at;
		}
	}
	if (best || !get_pcvar_num(g_cv_tower_vehicles))
	{
		return best;
	}
	new most = st_vehicle_max();
	for (new h = 1; h <= most; h++)
	{
		new ent, type, side, bool:alive, crew, Float:hp, Float:hpmax;
		if (!st_vehicle_info(h, ent, type, side, alive, crew, hp, hpmax) || !alive || ent <= 0 || !pev_valid(ent) || !tower_target_at(s, ent, muzzle, at))
		{
			continue;
		}
		new Float:d = get_distance_f(muzzle, at);
		if (d < bestd)
		{
			bestd = d;
			best = ent;
			aim = at;
		}
	}
	return best;
}

/// One round: somewhere in the cone about the aim, traced; it hurts what it meets that is not its own side's.
tower_round(s, const Float:muzzle[3], const Float:aim[3], by)
{
	new ent = g_ent[s], side = g_side[s];
	new Float:dir[3], Float:len;
	for (new k = 0; k < 3; k++)
	{
		dir[k] = aim[k] - muzzle[k];
	}
	len = floatsqroot(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
	if (len < 1.0)
	{
		return;
	}
	// two directions across the aim, and a point of the disc of that cone, even over its area
	new Float:ax[3], Float:ay[3], Float:flat = floatsqroot(dir[0] * dir[0] + dir[1] * dir[1]);
	for (new k = 0; k < 3; k++)
	{
		dir[k] /= len;
	}
	ax[0] = (flat > 0.1) ? -dir[1] * len / flat : 1.0;
	ax[1] = (flat > 0.1) ? dir[0] * len / flat : 0.0;
	ax[2] = 0.0;
	ay[0] = dir[1] * ax[2] - dir[2] * ax[1];
	ay[1] = dir[2] * ax[0] - dir[0] * ax[2];
	ay[2] = dir[0] * ax[1] - dir[1] * ax[0];
	new Float:cone = floattan(floatclamp(get_pcvar_float(g_cv_tower_spread), 0.0, 20.0), degrees);
	if (by == ent)
	{
		cone *= H9_SightBlur(H9_SightOf(), get_distance_f(muzzle, aim));   // its own shooting is wilder at the edge of sight
	}
	new Float:r = cone * floatsqroot(random_float(0.0, 1.0)), Float:a = random_float(0.0, 360.0);
	new Float:end[3];
	for (new k = 0; k < 3; k++)
	{
		end[k] = muzzle[k] + (dir[k] + ax[k] * r * floatcos(a, degrees) + ay[k] * r * floatsin(a, degrees)) * (get_pcvar_float(g_cv_tower_range) + 400.0);
	}
	engfunc(EngFunc_TraceLine, muzzle, end, DONT_IGNORE_MONSTERS, ent, 0);
	new Float:hitat[3];
	get_tr2(0, TR_vecEndPos, hitat);
	new hit = get_tr2(0, TR_pHit);
	new every = max(get_pcvar_num(g_cv_tower_trail), 1);
	if (++g_tw_round[s] % every == 0 && !st_vfx_tracer(muzzle, hitat, true))
	{
		message_begin_f(MSG_PVS, SVC_TEMPENTITY, muzzle);
		write_byte(TE_TRACER);
		for (new k = 0; k < 3; k++)
		{
			write_coord(floatround(muzzle[k]));
		}
		for (new k = 0; k < 3; k++)
		{
			write_coord(floatround(hitat[k]));
		}
		message_end();
	}
	emit_sound(ent, CHAN_WEAPON, SB_SND_FIRE, 0.8, ATTN_NORM, 0, PITCH_NORM);
	St_FarFire(ent, muzzle, get_pcvar_float(g_cv_tower_rate), g_far_at[s]);
	if (hit <= 0 || !pev_valid(hit))
	{
		return;
	}
	new bool:foe = false;
	if (hit <= g_maxplayers)
	{
		foe = is_user_alive(hit) && st_side(hit) != side;
	}
	else if (pev(hit, pev_flags) & FL_MONSTER)
	{
		new mark[16];
		pev(hit, pev_noise3, mark, charsmax(mark));
		foe = equal(mark, "ms_hostile") || pev(hit, pev_team) != side;
	}
	else
	{
		foe = st_vehicle_of(hit) > 0 && pev(hit, pev_team) != side;
	}
	if (foe)
	{
		ExecuteHamB(Ham_TakeDamage, hit, ent, by, get_pcvar_float(g_cv_tower_dmg), SB_DMG_BULLET | SB_DMG_NEVERGIB);
	}
}

tower_classic(s, Float:now)
{
	new Float:rate = get_pcvar_float(g_cv_tower_rate);
	if (rate <= 0.0 || now < g_shot_at[s])
	{
		return;
	}
	g_shot_at[s] = now + 1.0 / rate;
	new ent = g_ent[s];
	new Float:muzzle[3];
	tower_eye(s, muzzle);
	new best = 0, Float:bestd = 999999.0, Float:at[3], Float:aim[3];
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (tower_may_shoot(s, id, muzzle, at))
		{
			new Float:d = get_distance_f(muzzle, at);
			if (d < bestd)
			{
				bestd = d;
				best = id;
				aim = at;
			}
		}
	}
	new other = -1;
	while ((other = st_sphere_next(other, muzzle, get_pcvar_float(g_cv_tower_range))) > 0)
	{
		if (other <= g_maxplayers || !tower_may_shoot(s, other, muzzle, at))
		{
			continue;
		}
		new Float:d = get_distance_f(muzzle, at);
		if (d < bestd)
		{
			bestd = d;
			best = other;
			aim = at;
		}
	}
	if (!best)
	{
		return;
	}
	// the head turns to it: controller 0 the yaw about the body, 1 the pitch (-60 to 60)
	new Float:dir[3];
	for (new k = 0; k < 3; k++)
	{
		dir[k] = aim[k] - muzzle[k];
	}
	new Float:yaw = floatatan2(dir[1], dir[0], degrees) - g_yaw[s];
	while (yaw < 0.0)
	{
		yaw += 360.0;
	}
	while (yaw >= 360.0)
	{
		yaw -= 360.0;
	}
	new Float:flat = floatsqroot(dir[0] * dir[0] + dir[1] * dir[1]);
	new Float:pitch = floatclamp(floatatan2(dir[2], flat, degrees), -60.0, 60.0);
	set_pev(ent, pev_controller_0, floatround(yaw * 255.0 / 360.0));
	set_pev(ent, pev_controller_1, floatround((pitch + 60.0) * 255.0 / 120.0));
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, muzzle);
	write_byte(TE_TRACER);
	write_coord(floatround(muzzle[0]));
	write_coord(floatround(muzzle[1]));
	write_coord(floatround(muzzle[2]));
	write_coord(floatround(aim[0]));
	write_coord(floatround(aim[1]));
	write_coord(floatround(aim[2]));
	message_end();
	emit_sound(ent, CHAN_WEAPON, SB_SND_FIRE, 0.8, ATTN_NORM, 0, PITCH_NORM);
	St_FarFire(ent, muzzle, rate, g_far_at[s]);
	ExecuteHamB(Ham_TakeDamage, best, ent, ent, get_pcvar_float(g_cv_tower_dmg), SB_DMG_BULLET | SB_DMG_NEVERGIB);
}

/* ---- aiming at a building ---------------------------------------------------------------------------- */

eye_ray(id, Float:eye[3], Float:dir[3])
{
	new Float:ofs[3], Float:ang[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	for (new k = 0; k < 3; k++)
	{
		eye[k] += ofs[k];
	}
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
}

/// The building of a side (0: any) a player aims at within range, the first along his sight before the world stops it: its slot, -1 none.
aim_slot(id, Float:range, side)
{
	if (g_rts[id])
	{
		return slot_at(g_rts_at[id], side);   // in the top-down view: what stands under his cursor
	}
	new Float:eye[3], Float:dir[3], Float:end[3];
	eye_ray(id, eye, dir);
	for (new k = 0; k < 3; k++)
	{
		end[k] = eye[k] + dir[k] * range;
	}
	engfunc(EngFunc_TraceLine, eye, end, IGNORE_MONSTERS, id, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	new hit = get_tr2(0, TR_pHit);
	new direct = (hit > g_maxplayers) ? slot_of(hit) : -1;
	if (direct >= 0 && (side == 0 || g_side[direct] == side) && g_state[direct] != ST_BSTATE_WRECK)
	{
		return direct;
	}
	new Float:reach = range * frac + 8.0;
	new best = -1, Float:bestt = 999999.0;
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_state[s] == ST_BSTATE_WRECK || (side && g_side[s] != side))
		{
			continue;
		}
		new Float:mins[3], Float:maxs[3], Float:org[3];
		pev(g_ent[s], pev_absmin, mins);
		pev(g_ent[s], pev_absmax, maxs);
		pev(g_ent[s], pev_origin, org);
		if (get_distance_f(eye, org) > reach + g_khx[g_kind[s]] + g_khy[g_kind[s]] + g_khz[g_kind[s]])
		{
			continue;
		}
		for (new Float:t = 0.0; t <= reach && t < bestt; t += 8.0)
		{
			new Float:p[3];
			for (new k = 0; k < 3; k++)
			{
				p[k] = eye[k] + dir[k] * t;
			}
			if (p[0] >= mins[0] - 4.0 && p[0] <= maxs[0] + 4.0 && p[1] >= mins[1] - 4.0 && p[1] <= maxs[1] + 4.0
				&& p[2] >= mins[2] - 4.0 && p[2] <= maxs[2] + 4.0)
			{
				best = s;
				bestt = t;
				break;
			}
		}
	}
	return best;
}

/// The building of a side (0: any) standing at a point: one whose box (48 wider) holds it across the ground, the nearest such, else the
/// nearest within 160 of its middle. Its slot, -1 none. The top-down view's pick (st_build_raze_at, aim_slot in the view).
slot_at(const Float:at[3], side)
{
	new best = -1, Float:bestd = 999999.0;
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_state[s] == ST_BSTATE_WRECK || (side && g_side[s] != side))
		{
			continue;
		}
		new Float:mins[3], Float:maxs[3], Float:org[3];
		pev(g_ent[s], pev_absmin, mins);
		pev(g_ent[s], pev_absmax, maxs);
		pev(g_ent[s], pev_origin, org);
		new Float:dx = at[0] - org[0], Float:dy = at[1] - org[1];
		new Float:d = floatsqroot(dx * dx + dy * dy);
		new bool:inside = at[0] >= mins[0] - 48.0 && at[0] <= maxs[0] + 48.0 && at[1] >= mins[1] - 48.0 && at[1] <= maxs[1] + 48.0;
		if ((inside || d <= 160.0) && d < bestd)
		{
			best = s;
			bestd = d;
		}
	}
	return best;
}

/* ---- who may place what --------------------------------------------------------------------------- */

bool:is_engineer(id)
{
	new c = tsm_class_of_perk(TSM_PERK_ENGINEER);
	return c > 0 && tsm_class_of(id) == c;
}

/// Whether a kind is a defence an engineer may place (SETTLED: the MG Tower and the barricades).
bool:is_defence(kind)
{
	return kind == ST_KIND_TOWER || kind == ST_KIND_ATGUN || kind == ST_KIND_AATOWER || kind == ST_KIND_SENTRY || kind == ST_KIND_PAD || St_KindBarricade(kind);
}

/// Whether the commander is at his truck now (M1: within st_cmd_menu_reach of it, standing).
bool:at_truck(id)
{
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		return false;
	}
	new truck = truck_hq(side);
	if (!truck)
	{
		return false;
	}
	new Float:a[3], Float:b[3];
	pev(id, pev_origin, a);
	pev(truck, pev_origin, b);
	return get_distance_f(a, b) <= get_pcvar_float(g_cv_cmd_reach);
}

/* ---- the drivable command truck (M3, 8.8) ------------------------------------------------------------------------------- */

new const g_tdep_why[ST_TDEP_COUNT][] = { "", "Only the commander deploys the truck.", "The truck is busy deploying or packing up.",
	"Stop the truck first.", "The ground is too steep to deploy.", "Too near an enemy building to deploy.", "Not in a zone the enemy holds.",
	"Go to the command truck first: get in, or stand beside it." };

/// How far a player's feet are from an entity's box (0 inside it), in three dimensions.
Float:box_dist(id, ent)
{
	new Float:a[3], Float:b[3], Float:p[3], Float:d[3];
	pev(id, pev_origin, p);
	pev(ent, pev_absmin, a);
	pev(ent, pev_absmax, b);
	for (new k = 0; k < 3; k++)
	{
		d[k] = floatmax(floatmax(a[k] - p[k], p[k] - b[k]), 0.0);
	}
	return floatsqroot(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
}

/// Whether a side's command truck stands (the vehicle, or M1's static one).
bool:truck_standing(side)
{
	if (!St_IsSide(side))
	{
		return false;
	}
	new ent = g_truck_veh[side];
	if (ent)
	{
		return !g_truck_dead[side] && pev_valid(ent) && !pev(ent, pev_iuser3);
	}
	new t = g_truck_slot[side];
	return t >= 0 && g_ent[t] && g_state[t] != ST_BSTATE_WRECK;
}

/// A side's truck while it is the HQ (deployed: the command seat, the build area, the income), else 0.
truck_hq(side)
{
	if (!truck_standing(side))
	{
		return 0;
	}
	if (g_truck_veh[side])
	{
		return St_TruckHQ(g_truck_state[side]) ? g_truck_veh[side] : 0;
	}
	return g_ent[g_truck_slot[side]];
}

/// Makes a side's command truck the drivable vehicle (st_vehicles' h9_veh_truck) on the floor at at, deployed (or driving: a rebuilt
/// one). 0 when it cannot be (st_truck_vehicle 0, st_vehicles missing, reTS refused it): M1's static truck stands in then.
truck_vehicle(side, const Float:at[3], Float:yaw, bool:report, bool:deployed = true)
{
	if (!g_have_veh || !get_pcvar_num(g_cv_truck_veh))
	{
		return 0;
	}
	new ent = st_vehicle_spawn("truck", side, at, yaw, "design Command_truck");
	if (ent <= 0 || !g_have_veh)
	{
		return 0;
	}
	g_truck_veh[side] = ent;
	g_truck_dead[side] = false;
	g_truck_state[side] = deployed ? ST_TRUCK_DEPLOYED : ST_TRUCK_DRIVING;
	g_truck_until[side] = 0.0;
	st_vehicle_deploy(ent, deployed);
	g_truck_driver[side] = 0;
	truck_driver(side);
	if (report)
	{
		st_truck_register(side, ent, deployed);
	}
	return ent;
}

/// Only the commander drives the truck (8.8): h9_veh_driver keeps its driver's seat for him (nobody while the chair is empty).
truck_driver(side)
{
	new ent = g_truck_veh[side];
	if (!ent || !pev_valid(ent))
	{
		return;
	}
	new want = St_TruckDriver(st_ai_commander(side) ? g_ai_driver[side] : st_commander(side));
	if (want != g_truck_driver[side])
	{
		g_truck_driver[side] = want;
		server_cmd("h9_veh_driver %d %d", ent, want);
		server_exec();
	}
}

/// Each tick: the deploy clock, the driver's seat, a destroyed truck.
truck_tick()
{
	new Float:now = get_gametime();
	for (new side = 1; side <= St_Sides(); side++)
	{
		new ent = g_truck_veh[side];
		if (!ent)
		{
			continue;
		}
		if (!pev_valid(ent) || pev(ent, pev_iuser3))
		{
			if (!g_truck_dead[side])
			{
				truck_lost(side);
			}
			if (!pev_valid(ent))
			{
				g_truck_veh[side] = 0;
			}
			continue;
		}
		truck_driver(side);
		new was = g_truck_state[side];
		if (was != ST_TRUCK_DEPLOYING && was != ST_TRUCK_UNDEPLOYING)
		{
			continue;
		}
		new st = St_TruckStep(was, floatround(now * 1000.0), floatround(g_truck_until[side] * 1000.0));
		if (st == was)
		{
			continue;
		}
		g_truck_state[side] = st;
		if (st == ST_TRUCK_DEPLOYED)
		{
			st_truck_report(side, true, true);
			st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NF_GOOD, side, "Truck deployed", "", "The command truck is deployed: the command view, the build area and its income are back.");
		}
		else
		{
			st_vehicle_deploy(ent, false);
			st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_INFO, side, "Truck packed up", "", "The command truck is packed up: the commander can drive it.");
		}
	}
}

truck_lost(side)
{
	g_truck_dead[side] = true;
	g_truck_state[side] = ST_TRUCK_DRIVING;
	st_truck_report(side, false, false);
	st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_ALERT, side, "Truck destroyed", "", "Our command truck was destroyed.");
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		st_notify(ST_TO_SIDE(foe), ST_NK_TRUCK, ST_NL_WARN | ST_NF_GOOD, side, "Enemy truck destroyed", "", "The enemy's command truck was destroyed.");
	}
}

/// st_vehicles' forward: a vehicle was destroyed (the truck's end is told at once, not at the next tick).
public st_vehicle_destroyed(ent, type, side, killer)
{
	if (active() && (St_IsSide(side)) && ent == g_truck_veh[side] && !g_truck_dead[side])
	{
		truck_lost(side);
	}
}

/// The truck takes no damage outside play (2.1), as the buildings.
public fw_truck_damage(ent, inflictor, attacker, Float:damage, bits)
{
	if (!active() || st_phase() == ST_PHASE_PLAY)
	{
		return HAM_IGNORED;
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (ent == g_truck_veh[s])
		{
			return HAM_SUPERCEDE;
		}
	}
	return HAM_IGNORED;
}

/// The ground under the truck: its normal's height in thousandths (1000 level).
truck_ground(ent)
{
	new Float:from[3], Float:to[3], Float:normal[3];
	pev(ent, pev_origin, from);
	to = from;
	from[2] += 16.0;
	to[2] -= 96.0;
	engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, ent, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac >= 1.0)
	{
		return 0;
	}
	get_tr2(0, TR_vecPlaneNormal, normal);
	return floatround(normal[2] * 1000.0);
}

/// .deploy / .undeploy / st_truck_deploy (the commander's menu, 4): deploys the truck where it stands, or packs it up.
truck_toggle(id)
{
	new side = st_side(id);
	if (!active() || (!St_IsSide(side)))
	{
		return;
	}
	new ent = g_truck_veh[side];
	if (!ent || !truck_standing(side))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "No truck", "", "Your side has no drivable command truck.");
		return;
	}
	if (st_phase() < ST_PHASE_COUNTDOWN || st_phase() > ST_PHASE_PLAY)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Not yet", "", "The truck deploys and packs up once the match has its commanders.");
		return;
	}
	new bool:cmdr = st_is_commander(id);
	new st = g_truck_state[side];
	new Float:secs = floatmax(get_pcvar_float(g_cv_truck_deploy), 0.0);
	// the owner's rule: from the truck itself, aboard (the driver deploys from inside) or standing beside it
	if (cmdr)
	{
		new where = St_TruckReachWhy(st_vehicle_seat(id) == ent, floatround(box_dist(id, ent)), get_pcvar_num(g_cv_truck_reach));
		if (where != ST_TDEP_OK)
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Truck", "", "%s", g_tdep_why[where]);
			return;
		}
	}
	if (st == ST_TRUCK_DEPLOYED || !cmdr)
	{
		new why = St_TruckUndeployWhy(cmdr, st);
		if (why != ST_TDEP_OK)
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Truck", "", "%s", g_tdep_why[why]);
			return;
		}
		g_truck_state[side] = ST_TRUCK_UNDEPLOYING;
		g_truck_until[side] = get_gametime() + secs;
		st_truck_report(side, true, false);   // no command seat, build area or income from now (8.8)
		st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_WARN, side, "Truck packing up", "", "The commander is packing up the command truck: %.0f seconds. No build area or income until it deploys again.", secs);
		return;
	}
	new Float:org[3];
	pev(ent, pev_origin, org);
	new Float:speed;
	pev(ent, pev_fuser2, speed);
	new least = floatround(floatcos(floatclamp(get_pcvar_float(g_cv_truck_slope), 0.0, 89.0), degrees) * 1000.0);
	new z = zone_of_point(org);
	new bool:enemyzone = z && St_IsFoe(side, st_zone_owner(z));
	new why = St_TruckDeployWhy(cmdr, st, floatround(speed), truck_ground(ent), least, enemy_dist(side, org), get_pcvar_num(g_cv_truck_gap), enemyzone);
	if (why != ST_TDEP_OK)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Truck", "", "%s", g_tdep_why[why]);
		return;
	}
	g_truck_state[side] = ST_TRUCK_DEPLOYING;
	g_truck_until[side] = get_gametime() + secs;
	st_vehicle_deploy(ent, true);   // it holds still from now
	st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_INFO, side, "Truck deploying", "", "The commander is deploying the command truck: %.0f seconds.", secs);
}

public cmd_deploy(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	// .deploy only deploys and .undeploy only packs up (st_truck_deploy, the menu's row, stays the toggle): ".deploy" on a truck that
	// stood deployed packed it up, and the command view was then refused ("deploy it first"), the owner's report 2026-12-21
	new arg[16];
	read_argv(1, arg, charsmax(arg));
	new want = equali(arg, ".deploy") ? 1 : (equali(arg, ".undeploy") ? 2 : 0);
	new side = st_side(id);
	if (want && (St_IsSide(side)) && g_truck_veh[side] && truck_standing(side))
	{
		new st = g_truck_state[side];
		if (want == 1 && (st == ST_TRUCK_DEPLOYED || st == ST_TRUCK_DEPLOYING))
		{
			st_notify(id, ST_NK_TRUCK, ST_NF_PERSONAL, 0, "Truck", "", st == ST_TRUCK_DEPLOYED ? "The command truck is deployed already (.undeploy packs it up)." : "The command truck is deploying already.");
			return PLUGIN_HANDLED;
		}
		if (want == 2 && (st == ST_TRUCK_DRIVING || st == ST_TRUCK_UNDEPLOYING))
		{
			st_notify(id, ST_NK_TRUCK, ST_NF_PERSONAL, 0, "Truck", "", st == ST_TRUCK_DRIVING ? "The command truck is packed up already (.deploy deploys it)." : "The command truck is packing up already.");
			return PLUGIN_HANDLED;
		}
	}
	truck_toggle(id);
	return PLUGIN_HANDLED;
}

/// st_truck_state(side): the truck's ST_TRUCK_* (M1's static truck reads as deployed), -1 for no standing truck.
public nat_truck_state(plugin, params)
{
	new side = get_param(1);
	if (!active() || !truck_standing(side))
	{
		return -1;
	}
	return g_truck_veh[side] ? g_truck_state[side] : ST_TRUCK_DEPLOYED;
}

/// st_truck_rebuild(side, const Float:origin[3], Float:yaw): a new command truck (st_win_truck 0, 8.8: st_factory builds it at a
/// factory), packed up, at origin; only while the side has none standing. Its entity, 0 when it could not be made.
public nat_truck_rebuild(plugin, params)
{
	new side = get_param(1);
	if (!active() || (!St_IsSide(side)) || truck_standing(side))
	{
		return 0;
	}
	new Float:at[3], Float:org[3];
	get_array_f(2, org, 3);
	floor_under(org, at);
	if (g_truck_veh[side] && pev_valid(g_truck_veh[side]))
	{
		st_vehicle_despawn(g_truck_veh[side]);   // the old wreck
	}
	g_truck_veh[side] = 0;
	new ent = truck_vehicle(side, at, get_param_f(3), true, false);
	if (ent)
	{
		st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NF_GOOD, side, "New truck", "", "A new command truck stands at the factory: the commander drives it to a place and deploys it (.deploy).");
	}
	return ent;
}

/// Whether a player may place a kind at all (before where): the commander anything (base buildings at his truck), an engineer the defences.
bool:may_place(id, kind)
{
	if (kind < ST_KIND_BARRACKS || kind > ST_KINDS || !is_user_alive(id))
	{
		return false;
	}
	if (kind == ST_KIND_SENTRY)
	{
		new amount;
		new gadget = is_engineer(id) ? st_kit_gadget(id, amount) : ST_GADGET_NONE;
		if (gadget == ST_GADGET_AMMO || gadget == ST_GADGET_SHIELD)
		{
			return false;   // an Engineer whose kit carries the ammo pack or the shield has no turret (st_loadout, 10.2)
		}
		if (!is_engineer(id) && !get_cvar_num("st_sentry_commander"))
		{
			return false;   // a commander of another class: st_sentry's rule
		}
	}
	if (kind == ST_KIND_PAD && tpad_on() && st_tpad_kits(id) > 0)
	{
		return true;   // whoever carries a teleporter lays it
	}
	if (st_is_commander(id) && (at_truck(id) || is_defence(kind)))
	{
		return true;
	}
	return is_defence(kind) && is_engineer(id);
}

/// The pads are the teleporter kit's (st_tpad): carried, laid ahead anywhere, paid for at the Armory. False: the match mode's, as before.
bool:tpad_on()
{
	return g_have_tpad && st_tpad_on() != 0;
}

/// What placing a kind takes from the pool.
kind_cost(kind)
{
	return (kind == ST_KIND_PAD && tpad_on()) ? 0 : g_kcost[kind];
}

/* ---- the ground ------------------------------------------------------------------------------------- */

floor_under(const Float:at[3], Float:out[3])
{
	new Float:from[3], Float:to[3];
	from[0] = at[0];
	from[1] = at[1];
	from[2] = at[2] + 32.0;
	to[0] = at[0];
	to[1] = at[1];
	to[2] = at[2] - 512.0;
	engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac < 1.0)
	{
		get_tr2(0, TR_vecEndPos, out);
		return;
	}
	out[0] = at[0];
	out[1] = at[1];
	out[2] = at[2];
}

/// A point of a footprint at org turned by yaw: along (its x) and across (its y).
foot_point(const Float:org[3], Float:yaw, Float:along, Float:across, Float:out[3])
{
	new Float:c = floatcos(yaw, degrees), Float:s = floatsin(yaw, degrees);
	out[0] = org[0] + c * along - s * across;
	out[1] = org[1] + s * along + c * across;
	out[2] = org[2];
}

/// Whether a standing body fits at a floor point (its feet there), clear of everything but skip.
bool:body_fits(const Float:feet[3], skip)
{
	new Float:p[3];
	p[0] = feet[0];
	p[1] = feet[1];
	p[2] = feet[2] + 37.0;
	engfunc(EngFunc_TraceHull, p, p, DONT_IGNORE_MONSTERS, HULL_HUMAN, skip, 0);
	return !get_tr2(0, TR_StartSolid) && !get_tr2(0, TR_AllSolid);
}

/// The ground's verdict on a footprint (St_PlaceGround): floor and slope under its corners and middle, room in it, and passages.
ground_check(id, kind, Float:org[3], Float:yaw)
{
	new Float:hx = g_khx[kind], Float:hy = g_khy[kind];
	new Float:low = 99999.0, Float:high = -99999.0, Float:least = 1.0;
	new bool:floor_ok = true;
	new Float:feet[5][3];
	for (new i = 0; i < 5; i++)
	{
		new Float:p[3];
		if (i == 4)
		{
			foot_point(org, yaw, 0.0, 0.0, p);
		}
		else
		{
			foot_point(org, yaw, (i & 1) ? hx : -hx, (i & 2) ? hy : -hy, p);
		}
		new Float:from[3], Float:to[3];
		from[0] = p[0];
		from[1] = p[1];
		from[2] = org[2] + 48.0;
		to[0] = p[0];
		to[1] = p[1];
		to[2] = org[2] - 64.0;
		engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, id, 0);
		new Float:frac;
		get_tr2(0, TR_flFraction, frac);
		if (frac >= 1.0 || get_tr2(0, TR_StartSolid))
		{
			floor_ok = false;
			break;
		}
		get_tr2(0, TR_vecEndPos, feet[i]);
		new Float:normal[3];
		get_tr2(0, TR_vecPlaneNormal, normal);
		least = floatmin(least, normal[2]);
		low = floatmin(low, feet[i][2]);
		high = floatmax(high, feet[i][2]);
	}
	new Float:mid[3];
	mid[0] = org[0];
	mid[1] = org[1];
	mid[2] = org[2] + 16.0;
	new contents = engfunc(EngFunc_PointContents, mid);
	if (contents == CONTENTS_WATER || contents == CONTENTS_SLIME || contents == CONTENTS_LAVA || contents == CONTENTS_SOLID)
	{
		floor_ok = false;
	}
	new bool:room = true;
	if (floor_ok)
	{
		org[2] = high;
		// room: a standing body's hull over its middle and, for a big one, inside each corner and between
		new Float:ix = floatmax(hx - 16.0, 0.0), Float:iy = floatmax(hy - 16.0, 0.0);
		for (new a = -1; a <= 1 && room; a++)
		{
			for (new b = -1; b <= 1 && room; b++)
			{
				if ((a != 0 && ix < 16.0) || (b != 0 && iy < 16.0))
				{
					continue;
				}
				new Float:p[3], Float:f[3];
				foot_point(org, yaw, ix * float(a), iy * float(b), p);
				floor_under(p, f);
				f[2] = floatmax(f[2], low);
				room = body_fits(f, id);
			}
		}
		if (room)
		{
			room = !overlaps(kind, org, yaw, -1, id);
		}
	}
	new bool:passage = false;
	if (floor_ok && room && !is_defence(kind))
	{
		passage = walls_off(kind, org, yaw);
	}
	new slope_least = floatround(floatcos(get_pcvar_float(g_cv_slope), degrees) * 1000.0);
	return St_PlaceGround(room, floor_ok, floatround(least * 1000.0), slope_least, floatround(high - low), 24, passage);
}

/// Whether a footprint would overlap a living player or another building (touching is allowed), slot skip aside.
/// The box of the lane in front of a Supply Depot at org, facing yaw: ahead 96 to 262, 208 each side (the artist's measures).
lane_box(const Float:org[3], Float:yaw, Float:mins[3], Float:maxs[3])
{
	new Float:mid[3], Float:ex, Float:ey;
	foot_point(org, yaw, 179.0, 0.0, mid);
	rot_box(83.0, 208.0, yaw, ex, ey);
	mins[0] = mid[0] - ex;
	mins[1] = mid[1] - ey;
	mins[2] = org[2] + 1.0;
	maxs[0] = mid[0] + ex;
	maxs[1] = mid[1] + ey;
	maxs[2] = org[2] + 100.0;
}

bool:overlaps(kind, const Float:org[3], Float:yaw, skip, placer = 0)
{
	new Float:ex, Float:ey;
	rot_box(g_khx[kind], g_khy[kind], yaw, ex, ey);
	new Float:mins[3], Float:maxs[3];
	mins[0] = org[0] - ex + 1.0;
	mins[1] = org[1] - ey + 1.0;
	mins[2] = org[2] + 1.0;
	maxs[0] = org[0] + ex - 1.0;
	maxs[1] = org[1] + ey - 1.0;
	maxs[2] = org[2] + g_khz[kind] - 1.0;
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || s == skip)
		{
			continue;
		}
		new Float:a[3], Float:b[3];
		pev(g_ent[s], pev_absmin, a);
		pev(g_ent[s], pev_absmax, b);
		if (a[0] < maxs[0] && b[0] > mins[0] && a[1] < maxs[1] && b[1] > mins[1] && a[2] < maxs[2] && b[2] > mins[2])
		{
			return true;
		}
	}
	// a Supply Depot's lorry lane stays free of buildings: the new one's own, and every standing one's
	new Float:lmins[3], Float:lmaxs[3];
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || s == skip)
		{
			continue;
		}
		new Float:a[3], Float:b[3];
		if (kind == ST_KIND_SUPPLYDEPOT)
		{
			lane_box(org, yaw, lmins, lmaxs);
			pev(g_ent[s], pev_absmin, a);
			pev(g_ent[s], pev_absmax, b);
			if (a[0] < lmaxs[0] && b[0] > lmins[0] && a[1] < lmaxs[1] && b[1] > lmins[1] && a[2] < lmaxs[2] && b[2] > lmins[2])
			{
				return true;
			}
		}
		if (g_kind[s] == ST_KIND_SUPPLYDEPOT)
		{
			new Float:at[3];
			pev(g_ent[s], pev_origin, at);
			lane_box(at, g_yaw[s], lmins, lmaxs);
			if (mins[0] < lmaxs[0] && maxs[0] > lmins[0] && mins[1] < lmaxs[1] && maxs[1] > lmins[1] && mins[2] < lmaxs[2] && maxs[2] > lmins[2])
			{
				return true;
			}
		}
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_alive(id) || (id == placer && kind == ST_KIND_PAD && !tpad_on()))
		{
			continue;   // the match mode lifts its engineer onto his pad
		}
		new Float:a[3], Float:b[3];
		pev(id, pev_absmin, a);
		pev(id, pev_absmax, b);
		if (a[0] < maxs[0] && b[0] > mins[0] && a[1] < maxs[1] && b[1] > mins[1] && a[2] < maxs[2] && b[2] > mins[2])
		{
			return true;
		}
	}
	return false;
}

/*
 * Whether a building there would shut a passage (Apollo RP's walls_off, made for any footprint): people could stand on both its
 * long sides but at neither end, or on both ends but at neither side.
 */
bool:walls_off(kind, const Float:org[3], Float:yaw)
{
	new bool:open[3][3];
	new Float:hx = g_khx[kind] + 24.0, Float:hy = g_khy[kind] + 24.0;
	for (new i = 0; i < 3; i++)
	{
		for (new k = 0; k < 3; k++)
		{
			if (i == 1 && k == 1)
			{
				continue;
			}
			new Float:p[3];
			foot_point(org, yaw, hx * float(i - 1), hy * float(k - 1), p);
			p[2] += 2.0;
			new Float:f[3];
			floor_under(p, f);
			open[i][k] = body_fits(f, 0);
		}
	}
	new bool:left = open[0][0] && open[0][1] && open[0][2];
	new bool:right = open[2][0] && open[2][1] && open[2][2];
	new bool:front = open[0][0] && open[1][0] && open[2][0];
	new bool:back = open[0][2] && open[1][2] && open[2][2];
	return (open[1][0] && open[1][2] && !left && !right) || (open[0][1] && open[2][1] && !front && !back);
}

/// Whether a door, a ladder, a button or a teleporter is beside a footprint (Apollo RP's near_what).
bool:fixture_near(kind, const Float:org[3])
{
	new const what[][] = { "func_door", "func_door_rotating", "func_button", "func_rot_button", "trigger_teleport", "func_ladder" };
	new cls[32], Float:at[3], ent = -1;
	at[0] = org[0];
	at[1] = org[1];
	at[2] = org[2] + 30.0;
	new Float:r = floatmax(g_khx[kind], g_khy[kind]) + 48.0;
	while ((ent = st_sphere_next(ent, at, r)) > 0)
	{
		if (!pev_valid(ent))
		{
			continue;
		}
		pev(ent, pev_classname, cls, charsmax(cls));
		for (new i = 0; i < sizeof what; i++)
		{
			if (equali(cls, what[i]))
			{
				return true;
			}
		}
	}
	return false;
}

/// The nearest spawn point (the map's and the core's) to a footprint's edge: units, -1 none near.
spawn_dist(kind, const Float:org[3])
{
	new const what[][] = { "info_player_deathmatch", "info_player_start", "info_player_team1", "info_player_team2" };
	new Float:r = floatmax(g_khx[kind], g_khy[kind]);
	new Float:best = -1.0;
	for (new i = 0; i < sizeof what; i++)
	{
		new ent = -1;
		while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", what[i])) > 0)
		{
			new Float:at[3];
			pev(ent, pev_origin, at);
			new Float:d = floatmax(get_distance_f(org, at) - r, 0.0);
			if (best < 0.0 || d < best)
			{
				best = d;
			}
		}
	}
	// sides 3 and 4: the base points of the map's spawn file, where the BSP has no spots of theirs (read once)
	if (St_Sides() > 2)
	{
		static Float:spots[ST_SIDES + 1][64][3], Float:yaws[64], spot_n[ST_SIDES + 1], bool:read;
		if (!read)
		{
			read = true;
			for (new s = 3; s <= St_Sides(); s++)
			{
				new cls[24];
				formatex(cls, charsmax(cls), "info_player_team%d", s);
				if (engfunc(EngFunc_FindEntityByString, -1, "classname", cls) <= 0)
				{
					spot_n[s] = st_side_spawns(s, spots[s], yaws, 64);
				}
			}
		}
		for (new s = 3; s <= St_Sides(); s++)
		{
			for (new i = 0; i < spot_n[s]; i++)
			{
				new Float:d = floatmax(get_distance_f(org, spots[s][i]) - r, 0.0);
				if (best < 0.0 || d < best)
				{
					best = d;
				}
			}
		}
	}
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		new side, skind, bool:ready, Float:at[3];
		if (!st_spawn_info(h, side, skind, ready, at))
		{
			continue;
		}
		new Float:d = floatmax(get_distance_f(org, at) - r, 0.0);
		if (best < 0.0 || d < best)
		{
			best = d;
		}
	}
	return best < 0.0 ? -1 : floatround(best);
}

/// The nearest resource node to a footprint's edge: units, -1 none.
node_dist(kind, const Float:org[3])
{
	new Float:r = floatmax(g_khx[kind], g_khy[kind]);
	new Float:best = -1.0;
	new n = st_node_count();
	for (new h = 1; h <= n; h++)
	{
		new Float:at[3], Float:rich, zone, home, name[4];
		if (!st_node_info(h, at, rich, zone, home, name, charsmax(name)))
		{
			continue;
		}
		new Float:d = floatmax(get_distance_f(org, at) - r, 0.0);
		if (best < 0.0 || d < best)
		{
			best = d;
		}
	}
	return best < 0.0 ? -1 : floatround(best);
}

/// The nearest building or frame of the other side (not its barricades; its truck counts): units, -1 none.
enemy_dist(side, const Float:org[3])
{
	new Float:best = -1.0;
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_side[s] == side || g_state[s] == ST_BSTATE_WRECK || St_KindBarricade(g_kind[s]))
		{
			continue;
		}
		new Float:at[3];
		pev(g_ent[s], pev_origin, at);
		new Float:d = get_distance_f(org, at);
		if (best < 0.0 || d < best)
		{
			best = d;
		}
	}
	// the enemy's command truck (M3: a vehicle, not a slot)
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		if (g_truck_veh[foe] && truck_standing(foe))
		{
			new Float:at[3];
			pev(g_truck_veh[foe], pev_origin, at);
			new Float:d = get_distance_f(org, at);
			if (best < 0.0 || d < best)
			{
				best = d;
			}
		}
	}
	return best < 0.0 ? -1 : floatround(best);
}

/// Whether the place is in the side's reach (St_InReach): its truck, its finished barracks, for a barricade its held zones.
bool:in_reach(side, kind, const Float:org[3])
{
	new truck = -1, bar = -1, zone = -1;
	new Float:truckr = get_pcvar_float(g_cv_rad_truck);
	new hq = truck_hq(side);
	if (hq)
	{
		new Float:at[3];
		pev(hq, pev_origin, at);
		truck = floatround(get_distance_f(org, at));
		new Float:bo[3], Float:by, Float:bb[4], Float:brad;
		if (st_base_info(side, bo, by, bb, brad) && brad > 0.0)
		{
			truckr = brad;
		}
	}
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_side[s] != side || g_kind[s] != ST_KIND_BARRACKS || g_state[s] != ST_BSTATE_DONE)
		{
			continue;
		}
		new Float:at[3];
		pev(g_ent[s], pev_origin, at);
		new d = floatround(get_distance_f(org, at));
		if (bar < 0 || d < bar)
		{
			bar = d;
		}
	}
	new bool:barricade = St_KindBarricade(kind), bool:ahead = kind == ST_KIND_BARRACKS && get_pcvar_num(g_cv_bar_zones) > 0;
	if (barricade || ahead)
	{
		new zn = st_zone_count();
		for (new z = 1; z <= zn; z++)
		{
			if (st_zone_owner(z) != side)
			{
				continue;
			}
			new name[4], Float:at[3], Float:radius, Float:height, base, start;
			st_zone_info(z, name, charsmax(name), at, radius, height, base, start);
			new d = floatround(get_distance_f(org, at));
			if (ahead && float(d) <= radius && St_ForwardZone(side, st_zone_owner(z), st_zone_taker(z)))
			{
				return true;   // st_barracks_zones: a barracks in a zone it holds, the front's respawn
			}
			if (zone < 0 || d < zone)
			{
				zone = d;
			}
		}
	}
	return St_InReach(truck, floatround(truckr), bar, get_pcvar_num(g_cv_rad_bar), barricade, zone, get_pcvar_num(g_cv_bar_reach));
}

/// The zone a point lies in (2D, the nearest centre where it lies in several), 0 none.
zone_of_point(const Float:org[3])
{
	new best = 0, Float:bestd = 0.0;
	new zn = st_zone_count();
	for (new z = 1; z <= zn; z++)
	{
		new name[4], Float:at[3], Float:radius, Float:height, base, start;
		st_zone_info(z, name, charsmax(name), at, radius, height, base, start);
		new Float:dx = org[0] - at[0], Float:dy = org[1] - at[1];
		new Float:d2 = dx * dx + dy * dy;
		if (d2 <= radius * radius && (!best || d2 < bestd))
		{
			best = z;
			bestd = d2;
		}
	}
	return best;
}

/// Who is taking a zone now, from its tsm_cap (st_zones, docs\BOT_OBJECTIVES.txt 2.5): 0 nobody.
zone_taker(z)
{
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "tsm_cap")) > 0)
	{
		if (pev(ent, pev_iuser1) == z)
		{
			new nm[12];
			pev(ent, pev_netname, nm, charsmax(nm));
			if (equal(nm, "st_zone"))
			{
				return (pev(ent, pev_iuser2) == 1) ? pev(ent, pev_iuser3) : 0;
			}
		}
	}
	return 0;
}

/// The node a refinery would go on near a point (the nearest within 192): its handle, 0 none; busy when a refinery or its wreck holds it.
node_at(const Float:org[3], &bool:busy)
{
	busy = false;
	new pick = 0, Float:best = 192.0;
	new n = st_node_count();
	for (new h = 1; h <= n; h++)
	{
		new Float:at[3], Float:rich, zone, home, name[4];
		if (!st_node_info(h, at, rich, zone, home, name, charsmax(name)))
		{
			continue;
		}
		new Float:d = get_distance_f(org, at);
		if (d <= best)
		{
			best = d;
			pick = h;
		}
	}
	if (!pick)
	{
		return 0;
	}
	new Float:nwreck = get_pcvar_float(g_cv_node_wreck), Float:now = get_gametime();
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_kind[s] != ST_KIND_REFINERY || g_node[s] != pick)
		{
			continue;
		}
		// a refinery's wreck frees its node st_node_wreck_time after it fell (it stays on for st_wreck_time)
		if (g_state[s] == ST_BSTATE_WRECK && now >= g_until[s] - get_pcvar_float(g_cv_wreck) + nwreck)
		{
			continue;
		}
		busy = true;
	}
	return pick;
}

bool:in_nobuild(kind, const Float:org[3])
{
	new Float:r = floatmax(g_khx[kind], g_khy[kind]);
	for (new i = 0; i < g_nb_n; i++)
	{
		if (org[0] + r > g_nb_min[i][0] && org[0] - r < g_nb_max[i][0] && org[1] + r > g_nb_min[i][1] && org[1] - r < g_nb_max[i][1]
			&& org[2] + g_khz[kind] > g_nb_min[i][2] && org[2] < g_nb_max[i][2])
		{
			return true;
		}
	}
	return false;
}

bool:on_wreck(kind, const Float:org[3], Float:yaw)
{
	new Float:ex, Float:ey;
	rot_box(g_khx[kind], g_khy[kind], yaw, ex, ey);
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_state[s] != ST_BSTATE_WRECK)
		{
			continue;
		}
		new Float:a[3], Float:b[3];
		pev(g_ent[s], pev_absmin, a);
		pev(g_ent[s], pev_absmax, b);
		if (a[0] < org[0] + ex && b[0] > org[0] - ex && a[1] < org[1] + ey && b[1] > org[1] - ey)
		{
			return true;
		}
	}
	return false;
}

/// How many of a kind a side has standing, frames included; frames (unbuilt building frames) and bars (barricades) beside.
side_counts(side, kind, &frames, &bars)
{
	new n = 0;
	frames = 0;
	bars = 0;
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_side[s] != side || g_state[s] == ST_BSTATE_WRECK)
		{
			continue;
		}
		if (g_kind[s] == kind)
		{
			n++;
		}
		if (St_KindBarricade(g_kind[s]))
		{
			bars++;
		}
		else if (g_state[s] == ST_BSTATE_FRAME || (g_state[s] == ST_BSTATE_RAZING && g_prev[s] == ST_BSTATE_FRAME))
		{
			frames++;
		}
	}
	return n;
}

bool:has_finished(side, kind)
{
	for (new s = 0; s < SB_MAX; s++)
	{
		if (g_ent[s] && g_side[s] == side && g_kind[s] == kind && g_state[s] == ST_BSTATE_DONE)
		{
			return true;
		}
	}
	return false;
}

/// Whether the pool can pay a placer's price now: the commander's st_pool_spend rules (only in play, never below st_respawn_reserve, never while the chair is empty).
bool:pool_can_pay(side, cost)
{
	if (cost <= 0)
	{
		return true;
	}
	if (st_phase() != ST_PHASE_PLAY || !st_commander_present(side))
	{
		return false;
	}
	new reserve = st_reserve_now();
	return St_CanSpend(st_pool_get(side), cost, true, reserve);
}

/*
 * Every rule of 3.3, 4.2, 6.2 and 12.3 for a player placing a kind at org (the floor) facing yaw, in the order the placer is told
 * them: ST_PLACE_OK or the first refusal. org is moved onto the floor (and onto the node for a refinery); node is the refinery's.
 */
place_check(id, kind, Float:org[3], Float:yaw, &node)
{
	new side = g_ai_side ? g_ai_side : st_side(id);   // the AI commander is no player: id 0
	node = 0;
	if (!truck_standing(side))
	{
		return ST_PLACE_NOTRUCK;
	}
	if (!is_defence(kind) && (g_ai_side ? !truck_hq(side) : !at_truck(id)))
	{
		return ST_PLACE_FAR;
	}
	if (get_gametime() < (g_ai_side ? g_ai_place_at[side] : g_place_at[id]))
	{
		return ST_PLACE_COOLDOWN;
	}
	new frames, bars;
	new count = side_counts(side, kind, frames, bars);
	if (kind == ST_KIND_SENTRY || kind == ST_KIND_PAD)
	{
		count = adopted_count(side, kind);
		new cap = (kind == ST_KIND_SENTRY) ? get_pcvar_num(g_cv_eng_turrets) : g_kcap[kind];
		new why0 = St_PlaceLimits(true, 0, 0, count, cap, 0, 0, true);
		if (why0 != ST_PLACE_OK)
		{
			return why0;
		}
	}
	new bool:needs = true;
	if (kind == ST_KIND_ARMORY || kind == ST_KIND_TOWER)
	{
		needs = has_finished(side, ST_KIND_BARRACKS);
	}
	else if (kind == ST_KIND_LAB)
	{
		needs = has_finished(side, ST_KIND_REFINERY);
	}
	else if (kind == ST_KIND_FACTORY)
	{
		needs = has_finished(side, ST_KIND_BARRACKS) && has_finished(side, ST_KIND_REFINERY);   // 5.1
	}
	else if (kind == ST_KIND_RADAR)
	{
		needs = has_finished(side, ST_KIND_LAB);
	}
	else if (kind == ST_KIND_DEPOT)
	{
		needs = has_finished(side, ST_KIND_FACTORY);
	}
	else if (kind == ST_KIND_HELIPAD)
	{
		needs = heli_offered() && has_finished(side, ST_KIND_FACTORY) && st_research_done(side, ST_RES_ROTOR);
	}
	else if (kind == ST_KIND_AATOWER)
	{
		needs = aa_offered() && has_finished(side, ST_KIND_BARRACKS) && st_research_done(side, ST_RES_ANTIAIR);
	}
	else if (kind == ST_KIND_ATGUN)
	{
		needs = at_offered() && has_finished(side, ST_KIND_BARRACKS);
	}
	else if (kind == ST_KIND_SUPPLYDEPOT)
	{
		needs = supply_offered() && st_research_done(side, ST_RES_LOGISTICS);
	}
	else if (kind == ST_KIND_SCRAPWALL)
	{
		needs = st_research_done(side, ST_RES_BARRICADES);   // Reinforced Barricades (7)
	}
	if (kind == ST_KIND_AATOWER)
	{
		g_kcap[kind] = get_pcvar_num(g_cv_aa_max);
	}
	else if (kind == ST_KIND_ATGUN)
	{
		g_kcap[kind] = get_pcvar_num(g_cv_at_max);
	}
	new why = St_PlaceLimits(St_KindBarricade(kind), frames, get_pcvar_num(g_cv_frames_max), count, g_kcap[kind], bars, get_pcvar_num(g_cv_bar_max), needs);
	if (why != ST_PLACE_OK)
	{
		return why;
	}
	if (kind == ST_KIND_REFINERY)
	{
		new bool:busy;
		node = node_at(org, busy);
		new zone = 0, owner = 0, taker = 0, defenders = 0;
		if (node && !busy)
		{
			new Float:at[3], Float:rich, home, name[4];
			st_node_info(node, at, rich, zone, home, name, charsmax(name));
			floor_under(at, org);
			if (zone > 0)
			{
				owner = max(st_zone_owner(zone), 0);
				taker = zone_taker(zone);
				defenders = st_zone_defenders(zone);
			}
		}
		why = St_PlaceRefinery((node && !busy) ? node : 0, side, zone, owner, taker, defenders);
		if (why != ST_PLACE_OK)
		{
			return why;
		}
	}
	why = ground_check(id, kind, org, yaw);
	if (why != ST_PLACE_OK)
	{
		return why;
	}
	// the Engineer's sentry goes anywhere there is room for it (owner, 2026-12-22), and so does a teleporter: no build area, enemy zone, enemy or node gap
	// and no nobuild volume; the spawn points stay clear of it as of everything else
	new bool:freely = (kind == ST_KIND_SENTRY || (kind == ST_KIND_PAD && tpad_on()));
	new nodegap = (kind == ST_KIND_REFINERY) ? 0 : get_pcvar_num(g_cv_node_gap);
	why = St_PlaceNear(spawn_dist(kind, org), get_pcvar_num(g_cv_spawn_gap), (kind == ST_KIND_REFINERY || freely) ? -1 : node_dist(kind, org), nodegap,
		freely ? -1 : enemy_dist(side, org), get_pcvar_num(g_cv_enemy_gap), fixture_near(kind, org));
	if (why != ST_PLACE_OK)
	{
		return why;
	}
	if (kind != ST_KIND_REFINERY && !freely)
	{
		if (kind != ST_KIND_PAD && !in_reach(side, kind, org))
		{
			return ST_PLACE_REACH;
		}
		new z = zone_of_point(org);
		if (z && St_IsFoe(side, st_zone_owner(z)))
		{
			return ST_PLACE_ENEMYZONE;
		}
	}
	if (!freely && in_nobuild(kind, org))
	{
		return ST_PLACE_NOBUILD;
	}
	if (on_wreck(kind, org, yaw))
	{
		return ST_PLACE_WRECK;
	}
	if (!pool_can_pay(side, kind_cost(kind)))
	{
		return ST_PLACE_CREDITS;
	}
	return ST_PLACE_OK;
}

/* ---- the ghost ------------------------------------------------------------------------------------- */

/// Where the ghost of a kind stands for a player: his aim, on the floor, pulled back from a wall; the yaw his turn and the kind say.
ghost_spot(id, kind, Float:org[3], &Float:yaw)
{
	if (kind == ST_KIND_SENTRY || kind == ST_KIND_PAD)
	{
		// the turret 64 ahead on his level, facing his way; a teleporter 72 ahead (its 64 by 64 plate clear of him on the diagonal too),
		// square to the map; the match mode's pad under his feet
		new Float:p[3], Float:ang[3];
		pev(id, pev_origin, p);
		pev(id, pev_v_angle, ang);
		yaw = (kind == ST_KIND_SENTRY) ? ang[1] + float(g_gturn[id]) : 0.0;
		new Float:ahead = (kind == ST_KIND_SENTRY) ? 64.0 : (tpad_on() ? 72.0 : 0.0);
		p[0] += floatcos(ang[1], degrees) * ahead;
		p[1] += floatsin(ang[1], degrees) * ahead;
		floor_under(p, org);
		return;
	}
	if (g_rts[id])
	{
		// the top-down view: on the floor under his cursor, facing the camera (a barricade across it), his turns added
		floor_under(g_rts_at[id], org);
		new turn = floatround(g_rts_yaw[id]) + g_gturn[id];
		yaw = float(St_SnapYaw(St_KindBarricade(kind) ? turn + 90 : turn + 180, 15));
		return;
	}
	new Float:eye[3], Float:dir[3], Float:end[3];
	eye_ray(id, eye, dir);
	new Float:range = get_pcvar_float(g_cv_place_range);
	for (new k = 0; k < 3; k++)
	{
		end[k] = eye[k] + dir[k] * range;
	}
	engfunc(EngFunc_TraceLine, eye, end, IGNORE_MONSTERS, id, 0);
	new Float:hit[3], Float:normal[3], Float:frac;
	get_tr2(0, TR_vecEndPos, hit);
	get_tr2(0, TR_vecPlaneNormal, normal);
	get_tr2(0, TR_flFraction, frac);
	new Float:flat = floatsqroot(dir[0] * dir[0] + dir[1] * dir[1]);
	if (frac < 1.0 && normal[2] < 0.7 && flat > 0.01)
	{
		new Float:back = floatmax(g_khx[kind], g_khy[kind]) + 8.0;
		hit[0] -= dir[0] / flat * back;
		hit[1] -= dir[1] / flat * back;
	}
	floor_under(hit, org);
	new Float:ang[3];
	pev(id, pev_v_angle, ang);
	if (St_KindBarricade(kind))
	{
		// across his sight, snapped to 15 degrees (6.2)
		yaw = float(St_SnapYaw(floatround(ang[1]) + 90 + g_gturn[id], 15));
	}
	else
	{
		// its front looks at him
		yaw = float(St_SnapYaw(floatround(ang[1]) + 180 + g_gturn[id], 15));
	}
}

ghost_on(id, kind)
{
	if (!g_ghost[id] || !pev_valid(g_ghost[id]))
	{
		new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
		if (ent <= 0)
		{
			return;
		}
		set_pev(ent, pev_classname, "st_ghost");
		set_pev(ent, pev_movetype, SB_MT_NONE);
		set_pev(ent, pev_solid, SB_SOLID_NOT);
		set_pev(ent, pev_rendermode, SB_RENDER_TEXTURE);   // as a frame (look)
		set_pev(ent, pev_renderamt, 130.0);
		set_pev(ent, pev_renderfx, SB_FX_SHELL);
		set_pev(ent, pev_owner, id);
		g_ghost[id] = ent;
	}
	new model[64];
	kind_model(kind, st_side(id), model, charsmax(model));
	engfunc(EngFunc_SetModel, g_ghost[id], model);
	set_pev(g_ghost[id], pev_scale, g_kmscale[kind]);
	g_gkind[id] = kind;
	g_gturn[id] = 0;
	g_ghold[id] = false;
	if (!g_fw_pack)
	{
		g_fw_pack = register_forward(FM_AddToFullPack, "fw_pack", 0);
	}
	ghost_move(id);
}

ghost_off(id)
{
	if (g_ghost[id] && pev_valid(g_ghost[id]))
	{
		engfunc(EngFunc_RemoveEntity, g_ghost[id]);
	}
	g_ghost[id] = 0;
	g_gkind[id] = 0;
	g_gclick[id] = false;
	g_ghold[id] = false;
	if (g_fw_pack)
	{
		for (new p = 1; p < SB_SLOTS; p++)
		{
			if (g_ghost[p])
			{
				return;
			}
		}
		unregister_forward(FM_AddToFullPack, g_fw_pack, 0);
		g_fw_pack = 0;
	}
}

/// The ghost follows its placer's aim, green where it may stand, red where not, and says why.
ghost_move(id)
{
	new ent = g_ghost[id];
	if (!ent || !pev_valid(ent))
	{
		return;
	}
	new kind = g_gkind[id];
	new Float:org[3], Float:yaw;
	ghost_spot(id, kind, org, yaw);
	new node;
	new why = place_check(id, kind, org, yaw, node);
	if (why == ST_PLACE_COOLDOWN)
	{
		why = ST_PLACE_OK;   // a moment's wait is no reason to paint it red
	}
	g_gwhy[id] = why;
	g_gnode[id] = node;
	g_gorg[id] = org;
	g_gyaw[id] = yaw;
	new Float:ang[3];
	ang[1] = yaw;
	set_pev(ent, pev_angles, ang);
	engfunc(EngFunc_SetOrigin, ent, org);
	new Float:tint[3];
	tint[0] = (why == ST_PLACE_OK) ? 0.0 : 255.0;
	tint[1] = (why == ST_PLACE_OK) ? 255.0 : 30.0;
	tint[2] = (why == ST_PLACE_OK) ? 60.0 : 30.0;
	set_pev(ent, pev_rendercolor, tint);
}

/// The kind whose kit he has in his hands (reTS's weapons 50, the sentry kit, and 53, the teleporter), 0 none: by its view model, which a
/// vehicle's seat, a Mech and death take away.
kit_held(id)
{
	new view[40];
	pev(id, pev_viewmodel2, view, charsmax(view));
	return equal(view, SB_KIT_VIEW) ? ST_KIND_SENTRY : (equal(view, SB_TPAD_VIEW) ? ST_KIND_PAD : 0);
}

/// A kind's kit can be taken in his hands: reTS has the weapon, he is on foot and has a kit. How many kits, 0 when it cannot.
kit_weapon(id, kind)
{
	if (g_rts[id] || !is_user_alive(id) || is_user_bot(id))
	{
		return 0;
	}
	if (kind == ST_KIND_PAD)
	{
		return (tpad_on() && get_cvar_num("h9_teleporter")) ? st_tpad_kits(id) : 0;
	}
	return (kind == ST_KIND_SENTRY && g_have_sentry && cvar_exists("h9_sentrykit")) ? st_sentry_kits(id) : 0;
}

/// Tells reTS his count of a kind's kit: how "select" (into his hands) or "place" (one has left them).
kit_tell(id, kind, const how[])
{
	server_cmd("%s %d %d %s", kind == ST_KIND_PAD ? "h9_teleporter_set" : "h9_sentrykit_set", id, kit_weapon(id, kind), how);
}

/// While he holds a kit its ghost is out (green where the turret or pad may stand), and gone when he puts the weapon away.
kit_hold_tick()
{
	for (new id = 1; id <= g_maxplayers && id < SB_SLOTS; id++)
	{
		if (!is_user_alive(id) || is_user_bot(id))
		{
			continue;
		}
		new held = g_rts[id] ? 0 : kit_held(id);
		if (g_ghold[id] && held != g_gkind[id])
		{
			ghost_off(id);
		}
		else if (held && !g_ghost[id] && get_gametime() >= g_hold_at[id] && kit_weapon(id, held) > 0 && may_place(id, held))
		{
			ghost_on(id, held);
			place_start(id);
			g_ghold[id] = (g_ghost[id] != 0);
		}
	}
}

ghosts_tick()
{
	kit_hold_tick();
	new bool:say = (g_ticks % 4 == 0);
	for (new id = 1; id < SB_SLOTS; id++)
	{
		if (!g_ghost[id])
		{
			continue;
		}
		if (!is_user_alive(id) || !may_place(id, g_gkind[id]))
		{
			ghost_off(id);
			continue;
		}
		ghost_move(id);
		if (g_gkind[id] == ST_KIND_RADAR)
		{
			radar_ring(id);
		}
		if (say && !g_rts[id])   // the top-down view shows the verdict itself
		{
			new text[96];
			if (g_gclick[id] && g_gwhy[id] == ST_PLACE_OK)
			{
				new price[16];
				price_text(id, g_gkind[id], price, charsmax(price));
				formatex(text, charsmax(text), "%s (%s)  Click: place  R: turn%s", g_kname[g_gkind[id]], price, g_ghold[id] ? "" : "  E: put away");
			}
			else
			{
				new price[16];
				price_text(id, g_gkind[id], price, charsmax(price));
				formatex(text, charsmax(text), "%s (%s): %s", g_kname[g_gkind[id]], price, g_reason[g_gwhy[id]]);
			}
			new bool:ok = (g_gwhy[id] == ST_PLACE_OK);
			if (st_notify_progress(id, ST_LIVE_PLACE, ST_NK_BUILDING, ok ? (ST_NL_INFO | ST_NF_GOOD) : ST_NL_WARN, -1, 0.6, "%s", text))
			{
				// the live line under the crosshair (STRATEGY.txt 15.10)
			}
			else if (h9vgui_supported(id))
			{
				h9vgui_notice(id, "stb.place", H9V_NOTICE_BANNER, text, 0.6, 0.1, ok ? 80 : 255, ok ? 255 : 80, 80, -1.0, 0.62);
			}
			else
			{
				set_hudmessage(ok ? 80 : 255, ok ? 255 : 80, 80, -1.0, 0.62, 0, 0.0, 0.6, 0.05, 0.1, 4);
				show_hudmessage(id, "%s", text);
			}
		}
	}
}

/// A ghost is drawn for its placer alone.
public fw_pack(es, e, ent, host, hostflags, player, pset)
{
	if (player || ent <= g_maxplayers || !pev_valid(ent))
	{
		return FMRES_IGNORED;
	}
	new owner = pev(ent, pev_owner);
	if (owner >= 1 && owner < SB_SLOTS && g_ghost[owner] == ent && host != owner)
	{
		forward_return(FMV_CELL, 0);
		return FMRES_SUPERCEDE;
	}
	return FMRES_IGNORED;
}

/// The placer confirms: every rule again, the pool pays, the frame stands. ST_PLACE_OK when it stands, else why not.
place_now(id)
{
	new kind = g_gkind[id];
	if (!kind || !may_place(id, kind))
	{
		return ST_PLACE_NOTRUCK;
	}
	ghost_move(id);
	new Float:org[3], Float:yaw = g_gyaw[id];
	org = g_gorg[id];
	new node;
	new why = place_check(id, kind, org, yaw, node);
	if (why != ST_PLACE_OK)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Cannot place", "", "%s", g_reason[why]);
		return why;
	}
	new side = st_side(id);
	new cost = kind_cost(kind);
	if (kind == ST_KIND_SENTRY || kind == ST_KIND_PAD)
	{
		place_matchmode(id, kind, side, cost, org, yaw);
		return ST_PLACE_OK;
	}
	if (cost > 0)
	{
		new bool:paid;
		if (st_is_commander(id))
		{
			paid = st_pool_spend(id, cost) != 0;
		}
		else
		{
			// an engineer's defence, from the same pool on the same terms (pool_can_pay); the core's st_pool_spend is the commander's alone
			paid = pool_can_pay(side, cost);
			if (paid)
			{
				st_pool_add(side, -cost);
			}
		}
		if (!paid)
		{
			st_notify(id, ST_NK_CREDITS, ST_NL_WARN | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Not enough credits", "", "%s", g_reason[ST_PLACE_CREDITS]);
			return ST_PLACE_CREDITS;
		}
	}
	new s = make(kind, side, org, yaw, false, cost, node, true);
	if (s < 0)
	{
		st_pool_add(side, cost);
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Cannot place", "", "No more buildings can stand on this map.");
		return ST_PLACE_CAP;
	}
	g_place_at[id] = get_gametime() + get_pcvar_float(g_cv_place_cd);
	emit_sound(g_ent[s], CHAN_AUTO, SB_SND_PLACE, VOL_NORM, ATTN_NORM, 0, PITCH_NORM);
	new name[32];
	get_user_name(id, name, charsmax(name));
	st_notify(ST_TO_SIDE(side), ST_NK_BUILDING, ST_NL_INFO, side, "Frame placed", "", "%s placed a %s (%d credits). Build it up with your build tool (or hold E on it).", name, g_kname[kind], cost);
	return ST_PLACE_OK;
}

/* ---- razing (3.4) -------------------------------------------------------------------------------------- */

raze_start(id, s)
{
	if (!st_is_commander(id) || !at_truck(id) || s < 0 || !g_ent[s] || g_side[s] != st_side(id) || g_kind[s] == ST_KIND_TRUCK
		|| g_state[s] == ST_BSTATE_WRECK)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Cannot raze", "", "Only your side's commander, at his truck, razes his side's buildings.");
		return;
	}
	if (g_state[s] == ST_BSTATE_RAZING)
	{
		g_state[s] = g_prev[s];
		look(s);
		st_notify(ST_TO_SIDE(g_side[s]), ST_NK_BUILDING, ST_NL_INFO, g_side[s], "Raze cancelled", "", "The commander kept the %s.", g_kname[g_kind[s]]);
		return;
	}
	if (St_KindBarricade(g_kind[s]))
	{
		new back = St_RazeRefund(g_cost[s], true, true, 0, 0, pct(g_cv_raze_refund), pct(g_cv_raze_frame), pct(g_cv_raze_hurt));
		if (back > 0)
		{
			st_pool_add(g_side[s], back);
		}
		st_notify(id, ST_NK_CREDITS, ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Razed", "", "%s razed: %d credits back.", g_kname[g_kind[s]], back);
		drop(s);
		return;
	}
	raze_begin(s);
}

/// The countdown to a building's end begins, and its side is told.
raze_begin(s)
{
	g_prev[s] = g_state[s];
	g_state[s] = ST_BSTATE_RAZING;
	g_until[s] = get_gametime() + floatmax(get_pcvar_float(g_cv_raze_time), 0.1);
	look(s);
	st_notify(ST_TO_SIDE(g_side[s]), ST_NK_BUILDING, ST_NL_WARN, g_side[s], "Razing", "", "The commander is razing the %s (%.0f s; .raze on it again keeps it).", g_kname[g_kind[s]], get_pcvar_float(g_cv_raze_time));
}

/// The raze's time is up: the building goes without a blast, and gives back what St_RazeRefund says.
raze_end(s)
{
	new bool:finished = (g_prev[s] == ST_BSTATE_DONE);
	new back = St_RazeRefund(g_cost[s], false, finished, floatround(g_hp[s]), floatround(g_maxhp[s]), pct(g_cv_raze_refund),
		pct(g_cv_raze_frame), pct(g_cv_raze_hurt));
	unreport(s);
	if (back > 0)
	{
		st_pool_add(g_side[s], back);
	}
	st_notify(ST_TO_SIDE(g_side[s]), ST_NK_CREDITS, ST_NL_INFO, g_side[s], "Razed", "", "The %s is razed: %d credits back.", g_kname[g_kind[s]], back);
	drop(s);   // a razed refinery's node is free at once
}

/* ---- the match mode's own pieces (the Engineer's kit) --------------------------------------------------------- */

/*
 * The Engineer's sentry turret and transporter pad. The SENTRY is st_sentry's (a copy of the match mode's turret under Strategy's
 * rules: the Engineer's kits, E to repair, pick up or scrap): st_sentry_place stands one of his kits where the ghost stood. The PAD is
 * ts_matchmode's (.transporter: tpad_*, its pairs and teleporting), not copied: st_build calls its own console command (callfunc
 * cmd_transporter_console), which stands it with every check of its, with its per-Engineer count (tsm_transporter_per_engineer)
 * lifted for the call alone (SB_MM_LIFT), as Strategy's own pad cap holds instead. With st_tpad (the teleporter kit) st_tpad_place
 * lays one of the player's kits where the ghost lay, and he paid at the Armory. Either way st_build only charges the pool, keeps
 * st_eng_turret_max and the pad cap, and registers them with the core (ST_BLD_SENTRY, ST_BLD_PAD) so the radar shows them.
 */
place_matchmode(id, kind, side, cost, const Float:org[3], Float:yaw)
{
	if (kind == ST_KIND_SENTRY)
	{
		new sent = g_have_sentry ? st_sentry_place(id, side, org, yaw, cost) : 0;
		if (!g_have_sentry)
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Cannot place", "", "This server has no sentry plugin (st_sentry).");
		}
		if (sent)
		{
			adopt(id, kind, side, cost, sent);
		}
		return;
	}
	if (tpad_on())
	{
		new pad = st_tpad_place(id, side, org);
		if (pad)
		{
			adopt(id, kind, side, cost, pad);
		}
		return;
	}
	// the match mode's own console command (.transporter's every check), and the new pad found as the one of its classname and side that
	// was not there before
	new cls[16];
	copy(cls, charsmax(cls), "transporter");
	new had[SB_ADOPT_MAX], nhad = 0, e = -1;
	while ((e = engfunc(EngFunc_FindEntityByString, e, "classname", cls)) > 0 && nhad < SB_ADOPT_MAX)
	{
		had[nhad++] = e;
	}
	if (callfunc_begin("cmd_transporter_console", "ts_matchmode.amxx") != 1)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Cannot place", "", "This server's match mode cannot place it.");
		return;
	}
	callfunc_push_int(id);
	new pc = get_cvar_pointer("tsm_transporter_per_engineer");
	new was = pc ? get_pcvar_num(pc) : 0;
	if (pc && was < SB_MM_LIFT)
	{
		set_pcvar_num(pc, SB_MM_LIFT);
	}
	callfunc_end();
	if (pc && was < SB_MM_LIFT)
	{
		set_pcvar_num(pc, was);
	}
	new ent = 0;
	e = -1;
	while (!ent && (e = engfunc(EngFunc_FindEntityByString, e, "classname", cls)) > 0)
	{
		if (pev(e, pev_team) != side || slot_of(e) >= 0)
		{
			continue;   // the other side's, or an MG Tower of st_build's own
		}
		new bool:old = false;
		for (new i = 0; i < nhad && !old; i++)
		{
			old = (had[i] == e);
		}
		if (!old)
		{
			ent = e;
		}
	}
	if (!ent)
	{
		return;   // the match mode refused it, and said why
	}
	adopt(id, kind, side, cost, ent);
}

/// A sentry or pad that stands: the pool pays for it, and the core's building table has it (the radar, the bots).
adopt(id, kind, side, cost, ent)
{
	if (cost > 0)
	{
		if (st_is_commander(id))
		{
			st_pool_spend(id, cost);
		}
		else
		{
			st_pool_add(side, -cost);
		}
	}
	g_place_at[id] = get_gametime() + get_pcvar_float(g_cv_place_cd);
	for (new a = 0; a < SB_ADOPT_MAX; a++)
	{
		if (!g_ad_ent[a])
		{
			g_ad_ent[a] = ent;
			g_ad_kind[a] = kind;
			g_ad_side[a] = side;
			g_ad_handle[a] = st_building_register(side, ent, g_kbld[kind], cost);
			if (g_ad_handle[a])
			{
				st_building_ready(g_ad_handle[a], true);
			}
			break;
		}
	}
}

/// A side's match-mode pieces of a kind standing.
adopted_count(side, kind)
{
	new n = 0;
	for (new a = 0; a < SB_ADOPT_MAX; a++)
	{
		if (g_ad_ent[a] && g_ad_side[a] == side && g_ad_kind[a] == kind)
		{
			n++;
		}
	}
	return n;
}

/// Once a second: a piece the match mode has taken away (destroyed: it stops taking damage; packed up; cleared) is reported gone.
adopted_tick()
{
	new cls[16];
	for (new a = 0; a < SB_ADOPT_MAX; a++)
	{
		new ent = g_ad_ent[a];
		if (!ent)
		{
			continue;
		}
		new bool:gone = !pev_valid(ent);
		if (!gone)
		{
			pev(ent, pev_classname, cls, charsmax(cls));
			gone = !equal(cls, g_ad_kind[a] == ST_KIND_SENTRY ? "turret" : "transporter") || pev(ent, pev_team) != g_ad_side[a]
				|| pev(ent, pev_takedamage) == 0;
		}
		if (gone)
		{
			adopted_drop(a);
		}
	}
}

adopted_drop(a)
{
	if (g_ad_handle[a])
	{
		st_building_report(g_ad_handle[a], false);
	}
	g_ad_ent[a] = 0;
	g_ad_handle[a] = 0;
}

public cmd_kit_turret(id)
{
	return kit_command(id, ST_KIND_SENTRY);
}

public cmd_kit_pad(id)
{
	return kit_command(id, ST_KIND_PAD);
}

/// .turret / .transporter (.teleporter) on a Strategy map: the kit in his hands, or its ghost alone; elsewhere the match mode's own, untouched.
kit_command(id, kind)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (kind == ST_KIND_PAD && tpad_on() && st_tpad_kits(id) <= 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "No teleporter", "", "You carry no teleporter: take one at an Armory (E on it).");
		return PLUGIN_HANDLED;
	}
	if (!may_place(id, kind))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Engineers only", "", "An Engineer places the defences, from the construction kit (.build).");
		return PLUGIN_HANDLED;
	}
	if (!kit_take(id, kind))
	{
		ghost_on(id, kind);
		place_start(id);
	}
	return PLUGIN_HANDLED;
}

/// A kind's kit into his hands, whose ghost then follows him (kit_hold_tick). False when there is no such weapon, or he has none.
bool:kit_take(id, kind)
{
	if (kit_weapon(id, kind) <= 0)
	{
		return false;
	}
	kit_tell(id, kind, "select");
	return true;
}

/* ---- research (7) ---------------------------------------------------------------------------------------- */

/// Whether a side has a finished Research Lab standing (not being razed): research runs only then, and pauses without one.
bool:lab_ready(side)
{
	for (new s = 0; s < SB_MAX; s++)
	{
		if (g_ent[s] && g_side[s] == side && g_kind[s] == ST_KIND_LAB && g_state[s] == ST_BSTATE_DONE)
		{
			return true;
		}
	}
	return false;
}

research_tick()
{
	for (new side = 1; side <= St_Sides(); side++)
	{
		new item = g_res_item[side];
		if (!item || !lab_ready(side))
		{
			continue;
		}
		g_res_work[side] += 100 * SB_TICK_MS;   // one lab's work: an ordinary builder's speed (100%) for the tick
		if (g_res_work[side] < g_res_full[side])
		{
			continue;
		}
		g_res_item[side] = 0;
		st_research_set(side, item, true);
		st_notify(ST_TO_SIDE(side), ST_NK_RESEARCH, ST_NF_GOOD, side, "Research done", "", "Research finished: %s.", g_res_name[item]);
	}
}

/// Reinforced Barricades makes every barricade of the side stronger, those standing too (6.1).
public st_research_changed(side, item, bool:done)
{
	if (!active() || !done || item != ST_RES_BARRICADES || !St_IsSide(side))
	{
		return;
	}
	new Float:more = get_pcvar_float(g_cv_bar_res_hp);
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s] || g_side[s] != side || !St_KindBarricade(g_kind[s]) || g_state[s] == ST_BSTATE_WRECK)
		{
			continue;
		}
		new Float:base = float(g_khp[g_kind[s]]);
		if (g_maxhp[s] > base + 1.0)
		{
			continue;   // made after the research: it has it already
		}
		g_maxhp[s] = base * (1.0 + more);
		g_hp[s] += base * more;
		set_pev(g_ent[s], pev_max_health, g_maxhp[s]);
		set_pev(g_ent[s], pev_health, g_hp[s]);
	}
}

public cmd_research(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	// the Strategy window's Research tab where the game draws it (st_menu, docs\STRATEGY.txt 15.8), else the menu
	if (!(st_is_commander(id) && st_menu_live() && st_menu_open(id, ST_TAB_RESEARCH)))
	{
		research_menu(id);
	}
	return PLUGIN_HANDLED;
}

/// The commander's research menu: the first seven items not done, their cost and time, under way or what they need; and cancelling.
research_menu(id)
{
	// st-window: fallback -- a non-commander's research list (the window's Research tab is the commander's); the commander's .research opens the tab (cmd_research)
	new side = st_side(id);
	if (!st_is_commander(id) || !at_truck(id))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Commander only", "", "Only the commander starts research, at his command truck.");
		return;
	}
	new bool:lab = lab_ready(side);
	new text[640], len = 0, keys = (1 << 9), key = 1;
	len += formatex(text[len], charsmax(text) - len, "\yResearch -- %d credits^n", st_pool_get(side));
	if (!lab)
	{
		len += formatex(text[len], charsmax(text) - len, "\dBuild a Research Lab first.^n");
	}
	len += formatex(text[len], charsmax(text) - len, "^n");
	for (new k = 0; k < 10; k++)
	{
		g_res_keys[id][k] = 0;
	}
	for (new item = 1; item <= SB_RES_ITEMS && key <= 7; item++)
	{
		new need = res_need(item);
		if (need < 0 || st_research_done(side, item))
		{
			continue;   // seven rows: what is done makes room for what is next
		}
		g_res_keys[id][key] = item;
		new state_text[40];
		new bool:may = false;
		if (g_res_item[side] == item)
		{
			formatex(state_text, charsmax(state_text), "%d%%%s", St_CapPercent(g_res_work[side], g_res_full[side]), lab ? "" : ", paused");
		}
		else if (need > 0 && !st_research_done(side, need))
		{
			formatex(state_text, charsmax(state_text), "needs %s", g_res_name[need]);
		}
		else
		{
			formatex(state_text, charsmax(state_text), "%d cr, %d s", g_res_cost[item], g_res_time[item]);
			may = lab && !g_res_item[side];
		}
		len += formatex(text[len], charsmax(text) - len, "%s%d. %s  %s^n", may ? "\w" : "\d", key, g_res_name[item], state_text);
		if (may)
		{
			keys |= (1 << (key - 1));
		}
		key++;
	}
	if (g_res_item[side])
	{
		g_res_keys[id][8] = -1;
		len += formatex(text[len], charsmax(text) - len, "^n\w8. Cancel %s^n", g_res_name[g_res_item[side]]);
		keys |= (1 << 7);
	}
	len += formatex(text[len], charsmax(text) - len, "^n\w0. Close");
	h9vgui_show_menu(id, keys, text, -1, "ST Research", "stb.research", "Research");
}

public menu_research(id, item)
{
	if (!active() || item == 9)
	{
		return PLUGIN_HANDLED;
	}
	new side = st_side(id);
	new what = g_res_keys[id][item + 1];
	if (!st_is_commander(id) || !at_truck(id) || !St_IsSide(side))
	{
		return PLUGIN_HANDLED;
	}
	if (what == -1)
	{
		research_cancel(id, side);
		return PLUGIN_HANDLED;
	}
	if (research_start(id, side, what) == ST_PLACE_CREDITS)
	{
		st_notify(id, ST_NK_CREDITS, ST_NL_WARN | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Not enough credits", "", "%s", g_reason[ST_PLACE_CREDITS]);
	}
	return PLUGIN_HANDLED;
}

/// The commander stops his side's research (the menu's 8, the window's Cancel): part of the price back. The credits back, -1 for none under way.
research_cancel(id, side)
{
	new cur = g_res_item[side];
	if (!cur || !st_is_commander(id))
	{
		return -1;
	}
	new back = St_ResearchRefund(g_res_paid[side], g_res_work[side], g_res_full[side], pct(g_cv_res_refund), pct(g_cv_res_partial));
	g_res_item[side] = 0;
	if (back > 0)
	{
		st_pool_add(side, back);
	}
	st_notify(ST_TO_SIDE(side), ST_NK_RESEARCH, ST_NL_INFO, side, "Research cancelled", "", "The commander cancelled %s: %d credits back.", g_res_name[cur], back);
	return back;
}

/// What an item needs first: 0 nothing, -1 not offered here (its st_tech_ cvar 0, or its plugin not loaded).
res_need(item)
{
	if (item == ST_RES_ANTIAIR && res_need(9) < 0 && res_need(10) < 0)
	{
		return -1;   // no helicopter to shoot at
	}
	if (g_res_cvar[item][0] && (!cvar_exists(g_res_cvar[item]) || get_cvar_num(g_res_cvar[item]) == 0))
	{
		return -1;
	}
	return g_res_need[item];
}

/// The commander starts research item what: ST_PLACE_OK, ST_PLACE_CREDITS when the pool cannot pay, ST_PLACE_NEEDS for anything else
/// (another under way, no Lab, done, its need not done, not in this milestone).
research_start(id, side, what)
{
	if (what < 1 || what > SB_RES_ITEMS || g_res_item[side] || !lab_ready(side) || st_research_done(side, what)
		|| (res_need(what) > 0 && !st_research_done(side, res_need(what))) || res_need(what) < 0)
	{
		return ST_PLACE_NEEDS;
	}
	if (!(id ? st_pool_spend(id, g_res_cost[what]) : st_ai_spend(side, g_res_cost[what])))   // 0: the AI commander
	{
		return ST_PLACE_CREDITS;
	}
	g_res_item[side] = what;
	g_res_work[side] = 0;
	g_res_full[side] = St_BuildFull(g_res_time[what]);
	g_res_paid[side] = g_res_cost[what];
	st_notify(ST_TO_SIDE(side), ST_NK_RESEARCH, ST_NL_INFO, side, "Research started", "", "Research started: %s (%d s).", g_res_name[what], g_res_time[what]);
	return ST_PLACE_OK;
}

/* ---- demolition charges (the Breacher's gadget) ---------------------------------------------------------- */

public fw_spawn(id)
{
	if (id >= 1 && id < SB_SLOTS)
	{
		g_demo_used[id] = 0;   // a new life carries its kit's charges again
	}
}

public cmd_demo(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	demo_plant(id);
	return PLUGIN_HANDLED;
}

/// A demolition charge on the enemy building (or frame, or barricade) a player aims at within st_eng_range, from his kit's.
demo_plant(id)
{
	if (!is_user_alive(id) || st_phase() != ST_PHASE_PLAY)
	{
		return;
	}
	new amount = 0;
	if (st_kit_gadget(id, amount) != ST_GADGET_DEMO || amount <= 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No charges", "", "Your kit carries no demolition charges.");
		return;
	}
	if (g_demo_used[id] >= amount)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No charges", "", "You have no demolition charge left.");
		return;
	}
	new side = st_side(id);
	new s = aim_slot(id, get_pcvar_float(g_cv_eng_range), 0);
	if (s < 0 || g_side[s] == side || g_state[s] == ST_BSTATE_WRECK)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Demolition", "", "Aim at an enemy building to plant a charge.");
		return;
	}
	if (!charge_put(id, side, s, g_ent[s]))
	{
		return;
	}
	g_demo_used[id]++;
	st_notify(id, ST_NK_DEMOLITION, ST_NL_WARN | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Charge planted", "", "Charge planted on the %s: %.0f s. Get clear.", g_kname[g_kind[s]], get_pcvar_float(g_cv_demo_fuse));
}

/// A charge on target (slot s, or the command truck with s -1) at the point nearest by, a player or a soldier of side. Its number + 1, 0 none free.
charge_put(by, side, s, target)
{
	new c = -1;
	for (new i = 0; i < SB_DEMO_MAX; i++)
	{
		if (!g_demo_ent[i])
		{
			c = i;
			break;
		}
	}
	if (c < 0)
	{
		return 0;
	}
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (ent <= 0)
	{
		return 0;
	}
	// on the side of the building nearest the one who plants it
	new Float:p[3], Float:a[3], Float:b[3], Float:at[3];
	pev(by, pev_origin, p);
	pev(target, pev_absmin, a);
	pev(target, pev_absmax, b);
	for (new k = 0; k < 3; k++)
	{
		at[k] = floatclamp(p[k], a[k], b[k]);
	}
	set_pev(ent, pev_classname, "st_charge");
	if (g_demo_mdl)
	{
		engfunc(EngFunc_SetModel, ent, SB_DEMO_MDL);
	}
	set_pev(ent, pev_movetype, SB_MT_NONE);
	set_pev(ent, pev_solid, SB_SOLID_NOT);
	if (by <= g_maxplayers)
	{
		set_pev(ent, pev_owner, by);
	}
	set_pev(ent, pev_team, side);   // a soldier may be dead when it goes off: the charge says whose it is
	engfunc(EngFunc_SetOrigin, ent, at);
	g_demo_ent[c] = ent;
	g_demo_slot[c] = s;
	g_demo_veh[c] = (s < 0) ? target : 0;
	g_demo_by[c] = by;
	g_demo_at[c] = get_gametime() + floatmax(get_pcvar_float(g_cv_demo_fuse), 1.0);
	emit_sound(ent, CHAN_ITEM, SB_SND_PLACE, VOL_NORM, ATTN_NORM, 0, PITCH_NORM);
	new whose = s < 0 ? St_NextFoe(side, 0) : g_side[s];   // whose building or truck it lies on
	for (new foe = whose; s < 0 && foe; foe = St_NextFoe(side, foe))
	{
		if (st_truck_ent(foe) == target)
		{
			whose = foe;
		}
	}
	if (St_IsFoe(side, whose))
	{
		st_notify(ST_TO_SIDE(whose), ST_NK_DEMOLITION, ST_NL_ALERT, whose, "Demolition charge", "# demolition charges on our buildings", "A demolition charge is on your %s!",
			(s < 0) ? "command truck" : g_kname[g_kind[s]]);
	}
	return c + 1;
}

/**
 * st_build_charge(unit, ent): an AI soldier or a bot at an enemy building, frame or command truck (within st_eng_range of it) plants a
 * demolition charge there, as the Breacher does with .demo. A soldier has one every st_ai_charge_gap seconds, a bot those of its kit. At
 * most SB_DEMO_HERE lie on one thing at a time. 1 when it did.
 */
public nat_build_charge(plugin, params)
{
	new unit = get_param(1), ent = get_param(2);
	if (!active() || st_phase() != ST_PHASE_PLAY || unit < 1 || !pev_valid(unit) || ent <= g_maxplayers || !pev_valid(ent))
	{
		return 0;
	}
	new side = (unit <= g_maxplayers) ? st_side(unit) : pev(unit, pev_team);
	if (!St_IsSide(side) || pev(unit, pev_deadflag))
	{
		return 0;
	}
	new s = slot_of(ent);
	if (s < 0)
	{
		new foe = St_NextFoe(side, 0);
		while (foe && (ent != st_truck_ent(foe) || !st_truck_alive(foe)))
		{
			foe = St_NextFoe(side, foe);
		}
		if (!foe)
		{
			return 0;
		}
	}
	else if (g_side[s] == side || g_state[s] == ST_BSTATE_WRECK)
	{
		return 0;
	}
	new Float:p[3], Float:a[3], Float:b[3];
	pev(unit, pev_origin, p);
	pev(ent, pev_absmin, a);
	pev(ent, pev_absmax, b);
	new Float:dx = floatmax(floatmax(a[0] - p[0], p[0] - b[0]), 0.0), Float:dy = floatmax(floatmax(a[1] - p[1], p[1] - b[1]), 0.0);
	if (floatsqroot(dx * dx + dy * dy) > get_pcvar_float(g_cv_eng_range) + 48.0 || p[2] < a[2] - 120.0 || p[2] > b[2] + 120.0)
	{
		return 0;
	}
	new here = 0;
	for (new i = 0; i < SB_DEMO_MAX; i++)
	{
		if (g_demo_ent[i] && ((s >= 0 && g_demo_slot[i] == s) || (s < 0 && g_demo_veh[i] == ent)))
		{
			here++;
		}
	}
	if (here >= SB_DEMO_HERE)
	{
		return 0;
	}
	if (unit <= g_maxplayers)
	{
		new amount = 0;
		if (st_kit_gadget(unit, amount) != ST_GADGET_DEMO || g_demo_used[unit] >= amount)
		{
			return 0;
		}
		if (!charge_put(unit, side, s, ent))
		{
			return 0;
		}
		g_demo_used[unit]++;
		return 1;
	}
	new Float:gap = get_pcvar_float(g_cv_ai_charge), Float:now = get_gametime();
	if (gap <= 0.0 || unit >= sizeof g_unit_charge)
	{
		return 0;
	}
	new Float:last = g_unit_charge[unit];
	if (last > 0.0 && now >= last && now - last < gap)
	{
		return 0;
	}
	if (!charge_put(unit, side, s, ent))
	{
		return 0;
	}
	g_unit_charge[unit] = now;
	return 1;
}

demo_drop(c)
{
	if (g_demo_ent[c] && pev_valid(g_demo_ent[c]))
	{
		engfunc(EngFunc_RemoveEntity, g_demo_ent[c]);
	}
	g_demo_ent[c] = 0;
}

/// The charges beep each second and go off at their time: st_demo_damage to the building they are on, a blast round them.
demo_tick(Float:now)
{
	for (new c = 0; c < SB_DEMO_MAX; c++)
	{
		new ent = g_demo_ent[c];
		if (!ent)
		{
			continue;
		}
		if (!pev_valid(ent))
		{
			g_demo_ent[c] = 0;
			continue;
		}
		if (now < g_demo_at[c])
		{
			if (g_ticks % 10 == 0)
			{
				emit_sound(ent, CHAN_ITEM, "buttons/blip1.wav", 0.8, ATTN_NORM, 0, PITCH_NORM);
			}
			// the lamp blinks every 0.5 s: a red glow shell on, off
			if (g_ticks % 5 == 0)
			{
				new bool:lit = (g_ticks % 10 == 0);
				set_pev(ent, pev_renderfx, lit ? SB_FX_SHELL : SB_FX_NONE);
				set_pev(ent, pev_renderamt, lit ? 40.0 : 0.0);
				new Float:red[3];
				red[0] = 255.0;
				set_pev(ent, pev_rendercolor, red);
			}
			continue;
		}
		new Float:org[3];
		pev(ent, pev_origin, org);
		message_begin_f(MSG_PVS, SVC_TEMPENTITY, org);
		write_byte(TE_EXPLOSION);
		write_coord(floatround(org[0]));
		write_coord(floatround(org[1]));
		write_coord(floatround(org[2]));
		write_short(g_spr_boom);
		write_byte(40);
		write_byte(15);
		write_byte(0);
		message_end();
		new s = g_demo_slot[c];
		new by = g_demo_by[c];
		if (s >= 0 && g_ent[s] && g_state[s] != ST_BSTATE_WRECK)
		{
			ExecuteHamB(Ham_TakeDamage, g_ent[s], ent, (by >= 1 && by <= g_maxplayers && is_user_connected(by)) ? by : ent, get_pcvar_float(g_cv_demo_damage), SB_DMG_BLAST);
		}
		else if (s < 0 && g_demo_veh[c] && pev_valid(g_demo_veh[c]) && !pev(g_demo_veh[c], pev_iuser3))
		{
			// a truck that drove off meanwhile left the charge behind
			new Float:lo[3], Float:hi[3];
			pev(g_demo_veh[c], pev_absmin, lo);
			pev(g_demo_veh[c], pev_absmax, hi);
			if (org[0] > lo[0] - 200.0 && org[0] < hi[0] + 200.0 && org[1] > lo[1] - 200.0 && org[1] < hi[1] + 200.0)
			{
				ExecuteHamB(Ham_TakeDamage, g_demo_veh[c], ent, (by >= 1 && by <= g_maxplayers && is_user_connected(by)) ? by : ent, get_pcvar_float(g_cv_demo_damage) * 0.5, SB_DMG_BLAST);   // half to a vehicle
			}
		}
		blast(ent, org);
		demo_drop(c);
	}
}

/* ---- the menus and commands ----------------------------------------------------------------------------- */

public cmd_build(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	// the Strategy window's Build tab where the game draws it: the commander's, and an Engineer's with the defences alone
	if (!((st_is_commander(id) || (is_engineer(id) && is_user_alive(id))) && st_menu_live() && st_menu_open(id, ST_TAB_BUILD)))
	{
		open_menu(id);
	}
	return PLUGIN_HANDLED;
}

public cmd_raze(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	// the window's Raze tab (the side's buildings with their refunds, again to confirm) where his game draws it; else the old menu
	if (!(st_is_commander(id) && st_menu_live() && st_menu_open(id, ST_TAB_RAZE)))
	{
		ask_raze(id);
	}
	return PLUGIN_HANDLED;
}

/// st_build_menu(id): the construction kit's menu, with what this player may place. 1 when it opened.
public nat_build_menu(plugin, params)
{
	new id = get_param(1);
	if (!active() || id < 1 || id > g_maxplayers || !is_user_connected(id))
	{
		return 0;
	}
	if ((st_is_commander(id) || (is_engineer(id) && is_user_alive(id))) && st_menu_live() && st_menu_open(id, ST_TAB_BUILD))
	{
		return 1;   // the kit opens the Strategy window's Build tab where the game draws it
	}
	return open_menu(id);
}

/// st_build_work(id, ent, rate): one stroke of the build tool on ent (building up or repairing), at rate percent (0: the class's). 1 when it counts.
public nat_build_work(plugin, params)
{
	new id = get_param(1), ent = get_param(2), rate = get_param(3);
	if (id > g_maxplayers)
	{
		return soldier_works(id, ent, rate);
	}
	if (!active() || id < 1 || !is_user_alive(id) || st_phase() != ST_PHASE_PLAY)
	{
		return 0;
	}
	// The stroke's entity, else what stands along his look within reach (aim_slot's box scan): a tank trap is not solid (men walk
	// through it), so no trace touches it, and a stroke that met the world just short of a building's edge still counts.
	new s = (ent > g_maxplayers) ? slot_of(ent) : -1;
	if (s < 0)
	{
		s = aim_slot(id, get_pcvar_float(g_cv_eng_range), st_side(id));
		ent = (s >= 0) ? g_ent[s] : 0;
	}
	if (s < 0 || g_side[s] != st_side(id) || g_state[s] == ST_BSTATE_WRECK || g_state[s] == ST_BSTATE_RAZING)
	{
		return 0;
	}
	if (g_state[s] == ST_BSTATE_DONE && g_hp[s] >= g_maxhp[s])
	{
		return 0;
	}
	new Float:a[3], Float:b[3], Float:p[3];
	pev(id, pev_origin, p);
	pev(ent, pev_absmin, a);
	pev(ent, pev_absmax, b);
	new Float:dx = floatmax(floatmax(a[0] - p[0], p[0] - b[0]), 0.0);
	new Float:dy = floatmax(floatmax(a[1] - p[1], p[1] - b[1]), 0.0);
	if (floatsqroot(dx * dx + dy * dy) > get_pcvar_float(g_cv_eng_range) + 32.0)
	{
		return 0;
	}
	g_tool_ent[id] = ent;
	g_tool_rate[id] = max(rate, 0);
	g_tool_until[id] = get_gametime() + (is_user_bot(id) ? 0.7 : 0.3);   // a bot is told every half second
	St_BotWork(id, ent);
	return 1;
}

/// st_build_work for an AI soldier of the side beside ent: it works on it for the next 0.7 s. 1 when it counts.
soldier_works(id, ent, rate)
{
	new s = (active() && st_phase() == ST_PHASE_PLAY && ent > g_maxplayers) ? slot_of(ent) : -1;
	if (s < 0 || !guard_alive(id, g_side[s]) || g_state[s] == ST_BSTATE_WRECK || g_state[s] == ST_BSTATE_RAZING || (g_state[s] == ST_BSTATE_DONE && g_hp[s] >= g_maxhp[s]))
	{
		return 0;
	}
	new Float:a[3], Float:b[3], Float:p[3];
	pev(id, pev_origin, p);
	pev(ent, pev_absmin, a);
	pev(ent, pev_absmax, b);
	new Float:dx = floatmax(floatmax(a[0] - p[0], p[0] - b[0]), 0.0), Float:dy = floatmax(floatmax(a[1] - p[1], p[1] - b[1]), 0.0);
	if (floatsqroot(dx * dx + dy * dy) > get_pcvar_float(g_cv_eng_range) + 32.0)
	{
		return 0;
	}
	new slot = -1;
	for (new i = 0; i < SB_HANDS; i++)
	{
		if (g_hand[i] == id)
		{
			slot = i;
			break;
		}
		if (!g_hand[i] && slot < 0)
		{
			slot = i;
		}
	}
	if (slot < 0)
	{
		return 0;
	}
	g_hand[slot] = id;
	g_hand_ent[slot] = ent;
	g_hand_rate[slot] = max(rate, 0);
	g_hand_until[slot] = get_gametime() + 0.7;
	return 1;
}

/* ---- the commander's top-down view (st_command.amxx calls these; st_api.inc) ------------------------------------- */

bool:rts_player(id)
{
	return active() && id >= 1 && id <= g_maxplayers && is_user_connected(id);
}

/// st_build_aim(id, on, at, yaw): the point under his cursor in the view, or back to his aim (and no ghost).
public nat_build_aim(plugin, params)
{
	new id = get_param(1);
	if (!rts_player(id))
	{
		return 0;
	}
	if (!get_param(2))
	{
		if (g_rts[id])
		{
			g_rts[id] = false;
			ghost_off(id);
		}
		return 1;
	}
	get_array_f(3, g_rts_at[id], 3);
	g_rts_yaw[id] = get_param_f(4);
	g_rts[id] = true;
	if (g_ghost[id])
	{
		ghost_move(id);   // at once: the client shows the verdict where the cursor is
	}
	return 1;
}

/// st_build_place(id): the place menu's 1. ST_PLACE_OK when it stands.
public nat_build_place(plugin, params)
{
	new id = get_param(1);
	if (!rts_player(id) || !g_ghost[id])
	{
		return ST_PLACE_NOTRUCK;
	}
	new kind = g_gkind[id];
	new why = place_now(id);
	if (why == ST_PLACE_OK && !(St_KindBarricade(kind) && g_ghost[id]))
	{
		ghost_off(id);
		show_menu(id, 0, "^n", 1);   // the place menu goes with it
	}
	return why;
}

/// st_build_cancel(id): the ghost and its menu go.
public nat_build_cancel(plugin, params)
{
	new id = get_param(1);
	if (!rts_player(id) || !g_ghost[id])
	{
		return 0;
	}
	ghost_off(id);
	show_menu(id, 0, "^n", 1);
	return 1;
}

/// st_build_turn(id, degrees): the place menu's 2 and 3.
public nat_build_turn(plugin, params)
{
	new id = get_param(1);
	if (!rts_player(id) || !g_ghost[id])
	{
		return 0;
	}
	g_gturn[id] += clamp(get_param(2), -180, 180);
	ghost_move(id);
	return 1;
}

/// st_build_ghost(id, &kind, origin, &yaw, &why, &cost, &hx, &hy, name[], nlen, reason[], rlen): 1 while a ghost stands.
public nat_build_ghost(plugin, params)
{
	new id = get_param(1);
	if (!rts_player(id) || !g_ghost[id] || !g_gkind[id])
	{
		set_param_byref(2, 0);
		return 0;
	}
	new kind = g_gkind[id];
	set_param_byref(2, kind);
	set_array_f(3, g_gorg[id], 3);
	set_float_byref(4, g_gyaw[id]);
	set_param_byref(5, g_gwhy[id]);
	set_param_byref(6, kind_cost(kind));
	set_float_byref(7, g_khx[kind]);
	set_float_byref(8, g_khy[kind]);
	set_string(9, g_kname[kind], get_param(10));
	set_string(11, g_reason[g_gwhy[id]], get_param(12));
	return 1;
}

/// st_build_raze_at(id, at): the raze menu for what stands there. 1 when one of his side's stands there.
public nat_build_raze_at(plugin, params)
{
	new id = get_param(1);
	if (!rts_player(id))
	{
		return 0;
	}
	new Float:at[3];
	get_array_f(2, at, 3);
	new bool:was = g_rts[id];
	new Float:keep[3];
	keep = g_rts_at[id];
	g_rts_at[id] = at;
	g_rts[id] = true;
	new found = (slot_at(at, st_side(id)) >= 0) ? 1 : 0;
	ask_raze(id);
	g_rts[id] = was;
	g_rts_at[id] = keep;
	return found;
}

/// st_build_research(side, &percent, name[], len): the item under way, 0 none.
public nat_build_research(plugin, params)
{
	new side = get_param(1);
	if (!active() || !St_IsSide(side) || !g_res_item[side])
	{
		set_param_byref(2, 0);
		set_string(3, "", get_param(4));
		return 0;
	}
	new item = g_res_item[side];
	set_param_byref(2, St_CapPercent(g_res_work[side], g_res_full[side]));
	set_string(3, g_res_name[item], get_param(4));
	return item;
}

/// The build menu: what this player may place (the commander at his truck, an engineer the defences) and, for the commander, razing.
open_menu(id)
{
	// st-window: fallback -- an Engineer's kit menu of defences (the window's Build tab is the commander's); the commander's kit opens the tab (cmd_build, st_build_menu)
	if (!is_user_alive(id))
	{
		return 0;
	}
	new side = st_side(id);
	new bool:cmdr = st_is_commander(id);
	new bool:eng = is_engineer(id);
	if ((!St_IsSide(side)) || (!cmdr && !eng))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Cannot build", "", "Your commander places the buildings and engineers the defences. Help build any frame with your build tool (or hold E on it).");
		return 0;
	}
	new text[640], len = 0, keys = (1 << 9);
	len += formatex(text[len], charsmax(text) - len, "\yBuild -- %d credits^n^n", st_pool_get(side));
	for (new k = 0; k < 10; k++)
	{
		g_menu_kinds[id][k] = 0;
	}
	new key = 1;
	new const page1[] = { ST_KIND_BARRACKS, ST_KIND_REFINERY, ST_KIND_ARMORY, ST_KIND_LAB, ST_KIND_FACTORY, ST_KIND_DEPOT };
	new const page2[] = { ST_KIND_TOWER, ST_KIND_SENTRY, ST_KIND_PAD, ST_KIND_SANDBAGS, ST_KIND_BARRIER, ST_KIND_HEDGEHOG, ST_KIND_SCRAPWALL };
	if (!cmdr)
	{
		g_menu_bars[id] = true;   // an Engineer's kit: the defences
	}
	new n = g_menu_bars[id] ? sizeof page2 : sizeof page1;
	for (new i = 0; i < n && key <= 7; i++)
	{
		new k = g_menu_bars[id] ? page2[i] : page1[i];
		new bool:may = may_place(id, k);
		if (!may && !(cmdr && !is_defence(k)))
		{
			continue;   // an engineer is not shown the base buildings
		}
		g_menu_kinds[id][key] = k;
		new price[16];
		price_text(id, k, price, charsmax(price));
		len += formatex(text[len], charsmax(text) - len, "%s%d. %s  %s^n", may ? "\w" : "\d", key, g_kname[k], price);
		if (may)
		{
			keys |= (1 << (key - 1));
		}
		key++;
	}
	if (g_menu_bars[id] && aa_offered())
	{
		new bool:may = may_place(id, ST_KIND_AATOWER);
		g_menu_kinds[id][9] = ST_KIND_AATOWER;
		len += formatex(text[len], charsmax(text) - len, "%s9. %s  %d cr^n", may ? "\w" : "\d", g_kname[ST_KIND_AATOWER], g_kcost[ST_KIND_AATOWER]);
		if (may)
		{
			keys |= (1 << 8);
		}
	}
	if (!cmdr && at_offered())   // an Engineer's page: its eighth line is free (the commander's gun is on his page of research and vehicles)
	{
		new bool:may = may_place(id, ST_KIND_ATGUN);
		g_menu_kinds[id][8] = ST_KIND_ATGUN;
		len += formatex(text[len], charsmax(text) - len, "%s8. %s  %d cr^n", may ? "\w" : "\d", g_kname[ST_KIND_ATGUN], g_kcost[ST_KIND_ATGUN]);
		if (may)
		{
			keys |= (1 << 7);
		}
	}
	if (!g_menu_bars[id])
	{
		g_menu_kinds[id][key] = -1;   // the barricades' page
		len += formatex(text[len], charsmax(text) - len, "\w%d. Defences...^n", key);
		keys |= (1 << (key - 1));
		key++;
		if (cmdr)
		{
			g_menu_kinds[id][key] = -6;   // research, the guards, the vehicles, the truck
			len += formatex(text[len], charsmax(text) - len, "\w%d. Research, vehicles, truck...^n", key);
			keys |= (1 << (key - 1));
			key++;
		}
	}
	else if (cmdr)
	{
		g_menu_kinds[id][8] = -2;   // back
		len += formatex(text[len], charsmax(text) - len, "\w8. Back^n");
		keys |= (1 << 7);
	}
	if (cmdr && !g_menu_bars[id])
	{
		g_menu_kinds[id][9] = -3;   // raze
		len += formatex(text[len], charsmax(text) - len, "%s9. Raze what you aim at^n", at_truck(id) ? "\w" : "\d");
		if (at_truck(id))
		{
			keys |= (1 << 8);
		}
	}
	if (cmdr && !at_truck(id))
	{
		len += formatex(text[len], charsmax(text) - len, "^n\dGo to your command truck for the base buildings.^n");
	}
	len += formatex(text[len], charsmax(text) - len, "^n\w0. Close");
	h9vgui_show_menu(id, keys, text, -1, "ST Build", "stb.build", "Build");
	return 1;
}

public menu_build(id, item)
{
	if (!active())
	{
		return PLUGIN_HANDLED;
	}
	new key = item + 1;
	if (key == 10)
	{
		g_menu_bars[id] = false;
		return PLUGIN_HANDLED;
	}
	new what = g_menu_kinds[id][key];
	if (what == -1)
	{
		g_menu_bars[id] = true;
		open_menu(id);
	}
	else if (what == -2)
	{
		g_menu_bars[id] = false;
		open_menu(id);
	}
	else if (what == -3)
	{
		ask_raze(id);
	}
	else if (what == -4)
	{
		research_menu(id);
	}
	else if (what == -5)
	{
		guards_reinforce(id);
	}
	else if (what == -6)
	{
		more_menu(id);
	}
	else if (what > 0 && may_place(id, what) && !kit_take(id, what))
	{
		ghost_on(id, what);
		place_start(id);
	}
	return PLUGIN_HANDLED;
}

/// Whether the match has helicopters at all (st_tech_heli, research 9): without it no Helipad is offered.
bool:heli_offered()
{
	return get_cvar_num("st_tech_heli") != 0;
}

/// Whether the match has the supply system (st_supply.amxx, st_supply 1): without it no Supply Depot and no Logistics Management.
bool:supply_offered()
{
	return cvar_exists("st_supply") && get_cvar_num("st_supply") != 0;
}

/// The commander's second page (M3): research, the barracks guards, the Vehicle Factory (st_factory's menu), the truck's deploy.
more_menu(id)
{
	// st-window: fallback -- a page of open_menu's
	new side = st_side(id);
	new text[512], len = 0, keys = (1 << 9) | (1 << 7);
	len += formatex(text[len], charsmax(text) - len, "\yCommand -- %d credits^n^n", st_pool_get(side));
	len += formatex(text[len], charsmax(text) - len, "\w1. Research...^n");
	len += formatex(text[len], charsmax(text) - len, "\w2. Reinforce barracks guards  %d cr each^n", get_pcvar_num(g_cv_guard_cost));
	len += formatex(text[len], charsmax(text) - len, "\w3. Vehicles...^n");
	keys |= (1 << 0) | (1 << 1) | (1 << 2);
	new st = (St_IsSide(side)) ? g_truck_state[side] : ST_TRUCK_DRIVING;
	if (St_IsSide(side) && g_truck_veh[side] && !g_truck_dead[side])
	{
		new what[48];
		if (st == ST_TRUCK_DEPLOYED)
		{
			copy(what, charsmax(what), "Undeploy the command truck");
		}
		else if (st == ST_TRUCK_DRIVING)
		{
			copy(what, charsmax(what), "Deploy the command truck here");
		}
		else
		{
			formatex(what, charsmax(what), "Truck %s: %.0f s", st == ST_TRUCK_DEPLOYING ? "deploying" : "packing up",
				floatmax(g_truck_until[side] - get_gametime(), 0.0));
		}
		len += formatex(text[len], charsmax(text) - len, "%s4. %s^n", (st == ST_TRUCK_DEPLOYED || st == ST_TRUCK_DRIVING) ? "\w" : "\d", what);
		if (st == ST_TRUCK_DEPLOYED || st == ST_TRUCK_DRIVING)
		{
			keys |= (1 << 3);
		}
	}
	new bool:mast = may_place(id, ST_KIND_RADAR);
	len += formatex(text[len], charsmax(text) - len, "%s5. %s  %d cr^n", mast ? "\w" : "\d", g_kname[ST_KIND_RADAR], g_kcost[ST_KIND_RADAR]);
	if (mast)
	{
		keys |= (1 << 4);
	}
	if (heli_offered())
	{
		new bool:deck = may_place(id, ST_KIND_HELIPAD);
		len += formatex(text[len], charsmax(text) - len, "%s6. %s  %d cr^n", deck ? "\w" : "\d", g_kname[ST_KIND_HELIPAD], g_kcost[ST_KIND_HELIPAD]);
		if (deck)
		{
			keys |= (1 << 5);
		}
	}
	if (supply_offered())
	{
		new bool:store = may_place(id, ST_KIND_SUPPLYDEPOT);
		len += formatex(text[len], charsmax(text) - len, "%s7. %s  %d cr^n", store ? "\w" : "\d", g_kname[ST_KIND_SUPPLYDEPOT], g_kcost[ST_KIND_SUPPLYDEPOT]);
		if (store)
		{
			keys |= (1 << 6);
		}
	}
	if (at_offered())
	{
		new bool:gun = may_place(id, ST_KIND_ATGUN);
		len += formatex(text[len], charsmax(text) - len, "%s9. %s  %d cr^n", gun ? "\w" : "\d", g_kname[ST_KIND_ATGUN], g_kcost[ST_KIND_ATGUN]);
		if (gun)
		{
			keys |= (1 << 8);
		}
	}
	len += formatex(text[len], charsmax(text) - len, "^n\w8. Back^n\w0. Close");
	h9vgui_show_menu(id, keys, text, -1, "ST More", "stb.more", "Command");
}

public menu_more(id, item)
{
	if (!active())
	{
		return PLUGIN_HANDLED;
	}
	switch (item + 1)
	{
		case 1:
		{
			research_menu(id);
		}
		case 2:
		{
			guards_reinforce(id);
		}
		case 3:
		{
			amxclient_cmd(id, "st_factory");   // st_factory's menu (where st_factory is not loaded, nothing answers)
		}
		case 4:
		{
			truck_toggle(id);
		}
		case 5:
		{
			if (may_place(id, ST_KIND_RADAR))
			{
				ghost_on(id, ST_KIND_RADAR);
				place_start(id);
			}
		}
		case 6:
		{
			if (heli_offered() && may_place(id, ST_KIND_HELIPAD))
			{
				ghost_on(id, ST_KIND_HELIPAD);
				place_start(id);
			}
		}
		case 7:
		{
			if (supply_offered() && may_place(id, ST_KIND_SUPPLYDEPOT))
			{
				ghost_on(id, ST_KIND_SUPPLYDEPOT);
				place_start(id);
			}
		}
		case 8:
		{
			open_menu(id);
		}
		case 9:
		{
			if (at_offered() && may_place(id, ST_KIND_ATGUN))
			{
				ghost_on(id, ST_KIND_ATGUN);
				place_start(id);
			}
		}
	}
	return PLUGIN_HANDLED;
}

/// A ghost stands in the world: the mouse places it (fw_cmdstart), no menu; the line under the crosshair says the cost and whether it
/// may stand there. The top-down view places with its own cursor (st_command).
place_start(id)
{
	g_gclick[id] = !g_rts[id];
	g_gbtn[id] = pev(id, pev_button);   // a press held as it comes out does not place it at once
}

/// A ghost on foot: left click places it, right click or reload turns it 15 degrees, E puts it away (the held sentry kit's: switching
/// weapons does, and E stays his). Those presses go no further (no shot).
public fw_cmdstart(id, uc, seed)
{
	if (id < 1 || id >= SB_SLOTS || (!g_gclick[id] && !g_gheld[id]))
	{
		return FMRES_IGNORED;
	}
	// The engine runs a command over 50 ms in two halves, and the second half carries what this hook left of the first: a button
	// missing from one command only is still held.
	new raw = get_uc(uc, UC_Buttons);
	new old = g_gbtn[id];
	new miss = old & ~raw & ~g_gmiss[id] & (IN_ATTACK | IN_ATTACK2 | IN_RELOAD | IN_USE);
	new btn = raw | miss;
	g_gmiss[id] = miss;
	g_gbtn[id] = btn;
	if (!g_gclick[id] || !g_ghost[id])
	{
		// the press that placed the sentry or put it away, until he lets go: it fires no shot and opens no menu
		g_gheld[id] &= btn;
		set_uc(uc, UC_Buttons, raw & ~g_gheld[id]);
		return FMRES_HANDLED;
	}
	new bool:hold = g_ghold[id];
	if ((btn & IN_ATTACK) && !(old & IN_ATTACK))
	{
		// refused (the message says why): it stays out; barricades go one after another
		new kit = g_gkind[id], kits = hold ? kit_weapon(id, kit) : 0;
		if (place_now(id) == ST_PLACE_OK && !St_KindBarricade(g_gkind[id]))
		{
			if (!hold)
			{
				ghost_off(id);
			}
			else if (kit_weapon(id, kit) < kits)   // it stands: his hands lower it, then take the weapon he held before (a kit left stays in the bar)
			{
				ghost_off(id);
				g_hold_at[id] = get_gametime() + SB_KIT_AGAIN;
				kit_tell(id, kit, "place");
			}
		}
	}
	else if (((btn & IN_ATTACK2) && !(old & IN_ATTACK2)) || ((btn & IN_RELOAD) && !(old & IN_RELOAD)))
	{
		g_gturn[id] += 15;
	}
	else if (!hold && (btn & IN_USE) && !(old & IN_USE))
	{
		new kind = g_gkind[id];
		ghost_off(id);
		st_notify(id, ST_NK_BUILDING, ST_NF_PERSONAL, 0, g_kname[kind], "", "Put away. The construction kit (.build) takes it out again.");
	}
	g_gheld[id] = btn & (hold ? (IN_ATTACK | IN_ATTACK2 | IN_RELOAD) : (IN_ATTACK | IN_ATTACK2 | IN_RELOAD | IN_USE));
	set_uc(uc, UC_Buttons, raw & ~g_gheld[id]);
	return FMRES_HANDLED;
}

ask_raze(id)
{
	// st-window: fallback -- a non-commander's or the command view's point (the window's Raze tab is the commander's; his .raze opens it, cmd_raze)
	if (!st_is_commander(id) || !at_truck(id))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Commander only", "", "Only the commander razes, at his command truck.");
		return;
	}
	new s = aim_slot(id, get_pcvar_float(g_cv_place_range), st_side(id));
	if (s < 0 || g_kind[s] == ST_KIND_TRUCK)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Raze", "", "Aim at one of your side's buildings, frames or barricades.");
		return;
	}
	if (g_state[s] == ST_BSTATE_RAZING)
	{
		raze_start(id, s);   // cancels it
		return;
	}
	g_raze_slot[id] = s;
	new back;
	if (St_KindBarricade(g_kind[s]))
	{
		back = St_RazeRefund(g_cost[s], true, true, 0, 0, pct(g_cv_raze_refund), pct(g_cv_raze_frame), pct(g_cv_raze_hurt));
	}
	else
	{
		back = St_RazeRefund(g_cost[s], false, g_state[s] == ST_BSTATE_DONE, floatround(g_hp[s]), floatround(g_maxhp[s]),
			pct(g_cv_raze_refund), pct(g_cv_raze_frame), pct(g_cv_raze_hurt));
	}
	new text[256];
	formatex(text, charsmax(text), "\yRaze the %s?^n\dAbout %d credits back.^n^n\w1. Raze it^n^n0. Keep it", g_kname[g_kind[s]], back);
	h9vgui_show_menu(id, (1 << 0) | (1 << 9), text, -1, "ST Raze", "stb.raze", "Raze");
}

public menu_raze(id, item)
{
	if (!active())
	{
		return PLUGIN_HANDLED;
	}
	new s = g_raze_slot[id];
	g_raze_slot[id] = -1;
	if (item == 0 && s >= 0)
	{
		raze_start(id, s);
	}
	return PLUGIN_HANDLED;
}

public client_disconnected(id)
{
	if (id >= 1 && id < SB_SLOTS)
	{
		g_rts[id] = false;
		ghost_off(id);
		g_tool_ent[id] = 0;
		g_raze_slot[id] = -1;
		g_menu_bars[id] = false;
	}
}

/// Whether a studio model has attachments: the manned MG Tower's has its muzzle as one, the first tower's none.
bool:model_has_attachments(const path[])
{
	new f = fopen(path, "rb", true);
	if (!f)
	{
		return false;
	}
	new n = 0;
	fseek(f, 212, SEEK_SET);   // studiohdr_t numattachments
	fread(f, n, BLOCK_INT);
	fclose(f);
	return n > 0;
}

/*
 * plugin_precache, a Strategy map: every models/h9/strategy model the map's entities name (the barricades, set pieces, wrecks,
 * the node) is precached where the game has it, since st_barricade and st_prop never spawn as entities of the game library; and
 * the map's st_prop entities are read ("model", origin, angles, "skin", "body", "scale") to be stood in plugin_cfg.
 */
map_models()
{
	new map[32], path[96];
	get_mapname(map, charsmax(map));
	formatex(path, charsmax(path), "maps/%s.bsp", map);
	new f = fopen(path, "rb");
	if (!f)
	{
		return;
	}
	new at, len;
	fseek(f, 4, SEEK_SET);
	fread(f, at, BLOCK_INT);
	fread(f, len, BLOCK_INT);
	if (at > 0 && len > 0 && !fseek(f, at, SEEK_SET))
	{
		new line[256], key[32], value[128], model[64], origin[64], angles[64], cls[24];
		new skin, body, Float:scale;
		while (ftell(f) < at + len && fgets(f, line, charsmax(line)))
		{
			trim(line);
			if (line[0] == '{')
			{
				model[0] = EOS;
				origin[0] = EOS;
				angles[0] = EOS;
				cls[0] = EOS;
				skin = 0;
				body = 0;
				scale = 1.0;
			}
			else if (line[0] == '}')
			{
				if (equali(model, "models/h9/strategy/", 19) && file_exists(model, true))
				{
					precache_model(model);
					if (equal(cls, "st_prop") && origin[0] && g_pr_n < SB_PROP_MAX)
					{
						copy(g_pr_model[g_pr_n], charsmax(g_pr_model[]), model);
						str_vec(origin, g_pr_org[g_pr_n], 3);
						g_pr_ang[g_pr_n][0] = 0.0;
						g_pr_ang[g_pr_n][1] = 0.0;
						g_pr_ang[g_pr_n][2] = 0.0;
						if (angles[0])
						{
							str_vec(angles, g_pr_ang[g_pr_n], 3);
						}
						g_pr_skin[g_pr_n] = skin;
						g_pr_body[g_pr_n] = body;
						g_pr_scale[g_pr_n] = (scale > 0.0) ? scale : 1.0;
						g_pr_n++;
					}
				}
			}
			else if (line[0] == '"')
			{
				parse(line, key, charsmax(key), value, charsmax(value));
				if (equal(key, "classname"))
				{
					copy(cls, charsmax(cls), value);
				}
				else if (equal(key, "model"))
				{
					copy(model, charsmax(model), value);
				}
				else if (equal(key, "origin"))
				{
					copy(origin, charsmax(origin), value);
				}
				else if (equal(key, "angles"))
				{
					copy(angles, charsmax(angles), value);
				}
				else if (equal(key, "skin"))
				{
					skin = str_to_num(value);
				}
				else if (equal(key, "body"))
				{
					body = str_to_num(value);
				}
				else if (equal(key, "scale"))
				{
					scale = str_to_float(value);
				}
			}
		}
	}
	fclose(f);
}

/// The map's st_prop entities, stood once as plain models: not solid, not shootable (the map's own clip brushes block them).
public plugin_cfg()
{
	for (new i = 0; i < g_pr_n; i++)
	{
		new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
		if (ent <= 0)
		{
			break;
		}
		set_pev(ent, pev_classname, "st_prop");
		engfunc(EngFunc_SetModel, ent, g_pr_model[i]);
		set_pev(ent, pev_movetype, SB_MT_NONE);
		set_pev(ent, pev_solid, SB_SOLID_NOT);
		set_pev(ent, pev_angles, g_pr_ang[i]);
		set_pev(ent, pev_skin, g_pr_skin[i]);
		set_pev(ent, pev_body, g_pr_body[i]);
		set_pev(ent, pev_scale, g_pr_scale[i]);
		engfunc(EngFunc_SetOrigin, ent, g_pr_org[i]);
	}
	if (g_pr_n)
	{
		log_amx("[STRATEGY] st_build: %d st_prop model(s) stood.", g_pr_n);
	}
}

/* ---- the map's nobuild volumes ------------------------------------------------------------------------ */

/*
 * func_st_nobuild brushes (their model's box, read from the BSP's models lump: the game library has no such class, so they never
 * become entities), then [nobuild] lines of configs/strategy/<map>.ini: "mins" "x y z" "maxs" "x y z", or "model" "*N".
 */
load_nobuild()
{
	new map[32], path[96];
	get_mapname(map, charsmax(map));
	formatex(path, charsmax(path), "maps/%s.bsp", map);
	new models[SB_NOBUILD];
	new Float:shift[SB_NOBUILD][3];
	new nm = 0;
	new f = fopen(path, "rb");
	if (f)
	{
		new at, len, mat, mlen;
		fseek(f, 4, SEEK_SET);
		fread(f, at, BLOCK_INT);
		fread(f, len, BLOCK_INT);
		fseek(f, 4 + 14 * 8, SEEK_SET);   // lump 14, the models: the same place in BSP30 and BSP2
		fread(f, mat, BLOCK_INT);
		fread(f, mlen, BLOCK_INT);
		if (at > 0 && len > 0 && !fseek(f, at, SEEK_SET))
		{
			new line[256], key[32], value[64], model[64], origin[64], angles[64], kind[16], team[8], cls[24];
			new bool:nobuild = false;
			while (ftell(f) < at + len && fgets(f, line, charsmax(line)))
			{
				trim(line);
				if (line[0] == '{')
				{
					nobuild = false;
					model[0] = EOS;
					origin[0] = EOS;
					angles[0] = EOS;
					kind[0] = EOS;
					team[0] = EOS;
					cls[0] = EOS;
				}
				else if (line[0] == '}')
				{
					map_barricade(cls, model, origin, angles, kind, team);
					if (nobuild && model[0] == '*' && nm < SB_NOBUILD)
					{
						models[nm] = str_to_num(model[1]);
						shift[nm][0] = 0.0;
						shift[nm][1] = 0.0;
						shift[nm][2] = 0.0;
						if (origin[0])
						{
							str_vec(origin, shift[nm], 3);
						}
						nm++;
					}
				}
				else if (line[0] == '"')
				{
					parse(line, key, charsmax(key), value, charsmax(value));
					if (equal(key, "classname"))
					{
						nobuild = equal(value, "func_st_nobuild") != 0;
						copy(cls, charsmax(cls), value);
					}
					else if (equal(key, "angles"))
					{
						copy(angles, charsmax(angles), value);
					}
					else if (equal(key, "kind"))
					{
						copy(kind, charsmax(kind), value);
					}
					else if (equal(key, "team"))
					{
						copy(team, charsmax(team), value);
					}
					else if (equal(key, "model"))
					{
						copy(model, charsmax(model), value);
					}
					else if (equal(key, "origin"))
					{
						copy(origin, charsmax(origin), value);
					}
				}
			}
		}
		for (new i = 0; i < nm && g_nb_n < SB_NOBUILD; i++)
		{
			if (models[i] < 1 || mat <= 0 || (models[i] + 1) * 64 > mlen)
			{
				continue;
			}
			fseek(f, mat + models[i] * 64, SEEK_SET);   // dmodel_t: mins[3], maxs[3], ...
			for (new k = 0; k < 6; k++)
			{
				new v;
				fread(f, v, BLOCK_INT);
				if (k < 3)
				{
					g_nb_min[g_nb_n][k] = Float:v + shift[i][k];
				}
				else
				{
					g_nb_max[g_nb_n][k - 3] = Float:v + shift[i][k - 3];
				}
			}
			g_nb_n++;
		}
		fclose(f);
	}
	new dir[64];
	get_configsdir(dir, charsmax(dir));
	formatex(path, charsmax(path), "%s/strategy/%s.ini", dir, map);
	f = fopen(path, "rt");
	if (f)
	{
		new line[256], word[64], key[32];
		new bool:section = false;
		while (fgets(f, line, charsmax(line)))
		{
			trim(line);
			if (!line[0] || line[0] == ';' || (line[0] == '/' && line[1] == '/'))
			{
				continue;
			}
			if (line[0] == '[')
			{
				section = equali(line, "[nobuild]") != 0;
				continue;
			}
			if (!section || g_nb_n >= SB_NOBUILD)
			{
				continue;
			}
			new pos = 0, k = 0;
			new bool:got_min = false, bool:got_max = false;
			while ((pos = argparse(line, pos, word, charsmax(word))) != -1)
			{
				if (k == 0)
				{
					copy(key, charsmax(key), word);
					k = 1;
					continue;
				}
				k = 0;
				if (equal(key, "mins"))
				{
					got_min = str_vec(word, g_nb_min[g_nb_n], 3) == 3;
				}
				else if (equal(key, "maxs"))
				{
					got_max = str_vec(word, g_nb_max[g_nb_n], 3) == 3;
				}
			}
			if (got_min && got_max)
			{
				g_nb_n++;
			}
			else
			{
				log_amx("[STRATEGY] %s: a [nobuild] line without ^"mins^" and ^"maxs^" is left out.", map);
			}
		}
		fclose(f);
	}
	log_amx("[STRATEGY] st_build %s: %d nobuild volume(s); models %s.", SB_BUILD, g_nb_n, g_kmodel_ok[ST_KIND_SANDBAGS] ? "ready" : "MISSING (models/h9/strategy)");
}

/*
 * A map's barricade, from its entity: an st_barricade ("kind" sandbags, barrier, hedgehog or wall; "team" 0 nobody's, 1 or 2; origin;
 * angles), or a cycler_sprite / env_model / cycler standing one of the barricade models (models/h9/strategy/st_sandbags, st_barrier,
 * st_hedgehog, st_scrapwall .mdl), which is adopted: it becomes a destructible barricade of nobody's ("team" may give it a side).
 * Map barricades are not razed by anyone but their side's commander and give nothing back; each match stands them again.
 */
map_barricade(const cls[], const model[], const origin[], const angles[], const kind[], const team[])
{
	if (g_mb_n >= SB_MAPBAR || !origin[0])
	{
		return;
	}
	new k = 0;
	if (equal(cls, "st_barricade"))
	{
		for (new i = ST_KIND_SANDBAGS; i <= ST_KINDS; i++)
		{
			if (equali(kind, g_kkey[i]))
			{
				k = i;
			}
		}
		if (!k)
		{
			log_amx("[STRATEGY] an st_barricade of kind ^"%s^" is left out (sandbags, barrier, hedgehog, wall).", kind);
			return;
		}
	}
	else if (equal(cls, "cycler_sprite") || equal(cls, "env_model") || equal(cls, "cycler"))
	{
		k = barricade_of_model(model);
		if (!k)
		{
			return;
		}
	}
	else
	{
		return;
	}
	new Float:ang[3];
	str_vec(origin, g_mb_org[g_mb_n], 3);
	if (angles[0])
	{
		str_vec(angles, ang, 3);
	}
	g_mb_kind[g_mb_n] = k;
	g_mb_side[g_mb_n] = clamp(str_to_num(team), 0, St_Sides());
	g_mb_yaw[g_mb_n] = ang[1];
	g_mb_n++;
}

/// The barricade kind a model path stands for (the art in models/h9/strategy), 0 none.
barricade_of_model(const model[])
{
	for (new i = ST_KIND_SANDBAGS; i <= ST_KINDS; i++)
	{
		if (equali(model, g_kart[i]))
		{
			return i;
		}
	}
	return 0;
}

/// The map's barricade props go as the mode takes the map: st_build stands them again as barricades.
adopt_props()
{
	new const what[][] = { "cycler_sprite", "env_model", "cycler" };
	new model[64];
	for (new i = 0; i < sizeof what; i++)
	{
		new ent = -1;
		while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", what[i])) > 0)
		{
			pev(ent, pev_model, model, charsmax(model));
			if (barricade_of_model(model))
			{
				set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
			}
		}
	}
}

str_vec(const text[], Float:out[], count)
{
	new word[32], pos = 0, n = 0;
	while (n < count && (pos = argparse(text, pos, word, charsmax(word))) != -1)
	{
		out[n++] = str_to_float(word);
	}
	return n;
}

/* ---- small things ------------------------------------------------------------------------------------ */

/// A share cvar (0.5) as a percent (50).
pct(cv)
{
	return cv ? floatround(get_pcvar_float(cv) * 100.0) : 0;
}

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if (!active())
	{
		console_print(id, "[STRATEGY] st_build %s: this map is not Strategy's.", SB_BUILD);
		return PLUGIN_HANDLED;
	}
	console_print(id, "[STRATEGY] st_build %s: phase %d, nobuild %d, static trucks %d/%d, vehicle trucks #%d (state %d) / #%d (state %d)", SB_BUILD,
		st_phase(), g_nb_n, g_truck_slot[1], g_truck_slot[2], g_truck_veh[1], g_truck_state[1], g_truck_veh[2], g_truck_state[2]);
	for (new s = 0; s < SB_MAX; s++)
	{
		if (!g_ent[s])
		{
			continue;
		}
		new Float:org[3];
		pev(g_ent[s], pev_origin, org);
		console_print(id, "  #%d %-16s side %d state %d hp %.0f/%.0f work %d%% cost %d core %d spawn %d node %d at %.0f %.0f %.0f",
			s, g_kname[g_kind[s]], g_side[s], g_state[s], g_hp[s], g_maxhp[s], St_CapPercent(g_work[s], g_full[s]), g_cost[s], g_handle[s],
			g_spawn[s], g_node[s], org[0], org[1], org[2]);
	}
	return PLUGIN_HANDLED;
}

/* ---- the Strategy window's Build, Research and Raze tabs, and the context rows of buildings, frames, the truck and nodes ------- */
/* (st_menu, include\st_menu.inc; docs\STRATEGY.txt 15.8) */

new const g_ktip[ST_KINDS + 1][] = { "",
	"The side's HQ.",
	"A spawn point. Armories and MG Towers need one finished.",
	"On a free node your side holds: credits every minute.",
	"Players change their kit here at once and refill.",
	"An MG Tower fires at the nearest enemy in sight.",
	"A low line of sandbags.",
	"A concrete barrier.",
	"Tank traps: stops vehicles, not people.",
	"A wall section (Reinforced Barricades research).",
	"Researches upgrades. Needs a finished Refinery.",
	"The Engineer's sentry turret.",
	"Your side steps on one pad and comes out at its pair.",
	"Builds vehicles. Needs a finished Barracks and Refinery.",
	"Repairs and refits vehicles on its pad. Needs a Factory.",
	"The side's radar shows enemies round it (6000 units) while it stands. Needs a Research Lab.",
	"Where helicopters are built and rearmed. Needs a Factory and Rotor Flight research.",
	"Guided missiles at enemy helicopters. Needs a Barracks and Anti-Air research.",
	"Makes and stores supplies; trucks take them to buildings that need them. Needs Logistics Management research.",
	"Slow, heavy shots at enemy tanks, trucks and buggies, not at men. E takes its gun. Needs a Barracks." };

/// Why a kind cannot be placed now, before any ground is looked at (the parts of place_check that need no point), as a short note:
/// "" when it can. The server checks every rule again at the point he places it.
menu_why(id, kind, note[], len)
{
	note[0] = EOS;
	new side = st_side(id);
	if (!may_place(id, kind))
	{
		copy(note, len, st_is_commander(id) && !is_defence(kind) ? "Go to your truck" : "Not yours to place");
		return;
	}
	if (kind == ST_KIND_PAD && tpad_on() && st_tpad_kits(id) <= 0)
	{
		copy(note, len, "None carried: go to an Armory");
		return;
	}
	if (!truck_standing(side))
	{
		copy(note, len, "No command truck");
		return;
	}
	new frames, bars;
	new count = side_counts(side, kind, frames, bars);
	new cap = (kind == ST_KIND_AATOWER) ? get_pcvar_num(g_cv_aa_max) : ((kind == ST_KIND_ATGUN) ? get_pcvar_num(g_cv_at_max) : g_kcap[kind]);
	if (kind == ST_KIND_SENTRY || kind == ST_KIND_PAD)
	{
		count = adopted_count(side, kind);
		cap = (kind == ST_KIND_SENTRY) ? get_pcvar_num(g_cv_eng_turrets) : g_kcap[kind];
	}
	new bool:needs = true;
	new need_name[24];
	if (kind == ST_KIND_ARMORY || kind == ST_KIND_TOWER)
	{
		needs = has_finished(side, ST_KIND_BARRACKS);
		copy(need_name, charsmax(need_name), "a Barracks");
	}
	else if (kind == ST_KIND_LAB)
	{
		needs = has_finished(side, ST_KIND_REFINERY);
		copy(need_name, charsmax(need_name), "a Refinery");
	}
	else if (kind == ST_KIND_FACTORY)
	{
		needs = has_finished(side, ST_KIND_BARRACKS) && has_finished(side, ST_KIND_REFINERY);
		copy(need_name, charsmax(need_name), has_finished(side, ST_KIND_BARRACKS) ? "a Refinery" : "a Barracks");
	}
	else if (kind == ST_KIND_RADAR)
	{
		needs = has_finished(side, ST_KIND_LAB);
		copy(need_name, charsmax(need_name), "a Research Lab");
	}
	else if (kind == ST_KIND_DEPOT)
	{
		needs = has_finished(side, ST_KIND_FACTORY);
		copy(need_name, charsmax(need_name), "a Factory");
	}
	else if (kind == ST_KIND_HELIPAD)
	{
		needs = heli_offered() && has_finished(side, ST_KIND_FACTORY) && st_research_done(side, ST_RES_ROTOR);
		copy(need_name, charsmax(need_name), has_finished(side, ST_KIND_FACTORY) ? "Rotor Flight" : "a Factory");
	}
	else if (kind == ST_KIND_AATOWER)
	{
		needs = aa_offered() && has_finished(side, ST_KIND_BARRACKS) && st_research_done(side, ST_RES_ANTIAIR);
		copy(need_name, charsmax(need_name), has_finished(side, ST_KIND_BARRACKS) ? "Anti-Air research" : "a Barracks");
	}
	else if (kind == ST_KIND_ATGUN)
	{
		needs = at_offered() && has_finished(side, ST_KIND_BARRACKS);
		copy(need_name, charsmax(need_name), "a Barracks");
	}
	else if (kind == ST_KIND_SUPPLYDEPOT)
	{
		needs = supply_offered() && st_research_done(side, ST_RES_LOGISTICS);
		copy(need_name, charsmax(need_name), supply_offered() ? "Logistics Management" : "the supply system");
	}
	else if (kind == ST_KIND_SCRAPWALL)
	{
		needs = st_research_done(side, ST_RES_BARRICADES);
		copy(need_name, charsmax(need_name), "Reinforced Barricades");
	}
	new why = St_PlaceLimits(St_KindBarricade(kind), frames, get_pcvar_num(g_cv_frames_max), count, cap, bars, get_pcvar_num(g_cv_bar_max), needs);
	if (why == ST_PLACE_NEEDS)
	{
		formatex(note, len, "Needs %s", need_name);
	}
	else if (why == ST_PLACE_CAP)
	{
		formatex(note, len, "Cap: %d of %d", count, St_KindBarricade(kind) ? get_pcvar_num(g_cv_bar_max) : cap);
	}
	else if (why == ST_PLACE_FRAMES)
	{
		copy(note, len, "Too many frames");
	}
	else if (why != ST_PLACE_OK)
	{
		copy(note, len, g_reason[why]);
	}
	else if (!pool_can_pay(side, kind_cost(kind)))
	{
		if (st_phase() == ST_PHASE_PLAY && st_credits_short(side, g_kcost[kind]) > 0)
		{
			formatex(note, len, "%d credits short", st_credits_short(side, g_kcost[kind]));   // (the game's button reads this note)
		}
		else
		{
			copy(note, len, st_phase() == ST_PHASE_PLAY ? "Not enough credits" : "Once the match is live");
		}
	}
}

/// What a kind costs him: credits, and for a sentry that costs none and a teleporter, the kits he has left.
price_text(id, kind, out[], len)
{
	if (kind == ST_KIND_PAD && tpad_on())
	{
		formatex(out, len, "%d carried", st_tpad_kits(id));
		return;
	}
	if (kind == ST_KIND_SENTRY && g_kcost[kind] <= 0)
	{
		new kits = g_have_sentry ? st_sentry_kits(id) : 0;
		formatex(out, len, "%d kit%s", kits, kits == 1 ? "" : "s");
		return;
	}
	formatex(out, len, "%d cr", g_kcost[kind]);
}

menu_kind_row(id, kind)
{
	new why[34], note[34], action[8];
	menu_why(id, kind, why, charsmax(why));
	if (why[0])
	{
		copy(note, charsmax(note), why);
	}
	else
	{
		new frames, bars, count = side_counts(st_side(id), kind, frames, bars);
		if ((kind == ST_KIND_SENTRY && g_kcost[kind] <= 0) || (kind == ST_KIND_PAD && tpad_on()))
		{
			new price[16];
			price_text(id, kind, price, charsmax(price));
			formatex(note, charsmax(note), "%s   %d/%d", price, kind == ST_KIND_PAD ? adopted_count(st_side(id), kind) : count,
				kind == ST_KIND_PAD ? g_kcap[kind] : get_pcvar_num(g_cv_eng_turrets));
		}
		else if (g_kcap[kind] > 0 && !St_KindBarricade(kind))
		{
			formatex(note, charsmax(note), "%c%d   %d/%d", 0xA2, g_kcost[kind], count, g_kcap[kind]);
		}
		else
		{
			formatex(note, charsmax(note), "%c%d", 0xA2, g_kcost[kind]);
		}
	}
	new tip[96];
	formatex(tip, charsmax(tip), "%s Click, then place its ghost.", g_ktip[kind]);
	formatex(action, charsmax(action), "b%d", kind);
	st_menu_row(why[0] ? 0 : STM_ON, g_kname[kind], note, tip, action);
	st_menu_verb("Place");
}

public st_menu_build(id, tab, page)
{
	new bool:cmdr = st_is_commander(id);
	if (!active() || (!cmdr && !(tab == ST_TAB_BUILD && is_engineer(id))))
	{
		return;
	}
	new side = st_side(id);
	new note[34];
	if (tab == ST_TAB_BUILD)
	{
		if (page == 2 && cmdr)
		{
			st_menu_row(STM_HEAD, "More buildings", "");
			menu_kind_row(id, ST_KIND_HELIPAD);
			menu_kind_row(id, ST_KIND_SUPPLYDEPOT);
			return;
		}
		if (page == 1 || !cmdr)
		{
			if (!cmdr)
			{
				new frames, bars;
				side_counts(side, ST_KIND_BARRACKS, frames, bars);
				formatex(note, charsmax(note), "barricades %d of %d", bars, get_pcvar_num(g_cv_bar_max));
				st_menu_row(STM_HEAD, "Defences", note);
			}
			new const defs[] = { ST_KIND_TOWER, ST_KIND_SENTRY, ST_KIND_PAD, ST_KIND_SANDBAGS, ST_KIND_BARRIER, ST_KIND_HEDGEHOG, ST_KIND_SCRAPWALL };
			for (new i = 0; i < sizeof defs; i++)
			{
				menu_kind_row(id, defs[i]);
			}
			if (aa_offered())
			{
				menu_kind_row(id, ST_KIND_AATOWER);
			}
			if (at_offered())
			{
				g_kcap[ST_KIND_ATGUN] = get_pcvar_num(g_cv_at_max);
				menu_kind_row(id, ST_KIND_ATGUN);
			}
			return;
		}
		new frames, bars;
		side_counts(side, ST_KIND_BARRACKS, frames, bars);
		formatex(note, charsmax(note), "frames %d of %d", frames, get_pcvar_num(g_cv_frames_max));
		st_menu_row(STM_HEAD, "Base", note);
		new const base[] = { ST_KIND_BARRACKS, ST_KIND_REFINERY, ST_KIND_ARMORY, ST_KIND_LAB, ST_KIND_RADAR, ST_KIND_FACTORY, ST_KIND_DEPOT };
		for (new i = 0; i < sizeof base; i++)
		{
			menu_kind_row(id, base[i]);
		}
		// twelve rows with Close are the most a page shows: with helicopters, supplies and the truck's row all there, two buildings
		// go to a second page
		new ent = g_truck_veh[side];
		new bool:truck_row = ent && truck_standing(side);
		new bool:paged = heli_offered() && supply_offered() && truck_row;
		if (heli_offered() && !paged)
		{
			menu_kind_row(id, ST_KIND_HELIPAD);
		}
		if (supply_offered() && !paged)
		{
			menu_kind_row(id, ST_KIND_SUPPLYDEPOT);
		}
		if (paged)
		{
			st_menu_row(STM_ON | STM_MORE, "More buildings", "Helipad, Supply Depot", "", "bmore");
		}
		formatex(note, charsmax(note), "barricades %d of %d", bars, get_pcvar_num(g_cv_bar_max));
		st_menu_row(STM_ON | STM_MORE | STM_GAP, "Defences", note, "The MG Tower, sentries and the barricades: an Engineer places them too.", "defs");
		// the truck: deploy and pack up (8.8)
		if (truck_row)
		{
			new st = g_truck_state[side];
			if (st == ST_TRUCK_DEPLOYED)
			{
				st_menu_row(STM_ON | STM_CONFIRM | STM_GAP, "Undeploy the truck", "to drive it",
					"Pack the truck to drive it. Packed, it is no HQ: no command view, build area or income.", "truck");
			}
			else if (st == ST_TRUCK_DRIVING)
			{
				st_menu_row(STM_ON | STM_GAP, "Deploy the truck here", "", "Stopped, on level ground, away from the enemy: it becomes the HQ again.", "truck");
			}
			else
			{
				formatex(note, charsmax(note), "%s %.0f s", st == ST_TRUCK_DEPLOYING ? "deploying" : "packing up", floatmax(g_truck_until[side] - get_gametime(), 0.0));
				st_menu_row(STM_GAP, "Truck", note, "Busy: wait for it.");
			}
		}
		return;
	}
	if (tab == ST_TAB_RESEARCH)
	{
		new bool:lab = lab_ready(side);
		if (!lab)
		{
			st_menu_row(STM_HEAD, "Build a Research Lab first", "");
		}
		// twelve rows with Close are the most a page shows, and the heading, "More research" and Cancel need theirs
		new offered = 0, at = 0;
		for (new item = 1; item <= SB_RES_ITEMS; item++)
		{
			offered += res_need(item) >= 0 ? 1 : 0;
		}
		new each = offered <= SB_RES_PAGE + 1 ? offered : SB_RES_PAGE, first = max(page, 0) * each;
		new tip[96];
		for (new item = 1; item <= SB_RES_ITEMS; item++)
		{
			new need = res_need(item);
			if (need < 0)
			{
				continue;   // not in this milestone: hidden, not greyed (19)
			}
			at++;
			if (at <= first || at > first + each)
			{
				continue;   // on another page
			}
			new action[8], flags = 0, prog = -1;
			formatex(action, charsmax(action), "r%d", item);
			if (st_research_done(side, item))
			{
				copy(note, charsmax(note), "done");
				flags = STM_SEL;
				prog = 100;
			}
			else if (g_res_item[side] == item)
			{
				new left = floatround(float(g_res_time[item]) * float(g_res_full[side] - g_res_work[side]) / float(max(g_res_full[side], 1)), floatround_ceil);
				formatex(note, charsmax(note), lab ? "%d%%, %d s" : "%d%%, paused", St_CapPercent(g_res_work[side], g_res_full[side]), left);
				prog = St_CapPercent(g_res_work[side], g_res_full[side]);
			}
			else if (need > 0 && !st_research_done(side, need))
			{
				formatex(note, charsmax(note), "Needs %s", g_res_name[need]);
			}
			else if (g_res_item[side])
			{
				copy(note, charsmax(note), "One at a time");
			}
			else if (!lab)
			{
				copy(note, charsmax(note), "Needs a Research Lab");
			}
			else
			{
				new lacks = st_credits_short(side, g_res_cost[item]);
				if (st_phase() != ST_PHASE_PLAY)
				{
					copy(note, charsmax(note), "Once the match is live");
				}
				else if (lacks > 0)
				{
					formatex(note, charsmax(note), "%d credits short", lacks);
				}
				else
				{
					formatex(note, charsmax(note), "%c%d  %d s", 0xA2, g_res_cost[item], g_res_time[item]);
					flags = STM_ON;
				}
			}
			formatex(tip, charsmax(tip), "%s: %d credits, %d seconds at a finished Research Lab.", g_res_name[item], g_res_cost[item], g_res_time[item]);
			// what a weapon research opens (st_kits.inc) says more than its name
			if (item == 2)      // Improved Arms
			{
				formatex(tip, charsmax(tip), "%d cr, %d s. Opens: Engineer's Benelli, Marksman's STEYR, Medic's MP7.", g_res_cost[item], g_res_time[item]);
			}
			else if (item == 11)   // Energy Weapons
			{
				formatex(tip, charsmax(tip), "%d cr, %d s. Opens: the Heavy's Red Laser MG42, Laser Rifle (Assault, Recon).", g_res_cost[item], g_res_time[item]);
			}
			st_menu_row(flags, g_res_name[item], note, tip, action, prog);
			st_menu_verb("Research");
		}
		if (offered > first + each)
		{
			formatex(note, charsmax(note), "%d more", offered - first - each);
			st_menu_row(STM_ON | STM_MORE | STM_GAP, "More research", note, "", "rmore");
		}
		if (g_res_item[side])
		{
			new back = St_ResearchRefund(g_res_paid[side], g_res_work[side], g_res_full[side], pct(g_cv_res_refund), pct(g_cv_res_partial));
			new label[28];
			formatex(label, charsmax(label), "Cancel %s", g_res_name[g_res_item[side]]);
			formatex(note, charsmax(note), "%c%d back", 0xA2, back);
			st_menu_row(STM_ON | STM_CONFIRM | STM_RED | STM_GAP, label, note, "Stops it: part of the price comes back.", "rc");
			st_menu_verb("Cancel");
		}
		return;
	}
	if (tab == ST_TAB_RAZE)
	{
		new bool:here = at_truck(id);
		new shown = 0;
		for (new s = 0; s < SB_MAX && shown < 10; s++)
		{
			if (!g_ent[s] || g_side[s] != side || g_kind[s] == ST_KIND_TRUCK || g_state[s] == ST_BSTATE_WRECK || St_KindBarricade(g_kind[s]))
			{
				continue;
			}
			new label[28], action[16], letter[4], zname[4], Float:org[3], Float:r, Float:h, b, st0;
			pev(g_ent[s], pev_origin, org);
			new z = zone_of_point(org);
			letter[0] = EOS;
			if (z && st_zone_info(z, zname, charsmax(zname), org, r, h, b, st0))
			{
				formatex(letter, charsmax(letter), "%c", st_zone_info(z, zname, charsmax(zname), org, r, h, b, st0));
			}
			formatex(label, charsmax(label), "%s%s%s%s", g_state[s] == ST_BSTATE_FRAME ? "Frame: " : "", g_kname[g_kind[s]], letter[0] ? " - " : "", letter);
			formatex(action, charsmax(action), "z%d:%d", s, g_ent[s]);
			new pctv = floatround(100.0 * g_hp[s] / floatmax(g_maxhp[s], 1.0));
			if (g_state[s] == ST_BSTATE_RAZING)
			{
				formatex(note, charsmax(note), "razing %.0f s", floatmax(g_until[s] - get_gametime(), 0.0));
				st_menu_row(here ? STM_ON : 0, label, here ? note : "Go to your truck", "Being razed: choose it to keep it.", action, pctv);
				st_menu_verb("Keep it");
			}
			else
			{
				new back = St_RazeRefund(g_cost[s], false, g_state[s] == ST_BSTATE_DONE, floatround(g_hp[s]), floatround(g_maxhp[s]),
					pct(g_cv_raze_refund), pct(g_cv_raze_frame), pct(g_cv_raze_hurt));
				if (back > 0)
				{
					formatex(note, charsmax(note), "%c%d back", 0xA2, back);
				}
				else
				{
					copy(note, charsmax(note), "nothing back");
				}
				st_menu_row(here ? (STM_ON | STM_CONFIRM | STM_RED) : 0, label, here ? note : "Go to your truck",
					"Razed after a countdown, with no blast; it can be shot meanwhile. Choose it again to keep it.", action, pctv);
				st_menu_verb("Raze");
			}
			shown++;
		}
		if (!shown)
		{
			st_menu_row(0, "Nothing to raze", "", "Your side's buildings and frames show here. Barricades: .raze at your aim.");
		}
	}
}

public st_menu_status(id)
{
	if (!active() || !st_is_commander(id))
	{
		return;
	}
	new side = st_side(id);
	if (g_res_item[side])
	{
		new value[16];
		formatex(value, charsmax(value), "%d%%", St_CapPercent(g_res_work[side], g_res_full[side]));
		st_menu_chip(STM_TONE_ACCENT, "LAB", value);
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!active())
	{
		return;
	}
	new side = st_side(id);
	if (tab == -1)
	{
		menu_ctx_do(id, ent, action);
		return;
	}
	if (equal(action, "rmore"))
	{
		st_menu_page(id, page + 1);
		return;
	}
	if (equal(action, "bmore"))
	{
		st_menu_page(id, 2);
		return;
	}
	if (equal(action, "defs"))
	{
		st_menu_page(id, 1);
		return;
	}
	if (equal(action, "truck"))
	{
		if (st_is_commander(id))
		{
			truck_toggle(id);
		}
		return;
	}
	if (action[0] == 'b')
	{
		new kind = str_to_num(action[1]);
		new why[34];
		if (kind < ST_KIND_BARRACKS || kind > ST_KINDS)
		{
			return;
		}
		menu_why(id, kind, why, charsmax(why));
		if (why[0])
		{
			st_menu_note(id, STM_NOTE_REFUSED, "%s", why);
			return;
		}
		st_menu_close(id);   // the world is his now: the ghost stands at his aim, or under his cursor in the command view
		if (!kit_take(id, kind))
		{
			ghost_on(id, kind);
			place_start(id);
		}
		return;
	}
	if (action[0] == 'r' && action[1] == 'c')
	{
		new back = research_cancel(id, side);
		if (back >= 0)
		{
			st_menu_note(id, STM_NOTE_DONE, "Research cancelled: %d credits back.", back);
		}
		return;
	}
	if (action[0] == 'r')
	{
		new what = str_to_num(action[1]);
		new why = research_start(id, side, what);
		if (why == ST_PLACE_OK)
		{
			st_menu_note(id, STM_NOTE_DONE, "Research started: %s.", g_res_name[what]);
		}
		else
		{
			st_menu_note(id, STM_NOTE_REFUSED, "%s", why == ST_PLACE_CREDITS ? g_reason[ST_PLACE_CREDITS] : "It cannot start now.");
		}
		return;
	}
	if (action[0] == 'z')
	{
		new colon = contain(action, ":");
		if (colon < 0)
		{
			return;
		}
		new s = str_to_num(action[1]), e = str_to_num(action[colon + 1]);
		if (s < 0 || s >= SB_MAX || g_ent[s] != e || g_side[s] != side)
		{
			st_menu_note(id, STM_NOTE_REFUSED, "That building is gone.");
			return;
		}
		new bool:was = g_state[s] == ST_BSTATE_RAZING;
		raze_start(id, s);
		st_menu_note(id, STM_NOTE_DONE, was ? "Kept: the raze is called off." : "Razing it.");
	}
	#pragma unused page
}

/// E on one of the side's buildings, frames or its truck, or on a node: the heading and what can be done.
public st_menu_ctx(id, ent, kind)
{
	if (!active())
	{
		return;
	}
	new side = st_side(id);
	new bool:cmdr = st_is_commander(id);
	new note[34], title[40], sub[40];
	if (kind == ST_CTX_NODE)
	{
		new node = st_menu_ctx_place(id);
		if (!node)
		{
			return;
		}
		new owner = st_node_owner(node);
		if (owner == 0)
		{
			if (cmdr)
			{
				menu_why(id, ST_KIND_REFINERY, note, charsmax(note));
				if (!note[0])
				{
					formatex(note, charsmax(note), "%c%d", 0xA2, g_kcost[ST_KIND_REFINERY]);
				}
				st_menu_row(note[0] == 0xA2 ? STM_ON : 0, "Place a refinery", note, "", "refinery");
			}
			else
			{
				st_menu_row(0, "Place a refinery", "Your commander does it", "");
			}
		}
		return;
	}
	if (kind == ST_CTX_TRUCK)
	{
		new ent2 = g_truck_veh[side];
		if (cmdr && ent2 && ent2 == ent && truck_standing(side))
		{
			new st = g_truck_state[side];
			if (st == ST_TRUCK_DEPLOYED)
			{
				st_menu_row(STM_ON | STM_CONFIRM, "Undeploy", "to drive it", "", "truck");
			}
			else if (st == ST_TRUCK_DRIVING)
			{
				st_menu_row(STM_ON, "Deploy here", "", "", "truck");
			}
			else
			{
				formatex(note, charsmax(note), "%s %.0f s", st == ST_TRUCK_DEPLOYING ? "deploying" : "packing up", floatmax(g_truck_until[side] - get_gametime(), 0.0));
				st_menu_row(0, "Truck", note, "");
			}
		}
		return;
	}
	if (kind != ST_CTX_BUILDING && kind != ST_CTX_FRAME)
	{
		return;
	}
	new s = slot_of(ent);
	if (s < 0 || g_side[s] != side)
	{
		return;
	}
	new pctv = floatround(100.0 * g_hp[s] / floatmax(g_maxhp[s], 1.0));
	copy(title, charsmax(title), g_kname[g_kind[s]]);
	if (g_state[s] == ST_BSTATE_FRAME)
	{
		formatex(title, charsmax(title), "%s frame", g_kname[g_kind[s]]);
		formatex(sub, charsmax(sub), "building %d%%%s", St_CapPercent(g_work[s], g_full[s]), g_outside[s] ? "  paused" : "");
		st_menu_row(STM_ON, "Build it up", "hold E", "", "work");
	}
	else if (g_state[s] == ST_BSTATE_RAZING)
	{
		formatex(sub, charsmax(sub), "razing  %.0f s", floatmax(g_until[s] - get_gametime(), 0.0));
	}
	else
	{
		formatex(sub, charsmax(sub), "%d/%d  %d%%", floatround(g_hp[s]), floatround(g_maxhp[s]), pctv);
		if (g_hp[s] < g_maxhp[s])
		{
			st_menu_row(STM_ON, "Repair it", "hold E", "", "work");
		}
		if (g_kind[s] == ST_KIND_LAB && cmdr)
		{
			st_menu_row(STM_ON, "Research", g_res_item[side] ? "under way" : "", "", "lab");
		}
	}
	st_menu_title(title, sub);
	if (cmdr && g_kind[s] != ST_KIND_TRUCK)
	{
		new bool:here = at_truck(id);
		new action[16];
		formatex(action, charsmax(action), "z%d:%d", s, g_ent[s]);
		if (g_state[s] == ST_BSTATE_RAZING)
		{
			st_menu_row(here ? STM_ON : 0, "Keep it", here ? "stop the raze" : "At your truck only", "", action);
		}
		else
		{
			new back = St_RazeRefund(g_cost[s], St_KindBarricade(g_kind[s]), g_state[s] == ST_BSTATE_DONE, floatround(g_hp[s]), floatround(g_maxhp[s]),
				pct(g_cv_raze_refund), pct(g_cv_raze_frame), pct(g_cv_raze_hurt));
			if (here)
			{
				formatex(note, charsmax(note), back > 0 ? "%c%d back" : "nothing back", 0xA2, back);
			}
			else
			{
				copy(note, charsmax(note), "At your truck only");
			}
			st_menu_row(here ? (STM_ON | STM_RED | STM_CONFIRM) : 0, "Raze", note, "", action);
		}
	}
}

menu_ctx_do(id, ent, const action[])
{
	new side = st_side(id);
	if (equal(action, "work"))
	{
		st_menu_close(id);
		st_notify(id, ST_NK_BUILDING, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Build it up", "", "Hold E on it (or swing the build tool) to build it up and repair it.");
		return;
	}
	if (equal(action, "lab"))
	{
		st_menu_open(id, ST_TAB_RESEARCH);
		return;
	}
	if (equal(action, "truck"))
	{
		truck_toggle(id);
		st_menu_close(id);
		return;
	}
	if (equal(action, "refinery"))
	{
		if (!may_place(id, ST_KIND_REFINERY))
		{
			st_menu_note(id, STM_NOTE_REFUSED, "Go to your command truck to build.");
			return;
		}
		st_menu_close(id);
		ghost_on(id, ST_KIND_REFINERY);
		place_start(id);
		return;
	}
	if (action[0] == 'z')
	{
		new colon = contain(action, ":");
		new s = str_to_num(action[1]);
		if (colon < 0 || s < 0 || s >= SB_MAX || g_ent[s] != str_to_num(action[colon + 1]) || g_side[s] != side || g_ent[s] != ent)
		{
			return;
		}
		raze_start(id, s);
		st_menu_close(id);
	}
}

/* ---- the AI commander's hands (3.8; st_aicmdr.amxx calls these) and the tables read as data ------------------------------
 * Every rule, price and limit is a human commander's: place_check, st_ai_spend (the reserve kept), the frames, the caps, the truck's.
 * What differs: no body has to stand at the truck, and nothing here works for a side whose chair the AI does not hold. */

/// st_ai_place(side, kind, Float:origin[3], Float:yaw, bool:commit): the verdict (ST_PLACE_*); commit: the frame stands when it is OK.
public nat_ai_place(plugin, params)
{
	new side = get_param(1), kind = get_param(2);
	if (!active() || !st_ai_commander(side) || kind < ST_KIND_BARRACKS || kind > ST_KINDS || kind == ST_KIND_SENTRY || kind == ST_KIND_PAD)
	{
		return ST_PLACE_NOTRUCK;
	}
	new Float:org[3], Float:yaw = get_param_f(4), node;
	get_array_f(3, org, 3);
	g_ai_side = side;
	new why = place_check(0, kind, org, yaw, node);
	g_ai_side = 0;
	if (why != ST_PLACE_OK || !get_param(5))
	{
		return why;
	}
	new cost = g_kcost[kind];
	if (cost > 0 && !st_ai_spend(side, cost))
	{
		return ST_PLACE_CREDITS;
	}
	new s = make(kind, side, org, yaw, false, cost, node, true);
	if (s < 0)
	{
		st_pool_add(side, cost);
		return ST_PLACE_CAP;
	}
	g_ai_place_at[side] = get_gametime() + get_pcvar_float(g_cv_place_cd);
	emit_sound(g_ent[s], CHAN_AUTO, SB_SND_PLACE, VOL_NORM, ATTN_NORM, 0, PITCH_NORM);
	if (!St_KindBarricade(kind))
	{
		st_notify(ST_TO_SIDE(side), ST_NK_BUILDING, ST_NL_INFO, side, "Frame placed", "", "The AI commander placed a %s (%d credits). Build it up with your build tool (or hold E on it).", g_kname[kind], cost);
	}
	return ST_PLACE_OK;
}

/// st_ai_raze(side, ent): the AI razes a finished building of its side (never the truck). 1 when it began.
public nat_ai_raze(plugin, params)
{
	new side = get_param(1), ent = get_param(2);
	if (!active() || !st_ai_commander(side) || st_phase() != ST_PHASE_PLAY || ent <= 0)
	{
		return 0;
	}
	for (new s = 0; s < SB_MAX; s++)
	{
		if (g_ent[s] == ent)
		{
			if (g_side[s] != side || g_kind[s] == ST_KIND_TRUCK || g_state[s] != ST_BSTATE_DONE)
			{
				return 0;
			}
			raze_begin(s);
			return 1;
		}
	}
	return 0;
}

/// st_ai_research(side, item): ST_PLACE_OK when it started.
public nat_ai_research(plugin, params)
{
	new side = get_param(1);
	if (!active() || !st_ai_commander(side) || st_phase() != ST_PHASE_PLAY)
	{
		return ST_PLACE_NEEDS;
	}
	return research_start(0, side, get_param(2));
}

/// st_ai_truck(side, bool:deploy): deploys the truck where it stands or packs it up; ST_TDEP_OK, or why not.
public nat_ai_truck(plugin, params)
{
	new side = get_param(1), bool:deploy = get_param(2) != 0;
	if (!active() || !st_ai_commander(side) || !g_truck_veh[side] || !truck_standing(side) || st_phase() != ST_PHASE_PLAY)
	{
		return ST_TDEP_COMMANDER;
	}
	new ent = g_truck_veh[side], st = g_truck_state[side];
	new Float:secs = floatmax(get_pcvar_float(g_cv_truck_deploy), 0.0);
	if (!deploy)
	{
		new why = St_TruckUndeployWhy(true, st);
		if (why == ST_TDEP_OK)
		{
			g_truck_state[side] = ST_TRUCK_UNDEPLOYING;
			g_truck_until[side] = get_gametime() + secs;
			st_truck_report(side, true, false);
			st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_WARN, side, "Truck packing up", "", "The AI commander moves the command truck to safety: no build area or income until it deploys again.");
		}
		return why;
	}
	new Float:org[3], Float:speed;
	pev(ent, pev_origin, org);
	pev(ent, pev_fuser2, speed);
	new least = floatround(floatcos(floatclamp(get_pcvar_float(g_cv_truck_slope), 0.0, 89.0), degrees) * 1000.0);
	new z = zone_of_point(org);
	new why = St_TruckDeployWhy(true, st, floatround(speed), truck_ground(ent), least, enemy_dist(side, org), get_pcvar_num(g_cv_truck_gap),
		z && St_IsFoe(side, st_zone_owner(z)));
	if (why == ST_TDEP_OK)
	{
		g_truck_state[side] = ST_TRUCK_DEPLOYING;
		g_truck_until[side] = get_gametime() + secs;
		st_vehicle_deploy(ent, true);
		st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_INFO, side, "Truck deploying", "", "The AI commander is deploying the command truck: %.0f seconds.", secs);
	}
	return why;
}

/// st_ai_truck_driver(side, id): the bot that may take the command truck's wheel while the AI commands (0 nobody).
public nat_ai_truck_driver(plugin, params)
{
	new side = get_param(1), id = get_param(2);
	if (!St_IsSide(side))
	{
		return 0;
	}
	g_ai_driver[side] = (id >= 1 && id <= g_maxplayers && is_user_connected(id)) ? id : 0;
	if (active())
	{
		truck_driver(side);
	}
	return 1;
}

/// st_build_kind(kind, name[], len, &cost, &cap, &Float:hx, &Float:hy): a building kind's numbers; 0 for no such kind.
public nat_build_kind(plugin, params)
{
	new kind = get_param(1);
	if (kind < 1 || kind > ST_KINDS)
	{
		return 0;
	}
	if (kind == ST_KIND_ATGUN)
	{
		g_kcap[kind] = get_pcvar_num(g_cv_at_max);
	}
	set_string(2, g_kname[kind], get_param(3));
	set_param_byref(4, kind_cost(kind));
	set_param_byref(5, g_kcap[kind]);
	set_float_byref(6, g_khx[kind]);
	set_float_byref(7, g_khy[kind]);
	return 1;
}

/// st_build_count(side, kind, &frames): a side's standing buildings of a kind, frames counted in; frames: all its frames.
public nat_build_count(plugin, params)
{
	new frames, bars, kind = get_param(2);
	new n = (kind >= 1 && kind <= ST_KINDS) ? side_counts(get_param(1), kind, frames, bars) : 0;
	set_param_byref(3, frames);
	return n;
}

/// st_research_item(item, name[], len, &cost, &secs, &need): a research item's numbers; 0 past the last, -1 one that is not offered.
public nat_research_item(plugin, params)
{
	new item = get_param(1);
	if (item < 1 || item > SB_RES_ITEMS)
	{
		return 0;
	}
	set_string(2, g_res_name[item], get_param(3));
	set_param_byref(4, g_res_cost[item]);
	set_param_byref(5, g_res_time[item]);
	set_param_byref(6, max(res_need(item), 0));
	return res_need(item) < 0 ? -1 : 1;
}
