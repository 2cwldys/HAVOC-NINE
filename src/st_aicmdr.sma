/*
 * st_aicmdr.amxx -- STRATEGY's AI commander (docs\STRATEGY.txt 3.8): what sits in a side's chair when no human wants it.
 *
 * The core (ts_strategy) gives and takes the chair (st_ai_commander_changed: a vote, .aicommander, a side with no human, an admin); this
 * plugin plays it. It has no player slot and no body. It acts only through the natives a commander's window ends in, so every rule,
 * price, cap and the respawn reserve hold for it, and it sees of the enemy only what its side's radar shows (st_side_sees, _knows).
 *
 * THE WORK IS SPREAD: a tick every 0.1 s does one small job of one side (a job list, run through once in 1.4 to 4 seconds by
 * st_ai_difficulty), plus a slice of the drive net's reading and of a way field. The jobs: what stands and what is threatened; who is
 * there; what to build and where; research; squads; vehicles and crews; the operation; everyone's orders; the marks and the humans;
 * the command truck and the Lance.
 *
 * THE WAYS come from the map's drive net (maps\<map>_drive.txt, st_units' drivers' own): a breadth-first field from a goal gives every
 * point its way there. One from each base for good, and a few a side for its plans. The enemy's likely approach to a thing of ours is the
 * way from the thing down the field of the enemy's base; towers stand on it, where it is narrow and where many such ways meet. A
 * soldier's long walk goes leg by leg down the field of its goal (msscript finds a way of about 4500 units at a time). A map without
 * the file: straight lines.
 *
 * THE SIDE'S AI is shared out by role: a third of the bots stay free (rcbot's own plan builds, clears, captures and guards), builders for
 * the frames, crews for the vehicles, a reserve that defends, and the rest are the operation: it gathers at a rally point, may send a part
 * round the flank, attacks together, and goes back when it has lost. A target that beat it is left alone for a while. Humans are never
 * ordered: they see the marks (attack, rally, defend), a line that says why, and now and then a hint for their class (.aihints).
 *
 * The decisions as arithmetic are include\st_aicmdr.inc, tested by tools\strategy\st_aicmdr.test.mjs. amx_st_ai says what it thinks;
 * st_ai_log 1 writes it to logs\st_ai. st_aitest.amxx plays AI against AI by itself.
 *
 * GPLv3, as the rest of the plugins (LICENSE.md).
 */
#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsm_api>
#include <st_api>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_field>
#include <st_squads>
#include <st_lance>
#include <st_aicmdr>
#include <st_aiplan>
#include <st_side>
#include <st_guide>

#pragma semicolon 1

#define PLUGIN  "Strategy AI Commander"
#define VERSION "1.0"
#define AUTHOR  "HAVOC 9"

#define SA_TICK     0.1
#define SA_LIVES    3.0            // seconds between two looks at which sides still fight (three or four sides)
#define SA_TASK     77310
#define SA_NODES    16000          // points of the drive net
#define SA_LINKS    130000         // its links, each way one
#define SA_BRIDGES  8
#define SA_SOLID    -2        // the engine's CONTENTS_SOLID
#define SA_LINES    500            // lines of its file read a tick
#define SA_SPREAD   900            // points a way field grows by a tick
#define SA_LATE     2048           // points put off while a field grows (at the nests)
#define SA_CELL     512.0          // the grid the nearest point is looked up in
#define SA_GRID     128
#define SA_ENTS     8192
#define SA_UNITS    96
#define SA_FOES     64
#define SA_AAS      6    // enemy Anti-Air Towers it keeps in mind
#define SA_FRAMES   8
#define SA_SPOTS    64
#define SA_FAILS    8
#define ST_SLOTS    129            // player ids 1..128
#define SA_LEG      3200.0         // a soldier's leg
#define SA_VREACH   3500.0         // an enemy this near keeps the gunner in a vehicle that stands
#define SA_NEAR     900.0          // at the rally point
#define SA_PADWAY   128            // pieces of a new factory's
#define SA_LANES    512            // pieces of the ways out of the base it keeps open
#define SA_WAYS     512            // points looked at for them
#define SA_LANE     14             // ... so many of the net's steps long
#define SA_ROOM_LEAST 120          // ... when the base is full: it passes
#define SA_ROOM     200            // half of what a way out needs: the tank is 170 wide and turns
#define SA_THREAT   1800.0         // an enemy this near a thing of ours threatens it
#define SA_PROBES   4              // places tried a job
#define SA_SUMS     16             // measure()'s sums
#define SA_LOOKS    8              // good places weighed against each other before the best is taken
#define SA_K_ZONE   100000         // a post's key: a zone ...
#define SA_K_SITE   300000         // ... a node it wants back, held before anything is built there again
#define SA_K_HELP   200000         // ... a place that needs help now (a zone's, 0: the worst threat); below them an entity
#define SA_K_MATES  250000         // ... one of its own people under fire (st_ai_help): where he is now
#define SA_CRYREACH 3500.0         // those nearer than this go to him
#define SA_CRYLOOK  3              // people looked at a piece of its thinking
#define SA_POSTS    32             // posts a side fills at the most
#define SA_SKEEP    40             // posts whose guard spots a side remembers
#define SA_SMEN     4              // spots a post
#define SA_STRY     24             // tried for them: three rings of eight, three every 0.4 seconds
#define SA_LOSTS    24             // buildings it lost, remembered
#define SA_LOSTNEAR 1500.0         // the same place
#define SA_HOME     4500.0         // this near the truck a vehicle is still at the base
#define SA_FORWARD  14             // no barracks of its own nearer the enemy's base than so many of the net's steps
#define SA_ORDERS   16             // orders given a job, at the most

// the way fields
#define SA_F_BASE   0              // + side - 1: to that side's base
#define SA_F_OP     (ST_SIDES)              // + side - 1: to its operation's target
#define SA_F_FLANK  (ST_SIDES * 2)              // ... to its flank's point
#define SA_F_DEF    (ST_SIDES * 3)              // ... to what its reserve defends
#define SA_F_SECOND (ST_SIDES * 4)              // ... to its second group's zone
#define SA_FIELDS   (ST_SIDES * 5)

// a unit's role
#define SA_R_FREE   0
#define SA_R_OP     1
#define SA_R_FLANK  2
#define SA_R_RES    3
#define SA_R_BUILD  4
#define SA_R_DRIVE  5
#define SA_R_GUN    6
#define SA_R_TRUCK  7
#define SA_R_POST   9              // on a post: a guard, a zone's holder, a truck's escort (g_rarg: its key)
#define SA_R_AIR   10              // in an aircraft of the AI's, or on the way to it: pilot, gunner, rider (g_rarg: the aircraft)
#define SA_R_SCOUT 11              // sent to look at a place nobody has seen for a while (st_ai_scout)
#define SA_R_WALKER 12             // a bot in the Mech walker, or on the way to it (g_rarg: the walker; st_ai_walker)
#define SA_R_SECOND 8              // in the second group

// the jobs, in turn
enum
{
	SA_J_ASSETS = 0,
	SA_J_UNITS,
	SA_J_WANT,
	SA_J_PLACE,
	SA_J_RESEARCH,
	SA_J_PLACE2,
	SA_J_SQUADS,
	SA_J_VEHICLES,
	SA_J_OP,
	SA_J_PLACE3,
	SA_J_ROLES,
	SA_J_ORDERS,
	SA_J_HUMANS,
	SA_J_TRUCK,
	SA_JOBS
};

// the marks' slots it uses
#define SA_M_ATTACK 0
#define SA_M_RALLY  1
#define SA_M_DEFEND 2

/* ---- the net ------------------------------------------------------------------------------------------------------------ */
new g_nn;                          // points read (1 .. g_nn)
new g_nl;                          // links read
new Float:g_nx[SA_NODES], Float:g_ny[SA_NODES], Float:g_nz[SA_NODES];
new g_nhead[SA_NODES];             // a point's first link
new g_ndeg[SA_NODES];
new g_lto[SA_LINKS], g_lnext[SA_LINKS];
new g_ghead[SA_GRID * SA_GRID], g_gnext[SA_NODES];
new g_file;                        // the net's file while it is read
new bool:g_net;                    // the net is whole
new g_field[SA_FIELDS][SA_NODES];  // steps to the field's goal, -1 none
new g_fgoal[SA_FIELDS];            // its goal's point
new bool:g_fready[SA_FIELDS], bool:g_fwant[SA_FIELDS];
new g_bf = -1, g_bq[SA_NODES], g_bhead, g_btail;

/* ---- the sides ---------------------------------------------------------------------------------------------------------- */
new g_foe[ST_SIDES + 1];             // the enemy its plan is made against (foe_of)
new g_cv_foes;
new Float:g_foeat[ST_SIDES + 1], Float:g_foenext[ST_SIDES + 1];   // since when; when it weighs them again
new g_kfoe[ST_SIDES + 1];            // that enemy's buildings it knows (g_kbld: every enemy's)
new g_lives, Float:g_livesat;        // three or four sides: those that still fight, bit side; when that was looked at
new bool:g_turn2, Float:g_turnat;    // three or four sides: a second side thinks in the next frame; the frame one thought in last
new bool:g_on[ST_SIDES + 1];
new Float:g_next[ST_SIDES + 1];
new g_job[ST_SIDES + 1];
new Float:g_began[ST_SIDES + 1];
new g_cycle[ST_SIDES + 1];
// what stands
new g_zown[ST_SIDES + 1], g_zfree[ST_SIDES + 1];         // zones held, zones nobody holds
new g_bar[ST_SIDES + 1], g_ref[ST_SIDES + 1], g_fac[ST_SIDES + 1], g_lab[ST_SIDES + 1], g_dep[ST_SIDES + 1];   // finished ones
// WHERE GUARDS STAND (st_ai_posts), by side and post: its key, when they were found, how many, which way the enemy comes, the spots; the search under way
new g_sk[ST_SIDES + 1][SA_SKEEP], Float:g_skt[ST_SIDES + 1][SA_SKEEP], g_skn[ST_SIDES + 1][SA_SKEEP], Float:g_skyaw[ST_SIDES + 1][SA_SKEEP];
new Float:g_skp[(ST_SIDES + 1) * SA_SKEEP * SA_SMEN][3];
new g_sj[ST_SIDES + 1], g_sji[ST_SIDES + 1], Float:g_sjat[ST_SIDES + 1][3], g_sjs[ST_SIDES + 1][SA_SMEN], Float:g_sjp[(ST_SIDES + 1) * SA_SMEN][3];
// WHERE ITS DEAD BOTS COME BACK (st_ai_spawns): a spawn point for each purpose (ST_ASP_*, 0 none), how far that is from the place under attack (-1 none)
new g_spn[ST_SIDES + 1][ST_ASP_BUILD + 1], g_spdist[ST_SIDES + 1];
// the zone for each of those that is nearer than the spawn point (st_zone_spawns, 0 none), how far each is, and the vehicles at the base without a crew
new bool:g_2van[ST_SIDES + 1];   // the second group is a vanguard: its zone opens when the attack's falls (st_ai_tempo)
new bool:g_retake[ST_SIDES + 1], g_cv_retake;   // the attack is after the key zone, which the enemy holds: all together, from its own nearest zone (st_ai_retake)
new g_zsp[ST_SIDES + 1][ST_ASP_BUILD + 1], g_zspd[ST_SIDES + 1][ST_ASP_BUILD + 1], g_zback[ST_SIDES + 1], g_spd[ST_SIDES + 1][ST_ASP_BUILD + 1], g_vidle[ST_SIDES + 1];
new g_frn[ST_SIDES + 1], g_fre[ST_SIDES + 1][SA_FRAMES];
new g_front[ST_SIDES + 1];                    // its zone nearest the enemy's base
new g_kbld[ST_SIDES + 1];                     // enemy buildings it knows
new Float:g_bhp[ST_MAX_BUILDINGS + 1];
new Float:g_fsince[ST_MAX_BUILDINGS + 1];   // since when it is a frame (0: it is none), for the log
// WHAT IT DOES NOW (StAp_Stance) and what that is judged by
new g_stance[ST_SIDES + 1], Float:g_stat[ST_SIDES + 1], Float:g_waitat[ST_SIDES + 1], g_alive[ST_SIDES + 1], g_fseen[ST_SIDES + 1], g_fly[ST_SIDES + 1], g_empty[ST_SIDES + 1];
new Float:g_aprog[ST_SIDES + 1], g_anow[ST_SIDES + 1], g_apeak[ST_SIDES + 1];   // the running attack: when something was last won, men there now, enemies there at the most
new g_xforce[ST_SIDES + 1][SA_FAILS], g_xfoes[ST_SIDES + 1][SA_FAILS];          // what a failed attack was made with, what stood there
// how well it does, for the log (MEASURE): seconds to the first research, to Logistics Management, to the first Supply Depot; and sums, a second each
new g_mfirst[ST_SIDES + 1][3], g_mpeak[ST_SIDES + 1], Float:g_msum[ST_SIDES + 1][SA_SUMS], Float:g_mlast[ST_SIDES + 1];

// THE PLAN (st_aiplan.inc): the phase, what it is told of the supplies, the places it lost, why a place was chosen
new g_phase[ST_SIDES + 1], g_ztheirs[ST_SIDES + 1], g_sup[ST_SIDES + 1], g_bare[ST_SIDES + 1], Float:g_bareat[ST_SIDES + 1][3], g_store[ST_SIDES + 1], bool:g_supon[ST_SIDES + 1], bool:g_held[ST_SIDES + 1];
new Float:g_ambush[ST_SIDES + 1][3], g_lostto[ST_SIDES + 1], g_viafor[ST_SIDES + 1][8];   // where the last supply truck was lost, the place it went to, the trucks sent round it
// THE ARTILLERY'S FIRE PLAN (st_ai_shells): its own mark among the side's (slot + 1, 0 none), where, since when, on what (a building's number, 0 men)
#define SA_SHSLOT 3                // the first slot it looks at; 0 to 2 are g_mkind's, the designators fill theirs from the last down
new g_shslot[ST_SIDES + 1], Float:g_shat[ST_SIDES + 1][3], Float:g_shsince[ST_SIDES + 1], g_shon[ST_SIDES + 1], g_shells[ST_SIDES + 1];
// WALLS (st_ai_walls): where its buildings were attacked, the way they came from (degrees), how often, the last time, the pieces put there, the refused tries
#define SA_HITS 10
new Float:g_hitat[ST_SIDES + 1][SA_HITS][3], Float:g_hityaw[ST_SIDES + 1][SA_HITS], g_hits[ST_SIDES + 1][SA_HITS], Float:g_hitt[ST_SIDES + 1][SA_HITS], g_hitput[ST_SIDES + 1][SA_HITS], g_hitno[ST_SIDES + 1][SA_HITS];
new Float:g_wallnext[ST_SIDES + 1], g_wallsput[ST_SIDES + 1], g_frwall[ST_SIDES + 1];   // the last: how many of its frames (the last ones of g_fre) are barricades
// THE MUTANTS ON THE WAY (st_ai_march): those the side sees now; the places where it saw them (a nest once there are enough); a man's march
#define SA_BEASTS 24
#define SA_NESTS  10
new g_ben[ST_SIDES + 1], Float:g_bepos[ST_SIDES + 1][SA_BEASTS][3], Float:g_nepos[ST_SIDES + 1][SA_NESTS][3], g_neseen[ST_SIDES + 1][SA_NESTS], Float:g_net_at[ST_SIDES + 1][SA_NESTS];
new g_nemask[ST_SIDES + 1], g_fnest[SA_FIELDS];      // which of them are nests now; and were when a field was grown
new g_mst[SA_ENTS], g_mser[SA_ENTS], Float:g_mwait[SA_ENTS], Float:g_mlook[SA_ENTS], Float:g_mfight[SA_ENTS];   // steps to the target, the attack, seconds waited, when last, seconds spent on mutants
new g_nmark[SA_NODES], g_dq[SA_LATE], g_df[SA_LATE], g_dh, g_dt;   // the growing field: points at a nest (2: already put off), those put off and where from
new g_mheld[ST_SIDES + 1], g_mfought[ST_SIDES + 1];  // for the log
new g_pack[ST_SIDES + 1], g_closed[ST_SIDES + 1];   // the steps within which most of an attack are; how often one waited for the others
new g_cser[SA_ENTS], Float:g_cwait[SA_ENTS], Float:g_cat[SA_ENTS];   // the attack a man waited in, how long, when last
new bool:g_labuse[ST_SIDES + 1];
new g_front2[ST_SIDES + 1], g_wreason[ST_SIDES + 1][96], g_said[ST_SIDES + 1], g_trucklost[ST_SIDES + 1], Float:g_trucklostat[ST_SIDES + 1], Float:g_buyat[ST_SIDES + 1], g_deliv[ST_SIDES + 1], g_dropped[ST_SIDES + 1];
new g_bown[ST_MAX_BUILDINGS + 1], g_bokind[ST_MAX_BUILDINGS + 1], g_boent[ST_MAX_BUILDINGS + 1], Float:g_bopos[ST_MAX_BUILDINGS + 1][3];
new g_yard[ST_SIDES + 1], g_ytry[ST_SIDES + 1], g_ygood[ST_SIDES + 1], g_ybest[ST_SIDES + 1], Float:g_yat[ST_SIDES + 1][3], Float:g_yyaw[ST_SIDES + 1], g_ywhy[ST_SIDES + 1][96];   // the ground kept for the factory: 0 being looked for, 1 kept, 2 none found, 3 built on
new g_ywn[ST_SIDES + 1], g_yway[ST_SIDES + 1][SA_PADWAY][4], g_trucksave[ST_SIDES + 1];   // the way out of its pad; credits kept for a supply truck
new g_sbest[ST_SIDES + 1], g_sgood[ST_SIDES + 1], Float:g_sbat[ST_SIDES + 1][3], Float:g_sbyaw[ST_SIDES + 1], g_sbwhy[ST_SIDES + 1][96];   // the best place looked at so far for what is wanted
new g_dry[ST_SIDES + 1], g_nguard[ST_SIDES + 1], g_early[ST_SIDES + 1], Float:g_labsince[ST_SIDES + 1], Float:g_born[ST_MAX_BUILDINGS + 1];   // empty Supply Depots; a node to hold before it is built on again; buildings lost young; since when the lab is idle; a building's first second
new g_lostn[ST_SIDES + 1], g_lostk[ST_SIDES + 1][SA_LOSTS], Float:g_lostp[ST_SIDES + 1][SA_LOSTS][3], Float:g_lostt[ST_SIDES + 1][SA_LOSTS];
new g_pn[ST_SIDES + 1], g_pkey[ST_SIDES + 1][SA_POSTS], g_pkind[ST_SIDES + 1][SA_POSTS], g_pwant[ST_SIDES + 1][SA_POSTS], g_phave[ST_SIDES + 1][SA_POSTS], g_prank[ST_SIDES + 1][SA_POSTS], Float:g_ppt[ST_SIDES + 1][SA_POSTS][3];

// what threatens it
new g_danger[ST_SIDES + 1];                   // 0 to 100
#define SA_CARS 10                              // places where it saw enemy vehicles on the ground, for its Anti-Tank Guns (st_ai_atgun)
#define SA_CARS_OLD 480.0                       // seconds one is remembered
new Float:g_carat[ST_SIDES + 1][SA_CARS][3], Float:g_cart[ST_SIDES + 1][SA_CARS], g_carn[ST_SIDES + 1][SA_CARS];   // where, when last, how many times
new bool:g_atmodel;                             // the gun's model is in the game (st_build offers none without it)
new g_tfoes[ST_SIDES + 1];                    // the worst threat: enemies there (0 none), its place and name
new Float:g_tat[ST_SIDES + 1][3];
new g_tname[ST_SIDES + 1][40];
// the enemy as the side sees it
new g_fn[ST_SIDES + 1], Float:g_fpos[ST_SIDES + 1][SA_FOES][3], g_fwt[ST_SIDES + 1][SA_FOES];
new g_zmem[ST_SIDES + 1][ST_MAX_ZONES + 1];   // enemies remembered in a zone (tenths)
new g_bmem[ST_SIDES + 1];                     // ... round the enemy's buildings
new g_arm[ST_SIDES + 1], g_foot[ST_SIDES + 1];           // armour and infantry seen lately
new Float:g_decay[ST_SIDES + 1];
new g_losses[ST_SIDES + 1];
// aircraft (8.11.8): the enemy's Anti-Air Towers it knows, its own aircraft, how many it had, how many it lost lately and when
new g_aan[ST_SIDES + 1], Float:g_aaat[ST_SIDES + 1][SA_AAS][3], g_vfly[ST_SIDES + 1], g_flown[ST_SIDES + 1], g_flost[ST_SIDES + 1], Float:g_flostat[ST_SIDES + 1], g_wlost[ST_SIDES + 1], Float:g_wlostat[ST_SIDES + 1];
new g_ast[ST_VEH_MAX + 1], Float:g_asince[ST_VEH_MAX + 1], Float:g_atold[ST_VEH_MAX + 1], Float:g_apt[ST_VEH_MAX + 1][3];   // an aircraft: ST_AIR_*, since when, when its pilot was last told, where to
new Float:g_astick[ST_VEH_MAX + 1], Float:g_anear[ST_VEH_MAX + 1], Float:g_aland[ST_VEH_MAX + 1], Float:g_ahello[ST_VEH_MAX + 1], g_apeople[ST_VEH_MAX + 1];   // ... and persons: one last at its stick, one stands beside it since, landed with one aboard at, tell him at, how many are aboard
new Float:g_avat[ST_SIDES + 1][3], Float:g_avt[ST_SIDES + 1];   // an enemy vehicle on the ground the side saw, and when
// its men
new g_un[ST_SIDES + 1], g_ul[ST_SIDES + 1][SA_UNITS], g_uk[ST_SIDES + 1][SA_UNITS];
new g_bots[ST_SIDES + 1];
new g_role[SA_ENTS], g_rser[SA_ENTS], g_rarg[SA_ENTS], g_rop[SA_ENTS];
new Float:g_rat[SA_ENTS];          // when it got the role
new Float:g_dtry[SA_ENTS];         // when it was last sent to a wheel
new Float:g_bat[SA_ENTS][2], Float:g_bsince[SA_ENTS], Float:g_bno[SA_ENTS];   // a builder: where it stood last, since when, not one again before
new Float:g_sat[SA_ENTS][2];       // where it stood when it last got on, and when
new Float:g_ssince[SA_ENTS];
new Float:g_hpos[ST_SIDES + 1][3];           // where a side's home is (its truck)
new g_slev[SA_ENTS];              // how often in a row it was found hanging there
new Float:g_sback[SA_ENTS];        // on its way out of a corner until then
new Float:g_sshort[SA_ENTS];       // short legs until then
new Float:g_onext[SA_ENTS];        // its next order at the earliest
new g_ser[ST_SIDES + 1];
new g_ocur[ST_SIDES + 1];                     // the orders' round robin
// building
new g_want[ST_SIDES + 1], g_wscore[ST_SIDES + 1], g_wkind[ST_SIDES + 1], g_wtry[ST_SIDES + 1], Float:g_wsince[ST_SIDES + 1];
new Float:g_wblock[ST_SIDES + 1][ST_AIW_KINDS + 1];
new bool:g_wspot[ST_SIDES + 1], Float:g_wat[ST_SIDES + 1][3], Float:g_wyaw[ST_SIDES + 1];
new g_ncur[ST_SIDES + 1], g_nbest[ST_SIDES + 1], Float:g_nbestd[ST_SIDES + 1], g_nfree[ST_SIDES + 1], g_nnow[ST_SIDES + 1];
new g_sn[ST_SIDES + 1], g_snode[ST_SIDES + 1][SA_SPOTS], g_sfld[ST_SIDES + 1][SA_SPOTS], g_scount[ST_SIDES + 1][SA_SPOTS], bool:g_sused[ST_SIDES + 1][SA_SPOTS], Float:g_syaw[ST_SIDES + 1][SA_SPOTS];
// a barracks toward the front: the points it could stand at, from the foremost one; why the last places tried were refused
new g_fw[ST_SIDES + 1][SA_SPOTS], g_fwn[ST_SIDES + 1], g_wwhy[ST_SIDES + 1][32], Float:g_leap[ST_SIDES + 1];
// the operation
new g_op[ST_SIDES + 1], g_okind[ST_SIDES + 1], g_oid[ST_SIDES + 1], g_oent[ST_SIDES + 1], Float:g_oat[ST_SIDES + 1][3], g_oname[ST_SIDES + 1][40];
new bool:g_oplan[ST_SIDES + 1];               // the target is chosen, its field grows
new Float:g_osince[ST_SIDES + 1], g_oser[ST_SIDES + 1], g_ostart[ST_SIDES + 1], g_oneed[ST_SIDES + 1], Float:g_orally[ST_SIDES + 1][3], bool:g_oflank[ST_SIDES + 1], Float:g_ofpt[ST_SIDES + 1][3];
new g_obars[ST_SIDES + 1];                     // enemy buildings left in the zone it attacks (12.2)
new Float:g_idle_log[ST_SIDES + 1];
new Float:g_onext_op[ST_SIDES + 1];
new g_ohave[ST_SIDES + 1], g_onear[ST_SIDES + 1], g_ofl[ST_SIDES + 1];
// the one attack with everybody (StAi_Storms): until when, not again before; after a won target it goes straight on to the next
new Float:g_stormto[ST_SIDES + 1], Float:g_stormnext[ST_SIDES + 1], bool:g_chain[ST_SIDES + 1], bool:g_idle[ST_SIDES + 1];
// the final push (StAp_Pushes): on, when it ended last, waves in a row that brought nothing down, when the last wave was over; the enemy's base searched
new bool:g_push[ST_SIDES + 1], Float:g_pushoff[ST_SIDES + 1], g_pdry[ST_SIDES + 1], g_waves[ST_SIDES + 1], Float:g_pwait[ST_SIDES + 1], Float:g_pushck[ST_SIDES + 1];
new Float:g_srat[ST_SIDES + 1], Float:g_searched[ST_SIDES + 1];
new Float:g_vorder[ST_SIDES + 1];   // when it last ordered a vehicle
// how an attack went, for the log: the men who set out, those who came within 1500 of the target, seconds its buildings lost health, how much, fallen
new g_aset[ST_SIDES + 1], g_acame[ST_SIDES + 1], g_asec[ST_SIDES + 1], Float:g_admg[ST_SIDES + 1], g_afell[ST_SIDES + 1], Float:g_anext[ST_SIDES + 1];
new g_arr[SA_ENTS], Float:g_ahp[ST_SIDES + 1][ST_MAX_BUILDINGS + 1];
new bool:g_omus[ST_SIDES + 1], Float:g_ogo[ST_SIDES + 1][3], Float:g_ogop[ST_SIDES + 1];   // it musters at its barracks first; then the rally point, and the patience there
new g_omen[ST_SIDES + 1], g_othere[ST_SIDES + 1];   // of the force: the men on their feet, and those of them at the rally point
new g_xkey[ST_SIDES + 1][SA_FAILS], g_xn[ST_SIDES + 1][SA_FAILS], Float:g_xuntil[ST_SIDES + 1][SA_FAILS];
new Float:g_gather[ST_SIDES + 1];
// the second group: with men to spare a part of them goes against another zone meanwhile
new g_2ent[ST_SIDES + 1], g_2cars[ST_SIDES + 1], bool:g_v2[ST_VEH_MAX + 1];   // the second front: the building it goes for (its number then stands in g_2zone, above the zones), its vehicles
new g_2zone[ST_SIDES + 1], g_2size[ST_SIDES + 1], Float:g_2since[ST_SIDES + 1], Float:g_2next[ST_SIDES + 1], Float:g_2at[ST_SIDES + 1][3];
new g_wayi[SA_NODES], g_wayn[SA_WAYS], Float:g_wayc[SA_WAYS], bool:g_wayb[SA_WAYS];   // drive_ways: the points looked at
new g_brn, Float:g_brat[SA_BRIDGES][3], Float:g_bryaw[SA_BRIDGES], g_brlooks[SA_BRIDGES];   // the map's bridges, found on its drive net: middle, direction
new g_ln[ST_SIDES + 1], g_lane[ST_SIDES + 1][SA_LANES][4];   // the ways out of its base: from the truck and each factory's pad
new g_2bars[ST_SIDES + 1], g_2name[ST_SIDES + 1][40];
// what it spent since it took the chair, by kind, and how much of it while over 5000 credits lay there (st_ai_log)
enum
{
	SA_C_BASE = 0,
	SA_C_GUARD,
	SA_C_RESEARCH,
	SA_C_SQUAD,
	SA_C_WAVE,
	SA_C_VEHICLE,
	SA_C_OTHER,
	SA_COSTS
};
new g_paid[ST_SIDES + 1][SA_COSTS], g_paidrich[ST_SIDES + 1][SA_COSTS], g_paidmin[ST_SIDES + 1];
new Float:g_hplace[SA_ENTS][2], Float:g_hlast[SA_ENTS], g_htimes[SA_ENTS];   // where it hung last, when, and how often there
new Float:g_hsince[SA_ENTS], bool:g_hsaid[SA_ENTS], g_hangs[ST_SIDES + 1];   // since when a unit has not got on, and how many did not for 20 s
// vehicles
new Float:g_vbat[ST_VEH_MAX + 1], Float:g_vbfrom[ST_VEH_MAX + 1][3], g_vbmove[ST_VEH_MAX + 1];   // held at the base with a driver: since when, where, how often it was set down elsewhere (veh_holds)
new Float:g_vman[ST_VEH_MAX + 1], Float:g_vfrom[ST_VEH_MAX + 1][3], bool:g_vaway[ST_VEH_MAX + 1], g_vtold[ST_VEH_MAX + 1];   // standing at the base with a driver: since when, where, gone, lines told (veh_stand)
new Float:g_vsince[ST_VEH_MAX + 1], g_vent[ST_VEH_MAX + 1], bool:g_vrep[ST_VEH_MAX + 1], Float:g_vheld[ST_VEH_MAX + 1];
new g_vn[ST_SIDES + 1], g_vforce[ST_SIDES + 1];
new Float:g_vnext[ST_SIDES + 1];
// the truck
new g_tdrv[ST_SIDES + 1], Float:g_tnext[ST_SIDES + 1], bool:g_tgo[ST_SIDES + 1], Float:g_tto[ST_SIDES + 1][3], g_ttry[ST_SIDES + 1], Float:g_tsince[ST_SIDES + 1];
new Float:g_lnext_try[ST_SIDES + 1];
// words
new Float:g_say[ST_SIDES + 1];
new bool:g_hints_off[ST_SLOTS], Float:g_hint_at[ST_SLOTS], g_hint_last[ST_SLOTS];
new g_mkind[ST_SIDES + 1][3], Float:g_mat[ST_SIDES + 1][3][3];
new g_cworst[SA_JOBS + 2], g_csum[SA_JOBS + 2], g_ccount[SA_JOBS + 2];   // cost_note's
new Float:g_farok[ST_SIDES + 1];              // from when one builder may be sent far away again
new g_omid[ST_SIDES + 1], g_hung[ST_SIDES + 1], g_hops[ST_SIDES + 1];           // men walked back from a corner they hung on, and moved on from one
new g_mend[SA_ENTS];                           // the vehicle whose track a gunner is out to put back
new g_onfoot[ST_SIDES + 1];                               // of the attack under way: the most men on foot near its target at once
new Float:g_ridet[SA_ENTS], g_ride[SA_ENTS];    // a man sent to ride in a vehicle: when, and in which
new g_vout[ST_VEH_MAX + 1], Float:g_vgun[ST_VEH_MAX + 1], g_vleft[ST_SIDES + 1];   // how often its crew left it stuck; no gunner before then; bots who left a vehicle that stood
// a vehicle under way (veh_jam): its goal, the least it had left to it and when that was, how often it was sent aside, until when it is on its way there
new Float:g_vgoal[ST_VEH_MAX + 1][3], Float:g_vbest[ST_VEH_MAX + 1], Float:g_vgain[ST_VEH_MAX + 1], g_vjam[ST_VEH_MAX + 1], Float:g_vaside[ST_VEH_MAX + 1];
new Float:g_vrepat[ST_VEH_MAX + 1], Float:g_vrepoff[ST_VEH_MAX + 1], g_vpark[ST_VEH_MAX + 1];   // since when it goes back for repairs, when it gave that up; its parking place
new Float:g_vstill[ST_VEH_MAX + 1], Float:g_vwas[ST_VEH_MAX + 1][3], g_rode[ST_SIDES + 1];   // since when a vehicle stands, where it was; men who rode
new g_late[ST_SIDES + 1], Float:g_lateat[ST_SIDES + 1];  // men waiting to follow an attack that has gone in (st_ai_groups), since when
new g_sc[ST_SIDES + 1], g_scveh[ST_SIDES + 1], g_scplace[ST_SIDES + 1], Float:g_scpos[ST_SIDES + 1][3], g_schp[ST_SIDES + 1];   // its scout (st_ai_scout): who, his buggy, where to, his health as he set out
new Float:g_scat[ST_SIDES + 1], Float:g_scnext[ST_SIDES + 1], g_scskip[ST_SIDES + 1], g_scn[ST_SIDES + 1][ST_SO_GONE + 1];   // since when, when the next goes, a place left out next time, how the trips ended (0: how many)
new g_cry[ST_SIDES + 1], g_crymore[ST_SIDES + 1], Float:g_cryend[ST_SIDES + 1], g_crynext[ST_SIDES + 1], g_cries[ST_SIDES + 1];   // who is under fire (st_ai_help), how many too many, until when, who is looked at next
new Float:g_aslog[ST_SIDES + 1];                          // when the log says next where the men of an assault are
new Float:g_asnext[ST_SIDES + 1];                         // when it looks again whether to go for the enemy's base
new g_joined[ST_SIDES + 1];                               // men and vehicles who joined an attack under way
new g_count[ST_SIDES + 1][8];                 // for amx_st_ai: buildings, research, squads, vehicles, operations, won, lost, stalls

new g_cv_atgun, g_cv_walker, g_cv_mines, g_cv_scout, g_cv_smoke, g_cv_help, g_cv_groups, g_cv_classes, g_cv_designs, g_cv_posts, g_cv_spawns, g_cv_tempo, g_cv_old, g_cv_push, g_cv_assault, g_cv_shells, g_cv_walls, g_cv_march, g_cv_muster, g_cv_vwait, g_cv_diff, g_cv_sdiff[ST_SIDES + 1], g_cv_aggr, g_cv_hints, g_cv_every, g_cv_log, g_cv_veh, g_cv_heli, g_cv_gship;
new g_cv_pack, g_pack_ser[SA_ENTS], g_pack_no[SA_ENTS], g_packs[ST_SIDES + 1];                       // st_ai_pack: the attack a man's pack belongs to, its number, packs so far
new g_maxplayers, bool:g_core = true, bool:g_missing;
new g_logfile[96];

new const g_kname[ST_AIW_KINDS + 1][] = { "nothing", "barracks", "refinery", "armory", "tower", "lab", "factory", "repair depot", "forward barracks", "barricade", "radar mast", "supply depot", "Anti-Air Tower", "Helipad", "Anti-Tank Gun" };
new const g_stname[6][] = { "nothing", "BUILD UP", "EXPAND", "DEFEND", "ATTACK", "RECOVER" };
new const g_phname[ST_PH_FINISH + 1][] = { "nothing", "opening", "economy", "army", "finish" };
// by ST_BLD_* (st_building_info's kinds, not the ST_KIND_* of the place menu)
new const g_bname[15][] = { "building", "barracks", "refinery", "armory", "factory", "lab", "radar mast", "repair depot", "helipad", "tower", "rocket tower", "sentry", "pad", "supply depot", "Anti-Tank Gun" };
new const g_kkind[ST_AIW_KINDS + 1] = { 0, ST_KIND_BARRACKS, ST_KIND_REFINERY, ST_KIND_ARMORY, ST_KIND_TOWER, ST_KIND_LAB, ST_KIND_FACTORY,
	ST_KIND_DEPOT, ST_KIND_BARRACKS, ST_KIND_BARRIER, ST_KIND_RADAR, ST_KIND_SUPPLYDEPOT, ST_KIND_AATOWER, ST_KIND_HELIPAD, ST_KIND_ATGUN };
new const g_opname[][] = { "no operation", "gathering", "flanking", "attacking", "falling back" };
new const g_rolename[][] = { "free", "attack", "flank", "reserve", "build", "driver", "gunner", "truck", "second group", "post", "aircraft", "scout", "walker" };

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_aicmdr");
	register_native("st_ai_log", "nat_log");
	register_native("st_ai_state", "nat_state");
	register_native("st_ai_bridge", "nat_bridge");
	register_native("st_ai_on_way", "nat_on_way");
	register_native("st_ai_spawn", "nat_spawn");
	register_native("st_ai_zone", "nat_zone");
	register_native("st_ai_met", "nat_met");
}

/// A missing plugin's native answers 0: that part of the plan is left out.
public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_active") || equal(name, "st_ai_commander"))
	{
		g_core = false;
	}
	g_missing = true;   // its answer is 0, which several of them mean as "done": see lance_at
	return PLUGIN_HANDLED;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();
	g_cv_diff     = register_cvar("st_ai_difficulty",   "2");    // 1 easy, 2 normal, 3 hard: how fast it thinks, what it leaves unspent, how many vehicles
	g_cv_sdiff[1] = register_cvar("st_ai_difficulty1",  "0");    // side 1's own (0: st_ai_difficulty)
	g_cv_sdiff[2] = register_cvar("st_ai_difficulty2",  "0");    // side 2's own
#if ST_SIDES > 2
	g_cv_sdiff[3] = register_cvar("st_ai_difficulty3",  "0");    // side 3's own
#endif
#if ST_SIDES > 3
	g_cv_sdiff[4] = register_cvar("st_ai_difficulty4",  "0");    // side 4's own
#endif
	g_cv_aggr     = register_cvar("st_ai_aggression",   "50");   // 0 careful to 100 bold
	g_cv_hints    = register_cvar("st_ai_hints",        "60");   // seconds between two hints to a player (0: none)
	g_cv_every    = register_cvar("st_ai_notice_every", "25");   // seconds between two lines of its plan to a side
	g_cv_log      = register_cvar("st_ai_log",          "0");    // 1: its decisions to logs\st_ai
	g_cv_assault  = register_cvar("st_ai_assault",      "1");    // 1: in a match by tickets it goes for the enemy's truck and barracks with everybody once it is ahead
	g_cv_push     = register_cvar("st_ai_push",         "1");    // 1: once it is ahead, or late in a match, everything that can move goes in waves until the enemy has nothing left
	g_cv_shells   = register_cvar("st_ai_shells",       "1");    // 1: it marks what its artillery shells: known buildings, towers first, and men it sees together
	g_cv_walls    = register_cvar("st_ai_walls",        "1");    // 1: sandbags, barriers, tank traps and scrap walls where its buildings were attacked
	g_cv_mines    = register_cvar("st_ai_mines",        "1");    // 1: Mines is researched against vehicles it has met, its Engineer bots lay on roads and bridges first, its drivers go round mines its people saw; 0: as before
	register_cvar("st_ai_crush", "1");    // 1: AI tank drivers go a little out of their way to run over an enemy sentry (mp.dll reads it, change 163; with st_sentry_crush 1); 0: only one that stands on it
	g_cv_foes     = register_cvar("st_ai_foes",         "1");    // 1: with three or four sides it weighs its enemies, makes war on one at a time, guards against all; 0: the nearest until he is out
	g_cv_atgun    = register_cvar("st_ai_atgun",        "1");    // 1: with st_atgun 1 it builds Anti-Tank Guns by the ways enemy vehicles come, once it has met some, and its bot Engineers stand a sentry by one; 0: none
	g_atmodel     = file_exists("models/h9/strategy/st_atgun.mdl", true) != 0;
	g_cv_walker   = register_cvar("st_ai_walker",       "1");    // 1: it researches the Walker Program, orders the Mech walker and has a bot walk in it with the attack, two men beside it (needs st_mech); 0: walkers are people's alone
	g_cv_scout    = register_cvar("st_ai_scout",        "1");    // 1: it sends one man or a buggy to look at what nobody of its side has seen for two minutes (needs st_duty 1); 0: only the bot Recons scout
	g_cv_smoke    = register_cvar("st_ai_smoke",        "1");    // 1: its crews use smoke (hit hard and driving off) and a flare on a lock, and its tanks and APCs are bought with smoke launchers; 0: as before
	g_cv_help     = register_cvar("st_ai_help",         "1");    // 1: free men go to one of its own people who has more enemies about him than friends; 0: they do not
	g_cv_groups   = register_cvar("st_ai_groups",       "1");    // 1: those who come late to an attack follow it three together; 0: one by one, as before
	g_cv_classes  = register_cvar("st_ai_classes",      "1");    // 1: its bots' classes lean to what it has met: Heavies against armour, Breachers for buildings, Medics; 0: fixed shares
	g_cv_designs  = register_cvar("st_ai_designs",      "1");    // 1: its vehicles are fitted for the enemy it has met; 0: the stock designs as they are
	g_cv_posts    = register_cvar("st_ai_posts",        "1");    // 1: men on guard stand behind cover and face the way the enemy comes, far refineries get a guard; 0: as before
	g_cv_tempo    = register_cvar("st_ai_tempo",        "1");    // 1: an attack goes on while men are on their way to it, the reserve stands at the front, persons under fire get help first; 0: as before
	g_cv_spawns   = register_cvar("st_ai_spawns",       "1");    // 1: its dead bots come back where they are needed, and a respawn wave saves a place; 0: at the front, as before
	g_cv_march    = register_cvar("st_ai_march",        "1");    // 1: men on a long way wait for each other, turn on mutants together and go round known nests
	g_cv_muster   = register_cvar("st_ai_muster",       "0");    // 1: an attack from far away gathers at the barracks first, then at the rally point
	g_cv_retake   = register_cvar("st_ai_retake",       "0");    // 1: when the enemy holds the key zone the attack on it gathers at the side's own nearest zone and leaves as one; 0: as before
	g_cv_pack     = register_cvar("st_ai_pack",         "1");    // 1: the men of an attack walk in fives, and it keeps men enough before others build or go elsewhere; 0: as before
	g_cv_old      = register_cvar("st_ai_oldplan",      "0");    // tests only: this side (3: both) plays the plan of before (no phases, posts or judging)
	g_cv_vwait    = register_cvar("st_ai_veh_wait",     "40");   // seconds a gunner sits in a vehicle that stands with no enemy near (the driver of a stuck one: twice that); 0: for ever
	g_cv_veh      = register_cvar("st_ai_vehicles",     "1");    // 0: it orders and crews no vehicles
	g_cv_heli     = register_cvar("st_ai_heli",         "1");    // 0: no Helipad, and its AI flies no transport helicopter (needs an mp.dll with the AI pilot)
	g_cv_gship    = register_cvar("st_ai_gunship",      "1");    // 0: its AI flies no gunship
	register_clcmd("say .aihints", "cmd_hints");
	register_clcmd("say_team .aihints", "cmd_hints");
	register_clcmd("st_aihints", "cmd_hints", 0, "- the AI commander's hints to you, on or off");
	register_concmd("amx_st_ai", "cmd_status", ADMIN_KICK, "- STRATEGY: what the AI commanders see, want and do");
	register_event("DeathMsg", "ev_death", "a");
	set_task(SA_TICK, "task_tick", SA_TASK, _, _, "b");
	net_open();
}

/// Whether a side plays the plan of before (st_ai_oldplan: new against old in one match).
bool:oldplan(side)
{
	return (get_pcvar_num(g_cv_old) & (1 << (side - 1))) != 0;   // a bit a side: 1, 2 (3: both)
}

/// The enemy a side makes its war plan against: whose base its ways lead to, whose truck it hunts. Its men fight every other side's all the same.
/// With two sides the other one.
foe_of(side)
{
	return g_foe[side] ? g_foe[side] : St_NextFoe(side, 0);
}

/// Whether it plays the rules for more than one enemy (st_ai_foes): never with two sides.
bool:many()
{
	return St_Sides() > 2 && get_pcvar_num(g_cv_foes) > 0;
}

/// Whether other is an enemy that still fights. A side with nobody on it, or out of tickets with nobody alive, is out (as ts_strategy counts it),
/// and so is one with neither truck nor buildings: no target. With two sides: whether it is the enemy.
bool:foe_lives(side, other)
{
	if (!St_IsFoe(side, other))
	{
		return false;
	}
	if (!many())
	{
		return true;
	}
	new Float:now = get_gametime();
	if (g_livesat <= 0.0 || now >= g_livesat + SA_LIVES || now < g_livesat)
	{
		g_livesat = now;
		new here = 0, alive = 0, mode[4];
		for (new p = 1; p <= g_maxplayers; p++)
		{
			if (is_user_connected(p) && !is_user_hltv(p))
			{
				new s = st_side(p);
				if (St_IsSide(s))
				{
					here |= 1 << s;
					alive |= is_user_alive(p) ? 1 << s : 0;
				}
			}
		}
		get_cvar_string("st_respawn_mode", mode, charsmax(mode));
		new bool:tickets = mode[0] == 't' || mode[0] == 'T';
		g_lives = 0;
		for (new s = 1; s <= St_Sides(); s++)
		{
			if ((here & (1 << s)) && (st_truck_alive(s) || st_building_count(s) > 0) && (!tickets || (alive & (1 << s)) || st_tickets_get(s) > 0))
			{
				g_lives |= 1 << s;
			}
		}
	}
	return (g_lives & (1 << other)) != 0;
}

/// Three or four sides: every enemy is weighed each ten seconds (StAp_FoeScore: near, weak, not everybody's), and it turns to another only when the
/// old one is out, or after some minutes for a clearly better one (StAp_FoeTurns). It knows what everybody sees: the bases, the zones each side
/// holds, who is out; of buildings only those its people found.
weigh_foes(side)
{
	new Float:now = get_gametime(), old = g_foe[side], bool:lives = old && foe_lives(side, old);
	if (lives && now < g_foenext[side] && g_foenext[side] < now + 60.0)
	{
		return;
	}
	g_foenext[side] = now + 10.0;
	new Float:home[3], Float:at[3], Float:yaw, Float:bb[4], Float:r, way[ST_SIDES + 1], held[ST_SIDES + 1], least = -1, most = 0;
	st_base_info(side, home, yaw, bb, r);
	for (new z = 1; z <= min(st_zone_count(), ST_MAX_ZONES); z++)
	{
		new owner = st_zone_owner(z);
		held[St_IsSide(owner) ? owner : 0]++;
	}
	new q = node_near(home), bool:ways = q > 0;   // by the ways, or all of them by the straight line while a field is not ready
	for (new n = St_NextFoe(side, 0); n; n = St_NextFoe(side, n))
	{
		new f = SA_F_BASE + n - 1;
		ways = ways && g_fready[f] && g_field[f][q] >= 0;
	}
	for (new n = St_NextFoe(side, 0); n; n = St_NextFoe(side, n))
	{
		way[n] = -1;
		if (!foe_lives(side, n) || !st_base_info(n, at, yaw, bb, r))
		{
			continue;
		}
		way[n] = ways ? g_field[SA_F_BASE + n - 1][q] : floatround(flat(home, at) / 384.0);
		if (least < 0 || way[n] < least)
		{
			least = way[n];
		}
		most = max(most, held[n]);
	}
	new best = 0, bs = 0, os = 0;
	for (new n = St_NextFoe(side, 0); n; n = St_NextFoe(side, n))
	{
		if (way[n] < 0)
		{
			continue;
		}
		new s = StAp_FoeScore(way[n], least, held[n], most, n == old && g_kfoe[side] > 0, st_truck_alive(n) != 0, (n - side + St_Sides()) % St_Sides() - 1);
		if (n == old)
		{
			os = s;
		}
		if (!best || s > bs)
		{
			best = n;
			bs = s;
		}
	}
	new bool:busy = g_op[side] != ST_AIO_NONE || g_oplan[side] || (lives && (g_push[side] || storms(side)));
	if (!StAp_FoeTurns(old, best, os, bs, lives, busy, floatround(now - g_foeat[side])))
	{
		return;
	}
	g_foe[side] = best;
	g_foeat[side] = now;
	g_searched[side] = -1000.0;
	g_kfoe[side] = 0;
	g_bmem[side] = 0;
	if (g_push[side])
	{
		g_push[side] = false;      // against him it is done: against the next one it begins when it is strong enough again
		g_chain[side] = false;
		g_pushoff[side] = 0.0;
	}
	ailog(side, "its war goes against side %d now (%d points, %d steps away, %d zones; before: side %d, %s)", best, bs, way[best], held[best], old, lives ? "still there" : (old ? "out" : "none"));
}

/// The enemy whose way to a place is the shortest: where trouble comes from first. With two sides the other one.
near_foe(side, const Float:at[3])
{
	new best = foe_of(side), least = -1;
	if (!many())
	{
		return best;
	}
	new q = node_near(at);
	for (new n = St_NextFoe(side, 0); n && q; n = St_NextFoe(side, n))
	{
		new f = SA_F_BASE + n - 1;
		if (g_fready[f] && g_field[f][q] >= 0 && (least < 0 || g_field[f][q] < least) && foe_lives(side, n))
		{
			best = n;
			least = g_field[f][q];
		}
	}
	return best;
}

/// Picks that enemy: the living one whose base is nearest; never a new one while an attack runs or the old one lives. With st_ai_foes 1: weigh_foes.
choose_foe(side)
{
	new first = St_NextFoe(side, 0);
	if (!St_NextFoe(side, first))
	{
		g_foe[side] = first;   // there is no other
		return;
	}
	if (many())
	{
		weigh_foes(side);
		return;
	}
	if (g_foe[side] && (g_op[side] != ST_AIO_NONE || g_oplan[side] || st_truck_alive(g_foe[side]) || st_building_count(g_foe[side]) > 0))
	{
		return;
	}
	new Float:home[3], Float:at[3], Float:yaw, Float:bb[4], Float:r, best = 0, Float:bd = 0.0;
	st_base_info(side, home, yaw, bb, r);
	for (new n = first; n; n = St_NextFoe(side, n))
	{
		if ((!st_truck_alive(n) && st_building_count(n) < 1) || !st_base_info(n, at, yaw, bb, r))
		{
			continue;
		}
		new Float:d = flat(home, at);
		if (!best || d < bd)
		{
			best = n;
			bd = d;
		}
	}
	if (best && best != g_foe[side])
	{
		g_foe[side] = best;
		g_searched[side] = -1000.0;
		ailog(side, "its war goes against side %d now", best);
	}
}

bool:in_play()
{
	return g_core && st_active() && st_phase() == ST_PHASE_PLAY;
}

difficulty(side)
{
	new d = get_pcvar_num(g_cv_sdiff[side]);
	if (d < 1)
	{
		d = get_pcvar_num(g_cv_diff);
	}
	return clamp(d, 1, 3);
}

aggression()
{
	return clamp(get_pcvar_num(g_cv_aggr), 0, 100);
}

Float:flat(const Float:a[3], const Float:b[3])
{
	new Float:x = a[0] - b[0], Float:y = a[1] - b[1];
	return floatsqroot(x * x + y * y);
}

/* ---- the log ------------------------------------------------------------------------------------------------------------- */

ailog(side, const fmt[], any:...)
{
	if (!get_pcvar_num(g_cv_log))
	{
		return;
	}
	new text[420];
	vformat(text, charsmax(text), fmt, 3);
	if (!g_logfile[0])
	{
		new map[40], when[24], dir[40];
		get_mapname(map, charsmax(map));
		get_time("%Y%m%d-%H%M%S", when, charsmax(when));
		get_localinfo("amxx_logs", dir, charsmax(dir));
		if (!dir[0])
		{
			copy(dir, charsmax(dir), "addons/amxmodx/logs");
		}
		format(dir, charsmax(dir), "%s/st_ai", dir);
		if (!dir_exists(dir))
		{
			mkdir(dir);
		}
		formatex(g_logfile, charsmax(g_logfile), "%s/%s-%s.log", dir, map, when);
	}
	new f = fopen(g_logfile, "at");
	if (f)
	{
		new s = st_play_seconds();
		fprintf(f, "%02d:%02d side %d  %s^n", s / 60, s % 60, side, text);
		fclose(f);
	}
}

/* ---- the drive net -------------------------------------------------------------------------------------------------------- */

net_open()
{
	new map[40], path[80];
	get_mapname(map, charsmax(map));
	formatex(path, charsmax(path), "maps/%s_drive.txt", map);
	if (equali(map, "h9_st_", 6) && file_exists(path))
	{
		g_file = fopen(path, "rt");
	}
}

/// Reads the next lines of the net's file; whole at its end.
net_read()
{
	new line[64], a[16], b[16], c[16], w[8];
	for (new i = 0; i < SA_LINES; i++)
	{
		if (feof(g_file))
		{
			fclose(g_file);
			g_file = 0;
			g_net = g_nn > 10;
			for (new side = 1; side <= St_Sides(); side++)
			{
				new Float:at[3], Float:yaw, Float:bb[4], Float:r;
				if (g_net && st_base_info(side, at, yaw, bb, r))
				{
					field_ask(SA_F_BASE + side - 1, at);
				}
			}
			return;
		}
		fgets(g_file, line, charsmax(line));
		if (line[0] == 'w')
		{
			parse(line, w, charsmax(w), a, charsmax(a), b, charsmax(b), c, charsmax(c));
			if (g_nn + 1 >= SA_NODES)
			{
				continue;
			}
			new n = ++g_nn;
			g_nx[n] = str_to_float(a);
			g_ny[n] = str_to_float(b);
			g_nz[n] = str_to_float(c);
			new cell = cell_of(g_nx[n], g_ny[n]);
			g_gnext[n] = g_ghead[cell];
			g_ghead[cell] = n;
		}
		else if (line[0] == 'l')
		{
			parse(line, w, charsmax(w), a, charsmax(a), b, charsmax(b));
			new p = str_to_num(a), q = str_to_num(b);
			if (p < 1 || q < 1 || p > g_nn || q > g_nn || g_nl + 2 >= SA_LINKS)
			{
				continue;
			}
			link_add(p, q);
			link_add(q, p);
			bridge_look(p, q);
		}
	}
}

/// A bridge of the map: a way of the net with a floor under it and, below that floor, the open. Three looks between a link's two points.
bridge_look(p, q)
{
	for (new i = 1; i <= 3; i++)
	{
		new Float:at[3], Float:t = float(i) * 0.25;
		at[0] = g_nx[p] + (g_nx[q] - g_nx[p]) * t;
		at[1] = g_ny[p] + (g_ny[q] - g_ny[p]) * t;
		at[2] = g_nz[p] + (g_nz[q] - g_nz[p]) * t;
		if (!open_below(at))
		{
			continue;
		}
		new b = 0;
		while (b < g_brn && (floatabs(g_brat[b][0] - at[0]) > 900.0 || floatabs(g_brat[b][1] - at[1]) > 900.0))
		{
			b++;
		}
		if (b >= SA_BRIDGES)
		{
			return;
		}
		if (b == g_brn)
		{
			g_brn++;
			g_brlooks[b] = 0;
			g_brat[b] = at;
			g_bryaw[b] = floatatan2(g_ny[q] - g_ny[p], g_nx[q] - g_nx[p], degrees);
		}
		new Float:n = float(g_brlooks[b]++);
		for (new k = 0; k < 3; k++)
		{
			g_brat[b][k] = (g_brat[b][k] * n + at[k]) / (n + 1.0);   // the middle of all that was found of it
		}
	}
}

/// Whether the floor under a standing man's place is a deck: something to stand on, and under it 120 units of open at least.
bool:open_below(const Float:at[3])
{
	new Float:p[3];
	p[0] = at[0];
	p[1] = at[1];
	p[2] = at[2] - 40.0;
	if (engfunc(EngFunc_PointContents, p) != SA_SOLID)
	{
		p[2] = at[2] - 52.0;
		if (engfunc(EngFunc_PointContents, p) != SA_SOLID)
		{
			return false;
		}
	}
	for (new i = 0; i < 4; i++)
	{
		p[2] = at[2] - 72.0 - float(i) * 32.0;
		if (engfunc(EngFunc_PointContents, p) != SA_SOLID)
		{
			new Float:end[3], Float:down;
			end[0] = p[0];
			end[1] = p[1];
			end[2] = p[2] - 1000.0;
			engfunc(EngFunc_TraceLine, p, end, IGNORE_MONSTERS, 0, 0);
			get_tr2(0, TR_flFraction, down);
			return down * 1000.0 >= 120.0;
		}
	}
	return false;
}

link_add(p, q)
{
	new l = ++g_nl;
	g_lto[l] = q;
	g_lnext[l] = g_nhead[p];
	g_nhead[p] = l;
	g_ndeg[p]++;
}

cell_of(Float:x, Float:y)
{
	new cx = clamp(floatround(x / SA_CELL, floatround_floor) + SA_GRID / 2, 0, SA_GRID - 1);
	new cy = clamp(floatround(y / SA_CELL, floatround_floor) + SA_GRID / 2, 0, SA_GRID - 1);
	return cy * SA_GRID + cx;
}

/// The net's point nearest a place (0 none within three cells); a point far above or below counts as farther.
node_near(const Float:at[3])
{
	if (!g_net)
	{
		return 0;
	}
	new c = cell_of(at[0], at[1]), cx = c % SA_GRID, cy = c / SA_GRID;
	new best = 0, Float:bd = 0.0;
	for (new r = 0; r <= 3; r++)
	{
		for (new y = cy - r; y <= cy + r; y++)
		{
			if (y < 0 || y >= SA_GRID)
			{
				continue;
			}
			new step = (y == cy - r || y == cy + r || r == 0) ? 1 : r * 2;
			for (new x = cx - r; x <= cx + r; x += step)
			{
				if (x < 0 || x >= SA_GRID)
				{
					continue;
				}
				for (new n = g_ghead[y * SA_GRID + x]; n; n = g_gnext[n])
				{
					new Float:dx = g_nx[n] - at[0], Float:dy = g_ny[n] - at[1], Float:dz = floatabs(g_nz[n] - at[2]);
					new Float:d = dx * dx + dy * dy + (dz > 200.0 ? dz * dz * 4.0 : 0.0);
					if (!best || d < bd)
					{
						best = n;
						bd = d;
					}
				}
			}
		}
		if (best && r >= 1)
		{
			break;
		}
	}
	return best;
}

node_at(n, Float:out[3])
{
	out[0] = g_nx[n];
	out[1] = g_ny[n];
	out[2] = g_nz[n];
}

/// Asks for a way field to a place; ready a second or two later (g_fready).
field_ask(f, const Float:at[3])
{
	new n = node_near(at);
	if (!n)
	{
		g_fready[f] = false;
		g_fwant[f] = false;
		return;
	}
	if (g_fgoal[f] == n && (g_fready[f] || g_fwant[f] || g_bf == f) && (!marches_by(f) || g_fnest[f] == g_nemask[f % ST_SIDES + 1]))
	{
		return;
	}
	g_fnest[f] = g_nemask[f % ST_SIDES + 1];
	g_fgoal[f] = n;
	g_fready[f] = false;
	g_fwant[f] = true;
	if (g_bf == f)
	{
		g_bf = -1;   // begun for the old goal
	}
}

/// Whether a field is one of those men march by, which go round the nests: the operation's, its flank's, the second group's.
bool:marches_by(f)
{
	return f >= SA_F_OP && (f < SA_F_DEF || f >= SA_F_SECOND);
}

/// Marks the net's points at the nests a field goes round (g_nmark).
nests_mark(f)
{
	new side = f % ST_SIDES + 1;
	g_dh = g_dt = 0;
	for (new n = 0; n <= g_nn; n++)
	{
		g_nmark[n] = 0;
	}
	if (!marches_by(f) || !g_nemask[side])
	{
		return;
	}
	for (new k = 0; k < SA_NESTS; k++)
	{
		if (!(g_nemask[side] & (1 << k)))
		{
			continue;
		}
		new c = cell_of(g_nepos[side][k][0], g_nepos[side][k][1]), cx = c % SA_GRID, cy = c / SA_GRID;
		for (new y = max(cy - 2, 0); y <= min(cy + 2, SA_GRID - 1); y++)
		{
			for (new x = max(cx - 2, 0); x <= min(cx + 2, SA_GRID - 1); x++)
			{
				for (new n = g_ghead[y * SA_GRID + x]; n; n = g_gnext[n])
				{
					if (at_nest(side, k, n))
					{
						g_nmark[n] = 1;
					}
				}
			}
		}
	}
}

bool:at_nest(side, k, n)
{
	new Float:dx = g_nx[n] - g_nepos[side][k][0], Float:dy = g_ny[n] - g_nepos[side][k][1];
	return dx * dx + dy * dy < 1000.0 * 1000.0;
}

/// Grows the field at work by some points, or takes up the next one asked for. A point at a nest is put off when the field comes to it from
/// outside, until it has grown ST_NEST_DETOUR steps farther elsewhere: what is reached round the nest by then goes round it.
field_grow()
{
	if (g_bf < 0)
	{
		for (new f = 0; f < SA_FIELDS; f++)
		{
			if (g_fwant[f])
			{
				g_fwant[f] = false;
				g_bf = f;
				for (new n = 0; n <= g_nn; n++)
				{
					g_field[f][n] = -1;
				}
				nests_mark(f);
				g_field[f][g_fgoal[f]] = 0;
				g_bq[0] = g_fgoal[f];
				g_bhead = 0;
				g_btail = 1;
				return;   // the clearing was this tick's work
			}
		}
		return;
	}
	new f = g_bf;
	for (new i = 0; i < SA_SPREAD && (g_bhead < g_btail || g_dh < g_dt); i++)
	{
		while (g_dh < g_dt && (g_bhead >= g_btail || g_field[f][g_bq[g_bhead]] >= g_field[f][g_df[g_dh]] + ST_NEST_DETOUR))
		{
			new late = g_dq[g_dh];
			if (g_field[f][late] < 0)
			{
				g_field[f][late] = g_field[f][g_df[g_dh]] + 1;
				g_bq[g_btail++] = late;
			}
			g_dh++;
		}
		if (g_bhead >= g_btail)
		{
			break;
		}
		new n = g_bq[g_bhead++], d = g_field[f][n] + 1;
		for (new l = g_nhead[n]; l; l = g_lnext[l])
		{
			new m = g_lto[l];
			if (g_field[f][m] < 0)
			{
				if (g_nmark[m] && !g_nmark[n] && g_dt < SA_LATE)
				{
					if (g_nmark[m] == 1)
					{
						g_nmark[m] = 2;
						g_dq[g_dt] = m;
						g_df[g_dt++] = n;
					}
					continue;
				}
				g_field[f][m] = d;
				g_bq[g_btail++] = m;
			}
		}
	}
	if (g_bhead >= g_btail && g_dh >= g_dt)
	{
		g_fready[f] = true;
		g_bf = -1;
	}
}

/// The next point down a field from a point (0 at the goal, or none).
field_next(f, n)
{
	new d = g_field[f][n];
	if (d <= 0)
	{
		return 0;
	}
	// a diagonal counts as one step too, so there are many ways of as many steps: of the next places the one nearest the goal. The first in the net's
	// order had the north base's men walk through their first zone to a rally point behind it, and the south's stop short of theirs
	new side = f % ST_SIDES + 1, through = 0, best = 0, goal = g_fgoal[f], Float:bd = 0.0;
	for (new l = g_nhead[n]; l; l = g_lnext[l])
	{
		if (g_field[f][g_lto[l]] != d - 1)
		{
			continue;
		}
		new k = 0;
		if (g_nemask[side] && marches_by(f))
		{
			while (k < SA_NESTS && !((g_nemask[side] & (1 << k)) && at_nest(side, k, g_lto[l])))
			{
				k++;
			}
			if (k < SA_NESTS)
			{
				through = g_lto[l];   // at a nest: only when no other goes on
				continue;
			}
		}
		new m = g_lto[l];
		new Float:x = g_nx[m] - g_nx[goal], Float:y = g_ny[m] - g_ny[goal];
		if (!best || x * x + y * y < bd)
		{
			best = m;
			bd = x * x + y * y;
		}
	}
	return best ? best : through;
}

/// Whether a man walks straight from one place to another (both a standing player's origin): a low hull at the height of the chest, so that
/// steps and stones do not count; people, soldiers and vehicles in the way do not either. e: the one who walks.
bool:walk_clear(e, const Float:from[3], const Float:to[3])
{
	new Float:a[3], Float:z[3], tr = create_tr2(), Float:part;
	a = from;
	z = to;
	a[2] += 14.0;
	z[2] += 14.0;
	engfunc(EngFunc_TraceHull, a, z, DONT_IGNORE_MONSTERS, HULL_HEAD, e, tr);
	get_tr2(tr, TR_flFraction, part);
	new hit = get_tr2(tr, TR_pHit);
	free_tr2(tr);
	if (part >= 0.99)
	{
		return true;
	}
	if (hit > 0 && hit <= g_maxplayers)
	{
		return true;
	}
	return hit > 0 && pev_valid(hit) && ((pev(hit, pev_flags) & FL_MONSTER) || st_vehicle_of(hit) > 0);
}

/// Whether the ground goes along under a straight walk: no edge to fall off and no bank too steep to climb. The line of sight alone runs out
/// over a base's cliff to the road below it, and the soldiers who followed it stood on the ledge for the rest of the match.
bool:walk_ground(const Float:from[3], const Float:to[3])
{
	new Float:len = flat(from, to), n = floatround(len / 96.0, floatround_ceil);
	if (n < 1)
	{
		return true;
	}
	new Float:top[3], Float:low[3], Float:z = from[2], Float:frac, tr = create_tr2(), bool:ok = true, Float:most = len / float(n) * 0.95 + 18.0;
	for (new i = 0; i <= n && ok; i++)
	{
		new Float:k = float(i) / float(n);
		top[0] = low[0] = from[0] + (to[0] - from[0]) * k;
		top[1] = low[1] = from[1] + (to[1] - from[1]) * k;
		top[2] = z + (i ? most : 8.0);
		low[2] = z - most - 60.0;
		engfunc(EngFunc_TraceLine, top, low, IGNORE_MONSTERS, 0, tr);
		get_tr2(tr, TR_flFraction, frac);
		if (get_tr2(tr, TR_StartSolid) || frac >= 1.0)
		{
			ok = false;
			break;
		}
		new Float:at[3];
		get_tr2(tr, TR_vecEndPos, at);
		ok = !i || at[2] + 37.0 > z - most;
		z = at[2] + 37.0;
	}
	free_tr2(tr);
	return ok;
}

/// The net's point a walk begins at: of the nearest few the nearest one that can be walked to straight, else the nearest.
node_from(e, const Float:from[3])
{
	new c = cell_of(from[0], from[1]), cx = c % SA_GRID, cy = c / SA_GRID, near[6], Float:nd[6], cnt = 0;
	for (new y = max(cy - 1, 0); y <= min(cy + 1, SA_GRID - 1); y++)
	{
		for (new x = max(cx - 1, 0); x <= min(cx + 1, SA_GRID - 1); x++)
		{
			for (new n = g_ghead[y * SA_GRID + x]; n; n = g_gnext[n])
			{
				new Float:dx = g_nx[n] - from[0], Float:dy = g_ny[n] - from[1], Float:dz = floatabs(g_nz[n] - from[2]);
				new Float:d = dx * dx + dy * dy + (dz > 200.0 ? dz * dz * 4.0 : 0.0), i = cnt < 6 ? cnt++ : 5;
				if (i == 5 && cnt == 6 && near[5] && d >= nd[5])
				{
					continue;
				}
				while (i > 0 && nd[i - 1] > d)
				{
					near[i] = near[i - 1];
					nd[i] = nd[i - 1];
					i--;
				}
				near[i] = n;
				nd[i] = d;
			}
		}
	}
	new Float:at[3];
	for (new i = 0; i < cnt; i++)
	{
		node_at(near[i], at);
		if (walk_clear(e, from, at) && walk_ground(from, at))
		{
			return near[i];
		}
	}
	return cnt ? near[0] : node_near(from);
}

/// Where a walk of about reach units from a place toward a field's goal gets to: false without a way. last: the goal is within it. With e (who
/// walks) the leg ends at the last point that can be walked to straight: a soldier goes in a straight line and does not find a gate by itself.
bool:field_leg(f, const Float:from[3], Float:reach, Float:out[3], &bool:last, e = 0)
{
	last = false;
	if (!g_fready[f])
	{
		return false;
	}
	new n = e ? node_from(e, from) : node_near(from);
	if (!n || g_field[f][n] < 0)
	{
		return false;
	}
	new Float:at[3], hidden = 0, way[42], ways = 1, good = 0;
	node_at(n, out);
	way[0] = n;
	for (new i = 0; i < 40; i++)
	{
		new m = field_next(f, n);
		if (!m)
		{
			last = hidden == 0;
			break;
		}
		node_at(m, at);
		if (flat(from, at) > reach)
		{
			break;
		}
		n = m;
		way[ways++] = m;
		if (!e)
		{
			good = ways - 1;
			continue;
		}
		if (!walk_clear(e, from, at) || !along(from, at, way, ways - 1))
		{
			if (++hidden >= 3)
			{
				break;   // round a corner: this leg ends before it
			}
			continue;
		}
		hidden = 0;
		good = ways - 1;
	}
	// the farthest of them with ground all the way, else nearer ones
	while (e && good > 0)
	{
		node_at(way[good], at);
		if (walk_ground(from, at))
		{
			break;
		}
		last = false;
		good = good > 3 ? good / 2 : good - 1;
	}
	if (e && good == 0 && ways > 1)
	{
		// he stands on the way already: its next place, or the leg would end where it begins
		node_at(way[0], at);
		good = flat(from, at) < 120.0 ? 1 : 0;
	}
	node_at(way[good], out);
	return true;
}

/// Whether the points of a way between its first and the n-th lie near the straight line from one place to another (170 units): the road is
/// under it then. The first is where the walk joins the road, beside the line as like as not.
bool:along(const Float:from[3], const Float:to[3], const way[], n)
{
	new ax = floatround(from[0]), ay = floatround(from[1]), bx = floatround(to[0]), by = floatround(to[1]);
	for (new i = 1; i < n; i++)
	{
		if (StAi_OffLine(ax, ay, bx, by, floatround(g_nx[way[i]]), floatround(g_ny[way[i]])) > 17 * 17)
		{
			return false;
		}
	}
	return true;
}

/// The steps from a place to a field's goal; the straight line's when there is no net.
way_steps(f, const Float:from[3], const Float:goal[3])
{
	if (g_fready[f])
	{
		new n = node_near(from);
		if (n && g_field[f][n] >= 0)
		{
			return g_field[f][n];
		}
	}
	return floatround(flat(from, goal) / 384.0);
}

/* ---- the clock ------------------------------------------------------------------------------------------------------------ */

public task_tick()
{
	if (!g_core || !st_active())
	{
		return;
	}
	if (g_file)
	{
		net_read();
		return;
	}
	new ms;
	if (g_net)
	{
		ms = tickcount();
		field_grow();
		cost_note(SA_JOBS, ms);
	}
	if (st_phase() != ST_PHASE_PLAY)
	{
		return;
	}
	new Float:now = get_gametime();
	if (now == g_turnat && St_Sides() > 2)
	{
		return;   // a slow server: one has just thought in this frame (server_frame)
	}
	side_turn(now);
	g_turn2 = many();
}

/// Three or four sides: one side thinks in the clock's frame and the next in a frame after it, so that each has its turn about as often as one of
/// two has, and never two in one frame. With two sides nothing is done here.
public server_frame()
{
	if (!g_turn2)
	{
		return;
	}
	new Float:now = get_gametime();
	if (now == g_turnat)
	{
		return;
	}
	g_turn2 = false;
	if (g_core && st_active() && !g_file && st_phase() == ST_PHASE_PLAY)
	{
		side_turn(now);
	}
}

/// The next side's turn: its strokes, and its next job when that is due.
side_turn(Float:now)
{
	static ticks;
	new ms;
	ticks++;
	g_turnat = now;
	new side = 1 + ticks % St_Sides();
	if (!g_on[side])
	{
		if (!st_ai_commander(side))
		{
			return;
		}
		side_begin(side);   // it held the chair as play began
	}
	if (ticks % (St_Sides() * 2) < St_Sides())   // every other turn of a side
	{
		ms = tickcount();
		build_strokes(side);
		mend_tracks(side, now);
		spots_job(side, now);
		cost_note(SA_JOBS + 1, ms);
	}
	if (now < g_next[side])
	{
		return;
	}
	g_next[side] = floatmax(g_next[side] + float(StAi_ThinkTenths(difficulty(side))) / 10.0 / float(SA_JOBS), now - 0.5);
	ms = tickcount();
	new pool = st_pool_get(side), kind = pay_kind(side, g_job[side]);
	job(side, g_job[side], now);
	cry_look(side, now);
	if (g_job[side] != SA_J_SQUADS)
	{
		paid(side, kind, pool);   // squads and waves count their own
	}
	cost_note(g_job[side], ms);
	if (++g_job[side] >= SA_JOBS)
	{
		g_job[side] = 0;
		g_cycle[side]++;
	}
}

/// What a job's spending counts as: the place jobs' by what is wanted (before the job, which forgets it).
pay_kind(side, what)
{
	switch (what)
	{
		case SA_J_PLACE, SA_J_PLACE2, SA_J_PLACE3:
		{
			new w = g_want[side];
			return (w == ST_AIW_TOWER || w == ST_AIW_BARRICADE || w == ST_AIW_ATGUN) ? SA_C_GUARD : SA_C_BASE;
		}
		case SA_J_RESEARCH:
		{
			return SA_C_RESEARCH;
		}
		case SA_J_VEHICLES:
		{
			return SA_C_VEHICLE;
		}
	}
	return SA_C_OTHER;
}

/// Counts what went out of the pool since it held so much.
paid(side, kind, before)
{
	new d = before - st_pool_get(side);
	if (d <= 0)
	{
		return;
	}
	g_paid[side][kind] += d;
	if (before >= 5000)
	{
		g_paidrich[side][kind] += d;
	}
}

/// Once a minute of play: the credits, what they went for so far, and the units that hung.
paid_log(side)
{
	new m = st_play_seconds() / 60;
	if (m == g_paidmin[side])
	{
		return;
	}
	g_paidmin[side] = m;
	ailog(side, "credits %d; spent: base %d, towers and barriers %d, research %d, squads %d, waves %d, vehicles %d, else %d", st_pool_get(side), g_paid[side][SA_C_BASE],
		g_paid[side][SA_C_GUARD], g_paid[side][SA_C_RESEARCH], g_paid[side][SA_C_SQUAD], g_paid[side][SA_C_WAVE], g_paid[side][SA_C_VEHICLE], g_paid[side][SA_C_OTHER]);
	ailog(side, "of it with over 5000 there: base %d, towers and barriers %d, research %d, squads %d, waves %d, vehicles %d, else %d; hung for 20 s: %d", g_paidrich[side][SA_C_BASE],
		g_paidrich[side][SA_C_GUARD], g_paidrich[side][SA_C_RESEARCH], g_paidrich[side][SA_C_SQUAD], g_paidrich[side][SA_C_WAVE], g_paidrich[side][SA_C_VEHICLE],
		g_paidrich[side][SA_C_OTHER], g_hangs[side]);
	new crewed = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (g_role[e] == SA_R_DRIVE && pev_valid(g_rarg[e]))
		{
			new Float:o[3];
			pev(g_rarg[e], pev_origin, o);
			crewed += flat(o, g_hpos[side]) < SA_HOME ? 1 : 0;
		}
	}
	ailog(side, "vehicles with a driver still at the base: %d of %d; without a crew there: %d; dead bots back at a zone so far: %d", crewed, g_vn[side], g_vidle[side], g_zback[side]);
	new posts = 0, wanted = 0, roles[sizeof g_rolename], line[200], len = 0;
	for (new i = 0; i < g_pn[side]; i++)
	{
		posts += g_phave[side][i];
		wanted += g_pwant[side][i];
	}
	for (new i = 0; i < g_un[side]; i++)
	{
		roles[clamp(g_role[g_ul[side][i]], 0, sizeof g_rolename - 1)]++;
	}
	for (new r = 0; r < sizeof g_rolename; r++)
	{
		len += roles[r] ? formatex(line[len], charsmax(line) - len, ", %s %d", g_rolename[r], roles[r]) : 0;
	}
	ailog(side, "JOBS (phase %s, danger %d): posts filled %d of %d%s; bots who left a standing vehicle %d; deliveries %d (%d supplies), supply trucks lost %d, home stock %d per cent, places without a depot %d",
		g_phname[g_phase[side]], g_danger[side], posts, wanted, line, g_vleft[side], g_deliv[side], g_dropped[side], g_trucklost[side], g_store[side], g_bare[side]);
	measure_log(side);
	unspent(side);
}

/// Why credits lie about, once a minute: for each thing it could spend them on, what is in the way.
unspent(side)
{
	new pool = st_pool_get(side);
	if (pool < ST_AIDLE)
	{
		return;
	}
	new frames, b[64], r[64], s[48], w[48], name[32], pct, alive, queued, most, cost, size, left, waiting;
	st_build_count(side, ST_KIND_BARRACKS, frames);
	if (g_want[side])
	{
		formatex(b, charsmax(b), "saves for or places a %s (try %d)", g_kname[g_want[side]], g_wtry[side]);
	}
	else if (frames >= max(get_cvar_num("st_frames_max"), 1))
	{
		formatex(b, charsmax(b), "%d frames stand unfinished, no more allowed", frames);
	}
	else
	{
		new blocked = 0, Float:now = get_gametime();
		for (new k = 1; k <= ST_AIW_KINDS; k++)
		{
			blocked += now < g_wblock[side][k] ? 1 : 0;
		}
		formatex(b, charsmax(b), blocked ? "no place found for %d kinds" : "all that is wanted stands", blocked);
	}
	if (g_lab[side] < 1)
	{
		copy(r, charsmax(r), "no lab");
	}
	else if (st_build_research(side, pct, name, charsmax(name)))
	{
		formatex(r, charsmax(r), "%s runs (%d per cent)", name, pct);
	}
	else
	{
		copy(r, charsmax(r), "none left, or saved for");
	}
	st_squad_state(side, alive, queued, most, cost, size);
	formatex(s, charsmax(s), "%d of %d soldiers, %d on order", alive, most, queued);
	new bool:can = st_force_wave_state(side, cost, left, waiting) != 0;
	formatex(w, charsmax(w), can ? "%d wait" : "not open", waiting);
	ailog(side, "UNSPENT %d: building: %s; research: %s; vehicles: %d of %d, factories %d; squads: %s; waves: %s", pool, b, r, g_vn[side], vehicle_most(side), g_fac[side], s, w);
}

/// What a piece of its thinking cost the server, in milliseconds: the worst, the sum and the count of each (amx_st_ai prints them).
cost_note(what, since)
{
	new d = tickcount() - since;
	if (d < 0)
	{
		return;
	}
	g_cworst[what] = max(g_cworst[what], d);
	g_csum[what] += d;
	g_ccount[what]++;
}

job(side, what, Float:now)
{
	switch (what)
	{
		case SA_J_ASSETS:
		{
			sense_assets(side, now);
			paid_log(side);
		}
		case SA_J_UNITS:
		{
			sense_foes(side, now);
			sense_units(side);
			judge(side, now);
			measure(side, now);
		}
		case SA_J_WANT:
		{
			choose_want(side, now);
		}
		case SA_J_PLACE, SA_J_PLACE2, SA_J_PLACE3:
		{
			place_job(side, now);
		}
		case SA_J_RESEARCH:
		{
			research_job(side, now);
		}
		case SA_J_SQUADS:
		{
			new pool = st_pool_get(side);
			squad_job(side);
			paid(side, SA_C_SQUAD, pool);
			pool = st_pool_get(side);
			spawn_job(side);
			zone_job(side);
			wave_job(side);
			paid(side, SA_C_WAVE, pool);
		}
		case SA_J_VEHICLES:
		{
			if (get_pcvar_num(g_cv_veh))
			{
				vehicle_job(side, now);
			}
		}
		case SA_J_OP:
		{
			sense_beasts(side, now);
			op_job(side, now);
			second_job(side, now);
			scout_job(side, now);
		}
		case SA_J_ROLES:
		{
			role_job(side, now);
		}
		case SA_J_ORDERS:
		{
			order_job(side, now);
		}
		case SA_J_HUMANS:
		{
			human_job(side, now);
		}
		case SA_J_TRUCK:
		{
			truck_job(side, now);
			lance_job(side, now);
			shell_job(side, now);
		}
	}
}

/// The AI takes a side up: what stands there is found by the first jobs, so a human's base and frames are simply gone on with.
side_begin(side)
{
	new Float:now = get_gametime();
	g_on[side] = true;
	g_next[side] = now;
	g_job[side] = 0;
	g_cycle[side] = 0;
	g_began[side] = now;
	g_op[side] = ST_AIO_NONE;
	g_stormto[side] = g_stormnext[side] = 0.0;
	g_push[side] = false;
	g_pushoff[side] = g_pwait[side] = g_pushck[side] = g_srat[side] = 0.0;
	g_searched[side] = -1000.0;
	g_pdry[side] = g_waves[side] = 0;
	g_vorder[side] = get_gametime();
	g_chain[side] = g_omus[side] = false;
	g_oplan[side] = false;
	g_oser[side]++;
	g_onext_op[side] = now + 20.0;
	g_foe[side] = 0;
	g_foeat[side] = g_foenext[side] = 0.0;
	g_kfoe[side] = 0;
	g_sj[side] = 0;
	arrayset(g_sk[side], 0, SA_SKEEP);
	g_2zone[side] = g_2ent[side] = g_2cars[side] = 0;
	g_2van[side] = false;
	second_cars(side);
	g_2next[side] = now + (tempo(side) ? 6.0 : 60.0);
	g_want[side] = 0;
	g_wspot[side] = false;
	g_wtry[side] = 0;
	g_phase[side] = ST_PH_NONE;
	g_stance[side] = ST_AIS_NONE;
	g_stat[side] = g_mlast[side] = now;
	g_waitat[side] = now - 1000.0;
	g_fseen[side] = g_fly[side] = g_empty[side] = g_mpeak[side] = 0;
	g_mfirst[side][0] = g_mfirst[side][1] = g_mfirst[side][2] = 0;
	g_nguard[side] = g_early[side] = g_pack[side] = g_closed[side] = 0;
	g_wallnext[side] = now + 60.0;
	g_shslot[side] = g_shells[side] = 0;
	g_wallsput[side] = 0;
	for (new k = 0; k < SA_HITS; k++)
	{
		g_hits[side][k] = 0;
	}
	g_ben[side] = g_nemask[side] = g_mheld[side] = g_mfought[side] = 0;
	for (new k = 0; k < SA_NESTS; k++)
	{
		g_neseen[side][k] = 0;
	}
	g_yard[side] = g_ytry[side] = g_ygood[side] = g_ywn[side] = g_trucksave[side] = 0;
	g_trucklostat[side] = 0.0;
	g_labsince[side] = now;
	for (new i = 0; i < SA_SUMS; i++)
	{
		g_msum[side][i] = 0.0;
	}
	g_said[side] = g_lostn[side] = g_trucklost[side] = g_deliv[side] = g_dropped[side] = g_pn[side] = 0;
	g_buyat[side] = 0.0;
	for (new b = 0; b <= ST_MAX_BUILDINGS; b++)
	{
		g_bown[b] = g_bown[b] == side ? 0 : g_bown[b];
	}
	g_nnow[side] = 0;
	g_nfree[side] = 0;
	g_ncur[side] = 0;
	g_nbest[side] = 0;
	g_danger[side] = 0;
	g_tfoes[side] = 0;
	g_arm[side] = 0;
	for (new k = 0; k < SA_CARS; k++)
	{
		g_carn[side][k] = 0;
	}
	g_foot[side] = 0;
	g_bmem[side] = 0;
	g_losses[side] = 0;
	g_aan[side] = g_vfly[side] = g_flown[side] = g_flost[side] = g_wlost[side] = 0;
	g_flostat[side] = 0.0;
	g_avt[side] = 0.0;
	g_vnext[side] = 0.0;
	g_tdrv[side] = 0;
	g_tgo[side] = false;
	g_tnext[side] = now + 30.0;
	g_lnext_try[side] = 0.0;
	g_say[side] = 0.0;
	for (new i = 0; i < SA_FAILS; i++)
	{
		g_xkey[side][i] = 0;
	}
	for (new i = 0; i <= ST_AIW_KINDS; i++)
	{
		g_wblock[side][i] = 0.0;
	}
	for (new i = 0; i <= ST_MAX_ZONES; i++)
	{
		g_zmem[side][i] = 0;
	}
	for (new i = 0; i < 3; i++)
	{
		g_mkind[side][i] = 0;
	}
	for (new i = 0; i < 8; i++)
	{
		g_count[side][i] = 0;
	}
	g_hung[side] = g_hops[side] = g_hangs[side] = g_joined[side] = g_rode[side] = 0;
	g_late[side] = g_cry[side] = g_crymore[side] = g_crynext[side] = g_cries[side] = 0;
	g_lateat[side] = g_cryend[side] = 0.0;
	g_sc[side] = g_scveh[side] = g_scplace[side] = g_scskip[side] = 0;
	g_scnext[side] = get_gametime() + 90.0;
	arrayset(g_scn[side], 0, ST_SO_GONE + 1);
	g_paidmin[side] = 0;
	g_zback[side] = g_vidle[side] = 0;
	for (new i = 0; i < SA_COSTS; i++)
	{
		g_paid[side][i] = g_paidrich[side][i] = 0;
	}
	g_farok[side] = 0.0;
	st_mark_clear(side);   // a human's old marks would draw the artillery's fire
	ailog(side, "the AI commands: %d credits, net %d points %d links", st_pool_get(side), g_nn, g_nl);
}

/// The AI leaves a side's chair: its marks and its orders go, the drivers stand; the human goes on with everything built or begun.
side_end(side, bool:playing)
{
	if (!g_on[side])
	{
		return;
	}
	g_on[side] = false;
	g_op[side] = ST_AIO_NONE;
	g_oplan[side] = false;
	measure_log(side);
	if (!playing)
	{
		return;
	}
	for (new i = 0; i < 3; i++)
	{
		if (g_mkind[side][i])
		{
			st_mark_clear(side, i);
		}
	}
	shell_mark(side, false, g_shat[side], 0);
	new Float:none[3], flew = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (g_role[e] == SA_R_AIR && air_in(e, g_rarg[e]) == 1 && air_comes_down(side, e, g_rarg[e]))
		{
			flew++;
		}
		else if (g_role[e] == SA_R_DRIVE || g_role[e] == SA_R_WALKER || (g_role[e] == SA_R_AIR && air_in(e, g_rarg[e]) == 1))
		{
			order_to(e, ST_ORDER_HOLD, none);
		}
		else if (g_role[e] == SA_R_AIR && air_in(e, g_rarg[e]))
		{
			g_rarg[e] = 0;   // it stays in its seat
		}
		else if (g_role[e] != SA_R_FREE && g_role[e] != SA_R_GUN)
		{
			order_to(e, ST_ORDER_RELEASE, none);
		}
		g_role[e] = SA_R_FREE;
	}
	st_ai_truck_driver(side, 0);
	ailog(side, "the AI leaves the chair%s", flew ? "; its aircraft fly home and land" : "");
}

public st_ai_commander_changed(side, on)
{
	if (on)
	{
		if (in_play())
		{
			side_begin(side);
		}
	}
	else
	{
		side_end(side, in_play());
	}
}

public st_phase_changed(old, now)
{
	if (now != ST_PHASE_PLAY)
	{
		for (new side = 1; side <= St_Sides(); side++)
		{
			side_end(side, false);
		}
	}
	else
	{
		for (new b = 0; b <= ST_MAX_BUILDINGS; b++)
		{
			g_bhp[b] = 0.0;
		}
		for (new h = 0; h <= ST_VEH_MAX; h++)
		{
			g_vent[h] = 0;
		}
	}
}

/* ---- what stands, what is threatened ---------------------------------------------------------------------------------------- */

/// The weight of the enemies the side sees within reach of a place.
foes_near(side, const Float:at[3], Float:reach)
{
	new n = 0;
	for (new i = 0; i < g_fn[side]; i++)
	{
		if (flat(at, g_fpos[side][i]) <= reach)
		{
			n += g_fwt[side][i];
		}
	}
	return n;
}

/// A building of its is being hit: where, and from which way those it sees come (none seen: the way to the enemy's base).
struck(side, const Float:at[3], Float:now)
{
	new Float:x = 0.0, Float:y = 0.0, n = 0, slot = -1, old = 0;
	for (new i = 0; i < g_fn[side]; i++)
	{
		new Float:d = flat(at, g_fpos[side][i]);
		if (d > 150.0 && d < 4000.0)
		{
			x += (g_fpos[side][i][0] - at[0]) / d;
			y += (g_fpos[side][i][1] - at[1]) / d;
			n++;
		}
	}
	if (!n)
	{
		new q = node_near(at), f = SA_F_BASE + near_foe(side, at) - 1;
		for (new i = 0; i < 3 && q && g_fready[f]; i++)
		{
			q = field_next(f, q);
		}
		if (!q || !g_fready[f])
		{
			return;
		}
		x = g_nx[q] - at[0];
		y = g_ny[q] - at[1];
	}
	if (x * x + y * y < 0.01)
	{
		return;   // from all round
	}
	for (new k = 0; k < SA_HITS; k++)
	{
		if (g_hits[side][k] > 0 && flat(at, g_hitat[side][k]) < 700.0)
		{
			slot = k;
			break;
		}
		if (g_hits[side][k] <= 0 || (g_hits[side][old] > 0 && g_hitt[side][k] < g_hitt[side][old]))
		{
			old = k;
		}
	}
	if (slot < 0)
	{
		slot = old;
		g_hits[side][slot] = 0;
		g_hitat[side][slot] = at;
	}
	if (g_hits[side][slot] <= 0 || now - g_hitt[side][slot] > 60.0)
	{
		// a new attack: some of what stood there will be gone
		g_hitput[side][slot] = g_hits[side][slot] > 0 ? max(g_hitput[side][slot] - 2, 0) : 0;
		g_hits[side][slot] = min(g_hits[side][slot] + 1, 9);
		g_hitno[side][slot] = 0;
		g_hityaw[side][slot] = floatatan2(y, x, degrees);
	}
	g_hitt[side][slot] = now;
}

/// Frames of barricades: no buildings to the core, so nobody was sent to build them up. Two at a time go behind the buildings' frames.
wall_frames(side)
{
	g_frwall[side] = 0;
	new e = g_maxplayers;
	while (!oldplan(side) && g_frwall[side] < 2 && g_frn[side] < SA_FRAMES && (e = engfunc(EngFunc_FindEntityByString, e, "classname", "st_building")) > 0)
	{
		if (St_KindBarricade(pev(e, pev_iuser1)) && pev(e, pev_iuser2) == ST_BSTATE_FRAME && pev(e, pev_team) == side)
		{
			g_fre[side][g_frn[side]++] = e;
			g_frwall[side]++;
		}
	}
}

/// Sandbags, barriers, tank traps and scrap walls, a piece now and then, before what was attacked, across the way they came.
walls_job(side, Float:now)
{
	if (oldplan(side) || get_pcvar_num(g_cv_walls) < 1 || now < g_wallnext[side] || g_frwall[side] >= 2 || storms(side) || g_trucksave[side] > 0)
	{
		return;
	}
	g_wallnext[side] = now + 4.0;
	new frames, standing = 0, free = st_pool_get(side) - max(get_cvar_num("st_respawn_reserve"), 0), best = -1;
	for (new k = ST_KIND_SANDBAGS; k <= ST_KIND_SCRAPWALL; k++)
	{
		standing += st_build_count(side, k, frames);
	}
	for (new k = 0; k < SA_HITS; k++)
	{
		if (g_hits[side][k] > 0 && g_hitno[side][k] < 24 && (best < 0 || g_hits[side][k] > g_hits[side][best])
			&& StAp_WallNow(g_hits[side][k], g_hitput[side][k], floatround(now - g_hitt[side][k]), foes_near(side, g_hitat[side][k], 2500.0), standing, free)
			&& stands_near(side, g_hitat[side][k]))
		{
			best = k;
		}
	}
	if (best < 0)
	{
		return;
	}
	new i = g_hitput[side][best], no = g_hitno[side][best], Float:at[3], Float:out = 380.0 + float(no % 6) * 90.0, Float:beside = float(StAp_WallSide(i, 170) + (no / 6) * 60);
	new kind = StAp_WallKind(i, g_arm[side] > 0, st_research_done(side, ST_RES_BARRICADES));
	at[0] = g_hitat[side][best][0] + floatcos(g_hityaw[side][best], degrees) * out + floatcos(g_hityaw[side][best] + 90.0, degrees) * beside;
	at[1] = g_hitat[side][best][1] + floatsin(g_hityaw[side][best], degrees) * out + floatsin(g_hityaw[side][best] + 90.0, degrees) * beside;
	at[2] = g_hitat[side][best][2] + 64.0;
	new q = node_near(at);
	if (q && floatabs(g_nz[q] - at[2]) < 400.0)
	{
		at[2] = g_nz[q] + 24.0;
	}
	new Float:yaw = float(floatround((g_hityaw[side][best] + 90.0) / 15.0) * 15);
	if (!site_open(side, ST_AIW_BARRICADE, at, yaw, no))
	{
		g_hitno[side][best]++;   // on one of its own ways
		g_wallnext[side] = now + 1.0;
		return;
	}
	new why = st_ai_place(side, kind, at, yaw, true);
	if (why == ST_PLACE_OK)
	{
		g_hitput[side][best]++;
		g_hitno[side][best] = 0;
		g_wallsput[side]++;
		g_wallnext[side] = now + 8.0;
		new name[24], cost, cap, Float:hx, Float:hy;
		st_build_kind(kind, name, charsmax(name), cost, cap, hx, hy);
		ailog(side, "a %s at %.0f %.0f: attacked there %d times (piece %d of %d)", name, at[0], at[1], g_hits[side][best], i + 1, StAp_WallsWanted(g_hits[side][best]));
	}
	else if (why != ST_PLACE_CREDITS && why != ST_PLACE_COOLDOWN)
	{
		g_hitno[side][best]++;
		g_wallnext[side] = now + 1.0;
	}
}

/// Whether a building of the side (or its truck) still stands near a place.
bool:stands_near(side, const Float:at[3])
{
	for (new b = 1; b <= ST_MAX_BUILDINGS; b++)
	{
		if (g_bown[b] == side && flat(g_bopos[b], at) < 900.0)
		{
			return true;
		}
	}
	return flat(g_hpos[side], at) < 900.0;
}

threat(side, foes, const Float:at[3], const name[], &worst)
{
	if (foes > worst)
	{
		worst = foes;
		g_tat[side] = Float:{0.0, 0.0, 0.0};
		g_tat[side][0] = at[0];
		g_tat[side][1] = at[1];
		g_tat[side][2] = at[2];
		copy(g_tname[side], charsmax(g_tname[]), name);
	}
}

/// Whether this match is won by tickets, the base and the clock (st_win_mode 1, docs\STRATEGY.txt 13.0), not by total victory.
bool:by_tickets()
{
	return st_win_rules() == ST_RULES_SCORE;
}

/// By tickets: whether that enemy's base is one step from its end, his truck gone or no barracks left. Both sides are told so, whoever sees it.
bool:foe_falls(foe)
{
	return by_tickets() && st_base_edge(foe) != 0;
}

sense_assets(side, Float:now)
{
	choose_foe(side);
	new foe = foe_of(side), worst = 0;
	g_zown[side] = 0;
	g_zfree[side] = 0;
	g_kfoe[side] = 0;
	new held[ST_SIDES + 1], bool:each = many();
	g_bar[side] = g_ref[side] = g_fac[side] = g_lab[side] = g_dep[side] = 0;
	g_frn[side] = 0;
	g_kbld[side] = 0;
	g_aan[side] = 0;
	g_front[side] = g_front2[side] = 0;
	g_sup[side] = g_ztheirs[side] = 0;
	new Float:fd2 = 0.0;
	new Float:eb[3], Float:yaw, Float:bb[4], Float:r;
	st_base_info(foe, eb, yaw, bb, r);
	new Float:fd = 0.0, zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		new name[40], Float:at[3], Float:radius, Float:height, base, start;
		st_zone_info(z, name, charsmax(name), at, radius, height, base, start);
		new owner = st_zone_owner(z);
		new seen = foes_near(side, at, radius + 600.0) * 10;
		g_zmem[side][z] = max(seen, g_zmem[side][z] * 9 / 10);
		if (owner == side)
		{
			g_zown[side]++;
			new Float:d = flat(at, eb);
			if (!g_front[side] || d < fd)
			{
				g_front2[side] = g_front[side];
				fd2 = fd;
				g_front[side] = z;
				fd = d;
			}
			else if (!g_front2[side] || d < fd2)
			{
				g_front2[side] = z;
				fd2 = d;
			}
			threat(side, seen / 10 + (St_IsFoe(side, st_zone_taker(z)) ? 4 : 0), at, name, worst);
		}
		else if (owner == 0)
		{
			g_zfree[side]++;
		}
		else if (each)
		{
			g_ztheirs[side] = max(g_ztheirs[side], ++held[St_IsSide(owner) ? owner : 0]);   // the strongest enemy's, not all of theirs together
		}
		else
		{
			g_ztheirs[side]++;
		}
	}
	new most = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (g_bown[b] == side && (!st_building_info(b, bs, ent, kind, alive, ready) || !alive || bs != side || ent != g_boent[b]))
		{
			if (g_born[b] > 0.0 && now - g_born[b] < 240.0 && g_bokind[b] != ST_BLD_SENTRY && g_bokind[b] != ST_BLD_PAD)
			{
				g_early[side]++;
			}
			lost_add(side, g_bokind[b], g_bopos[b], now);
			g_bown[b] = 0;
		}
		if (!st_building_info(b, bs, ent, kind, alive, ready) || !alive || !pev_valid(ent))
		{
			continue;
		}
		if (St_IsFoe(side, bs))
		{
			if (st_side_knows_building(side, b))
			{
				g_kbld[side]++;
				g_kfoe[side] += (!each || bs == foe) ? 1 : 0;
				if (kind == ST_BLD_ROCKET_TOWER && ready && g_aan[side] < SA_AAS)
				{
					pev(ent, pev_origin, g_aaat[side][g_aan[side]++]);
				}
			}
			continue;
		}
		if (bs != side)
		{
			continue;
		}
		if (g_bown[b] != side || g_boent[b] != ent)
		{
			g_born[b] = now;
		}
		g_bown[b] = side;
		g_boent[b] = ent;
		g_bokind[b] = kind;
		pev(ent, pev_origin, g_bopos[b]);
		if (!ready)
		{
			if (g_frn[side] < SA_FRAMES && kind != ST_BLD_SENTRY && kind != ST_BLD_PAD)
			{
				g_fre[side][g_frn[side]++] = ent;
			}
			g_bhp[b] = 0.0;
			if (g_fsince[b] <= 0.0 || g_fsince[b] > now)
			{
				g_fsince[b] = now;
			}
			continue;
		}
		if (g_fsince[b] > 0.0)
		{
			ailog(side, "a %s is finished, %.0f s after its frame (%d frames, %d builders wanted)", g_bname[clamp(kind, 0, sizeof g_bname - 1)], now - g_fsince[b], g_frn[side], StAi_BuilderSize(g_frn[side], g_bots[side]));
			g_fsince[b] = 0.0;
		}
		new Float:hp, Float:at[3], name[24];
		pev(ent, pev_health, hp);
		pev(ent, pev_origin, at);
		new bool:hurt = g_bhp[b] > 0.0 && hp < g_bhp[b] - 15.0;
		g_bhp[b] = hp;
		switch (kind)
		{
			case ST_BLD_BARRACKS:
			{
				g_bar[side]++;
				copy(name, charsmax(name), "the Barracks");
			}
			case ST_BLD_REFINERY:
			{
				g_ref[side]++;
				copy(name, charsmax(name), "the Refinery");
			}
			case ST_BLD_FACTORY:
			{
				g_fac[side]++;
				copy(name, charsmax(name), "the Factory");
			}
			case ST_BLD_LAB:
			{
				g_lab[side]++;
				copy(name, charsmax(name), "the Research Lab");
			}
			case ST_BLD_DEPOT:
			{
				g_dep[side]++;
				copy(name, charsmax(name), "the Repair Depot");
			}
			case ST_BLD_SUPPLYDEPOT:
			{
				g_sup[side]++;
				copy(name, charsmax(name), "the Supply Depot");
			}
			default:
			{
				copy(name, charsmax(name), "our base");
			}
		}
		new foes = foes_near(side, at, SA_THREAT);
		if (hurt)
		{
			struck(side, at, now);
			foes += 4;   // it is being hit, whoever does it
		}
		foes += (foes > 0 && kind == ST_BLD_BARRACKS) ? 2 : 0;
		if (kind == ST_BLD_BARRACKS && by_tickets())
		{
			foes += StAp_ScoreGuard(foes, !st_truck_alive(side) && st_base_barracks(side) <= 1);
		}
		threat(side, foes, at, name, worst);
	}
	new truck = st_truck_ent(side);
	if (truck > 0 && pev_valid(truck) && st_truck_alive(side))
	{
		new Float:at[3];
		pev(truck, pev_origin, at);
		new foes = foes_near(side, at, SA_THREAT);
		foes += foes > 0 ? 3 : 0;
		if (by_tickets())
		{
			foes += StAp_ScoreGuard(foes, st_base_barracks(side) < 1);
		}
		threat(side, foes, at, "the command truck", worst);
	}
	wall_frames(side);
	sense_supplies(side, now);
	phase_now(side);
	new before = g_tfoes[side];
	g_tfoes[side] = worst;
	g_danger[side] = max(min(worst * 8, 100), g_danger[side] * 9 / 10);
	new z = g_front[side];
	if (worst > 0)
	{
		field_ask(SA_F_DEF + side - 1, g_tat[side]);
	}
	else if (z)
	{
		new name[4], Float:at[3], Float:radius, Float:height, base, start;
		st_zone_info(z, name, charsmax(name), at, radius, height, base, start);
		field_ask(SA_F_DEF + side - 1, at);
	}
	if (worst >= 3 && before < 3)
	{
		ailog(side, "threat: %d at %s", worst, g_tname[side]);
	}
	if (now >= g_decay[side])
	{
		g_decay[side] = now + 45.0;
		g_arm[side] = max(g_arm[side] - 1, 0);
		g_foot[side] = max(g_foot[side] - 2, 0);
		g_losses[side] = max(g_losses[side] - 1, 0);
		if (g_wlost[side] > 0 && now - g_wlostat[side] > 600.0)
		{
			g_wlost[side]--;
			g_wlostat[side] = now;
		}
		if (g_flost[side] > 0 && now - g_flostat[side] > 600.0)
		{
			g_flost[side]--;
		}
		g_fseen[side] = g_fseen[side] * 8 / 10;
	}
}

/* ---- who is there ------------------------------------------------------------------------------------------------------------ */

/// An enemy vehicle on the ground in sight: its place is remembered, one that stays there counts once in 20 seconds.
car_seen(side, const Float:at[3], Float:now)
{
	new slot = 0;
	for (new k = 0; k < SA_CARS; k++)
	{
		if (g_carn[side][k] > 0 && flat(g_carat[side][k], at) < 700.0)
		{
			if (now - g_cart[side][k] > SA_CARS_OLD)
			{
				g_carn[side][k] = 0;
			}
			else if (now - g_cart[side][k] < 20.0)
			{
				return;
			}
			g_carn[side][k]++;
			g_cart[side][k] = now;
			return;
		}
		if (g_carn[side][slot] > 0 && (g_carn[side][k] < 1 || g_cart[side][k] < g_cart[side][slot]))
		{
			slot = k;
		}
	}
	g_carat[side][slot][0] = at[0];
	g_carat[side][slot][1] = at[1];
	g_carat[side][slot][2] = at[2];
	g_cart[side][slot] = now;
	g_carn[side][slot] = 1;
}

/// How often enemy vehicles were seen in the last minutes: anywhere, or (reach) before a point that looks that way, no nearer than a gun can turn to.
cars_seen(side, Float:now, const Float:at[3], Float:yaw, Float:reach)
{
	new n = 0;
	for (new k = 0; k < SA_CARS; k++)
	{
		if (g_carn[side][k] < 1 || now - g_cart[side][k] > SA_CARS_OLD)
		{
			continue;
		}
		if (reach > 0.0)
		{
			new Float:d = flat(g_carat[side][k], at), Float:off = floatatan2(g_carat[side][k][1] - at[1], g_carat[side][k][0] - at[0], degrees) - yaw;
			while (off > 180.0)
			{
				off -= 360.0;
			}
			while (off < -180.0)
			{
				off += 360.0;
			}
			if (d > reach || (d > 300.0 && floatabs(off) > 80.0))
			{
				continue;
			}
		}
		n += g_carn[side][k];
	}
	return n;
}

/// Whether it may have Anti-Tank Guns at all: its own cvar, the match's, and the model.
bool:guns_offered()
{
	return g_atmodel && get_pcvar_num(g_cv_atgun) > 0 && get_cvar_num("st_atgun") > 0;
}

/// Whether a gun beside a point of a way sees the way in: one of the next points, 900 to 2400 units off, with no wall between.
bool:gun_view(f, n, const Float:at[3])
{
	new Float:from[3], Float:end[3], Float:part, bool:far = false;
	from[0] = at[0];
	from[1] = at[1];
	from[2] = at[2] + 60.0;
	for (new i = 0; i < 9 && n; i++)
	{
		n = field_next(f, n);
		if (!n)
		{
			break;
		}
		node_at(n, end);
		new Float:d = flat(end, at);
		if (d < 900.0)
		{
			continue;
		}
		if (d > 2400.0)
		{
			break;
		}
		far = true;
		end[2] += 40.0;
		engfunc(EngFunc_TraceLine, from, end, IGNORE_MONSTERS, 0, 0);
		get_tr2(0, TR_flFraction, part);
		if (part >= 1.0)
		{
			return true;
		}
	}
	return !far;   // the way is short: the enemy's own base is near
}

sense_foes(side, Float:now)
{
	#pragma unused now
	new n = 0, foot = 0, armour = 0;
	for (new p = 1; p <= g_maxplayers && n < SA_FOES; p++)
	{
		if (is_user_alive(p) && St_IsFoe(side, st_side(p)) && st_side_sees(side, p) && !st_vehicle_seat(p))
		{
			new Float:o[3];
			pev(p, pev_origin, o);
			g_fpos[side][n][0] = o[0];
			g_fpos[side][n][1] = o[1];
			g_fpos[side][n][2] = o[2];
			g_fwt[side][n++] = 1;
			foot++;
		}
	}
	if (!oldplan(side))
	{
		// their AI soldiers, as far as its radar and its men's eyes show them
		for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
		{
			new list[SA_UNITS], k = st_units_list(foe, list, SA_UNITS, ST_UNIT_SOLDIER);
			for (new i = 0; i < k && n < SA_FOES; i++)
			{
				if (pev_valid(list[i]) && st_side_sees(side, list[i]))
				{
					new Float:o[3];
					pev(list[i], pev_origin, o);
					g_fpos[side][n][0] = o[0];
					g_fpos[side][n][1] = o[1];
					g_fpos[side][n][2] = o[2];
					g_fwt[side][n++] = 1;
					foot++;
				}
			}
		}
	}
	new flyers = 0;
	new most = min(st_vehicle_max(), ST_VEH_MAX);
	for (new h = 1; h <= most && n < SA_FOES; h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax;
		if (!st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive || !St_IsFoe(side, vs) || !st_side_sees_vehicle(side, h) || !pev_valid(ent))
		{
			continue;
		}
		if (type == ST_VEH_TRUCK)
		{
			continue;
		}
		new Float:o[3];
		pev(ent, pev_origin, o);
		g_fpos[side][n][0] = o[0];
		g_fpos[side][n][1] = o[1];
		g_fpos[side][n][2] = o[2];
		g_fwt[side][n++] = StAi_VehicleForce(type);
		if (type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL)
		{
			flyers++;
		}
		else
		{
			g_avat[side][0] = o[0];
			g_avat[side][1] = o[1];
			g_avat[side][2] = o[2];
			g_avt[side] = get_gametime();
			car_seen(side, o, get_gametime());
		}
		if (type != ST_VEH_HELI && type != ST_VEH_GUNSHIP && type != ST_VEH_VTOL && type != ST_VEH_BUGGY)
		{
			armour++;
		}
	}
	g_fn[side] = n;
	g_arm[side] = max(g_arm[side], armour);
	g_foot[side] = max(g_foot[side], foot);
	if (flyers > g_fly[side])
	{
		ailog(side, "sees %d enemy aircraft: Anti-Air", flyers);
	}
	g_fly[side] = max(g_fly[side], flyers);
	new all = 0;
	for (new i = 0; i < n; i++)
	{
		all += g_fwt[side][i];
	}
	g_fseen[side] = max(g_fseen[side], all);
}

/// Whether the side's men march in groups and heed the mutants.
bool:marching(side)
{
	return !oldplan(side) && get_pcvar_num(g_cv_march) > 0;
}

/// Whether the men of the side's attacks walk in packs (st_ai_pack).
bool:in_packs(side)
{
	return !oldplan(side) && get_pcvar_num(g_cv_pack) > 0;
}

/// Puts the attack's men who are in no pack yet into packs, by the way they have to go: those near each other come together.
packs_make(side)
{
	new list[SA_UNITS], n = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if ((g_role[e] != SA_R_OP && g_role[e] != SA_R_FLANK) || g_mser[e] != g_oser[side] || g_pack_ser[e] == g_oser[side] || !pev_valid(e))
		{
			continue;
		}
		new k = n++;
		while (k > 0 && g_mst[list[k - 1]] > g_mst[e])
		{
			list[k] = list[k - 1];
			k--;
		}
		list[k] = e;
	}
	new men = 0, first = 0;
	for (new i = 0; i < n; i++)
	{
		new e = list[i];
		if (!men || !StAp_PackTakes(men, g_mst[e] - first))
		{
			g_packs[side]++;
			men = 0;
			first = g_mst[e];
		}
		men++;
		g_pack_ser[e] = g_oser[side];
		g_pack_no[e] = g_packs[side];
	}
}

/// How many steps the hindmost of a man's pack is behind him; who is farther behind than ST_PACK_REACH does not count.
pack_gap(side, e)
{
	new gap = 0;
	for (new i = 0; i < g_un[side] && g_pack_ser[e] == g_oser[side]; i++)
	{
		new m = g_ul[side][i];
		if (m != e && g_pack_no[m] == g_pack_no[e] && g_pack_ser[m] == g_oser[side] && (g_role[m] == SA_R_OP || g_role[m] == SA_R_FLANK) && g_mst[m] - g_mst[e] <= ST_PACK_REACH)
		{
			gap = max(gap, g_mst[m] - g_mst[e]);
		}
	}
	return gap;
}

/// Whether the side sees a mutant within reach of a place.
bool:beast_near(side, const Float:at[3], Float:reach)
{
	for (new k = 0; k < g_ben[side]; k++)
	{
		if (flat(at, g_bepos[side][k]) < reach)
		{
			return true;
		}
	}
	return false;
}

/// The mutants the side sees now (its men's eyes and its radar, the haze counted: st_side_sees), and where it saw them lately.
sense_beasts(side, Float:now)
{
	g_ben[side] = 0;
	new mask = 0, e = g_maxplayers;
	while (marching(side) && g_ben[side] < SA_BEASTS && (e = engfunc(EngFunc_FindEntityByString, e, "noise3", "ms_hostile")) > 0)
	{
		if (pev(e, pev_deadflag) != DEAD_NO || (pev(e, pev_effects) & EF_NODRAW) || !st_side_sees(side, e))
		{
			continue;
		}
		new n = g_ben[side]++;
		pev(e, pev_origin, g_bepos[side][n]);
		new best = -1, old = 0;
		for (new k = 0; k < SA_NESTS; k++)
		{
			if (g_neseen[side][k] > 0 && flat(g_nepos[side][k], g_bepos[side][n]) < 1000.0)
			{
				best = k;
				break;
			}
			if (g_neseen[side][k] <= 0 || (g_neseen[side][old] > 0 && g_net_at[side][k] < g_net_at[side][old]))
			{
				old = k;
			}
		}
		if (best < 0)
		{
			best = old;
			g_neseen[side][best] = 0;
			g_nepos[side][best] = g_bepos[side][n];
		}
		g_neseen[side][best] = min(g_neseen[side][best] + 1, 60);
		g_net_at[side][best] = now;
	}
	for (new k = 0; k < SA_NESTS; k++)
	{
		if (g_neseen[side][k] > 0 && (now < g_net_at[side][k] || now - g_net_at[side][k] > float(ST_NEST_SECS)))
		{
			g_neseen[side][k] = 0;
		}
		mask |= StAp_NestKnown(g_neseen[side][k], floatround(now - g_net_at[side][k])) ? (1 << k) : 0;
	}
	if (mask & ~g_nemask[side])
	{
		for (new k = 0; k < SA_NESTS; k++)
		{
			if ((mask & (1 << k)) && !(g_nemask[side] & (1 << k)))
			{
				ailog(side, "mutants keep about %.0f %.0f: the next attacks go round them", g_nepos[side][k][0], g_nepos[side][k][1]);
			}
		}
	}
	g_nemask[side] = mask;
}

/// Once a turn: what the side does now (StAp_Stance), and why. A new one stands for 20 seconds unless it is hit or loses much.
judge(side, Float:now)
{
	if (oldplan(side))
	{
		return;
	}
	new men = 0, alive = 0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_connected(p) && st_side(p) == side)
		{
			men++;
			alive += is_user_alive(p) ? 1 : 0;
		}
	}
	g_alive[side] = men > 0 ? alive * 100 / men : 100;
	new lost = 0;
	for (new i = 0; i < min(g_lostn[side], SA_LOSTS); i++)
	{
		lost += (now >= g_lostt[side][i] && now - g_lostt[side][i] < 180.0) ? 1 : 0;
	}
	new was = g_stance[side], own = g_un[side] + g_vforce[side];
	new s = StAp_Stance(g_phase[side], g_bar[side], g_danger[side], g_alive[side], own, g_fseen[side], g_zfree[side], g_zown[side], g_ztheirs[side], lost, st_pool_get(side));
	if (by_tickets())
	{
		s = StAp_ScoreStance(s, zones_count(side, g_zown[side]), zones_count(foe_of(side), g_ztheirs[side]), foe_falls(foe_of(side)));
	}
	if (s == was || (now >= g_stat[side] && now - g_stat[side] < 20.0 && s != ST_AIS_DEFEND && s != ST_AIS_RECOVER))
	{
		return;
	}
	g_stance[side] = s;
	g_stat[side] = now;
	if ((s == ST_AIS_DEFEND || s == ST_AIS_RECOVER) && (now - g_waitat[side] > 300.0 || g_waitat[side] > now))
	{
		g_waitat[side] = now;   // the attacks wait a little; not again and again
	}
	ailog(side, "NOW %s (was %s): phase %s, own force %d (%d%% of the men alive), enemies seen %d, danger %d, zones %d, theirs %d, free %d, %d buildings lost in 3 min, credits %d", g_stname[s], g_stname[was],
		g_phname[g_phase[side]], own, g_alive[side], g_fseen[side], g_danger[side], g_zown[side], g_ztheirs[side], g_zfree[side], lost, st_pool_get(side));
	switch (s)
	{
		case ST_AIS_EXPAND: tell(side, false, "Commander: we take more ground.");
		case ST_AIS_DEFEND: tell(side, false, "Commander: we hold %s, the nearest go back there.", g_tname[side]);
		case ST_AIS_ATTACK: tell(side, false, "Commander: we are strong enough, we attack.");
		case ST_AIS_RECOVER: tell(side, false, "Commander: we lost much. We gather again before the next attack.");
	}
}

/// Sums for the log, each weighed with the seconds since the last look: 0 all seconds, 1 credits, 2 units, 3 of them with a job, 4 zones, 5 seconds a barracks was empty.
measure(side, Float:now)
{
	new Float:dt = now - g_mlast[side];
	g_mlast[side] = now;
	if (dt <= 0.0 || dt > 30.0)
	{
		return;
	}
	new pool = st_pool_get(side), busy = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i], role = g_role[e];
		busy += (role != SA_R_FREE && ((role != SA_R_OP && role != SA_R_FLANK) || (g_op[side] != ST_AIO_NONE && g_rop[e] == g_oser[side]))) ? 1 : 0;
	}
	g_mpeak[side] = max(g_mpeak[side], pool);
	g_msum[side][0] += dt;
	g_msum[side][1] += dt * float(pool);
	g_msum[side][2] += dt * float(g_un[side]);
	g_msum[side][3] += dt * float(busy);
	g_msum[side][4] += dt * float(g_zown[side]);
	g_msum[side][5] += g_empty[side] ? dt : 0.0;
	g_msum[side][6] += (g_lab[side] > 0 && now - g_labsince[side] > 5.0 && g_labuse[side]) ? dt : 0.0;
	g_msum[side][7] += g_dry[side] ? dt : 0.0;
	g_msum[side][8] += dt * float(at_factory(side, now));
	// the four jobs: does it build, research, supply and fight right now
	new pct, name[32], frames, trucks[8], t = g_supon[side] ? st_supply_trucks(side, trucks, sizeof trucks) : 0, bool:four[4];
	st_build_count(side, ST_KIND_BARRACKS, frames);
	four[0] = frames > 0 || (g_want[side] && g_wspot[side]);
	four[1] = st_build_research(side, pct, name, charsmax(name)) != 0;
	for (new i = 0; i < t; i++)
	{
		new load, cap, driver, from, to;
		four[2] = four[2] || (st_supply_truck(trucks[i], load, cap, driver, from, to) && driver && to >= 0);
	}
	four[3] = g_op[side] >= ST_AIO_GO || storms(side) || g_danger[side] >= 40;
	for (new i = 0; i < 4; i++)
	{
		g_msum[side][9 + i] += four[i] ? dt : 0.0;
	}
	g_msum[side][13] += (four[0] && four[1] && four[3] && (four[2] || !g_supon[side])) ? dt : 0.0;
	if (!g_mfirst[side][2] && g_sup[side] > 0)
	{
		g_mfirst[side][2] = st_play_seconds();
	}
}

/// How many crewed vehicles of the side stand still at a factory of its for 40 s or more.
at_factory(side, Float:now)
{
	new n = 0;
	for (new h = 1; h <= min(st_vehicle_max(), ST_VEH_MAX); h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax, Float:o[3];
		if (!st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive || vs != side || !(crew & 1) || type == ST_VEH_TRUCK || !pev_valid(ent) || g_vstill[h] <= 0.0 || now - g_vstill[h] < 40.0)
		{
			continue;
		}
		pev(ent, pev_origin, o);
		for (new b = 1; b <= ST_MAX_BUILDINGS; b++)
		{
			if (g_bown[b] == side && g_bokind[b] == ST_BLD_FACTORY && flat(o, g_bopos[b]) < 900.0)
			{
				n++;
				break;
			}
		}
	}
	return n;
}

measure_log(side)
{
	new Float:t4 = floatmax(g_msum[side][0], 1.0);
	ailog(side, "MEASURE2 (%s plan): lab idle with means %.1f min; buildings lost within 4 min %d; vehicles standing at the factory %.1f min; a Supply Depot empty %.1f min; supply runs %d, trucks lost %d; it built %.0f%%, researched %.0f%%, supplied %.0f%%, fought %.0f%% of the time, all at once %.0f%%",
		oldplan(side) ? "old" : "new", g_msum[side][6] / 60.0, g_early[side], g_msum[side][8] / 60.0, g_msum[side][7] / 60.0, g_deliv[side], g_trucklost[side], g_msum[side][9] * 100.0 / t4, g_msum[side][10] * 100.0 / t4,
		g_msum[side][11] * 100.0 / t4, g_msum[side][12] * 100.0 / t4, g_msum[side][13] * 100.0 / t4);
	new Float:t = floatmax(g_msum[side][0], 1.0), Float:u = floatmax(g_msum[side][2], 1.0);
	ailog(side, "MEASURE (%s plan): first research %d s, Logistics %d s, first Supply Depot %d s; credits %.0f on average, %d at the most; units with a job %.0f%%; zones %.1f on average; attacks won %d, failed %d; a barracks empty %.1f min",
		oldplan(side) ? "old" : "new", g_mfirst[side][0], g_mfirst[side][1], g_mfirst[side][2], g_msum[side][1] / t, g_mpeak[side], g_msum[side][3] * 100.0 / u, g_msum[side][4] / t,
		g_count[side][5], g_count[side][6], g_msum[side][5] / 60.0);
	ailog(side, "MARCH: men who waited for others on the way %d, who turned on mutants %d; walls put where it was attacked %d; targets marked for its artillery %d", g_mheld[side], g_mfought[side], g_wallsput[side], g_shells[side]);
}

/// A building it lost: remembered with its place, so that the same thing is not put there a third time.
lost_add(side, kind, const Float:at[3], Float:now)
{
	if (st_phase() != ST_PHASE_PLAY || (now >= g_leap[side] - 60.0 && now < g_leap[side]) || kind == ST_BLD_SENTRY || kind == ST_BLD_PAD)
	{
		return;
	}
	new i = g_lostn[side]++ % SA_LOSTS;
	g_lostk[side][i] = kind;
	g_lostp[side][i][0] = at[0];
	g_lostp[side][i][1] = at[1];
	g_lostp[side][i][2] = at[2];
	g_lostt[side][i] = now;
	ailog(side, "a %s is gone at %.0f %.0f (%d buildings lost round there)", g_bname[clamp(kind, 0, sizeof g_bname - 1)], at[0], at[1], lost_here(side, at, now));
}

/// How many of its buildings it lost round a place in the last quarter of an hour.
lost_here(side, const Float:at[3], Float:now)
{
	new n = 0;
	for (new i = 0; i < min(g_lostn[side], SA_LOSTS); i++)
	{
		n += (now >= g_lostt[side][i] && now - g_lostt[side][i] < 900.0 && flat(at, g_lostp[side][i]) < SA_LOSTNEAR) ? 1 : 0;
	}
	return n;
}

/// SUPPLIES (st_supply): the home stock, the buildings far from home that no Supply Depot serves, the danger at each place (its trucks keep away), and one
/// more truck when the places run low. Who drives and where to is st_supply's own business.
/// Another road for the trucks after one was lost on the way: the shortest one on the drive net that keeps 1200 away from the ambush. BFS from the truck;
/// once for each truck and ambush, one truck a pass.
truck_ways(side, Float:now)
{
	if (g_trucklostat[side] <= 0.0 || now - g_trucklostat[side] > 300.0 || !g_net)
	{
		return;
	}
	new trucks[8], n = st_supply_trucks(side, trucks, sizeof trucks);
	for (new i = 0; i < n; i++)
	{
		new load, cap, driver, from, to, Float:at[3], Float:goal[3];
		if (!pev_valid(trucks[i]) || g_viafor[side][i] == trucks[i] || !st_supply_truck(trucks[i], load, cap, driver, from, to) || driver <= g_maxplayers || to < 0)
		{
			continue;
		}
		pev(trucks[i], pev_origin, at);
		if (!truck_goal(side, load > 0 ? to : from, goal) || flat(at, goal) < 1500.0)
		{
			continue;
		}
		if (flat(at, g_ambush[side]) < 1500.0 || flat(goal, g_ambush[side]) < 1300.0 || StAi_OffLine(floatround(at[0]), floatround(at[1]), floatround(goal[0]), floatround(goal[1]),
			floatround(g_ambush[side][0]), floatround(g_ambush[side][1])) > 150 * 150)
		{
			continue;   // it is past it, goes to the very place, or passes far from it
		}
		g_viafor[side][i] = trucks[i];
		new Float:via[3];
		if (way_round(at, goal, g_ambush[side], via))
		{
			st_supply_via(side, trucks[i], via);
			ailog(side, "a supply truck takes another road, by %d %d: one was lost %d s ago at %d %d", floatround(via[0]), floatround(via[1]), floatround(now - g_trucklostat[side]),
				floatround(g_ambush[side][0]), floatround(g_ambush[side][1]));
		}
		return;
	}
}

/// Where a place of st_supply is (0: home).
bool:truck_goal(side, place, Float:at[3])
{
	if (place <= 0)
	{
		at = g_hpos[side];
		return true;
	}
	new ps, kind, amount, pcap, used, coming, bool:athome;
	return st_supply_place(place, ps, kind, amount, pcap, used, coming, athome, at) && ps == side;
}

/// The shortest way from a to b that keeps 1200 from a place; via: its point farthest off the straight line. False: there is none, or it is the straight one.
bool:way_round(const Float:a[3], const Float:b[3], const Float:shun[3], Float:via[3])
{
	static prev[SA_NODES], queue[SA_NODES];
	new p = node_near(a), q = node_near(b), head = 0, tail = 0;
	if (!p || !q || p == q)
	{
		return false;
	}
	for (new n = 0; n <= g_nn; n++)
	{
		prev[n] = -1;
	}
	prev[p] = 0;
	queue[tail++] = p;
	while (head < tail && prev[q] < 0)
	{
		new n = queue[head++];
		for (new l = g_nhead[n]; l; l = g_lnext[l])
		{
			new m = g_lto[l], Float:dx = g_nx[m] - shun[0], Float:dy = g_ny[m] - shun[1];
			if (prev[m] < 0 && dx * dx + dy * dy > 1440000.0)
			{
				prev[m] = n;
				queue[tail++] = m;
			}
		}
	}
	if (prev[q] < 0)
	{
		return false;
	}
	new best = 0, far = 60 * 60;   // OffLine's measure: tens of units, squared
	for (new n = q; n; n = prev[n])
	{
		new d = StAi_OffLine(floatround(a[0]), floatround(a[1]), floatround(b[0]), floatround(b[1]), floatround(g_nx[n]), floatround(g_ny[n]));
		if (d > far)
		{
			far = d;
			best = n;
		}
	}
	if (best)
	{
		node_at(best, via);
	}
	return best > 0;
}

sense_supplies(side, Float:now)
{
	new home, cap, cargo, truck;
	g_bare[side] = g_empty[side] = g_dry[side] = 0;
	g_supon[side] = st_supply_info(side, home, cap, cargo, truck) != 0;
	g_store[side] = (g_supon[side] && cap > 0) ? home * 100 / cap : 100;
	if (!g_supon[side])
	{
		return;
	}
	new list[ST_MAX_BUILDINGS + 1], n = st_supply_places(side, list, sizeof list), low = 0, far = 0, Float:bd = 0.0;
	for (new i = 0; i < n; i++)
	{
		new ps, kind, amount, pcap, used, coming, bool:athome, Float:at[3];
		if (!st_supply_place(list[i], ps, kind, amount, pcap, used, coming, athome, at) || ps != side || athome)
		{
			continue;
		}
		g_empty[side] += (kind == ST_BLD_BARRACKS && amount <= 0) ? 1 : 0;
		g_dry[side] += (kind == ST_BLD_SUPPLYDEPOT && amount <= 0) ? 1 : 0;
		new foes = foes_near(side, at, SA_THREAT);
		st_supply_danger(side, list[i], oldplan(side) ? min(foes * 20, 100) : StAp_TruckDanger(foes, list[i] == g_lostto[side] && g_trucklost[side] > 0 ? floatround(now - g_trucklostat[side]) : -1));
		far++;
		if (kind != ST_BLD_SUPPLYDEPOT && pcap > 0 && (amount + coming) * 2 < pcap)
		{
			low++;
		}
		new depot, there;
		if (kind != ST_BLD_SUPPLYDEPOT && !st_supply_from(list[i], depot, there) && !StAp_PlaceLost(lost_here(side, at, now)))
		{
			new Float:d = flat(at, g_hpos[side]);
			g_bare[side]++;
			if (g_bare[side] == 1 || d < bd)
			{
				g_bareat[side] = at;
				bd = d;
			}
		}
	}
	new trucks[8];
	if (!oldplan(side))
	{
		new have = st_supply_trucks(side, trucks, sizeof trucks), want = StAp_Trucks(far, g_trucklost[side], clamp(get_cvar_num("st_supply_truck_max"), 1, 4));
		new free = st_pool_get(side) - max(get_cvar_num("st_respawn_reserve"), 0) - get_cvar_num("st_supply_truck_cost");
		g_trucksave[side] = (have < want && low > 0) ? get_cvar_num("st_supply_truck_cost") : 0;   // towers and the like wait for it (place_try)
		if (have < want && far > 0 && now >= g_buyat[side] && free >= 0 && (low > 0 || purse(side, 650) > 0))
		{
			g_buyat[side] = now + 20.0;
			if (st_supply_truck_buy(side))
			{
				ailog(side, "buys a supply truck: %d of %d stand, %d places far from home, %d of them low, %d trucks lost so far", have, want, far, low, g_trucklost[side]);
			}
		}
		truck_ways(side, now);
		return;
	}
	if (low > 0 && now >= g_buyat[side] && st_supply_trucks(side, trucks, sizeof trucks) < 1 + min(far, 3) && purse(side, 650) > 0)
	{
		g_buyat[side] = now + 45.0;
		if (st_supply_truck_buy(side))
		{
			ailog(side, "buys a supply truck: %d of %d places far from home run low", low, far);
		}
	}
}

public st_supply_delivered(side, place, amount)
{
	if (St_IsSide(side) && g_on[side])
	{
		g_deliv[side]++;
		g_dropped[side] += amount;
	}
}

public st_supply_truck_lost(side, ent, to, load)
{
	if (St_IsSide(side) && g_on[side])
	{
		g_trucklost[side]++;
		g_trucklostat[side] = get_gametime();
		g_lostto[side] = to;
		arrayset(g_viafor[side], 0, sizeof g_viafor[]);
		if (pev_valid(ent))
		{
			pev(ent, pev_origin, g_ambush[side]);
		}
		else
		{
			g_trucklostat[side] = -1000.0;   // gone without a wreck: nobody knows where
		}
		ailog(side, "a supply truck is lost with %d supplies: the next ones get an escort", load);
	}
}

/// The phase of its match (StAp_Phase), told to the side and the log when it changes; and whether a zone of its own covers a barracks farther forward.
phase_now(side)
{
	new was = g_phase[side], m = st_play_seconds() / 60;
	g_phase[side] = StAp_Phase(was, m, g_bar[side], g_ref[side], g_lab[side], g_fac[side], g_sup[side], g_supon[side], g_zown[side], g_ztheirs[side], st_pool_get(side));
	if (g_phase[side] != was)
	{
		ailog(side, "PHASE %s (was %s): %d min, barracks %d, refineries %d, lab %d, factories %d, supply depots %d, zones %d to %d, credits %d", g_phname[g_phase[side]], g_phname[was], m,
			g_bar[side], g_ref[side], g_lab[side], g_fac[side], g_sup[side], g_zown[side], g_ztheirs[side], st_pool_get(side));
	}
	new f = SA_F_BASE + foe_of(side) - 1, rear, n, ent;
	g_held[side] = false;
	if (g_front[side] && g_fready[f] && (ent = foremost(side, rear, n)))
	{
		new Float:b[3], Float:z[3], name[4], Float:radius, Float:height, base, start;
		pev(ent, pev_origin, b);
		st_zone_info(g_front[side], name, charsmax(name), z, radius, height, base, start);
		new q = node_near(b), w = node_near(z);
		g_held[side] = q && w && g_field[f][w] >= 0 && g_field[f][w] <= g_field[f][q] - 4;
	}
}

bool:in_list(const list[], n, what)
{
	for (new i = 0; i < n; i++)
	{
		if (list[i] == what)
		{
			return true;
		}
	}
	return false;
}

/// The side's AI, and each one's role kept while it lives (a new body begins free).
sense_units(side)
{
	new list[SA_UNITS];
	new n = st_units_list(side, list, SA_UNITS);
	new was = g_ser[side];
	g_ser[side] = was + 1;
	g_bots[side] = 0;
	g_un[side] = 0;
	for (new i = 0; i < n; i++)
	{
		new e = list[i];
		if (e < 1 || e >= SA_ENTS || !pev_valid(e))
		{
			continue;
		}
		if (e <= g_maxplayers && st_seat_busy(e))
		{
			continue;   // a person called it to a vehicle or took its seat (st_seats): not the AI's just now
		}
		if (st_unit_person(e))
		{
			continue;   // it has a player's order, or follows a player's Officer: that wins until it is over
		}
		if (e <= g_maxplayers && st_duty_has(e))
		{
			if (g_rser[e] == was)
			{
				g_rser[e] = g_ser[side];   // helping somebody (st_duty): it keeps its place in its group and gets no order meanwhile
			}
			continue;
		}
		if (g_rser[e] != was)
		{
			g_role[e] = SA_R_FREE;
			g_rarg[e] = 0;
			g_rop[e] = 0;
			g_onext[e] = 0.0;
		}
		g_rser[e] = g_ser[side];
		new bool:bot = e <= g_maxplayers;
		g_ul[side][g_un[side]] = e;
		g_uk[side][g_un[side]++] = bot ? ST_UNIT_BOT : ST_UNIT_SOLDIER;
		if (bot)
		{
			g_bots[side]++;
		}
	}
}

set_role(e, role, arg = 0)
{
	g_role[e] = role;
	g_rarg[e] = arg;
	g_rat[e] = get_gametime();
	g_onext[e] = 0.0;
}

/* ---- the credits ------------------------------------------------------------------------------------------------------------ */

/// What it may spend now on something of a rank (its score): a building it needs more is saved for.
purse(side, score)
{
	new p = st_pool_get(side) - max(get_cvar_num("st_respawn_reserve"), 0) - StAi_KeepBack(difficulty(side));
	if (g_want[side] && g_wscore[side] > score)
	{
		new name[4], cost, cap, Float:hx, Float:hy;
		if (st_build_kind(g_kkind[g_want[side]], name, charsmax(name), cost, cap, hx, hy))
		{
			p -= cost;
		}
	}
	return p;
}

/* ---- building ---------------------------------------------------------------------------------------------------------------- */

choose_want(side, Float:now)
{
	new frames, best = 0, bs = 0, after = 0, as = 0, bool:logistics = g_supon[side] && st_research_done(side, ST_RES_LOGISTICS);
	new pool = st_pool_get(side), plants = many() ? StAp_PlanRefineries(g_ref[side], g_nnow[side], pool, st_play_seconds() / 60) : g_ref[side];
	lanes(side);
	leap(side, now);
	for (new w = 1; w <= ST_AIW_KINDS; w++)
	{
		if (now < g_wblock[side][w] || (w == ST_AIW_RADAR && g_lab[side] < 1))
		{
			continue;
		}
		new name[4], cost, cap, Float:hx, Float:hy;
		if (!st_build_kind(g_kkind[w], name, charsmax(name), cost, cap, hx, hy))
		{
			continue;
		}
		new have = st_build_count(side, g_kkind[w], frames);
		new s;
		if (oldplan(side))
		{
			s = StAi_BuildScore(w, have, cap, g_bar[side], g_ref[side], g_fac[side], g_nnow[side], g_danger[side], g_vn[side], st_play_seconds() / 60, pool);
		}
		else if (w == ST_AIW_AATOWER)
		{
			s = (have < StAp_AaTowers(g_fly[side]) && st_research_done(side, ST_RES_ANTIAIR)) ? 710 : 0;
		}
		else if (w == ST_AIW_ATGUN)
		{
			s = guns_offered() ? StAp_AtGunWant(have, StAp_AtGuns(cars_seen(side, now, g_hpos[side], 0.0, 0.0), g_arm[side], cap), g_phase[side], g_arm[side], g_danger[side], g_ref[side]) : 0;
		}
		else if (w == ST_AIW_HELIPAD)
		{
			s = StAp_Helipad(have, ai_flies(side, false) && st_research_done(side, ST_RES_ROTOR), g_vn[side] - g_vfly[side], g_danger[side], g_aan[side]);
		}
		else
		{
			s = StAp_Build(w, have, cap, g_phase[side], g_bar[side], plants, g_fac[side], g_nnow[side], g_danger[side], g_vn[side], pool, logistics, g_store[side], g_bare[side], g_held[side]);
		}
		if (s > bs)
		{
			as = bs;
			after = best;
			bs = s;
			best = w;
		}
		else if (s > as)
		{
			as = s;
			after = w;
		}
	}
	g_idle[side] = !best;
	if (frames >= max(get_cvar_num("st_frames_max"), 1) && best != ST_AIW_BARRICADE)
	{
		best = 0;   // the frames that stand come first
	}
	if (!best && pool > 3000 && now >= g_idle_log[side])
	{
		g_idle_log[side] = now + 60.0;
		ailog(side, "has %d credits and nothing to build (frames %d; barracks %d, refineries %d, free nodes %d, factories %d, vehicles %d of %d)", pool, frames,
			g_bar[side], g_ref[side], g_nnow[side], g_fac[side], g_vn[side], StAi_VehicleMost(difficulty(side), g_bots[side], get_cvar_num("st_veh_max"), pool));
	}
	if (best != g_want[side])
	{
		if (best)
		{
			ailog(side, "wants a %s (score %d; pool %d, frames %d; phase %s), after it a %s", g_kname[best], bs, pool, frames, g_phname[g_phase[side]], g_kname[after]);
			if (best != ST_AIW_TOWER && best != ST_AIW_BARRICADE && best != ST_AIW_ATGUN && g_said[side] != best)
			{
				g_said[side] = best;
				tell(side, false, after ? "Commander: next a %s, then a %s." : "Commander: next a %s.", g_kname[best], g_kname[after]);
			}
		}
		g_want[side] = best;
		g_wkind[side] = g_kkind[best];
		g_wtry[side] = 0;
		g_wspot[side] = false;
		g_sgood[side] = 0;
		g_wsince[side] = now;
		g_sn[side] = 0;
		for (new k = 0; k < 32; k++)
		{
			g_wwhy[side][k] = 0;
		}
		if (best == ST_AIW_TOWER || best == ST_AIW_BARRICADE || best == ST_AIW_ATGUN)
		{
			spots_of_ways(side);
		}
	}
	g_wscore[side] = bs;
}

/// Forgets the last look over the nodes: none counts as free until the next one is through.
node_again(side)
{
	g_nnow[side] = 0;
	g_nbest[side] = 0;
	g_ncur[side] = 0;
	g_nfree[side] = 0;
	g_nbestd[side] = 0.0;
}

/// Looks over the map's nodes, a few a job: how many it could put a refinery on now, and the best of them.
node_scan(side)
{
	new count = st_node_count();
	if (count < 1)
	{
		return;
	}
	new truck = st_truck_ent(side), Float:home[3];
	if (truck > 0 && pev_valid(truck))
	{
		pev(truck, pev_origin, home);
	}
	for (new i = 0; i < 2; i++)
	{
		new n = ++g_ncur[side];
		if (n > count)
		{
			g_nnow[side] = g_nfree[side];
			g_nbest[side] = floatround(g_nbestd[side]) > 0 ? g_nbest[side] : 0;
			g_ncur[side] = 0;
			g_nfree[side] = 0;
			g_nbestd[side] = 0.0;
			return;
		}
		new Float:at[3], Float:rich, zone, base, name[8];
		if (!st_node_info(n, at, rich, zone, base, name, charsmax(name)) || st_node_owner(n) != 0)
		{
			continue;
		}
		new why = st_ai_place(side, ST_KIND_REFINERY, at, 0.0, false);
		if (why == ST_PLACE_COOLDOWN || why == ST_PLACE_FRAMES)
		{
			g_ncur[side]--;   // said before the place was looked at: this one again later
			return;
		}
		if (why != ST_PLACE_OK && why != ST_PLACE_CREDITS)
		{
			continue;
		}
		new Float:nw = get_gametime(), lost = lost_here(side, at, nw);
		if (foes_near(side, at, SA_THREAT) > 0 || (oldplan(side) ? StAp_PlaceLost(lost) : bad_place(side, at, nw)))
		{
			if (lost == 1 && !oldplan(side))
			{
				g_nguard[side] = n;   // lost once: two men hold it first (posts_list)
			}
			continue;   // not under the enemy's guns, nor where it was destroyed without a guard since
		}
		g_nfree[side]++;
		new Float:d = flat(at, home) / floatmax(rich, 0.25) + 1.0;
		if (g_nbestd[side] <= 0.0 || d < g_nbestd[side])
		{
			g_nbestd[side] = d;
			g_nbest[side] = n;
		}
	}
}

/// A place found: the frame if the pool can pay it, else the place is kept for when it can.
bool:place_try(side, const Float:at[3], Float:yaw)
{
	new w = g_want[side];
	new bool:waits = false;
	if (g_trucksave[side] > 0 && g_wscore[side] < 850)
	{
		new name[4], cost, cap, Float:hx, Float:hy;
		waits = st_build_kind(g_wkind[side], name, charsmax(name), cost, cap, hx, hy) && st_pool_get(side) < cost + g_trucksave[side];
	}
	new why = st_ai_place(side, g_wkind[side], at, yaw, !waits);
	if (waits && why == ST_PLACE_OK)
	{
		why = ST_PLACE_CREDITS;   // a place that runs dry needs its truck first
	}
	if (why == ST_PLACE_OK)
	{
		if (w == ST_AIW_FACTORY)
		{
			g_yard[side] = 3;
		}
		g_count[side][0]++;
		ailog(side, "places a %s at %.0f %.0f %.0f (try %d, pool %d): %s", g_kname[w], at[0], at[1], at[2], g_wtry[side], st_pool_get(side), g_wreason[side]);
		if (w == ST_AIW_BARRICADE)
		{
			g_wblock[side][w] = get_gametime() + 15.0;
		}
		else if (w == ST_AIW_REFINERY)
		{
			node_again(side);   // that node is taken: the next want waits for a new look
		}
		g_want[side] = 0;
		g_wspot[side] = false;
		return true;
	}
	if (why == ST_PLACE_CREDITS || why == ST_PLACE_COOLDOWN)
	{
		g_wspot[side] = true;
		g_wat[side][0] = at[0];
		g_wat[side][1] = at[1];
		g_wat[side][2] = at[2];
		g_wyaw[side] = yaw;
		return true;
	}
	g_wwhy[side][clamp(why, 0, 31)]++;
	return false;
}

/// Whether nothing is to be built at a place now (StAp_PlaceBad; the plan of before: only after two losses).
bool:bad_place(side, const Float:at[3], Float:now)
{
	new lost = lost_here(side, at, now);
	return oldplan(side) ? StAp_PlaceLost(lost) : (lost > 0 && StAp_PlaceBad(lost, units_near(side, at, 1500.0)));
}

/// How many of a side's AI and people on foot stand near a place.
units_near(side, const Float:at[3], Float:reach)
{
	new n = ours_near(side, at, reach);
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (e > g_maxplayers && pev_valid(e))
		{
			new Float:o[3];
			pev(e, pev_origin, o);
			n += flat(o, at) <= reach ? 1 : 0;
		}
	}
	return n;
}

/// Whether a want's places are weighed against each other (site_score) rather than the first good one taken.
bool:weighs(side, w)
{
	return !oldplan(side) && w != ST_AIW_REFINERY && w != ST_AIW_TOWER && w != ST_AIW_BARRICADE && w != ST_AIW_FORWARD && w != ST_AIW_ATGUN;
}

/// The worth of a place for a want (StAp_SiteScore) by what the side knows, with the numbers for the log.
site_score(side, w, const Float:at[3], Float:now)
{
	new f = SA_F_BASE + foe_of(side) - 1, back = 0, road = -1, cover = 0, Float:ref[3], Float:h[3];
	h = g_hpos[side];
	ref = h;
	if (w == ST_AIW_SUPPLY && g_sup[side] > 0 && g_bare[side] > 0)
	{
		ref = g_bareat[side];
	}
	new q = node_near(at), z = node_near(ref);
	if (g_fready[f] && q && z && g_field[f][q] >= 0 && g_field[f][z] >= 0)
	{
		back = g_field[f][q] - g_field[f][z];
	}
	new x = floatround(at[0]), y = floatround(at[1]), best = 0;
	for (new i = 0; i < g_ln[side]; i++)
	{
		new d = StAi_OffLine(g_lane[side][i][0], g_lane[side][i][1], g_lane[side][i][2], g_lane[side][i][3], x, y);
		if (!i || d < best)
		{
			best = d;
		}
	}
	if (g_ln[side] > 0)
	{
		road = floatround(floatsqroot(float(max(best, 0)))) * 10;
	}
	for (new b = 1; b <= ST_MAX_BUILDINGS; b++)
	{
		cover += (g_bown[b] == side && flat(g_bopos[b], at) < 1500.0) ? 1 : 0;
	}
	new walk = floatround(flat(at, ref)), s = StAp_SiteScore(w, back, walk, road, cover, lost_here(side, at, now));
	new was[64];
	copy(was, charsmax(was), g_wreason[side]);
	formatex(g_wreason[side], charsmax(g_wreason[]), "%s (%d points: %d steps back, %d away, road %d, %d near)", was, s, back, walk, road, cover);
	return s;
}

/// Looks for the ground the factory will stand on before anything else takes it: the biggest building, whose vehicles need a way out. In the first
/// trial the armory, the lab and the depot had the room near the truck, and the factory went 2800 units away. True when the look is over.
bool:yard_look(side, Float:now)
{
	new name[4], cost, cap, frames, Float:hx, Float:hy;
	if (!st_build_kind(ST_KIND_FACTORY, name, charsmax(name), cost, cap, hx, hy) || st_build_count(side, ST_KIND_FACTORY, frames) > 0)
	{
		g_yard[side] = 2;
		return true;
	}
	for (new i = 0; i < SA_PROBES * 3; i++)
	{
		if (++g_ytry[side] > 70 || g_ygood[side] >= SA_LOOKS)
		{
			g_yard[side] = g_ygood[side] > 0 ? 1 : 2;
			if (g_yard[side] == 1)
			{
				new Float:p[3];
				p = g_yat[side];
				p[0] += floatcos(g_yyaw[side], degrees) * float(ST_FACTORY_PAD);
				p[1] += floatsin(g_yyaw[side], degrees) * float(ST_FACTORY_PAD);
				g_ywn[side] = drive_ways(p, SA_F_BASE + foe_of(side) - 1, g_yway[side], 0, SA_PADWAY);
				ailog(side, "keeps %.0f %.0f for the factory: %s", g_yat[side][0], g_yat[side][1], g_ywhy[side]);
			}
			else
			{
				ailog(side, "finds no ground to keep for the factory (%d places looked at)", g_ytry[side] - 1);
			}
			return true;
		}
		new Float:at[3], Float:yaw;
		if (!candidate(side, ST_AIW_FACTORY, g_ytry[side], at, yaw) || !site_open(side, ST_AIW_FACTORY, at, yaw, g_ytry[side]))
		{
			continue;
		}
		// asked for a barracks, as big: a factory needs its refinery first, and is refused for that before the ground is looked at
		new why = st_ai_place(side, ST_KIND_BARRACKS, at, yaw, false);
		if (why == ST_PLACE_COOLDOWN || why == ST_PLACE_FRAMES)
		{
			g_ytry[side]--;
			return false;
		}
		if (why != ST_PLACE_OK && why != ST_PLACE_CREDITS)
		{
			continue;
		}
		new s = site_score(side, ST_AIW_FACTORY, at, now);
		if (!g_ygood[side] || s > g_ybest[side])
		{
			g_ybest[side] = s;
			g_yat[side] = at;
			g_yyaw[side] = yaw;
			copy(g_ywhy[side], charsmax(g_ywhy[]), g_wreason[side]);
		}
		g_ygood[side]++;
	}
	return false;
}

place_job(side, Float:now)
{
	node_scan(side);
	walls_job(side, now);
	new w = g_want[side];
	if (!w || st_truck_state(side) != ST_TRUCK_DEPLOYED)
	{
		return;
	}
	new f = SA_F_BASE + foe_of(side) - 1;
	if (g_net && w != ST_AIW_REFINERY && !g_fready[f] && (g_fwant[f] || g_bf == f))
	{
		return;   // the ways out are not known yet
	}
	if (!g_yard[side] && !oldplan(side) && w != ST_AIW_REFINERY && !yard_look(side, now))
	{
		return;   // a few seconds: where the factory will stand comes first
	}
	if (w == ST_AIW_FACTORY && g_yard[side] == 1 && !g_wtry[side])
	{
		g_wtry[side] = 1;
		copy(g_wreason[side], charsmax(g_wreason[]), g_ywhy[side]);
		if (place_try(side, g_yat[side], g_yyaw[side]))
		{
			return;
		}
		g_yard[side] = 2;   // something stands there now: a new place
	}
	if (g_wspot[side])
	{
		new Float:at[3];
		at = g_wat[side];
		if (!place_try(side, at, g_wyaw[side]))
		{
			g_wspot[side] = false;   // taken meanwhile
		}
		return;
	}
	for (new i = 0; i < SA_PROBES; i++)
	{
		new Float:at[3], Float:yaw;
		new bool:over = ++g_wtry[side] > 120 || (weighs(side, w) && g_sgood[side] > 0 && (g_sgood[side] >= SA_LOOKS || g_wtry[side] > 70));
		if (over && g_sgood[side] > 0)
		{
			at = g_sbat[side];   // the best of those looked at
			copy(g_wreason[side], charsmax(g_wreason[]), g_sbwhy[side]);
			g_sgood[side] = 0;
			if (place_try(side, at, g_sbyaw[side]))
			{
				return;
			}
			continue;
		}
		if (over || !candidate(side, w, g_wtry[side], at, yaw))
		{
			g_wblock[side][w] = now + (w == ST_AIW_REFINERY ? 10.0 : 45.0);
			if (w == ST_AIW_REFINERY)
			{
				node_again(side);
			}
			g_count[side][7]++;
			new most = 0;
			for (new k = 1; k < 32; k++)
			{
				if (g_wwhy[side][k] > g_wwhy[side][most])
				{
					most = k;
				}
			}
			if (w == ST_AIW_ATGUN)
			{
				g_wblock[side][w] = now + (most == ST_PLACE_NEEDS ? 300.0 : 90.0);   // it can wait: not the same search over and over
			}
			ailog(side, "finds no place for a %s (%d tries, %d in the way of others, most refused for reason %d, %d times): something else first", g_kname[w], g_wtry[side],
				g_wwhy[side][0], most, most ? g_wwhy[side][most] : 0);
			g_want[side] = 0;
			return;
		}
		if (w != ST_AIW_REFINERY && !site_open(side, w, at, yaw, g_wtry[side]))
		{
			g_wwhy[side][0]++;
			continue;
		}
		if (weighs(side, w))
		{
			new why = st_ai_place(side, g_wkind[side], at, yaw, false);
			if (why == ST_PLACE_COOLDOWN)
			{
				g_wtry[side]--;
				return;   // said before the ground was looked at
			}
			if (why != ST_PLACE_OK && why != ST_PLACE_CREDITS)
			{
				g_wwhy[side][clamp(why, 0, 31)]++;
				continue;
			}
			new s = site_score(side, w, at, now);
			if (!g_sgood[side] || s > g_sbest[side])
			{
				g_sbest[side] = s;
				g_sbat[side] = at;
				g_sbyaw[side] = yaw;
				copy(g_sbwhy[side], charsmax(g_sbwhy[]), g_wreason[side]);
			}
			g_sgood[side]++;
			continue;
		}
		if (place_try(side, at, yaw))
		{
			return;
		}
	}
}

/// The ways out: from the truck and from each factory's pad down the ways to the enemy's base and to the attack. Nothing is built on them: a
/// side that walls up its own gate never attacks.
lanes(side)
{
	g_ln[side] = 0;
	new Float:p[3], truck = st_truck_ent(side), most = min(st_building_max(), ST_MAX_BUILDINGS);
	if (truck > 0 && pev_valid(truck))
	{
		pev(truck, pev_origin, p);
		lane_from(side, p);
	}
	// the vehicles that stand there now: a depot built across the way of a parked tank keeps it for good
	for (new h = 1; h <= min(st_vehicle_max(), ST_VEH_MAX); h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax;
		if (st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) && alive && vs == side && type != ST_VEH_TRUCK && pev_valid(ent))
		{
			pev(ent, pev_origin, p);
			if (flat(p, g_hpos[side]) < SA_HOME)
			{
				lane_from(side, p);
			}
		}
	}
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && bs == side && alive && kind == ST_BLD_FACTORY && pev_valid(ent))
		{
			new Float:ang[3];
			pev(ent, pev_origin, p);
			pev(ent, pev_angles, ang);
			p[0] += floatcos(ang[1], degrees) * float(ST_FACTORY_PAD);
			p[1] += floatsin(ang[1], degrees) * float(ST_FACTORY_PAD);
			lane_from(side, p);
		}
	}
	if (many() && truck > 0 && pev_valid(truck))
	{
		// the ways to the other enemies, as far as there is room for them: the war may turn that way
		pev(truck, pev_origin, p);
		for (new n = St_NextFoe(side, 0); n; n = St_NextFoe(side, n))
		{
			if (n != foe_of(side) && foe_lives(side, n))
			{
				g_ln[side] += drive_ways(p, SA_F_BASE + n - 1, g_lane[side], g_ln[side], SA_LANES);
			}
		}
	}
}

lane_from(side, const Float:from[3])
{
	for (new k = 0; k < 2; k++)
	{
		g_ln[side] += drive_ways(from, k ? SA_F_OP + side - 1 : SA_F_BASE + foe_of(side) - 1, g_lane[side], g_ln[side], SA_LANES);
	}
}

/// The ways a vehicle may take from a place toward a field's goal, SA_LANE steps of them, as pieces from out[at] on; how many. The net is a grid with
/// many ways of the same length, and reTS's pilot (h9_vehicle_drive.h PlanWay) takes another of them than field_next: in match 9 a side's own tower
/// and factory stood across it, and its tanks never left the base. So every one of the shortest counts.
drive_ways(const Float:from[3], f, out[][4], at, most)
{
	new start = node_near(from), was = at;
	if (!start || !g_fready[f] || g_field[f][start] < 0 || at >= most)
	{
		return 0;
	}
	new end = start;
	for (new i = 0; i < SA_LANE; i++)
	{
		new n = field_next(f, end);
		if (!n)
		{
			break;
		}
		end = n;
	}
	// from the start on, one step nearer the goal each time: how far each point is
	new count = 1, last = g_field[f][end];
	g_wayn[0] = start;
	g_wayc[0] = 0.0;
	g_wayb[0] = false;
	g_wayi[start] = 1;
	for (new i = 0; i < count; i++)
	{
		new n = g_wayn[i];
		if (g_field[f][n] <= last)
		{
			continue;
		}
		for (new l = g_nhead[n]; l; l = g_lnext[l])
		{
			new m = g_lto[l];
			if (g_field[f][m] != g_field[f][n] - 1)
			{
				continue;
			}
			new Float:c = g_wayc[i] + node_dist(n, m);
			if (g_wayi[m])
			{
				g_wayc[g_wayi[m] - 1] = floatmin(g_wayc[g_wayi[m] - 1], c);
			}
			else if (count < SA_WAYS)
			{
				g_wayn[count] = m;
				g_wayc[count] = c;
				g_wayb[count] = false;
				g_wayi[m] = ++count;
			}
		}
	}
	// back from the end: the pieces that are on a shortest way
	out[at][0] = floatround(from[0]);
	out[at][1] = floatround(from[1]);
	out[at][2] = floatround(g_nx[start]);
	out[at][3] = floatround(g_ny[start]);
	at++;
	if (g_wayi[end])
	{
		g_wayb[g_wayi[end] - 1] = true;
	}
	for (new i = count - 1; i > 0; i--)
	{
		if (!g_wayb[i])
		{
			continue;
		}
		new m = g_wayn[i];
		for (new l = g_nhead[m]; l; l = g_lnext[l])
		{
			new n = g_lto[l], j = g_wayi[n] - 1;
			if (j < 0 || g_field[f][n] != g_field[f][m] + 1 || g_wayc[j] + node_dist(n, m) > g_wayc[i] + 4.0)
			{
				continue;
			}
			g_wayb[j] = true;
			if (at < most)
			{
				out[at][0] = floatround(g_nx[n]);
				out[at][1] = floatround(g_ny[n]);
				out[at][2] = floatround(g_nx[m]);
				out[at][3] = floatround(g_ny[m]);
				at++;
			}
		}
	}
	for (new i = 0; i < count; i++)
	{
		g_wayi[g_wayn[i]] = 0;
	}
	return at - was;
}

/// How far two of the net's points are from each other.
Float:node_dist(a, b)
{
	new Float:x = g_nx[a] - g_nx[b], Float:y = g_ny[a] - g_ny[b];
	return floatsqroot(x * x + y * y);
}

/// Whether a thing of a want may stand there for the side's own traffic: off the ways out, with room for a vehicle between it and the
/// other buildings, and with a factory's pad open to the way out. (The core looks at the ground and its own rules after that.)
bool:site_open(side, w, const Float:at[3], Float:yaw, try)
{
	new name[4], cost, cap, Float:hx, Float:hy;
	if (!st_build_kind(g_kkind[w], name, charsmax(name), cost, cap, hx, hy))
	{
		return false;
	}
	new half = floatround(floatmax(hx, hy)), x = floatround(at[0]), y = floatround(at[1]);
	for (new i = 0; i < g_ln[side]; i++)
	{
		if (!StAi_WayOpen(g_lane[side][i][0], g_lane[side][i][1], g_lane[side][i][2], g_lane[side][i][3], x, y, half, try > 60 ? SA_ROOM_LEAST : SA_ROOM))
		{
			return false;
		}
	}
	if (g_yard[side] == 1 && w != ST_AIW_FACTORY)
	{
		// the ground kept for the factory, and the way out of its pad
		new fc, fm, Float:fx, Float:fy;
		if (st_build_kind(ST_KIND_FACTORY, name, charsmax(name), fc, fm, fx, fy)
			&& StAi_Gap(x, y, half, floatround(g_yat[side][0]), floatround(g_yat[side][1]), floatround(floatmax(fx, fy))) < SA_ROOM)
		{
			return false;
		}
		for (new i = 0; i < g_ywn[side]; i++)
		{
			if (!StAi_WayOpen(g_yway[side][i][0], g_yway[side][i][1], g_yway[side][i][2], g_yway[side][i][3], x, y, half, SA_ROOM_LEAST))
			{
				return false;
			}
		}
	}
	if (w == ST_AIW_BARRICADE)
	{
		return true;
	}
	if (w == ST_AIW_HELIPAD && !air_open(at))
	{
		return false;
	}
	// a factory's way from its pad to the net and on
	static way[SA_PADWAY][4];
	new pn = 0;
	if (w == ST_AIW_FACTORY)
	{
		new Float:p[3];
		p = at;
		p[0] += floatcos(yaw, degrees) * float(ST_FACTORY_PAD);
		p[1] += floatsin(yaw, degrees) * float(ST_FACTORY_PAD);
		if (try <= 60 && !pad_room(p, yaw))
		{
			return false;   // a wall right in front of it: its vehicles would stand between the two for ever (a cramped base: they roll out sideways)
		}
		pn = drive_ways(p, SA_F_BASE + foe_of(side) - 1, way, 0, SA_PADWAY);
		// not back through its own walls: a pad that looks away from the gate
		for (new i = 0; i < pn; i++)
		{
			if (!StAi_WayOpen(way[i][0], way[i][1], way[i][2], way[i][3], x, y, half, SA_ROOM_LEAST))
			{
				return false;
			}
		}
	}
	new most = min(st_building_max(), ST_MAX_BUILDINGS), room = try > 80 ? 90 : SA_ROOM;   // a full base: a man's width will do
	for (new b = 0; b <= most; b++)
	{
		new bs, ent = st_truck_ent(side), kind, bool:alive = true, bool:ready;
		if (b && (!st_building_info(b, bs, ent, kind, alive, ready) || bs != side))
		{
			continue;
		}
		if (!alive || ent <= 0 || !pev_valid(ent))
		{
			continue;
		}
		new Float:low[3], Float:high[3];
		pev(ent, pev_absmin, low);
		pev(ent, pev_absmax, high);
		new ox = floatround((low[0] + high[0]) * 0.5), oy = floatround((low[1] + high[1]) * 0.5);
		new oh = floatround(floatmax(high[0] - low[0], high[1] - low[1]) * 0.5);
		if (StAi_Gap(x, y, half, ox, oy, oh) < room)
		{
			return false;
		}
		for (new i = 0; i < pn; i++)
		{
			if (!StAi_WayOpen(way[i][0], way[i][1], way[i][2], way[i][3], ox, oy, oh, SA_ROOM_LEAST))
			{
				return false;
			}
		}
	}
	return true;
}

/// Whether an aircraft can come down on a place: the air over it is open, and round it above the roofs.
bool:air_open(const Float:at[3])
{
	new Float:low[3], Float:high[3], Float:part;
	low = at;
	low[2] += 60.0;
	high = low;
	high[2] += 1100.0;
	engfunc(EngFunc_TraceHull, low, high, IGNORE_MONSTERS, HULL_LARGE, 0, 0);
	get_tr2(0, TR_flFraction, part);
	if (part < 1.0 || get_tr2(0, TR_StartSolid))
	{
		return false;
	}
	low[2] = at[2] + 330.0;
	for (new i = 0; i < 8; i++)
	{
		high[0] = low[0] + floatcos(float(i * 45), degrees) * 420.0;
		high[1] = low[1] + floatsin(float(i * 45), degrees) * 420.0;
		high[2] = low[2];
		engfunc(EngFunc_TraceLine, low, high, IGNORE_MONSTERS, 0, 0);
		get_tr2(0, TR_flFraction, part);
		if (part < 1.0)
		{
			return false;
		}
	}
	return true;
}

/// The try-th place worth trying for a want: false when there are no more.
bool:candidate(side, w, try, Float:at[3], &Float:yaw)
{
	new truck = st_truck_ent(side);
	if (truck <= 0 || !pev_valid(truck))
	{
		return false;
	}
	new Float:home[3], Float:now = get_gametime();
	pev(truck, pev_origin, home);
	yaw = float(random(4) * 90);
	copy(g_wreason[side], charsmax(g_wreason[]), "in the base, clear of the vehicles' ways out");
	if (w == ST_AIW_REFINERY)
	{
		// the best node of the last look, then any other
		new n = (try == 1 && g_nbest[side]) ? g_nbest[side] : try - 1;
		new Float:rich, zone, base, name[8];
		if (n < 1)
		{
			n = 1;
		}
		formatex(g_wreason[side], charsmax(g_wreason[]), "the best free node (%d), no enemy near", n);
		return n <= st_node_count() && st_node_info(n, at, rich, zone, base, name, charsmax(name)) != 0;
	}
	if ((w == ST_AIW_SUPPLY && g_sup[side] > 0 && g_bare[side] > 0) || (w == ST_AIW_RADAR && try <= 60))
	{
		// beside the building that has none (a radar mast: the foremost barracks), never nearer the enemy than it stands
		new f = SA_F_BASE + foe_of(side) - 1, rear, n, Float:by[3];
		by = g_bareat[side];
		if (w == ST_AIW_RADAR)
		{
			new ent = foremost(side, rear, n);
			if (!ent)
			{
				return false;
			}
			pev(ent, pev_origin, by);
		}
		new Float:a = random_float(0.0, 360.0), Float:d = 380.0 + float(try) * 8.0;
		at[0] = by[0] + floatcos(a, degrees) * d;
		at[1] = by[1] + floatsin(a, degrees) * d;
		at[2] = by[2] + 64.0;
		new q = node_near(at), z = node_near(by);
		if (!q || (g_fready[f] && z && w == ST_AIW_SUPPLY && g_field[f][q] < g_field[f][z]) || foes_near(side, at, 2000.0) > 0 || bad_place(side, at, now))
		{
			at[2] += 9000.0;   // no: the next try
			return true;
		}
		at[2] = g_nz[q] + 24.0;
		copy(g_wreason[side], charsmax(g_wreason[]), w == ST_AIW_RADAR ? "beside the foremost barracks: it sees the front" : "behind a building far from home that no depot serves");
		return true;
	}
	if (w == ST_AIW_TOWER || w == ST_AIW_BARRICADE || w == ST_AIW_ATGUN)
	{
		if (!g_sn[side])
		{
			// no net: a ring toward the enemy
			if (try > 40)
			{
				return false;
			}
			new Float:eb[3], Float:y, Float:bb[4], Float:r, foe = foe_of(side);
			for (new k = many() ? random(3) : 0, n = foe; k > 0; k--)
			{
				n = St_NextFoe(side, n) ? St_NextFoe(side, n) : St_NextFoe(side, 0);   // toward any of them
				foe = foe_lives(side, n) ? n : foe;
			}
			st_base_info(foe, eb, y, bb, r);
			new Float:a = floatatan2(eb[1] - home[1], eb[0] - home[0], degrees) + random_float(-60.0, 60.0);
			new Float:d = random_float(600.0, 2200.0);
			at[0] = home[0] + floatcos(a, degrees) * d;
			at[1] = home[1] + floatsin(a, degrees) * d;
			at[2] = home[2] + 64.0;
			yaw = float(floatround(a / 15.0) * 15);
			return true;
		}
		new i = spot_best(side, w, now);
		if (i < 0)
		{
			return false;
		}
		node_at(g_snode[side][i], at);
		formatex(g_wreason[side], charsmax(g_wreason[]), "beside a way in that %d of its buildings and zones share", g_scount[side][i]);
		if (w == ST_AIW_ATGUN)
		{
			formatex(g_wreason[side], charsmax(g_wreason[]), "beside a way in that %d of its things share, enemy vehicles seen before it %d times", g_scount[side][i],
				cars_seen(side, now, at, g_syaw[side][i], 2800.0));
		}
		if (bad_place(side, at, now))
		{
			g_sused[side][i] = true;
			at[2] += 9000.0;   // destroyed there and nobody of its own near: another way in
			return true;
		}
		// beside the way, never on it: the side's own vehicles and men use it too. A barrier not near home at all
		new Float:off = random_float(240.0, 380.0) * (random(2) ? 1.0 : -1.0);
		at[0] += floatcos(g_syaw[side][i] + 90.0, degrees) * off;
		at[1] += floatsin(g_syaw[side][i] + 90.0, degrees) * off;
		if (w == ST_AIW_ATGUN && !gun_view(g_sfld[side][i], g_snode[side][i], at))
		{
			at[2] += 9000.0;   // a wall before it: another try beside the way
		}
		if (w == ST_AIW_BARRICADE && flat(at, home) < 3500.0)
		{
			at[2] += 9000.0;
			g_sused[side][i] = true;
		}
		if (try % 3 == 0)
		{
			g_sused[side][i] = true;   // three tries a spot
		}
		// a tower looks up the way, a barrier lies across it
		yaw = float(floatround((g_syaw[side][i] + (w == ST_AIW_BARRICADE ? 90.0 : 0.0)) / 15.0) * 15);
		return true;
	}
	if (w == ST_AIW_FORWARD && g_fready[SA_F_BASE + foe_of(side) - 1])
	{
		if (try == 1)
		{
			forward_list(side);
		}
		new bool:zones = get_cvar_num("st_barracks_zones") > 0;
		if (g_fwn[side] < 1 || try > (zones ? 115 : 60))
		{
			return false;
		}
		// in a zone the ground is what the ruins leave: wider about each point, for a flat place
		new Float:off = zones ? 280.0 : 90.0;
		node_at(g_fw[side][random(g_fwn[side])], at);
		at[0] += random_float(-off, off);
		at[1] += random_float(-off, off);
		if (zones)
		{
			// the ground there: the rules look for it only 64 below the point they are given
			new Float:up[3], Float:down[3];
			up = at;
			down = at;
			up[2] += 80.0;
			down[2] -= 400.0;
			engfunc(EngFunc_TraceLine, up, down, IGNORE_MONSTERS, 0, 0);
			get_tr2(0, TR_vecEndPos, down);
			at[2] = down[2] + 2.0;
		}
		new Float:front[3], zn[4], Float:zr, Float:zh, zb, zs, f = SA_F_BASE + foe_of(side) - 1, a, b;
		if (!g_front[side] || !st_zone_info(g_front[side], zn, charsmax(zn), front, zr, zh, zb, zs) || !(a = node_near(at)) || !(b = node_near(front)) || (g_field[f][a] < g_field[f][b] - 2 && !(zones && in_own_zone(side, at, f, g_field[f][a])))
			|| foes_near(side, at, 2500.0) > (zones ? 1 : 0) || bad_place(side, at, now))
		{
			at[2] += 9000.0;   // past its own front, under fire, or lost there twice: the next try
		}
		formatex(g_wreason[side], charsmax(g_wreason[]), "behind the foremost zone it holds (%s)", zn);
		return true;
	}
	if (w == ST_AIW_FORWARD)
	{
		return false;
	}
	// a building of the base: rings round the truck, wider as they fail
	new Float:d = 560.0 + float(try) * 24.0 + random_float(0.0, 160.0), Float:a = random_float(0.0, 360.0);
	at[0] = home[0] + floatcos(a, degrees) * d;
	at[1] = home[1] + floatsin(a, degrees) * d;
	at[2] = home[2] + 64.0;
	new n = node_near(at);
	if (n)
	{
		at[2] = g_nz[n] + 24.0;
		if (g_ndeg[n] < 5 || foes_near(side, at, 1500.0) > 0 || bad_place(side, at, get_gametime()))
		{
			at[2] += 9000.0;   // a narrow way: left open for the vehicles; nor under fire, nor where one was just destroyed and nobody stands
		}
	}
	return true;
}

/// Its finished barracks nearest the enemy's base by the ways (0 none), the one a leap forward can do without (never the start one; 0
/// none), and how many are finished.
foremost(side, &rear, &n)
{
	new f = SA_F_BASE + foe_of(side) - 1, best = 0, bf = 0, rf = 0, home = 0, hf = -1, most = min(st_building_max(), ST_MAX_BUILDINGS);
	rear = 0;
	n = 0;
	for (new pass = 0; pass < 2; pass++)
	{
		for (new b = 1; b <= most; b++)
		{
			new bs, ent, kind, bool:alive, bool:ready, Float:p[3];
			if (!st_building_info(b, bs, ent, kind, alive, ready) || bs != side || !alive || !ready || kind != ST_BLD_BARRACKS || !pev_valid(ent))
			{
				continue;
			}
			pev(ent, pev_origin, p);
			new q = node_near(p), steps = q ? g_field[f][q] : -1;
			if (steps < 0)
			{
				continue;
			}
			if (pass == 0)
			{
				n++;
				if (!best || steps < bf)
				{
					best = ent;
					bf = steps;
				}
				if (steps > hf)
				{
					home = ent;
					hf = steps;
				}
			}
			else if (ent != best && ent != home && (!rear || steps > rf))
			{
				rear = ent;
				rf = steps;
			}
		}
	}
	return best;
}

/// Whether a point of the net lies in a zone the side holds, where a barracks may stand (st_barracks_zones): on the
/// half of it away from the enemy's base (field f, steps: the point's).
bool:in_own_zone(side, const Float:at[3], f, steps)
{
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		if (!St_ForwardZone(side, st_zone_owner(z), st_zone_taker(z)))
		{
			continue;
		}
		new name[4], Float:mid[3], Float:radius, Float:height, zb, zs;
		st_zone_info(z, name, charsmax(name), mid, radius, height, zb, zs);
		if (!zb && flat(at, mid) < radius - 200.0 && floatabs(at[2] - mid[2]) < 600.0)
		{
			new n = node_near(mid);
			return n > 0 && steps >= g_field[f][n];
		}
	}
	return false;
}

/// The open points a barracks' reach (st_build_radius_barracks) round the foremost barracks, or in a zone it holds (st_barracks_zones), that lie nearest
/// the enemy's base by the ways.
forward_list(side)
{
	new f = SA_F_BASE + foe_of(side) - 1, rear, n, ent = foremost(side, rear, n);
	g_fwn[side] = 0;
	if (!ent || !g_fready[f])
	{
		return;
	}
	new Float:p[3], Float:reach = floatmax(get_cvar_float("st_build_radius_barracks") - 130.0, 600.0);
	pev(ent, pev_origin, p);
	new q = node_near(p), from = q ? g_field[f][q] : -1, low = from - 1, bool:zones = get_cvar_num("st_barracks_zones") > 0;
	for (new pass = 0; pass < 2; pass++)
	{
		for (new i = 1; i <= g_nn && g_fwn[side] < SA_SPOTS; i++)
		{
			new steps = g_field[f][i];
			if (steps < SA_FORWARD || steps > low + (pass ? (zones ? 8 : 3) : -1) || steps >= from - 1 || g_ndeg[i] < 6)
			{
				continue;
			}
			new Float:o[3];
			node_at(i, o);
			if (flat(o, p) > reach && !(zones && in_own_zone(side, o, f, steps)))
			{
				continue;
			}
			if (!pass)
			{
				low = steps;
			}
			else
			{
				g_fw[side][g_fwn[side]++] = i;
			}
		}
	}
}

/// With every barracks it may have standing, the hindmost of those on the way gives its place to one farther forward: its men would walk
/// for minutes from there. The start barracks stays.
leap(side, Float:now)
{
	new name[4], cost, cap, Float:hx, Float:hy, frames;
	if (now < g_leap[side] || !st_build_kind(ST_KIND_BARRACKS, name, charsmax(name), cost, cap, hx, hy))
	{
		return;
	}
	g_leap[side] = now + 15.0;
	if (many() && now - g_foeat[side] < float(ST_AF_HOLD))
	{
		return;   // the war has just turned: the barracks against the old enemy stay for now
	}
	new rear, n;
	if (st_build_count(side, ST_KIND_BARRACKS, frames) < cap || !foremost(side, rear, n) || !rear)
	{
		return;
	}
	forward_list(side);
	if (!StAi_Leaps(n, cap, g_fwn[side], g_danger[side], st_pool_get(side), cost))
	{
		return;
	}
	if (st_ai_raze(side, rear) == 1)
	{
		g_leap[side] = now + 60.0;
		g_wblock[side][ST_AIW_BARRACKS] = now + 60.0;
		g_wblock[side][ST_AIW_FORWARD] = now + 11.0;
		ailog(side, "takes a barracks behind the others down for one farther forward");
	}
}

/// The points the enemy's ways to the side's things pass, the last stretch of each, and how many ways pass each. With three or four sides every
/// enemy's: a point where the ways of two of them meet counts for both.
spots_of_ways(side)
{
	g_sn[side] = 0;
	spots_from_base(side, foe_of(side));
	for (new n = many() ? St_NextFoe(side, 0) : 0; n; n = St_NextFoe(side, n))
	{
		if (n != foe_of(side) && foe_lives(side, n))
		{
			spots_from_base(side, n);
		}
	}
}

spots_from_base(side, foe)
{
	new f = SA_F_BASE + foe - 1;
	if (!g_fready[f])
	{
		return;
	}
	new most = min(st_building_max(), ST_MAX_BUILDINGS), Float:p[3];
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && bs == side && alive && pev_valid(ent) && kind != ST_BLD_MG_TOWER && kind != ST_BLD_ATGUN
			&& kind != ST_BLD_SENTRY && kind != ST_BLD_PAD)
		{
			pev(ent, pev_origin, p);
			spots_from(side, f, p);
		}
	}
	new truck = st_truck_ent(side);
	if (truck > 0 && pev_valid(truck))
	{
		pev(truck, pev_origin, p);
		spots_from(side, f, p);
	}
	if (g_front[side])
	{
		new name[4], Float:radius, Float:height, base, start;
		st_zone_info(g_front[side], name, charsmax(name), p, radius, height, base, start);
		spots_from(side, f, p);
	}
}

spots_from(side, f, const Float:from[3])
{
	new n = node_near(from);
	for (new i = 0; i < 6 && n; i++)
	{
		new m = field_next(f, n);
		if (!m)
		{
			return;
		}
		if (i >= 1)
		{
			new k = 0;
			while (k < g_sn[side] && g_snode[side][k] != m)
			{
				k++;
			}
			if (k >= SA_SPOTS)
			{
				return;
			}
			if (k == g_sn[side])
			{
				g_sn[side]++;
				g_snode[side][k] = m;
				g_sfld[side][k] = f;
				g_scount[side][k] = 0;
				g_sused[side][k] = false;
				g_syaw[side][k] = floatatan2(g_ny[m] - g_ny[n], g_nx[m] - g_nx[n], degrees);
			}
			g_scount[side][k]++;
		}
		n = m;
	}
}

/// The best spot not used up for a tower, a barrier or an Anti-Tank Gun, -1 none.
spot_best(side, w, Float:now)
{
	new best = -1, bs = 0, most = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new i = 0; i < g_sn[side]; i++)
	{
		if (g_sused[side][i])
		{
			continue;
		}
		new Float:at[3], towers = 0, near = 0, assets = 0, guns = 0;
		node_at(g_snode[side][i], at);
		for (new b = 1; b <= most; b++)
		{
			new bs2, ent, kind, bool:alive, bool:ready;
			if (st_building_info(b, bs2, ent, kind, alive, ready) && alive && bs2 == side && kind == ST_BLD_MG_TOWER && pev_valid(ent))
			{
				new Float:o[3];
				pev(ent, pev_origin, o);
				new Float:d = flat(o, at);
				towers += d < 700.0 ? 1 : 0;
				near += (d >= 700.0 && d < 1700.0) ? 1 : 0;
			}
			else if (alive && bs2 == side && kind != ST_BLD_SENTRY && kind != ST_BLD_PAD && flat(g_bopos[b], at) < 1400.0)
			{
				guns += kind == ST_BLD_ATGUN ? 1 : 0;
				assets++;
			}
		}
		new s = oldplan(side) ? StAi_ChokeScore(g_scount[side][i], g_ndeg[g_snode[side][i]], towers) + 200
			: StAp_TowerSpot(g_scount[side][i], g_ndeg[g_snode[side][i]], towers, near, assets, lost_here(side, at, get_gametime()));
		if (w == ST_AIW_ATGUN)
		{
			s = StAp_AtGunSpot(g_scount[side][i], cars_seen(side, now, at, g_syaw[side][i], 2800.0), guns, towers + near, assets - guns, lost_here(side, at, now));
		}
		if (best < 0 || s > bs)
		{
			best = i;
			bs = s;
		}
	}
	return best;
}

/// The builders at a frame work on it: a stroke a job, as a player's build tool.
build_strokes(side)
{
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (g_role[e] == SA_R_BUILD && pev_valid(e) && (e > g_maxplayers || is_user_alive(e)) && pev_valid(g_rarg[e]))
		{
			st_build_work(e, g_rarg[e]);
		}
	}
}

/// How many tracks a vehicle has lost (mp.dll: vuser2.y 64 the left one, 128 the right one).
tracks_off(veh)
{
	new Float:v[3];
	pev(veh, pev_vuser2, v);
	new bits = floatround(v[1]);
	return ((bits >> 6) & 1) + ((bits >> 7) & 1);
}

/// Whether an Engineer on its duty (st_duty) stands there: the repair is its.
bool:duty_at(const Float:at[3], Float:reach)
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		new Float:o[3];
		if (!is_user_alive(p) || !is_user_bot(p) || !st_duty_has(p))
		{
			continue;
		}
		pev(p, pev_origin, o);
		if (get_distance_f(o, at) < reach)
		{
			return true;
		}
	}
	return false;
}

/// The gunner of a vehicle with a track off gets out, mends it as a player does (the Sapper's Torch) and is sent for the gun again.
mend_tracks(side, Float:now)
{
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (e > g_maxplayers || g_role[e] != SA_R_GUN || !is_user_alive(e) || !pev_valid(g_rarg[e]))
		{
			continue;
		}
		new veh = g_rarg[e], off = tracks_off(veh);
		if (!off)
		{
			if (g_mend[e] == veh)
			{
				ailog(side, "vehicle %d has its tracks again", veh);
				set_role(e, SA_R_FREE);   // the nearest man is sent for the gun: this one
			}
			g_mend[e] = 0;
			continue;
		}
		new Float:at[3], Float:o[3], bool:human;
		pev(veh, pev_origin, at);
		pev(e, pev_origin, o);
		if (st_vehicle_seat(e) == veh)
		{
			driver_of(side, veh, human);
			if (!human && !duty_at(at, 200.0) && StAi_MendsTrack(off, foes_near(side, at, 1500.0)) && st_vehicle_unboard(e))
			{
				g_mend[e] = veh;
				g_rat[e] = now;
				ailog(side, "unit %d gets out to put a track back on vehicle %d", e, veh);
			}
		}
		else if (g_mend[e] == veh && flat(o, at) < 300.0)
		{
			g_rat[e] = now;   // this runs every 0.4 s: two strokes of the torch
			st_vehicle_repair(e, veh);
			st_vehicle_repair(e, veh);
		}
	}
}

/* ---- research ---------------------------------------------------------------------------------------------------------------- */

/// Why an item now, for the log.
research_why(side, item)
{
	new why[72];
	switch (item)
	{
		case 20: copy(why, charsmax(why), "without it no supply is ever made again");
		case 1, 2, 7:
		{
			if (g_foot[side] > 0)
			{
				formatex(why, charsmax(why), "it fights men on foot (%d seen)", g_foot[side]);
			}
			else
			{
				copy(why, charsmax(why), "everybody on foot is better for it from the first minute");
			}
		}
		case 3: copy(why, charsmax(why), g_arm[side] ? "it has met armour" : "nothing better is left");
		case 4: formatex(why, charsmax(why), "%d enemy buildings are known", g_kbld[side]);
		case 6: copy(why, charsmax(why), g_fac[side] ? "its factory can build tanks" : "nothing better is left");
		case 9: copy(why, charsmax(why), "men by air over the front, once the first vehicles stand");
		case 10: copy(why, charsmax(why), "its aircraft fly: an armed one for the attack");
		case 11, 12: copy(why, charsmax(why), g_phase[side] == ST_PH_FINISH ? "the Lance ends the match" : "the Heavies' laser gun, and the way to the Lance");
		case 13, 16, 17: formatex(why, charsmax(why), "it lost %d vehicles", g_losses[side]);
		case 19: copy(why, charsmax(why), g_fly[side] ? "it has met aircraft" : "nothing better is left");
		default: copy(why, charsmax(why), "nothing better is left");
	}
	return why;
}

research_job(side, Float:now)
{
	new pct, name[32];
	if (g_lab[side] < 1 || st_build_research(side, pct, name, charsmax(name)))
	{
		g_labsince[side] = now;
		return;
	}
	new best = 0, bs = 0, bcost = 0, bname[32], idle = floatround(now - g_labsince[side]), free = st_pool_get(side) - max(get_cvar_num("st_respawn_reserve"), 0);
	new cheap = 0, cs = 0, ccost = 0, cname[32];   // the best of those the pool can pay now
	for (new item = 1; item <= 40; item++)
	{
		new cost, secs, need;
		new ok = st_research_item(item, name, charsmax(name), cost, secs, need);
		if (!ok)
		{
			break;
		}
		if (ok < 0 || st_research_done(side, item) || (need > 0 && !st_research_done(side, need)))
		{
			continue;
		}
		new s = oldplan(side) ? StAi_ResearchScore(item, g_arm[side], g_foot[side], g_fac[side], g_losses[side], g_kbld[side], g_ref[side])
			: StAp_Research(item, g_phase[side], g_supon[side], g_fac[side], g_arm[side], g_foot[side], g_kbld[side], g_losses[side], g_fly[side], g_ref[side], st_pool_get(side));
		if ((item == ST_RES_ROTOR || item == ST_RES_GUNSHIP) && ai_flies(side, item == ST_RES_GUNSHIP))
		{
			s = StAp_FlightResearch(item == ST_RES_GUNSHIP, g_phase[side], g_fac[side], g_vn[side] - g_vfly[side], g_flown[side], g_aan[side], g_danger[side]);
		}
		if (item == ST_RES_WALKER && ai_walks(side))
		{
			s = StAp_WalkerResearch(g_phase[side], g_fac[side], g_vn[side] - g_vfly[side], st_pool_get(side));
		}
		if (item == ST_RES_MINES && !oldplan(side) && get_pcvar_num(g_cv_mines) && get_cvar_num("st_duty") && get_cvar_num("st_duty_lay"))
		{
			s = StAp_MinesResearch(g_phase[side], g_arm[side]);
		}
		if (item == ST_RES_SMOKE && !oldplan(side) && get_pcvar_num(g_cv_smoke))
		{
			s = StAp_SmokeResearch(g_phase[side], g_fac[side], g_vn[side] - g_vfly[side], g_losses[side]);
		}
		if (s > bs)
		{
			best = item;
			bs = s;
			bcost = cost;
			copy(bname, charsmax(bname), name);
		}
		if (s > cs && cost <= free)
		{
			cheap = item;
			cs = s;
			ccost = cost;
			copy(cname, charsmax(cname), name);
		}
	}
	g_labuse[side] = cheap > 0 && cs >= 100;   // it could work on something: idle time from here on is a fault (measure)
	new bool:pays = best && purse(side, bs) >= bcost;
	if (!pays && !oldplan(side) && best)
	{
		if (StAp_LabFirst(idle, g_want[side] ? g_wscore[side] : 0, free - bcost))
		{
			pays = true;
		}
		else if (cheap && cheap != best && StAp_LabInstead(idle, bs, cs) && StAp_LabFirst(idle, g_want[side] ? g_wscore[side] : 0, free - ccost))
		{
			best = cheap;
			bs = cs;
			copy(bname, charsmax(bname), cname);
			pays = true;
		}
	}
	if (best && pays && st_ai_research(side, best) == ST_PLACE_OK)
	{
		g_count[side][1]++;
		if (!g_mfirst[side][0])
		{
			g_mfirst[side][0] = max(st_play_seconds(), 1);
		}
		if (best == ST_RES_LOGISTICS)
		{
			g_mfirst[side][1] = max(st_play_seconds(), 1);
		}
		ailog(side, "researches %s after %d s without a topic: %s (score %d; phase %s, armour seen %d, aircraft %d, foot %d, enemy buildings known %d, vehicles lost %d)", bname, idle, research_why(side, best), bs,
			g_phname[g_phase[side]], g_arm[side], g_fly[side], g_foot[side], g_kbld[side], g_losses[side]);
		tell(side, false, "Commander: we research %s.", bname);
	}
}

/* ---- squads ------------------------------------------------------------------------------------------------------------------- */

/// The spawn point for each thing its dead bots can come back for, once a round of its thinking: a few distances, no search.
spawn_job(side)
{
	new list[ST_MAX_SPAWNS], n = 0;
	g_spdist[side] = -1;
	for (new w = 0; w <= ST_ASP_BUILD; w++)
	{
		g_spn[side][w] = g_zsp[side][w] = 0;
		g_spd[side][w] = g_zspd[side][w] = -1;
	}
	if (oldplan(side) || get_pcvar_num(g_cv_spawns) < 1 || (n = st_spawn_list(side, list, ST_MAX_SPAWNS)) < 1)
	{
		return;
	}
	new Float:to[ST_ASP_BUILD + 1][3], bool:is[ST_ASP_BUILD + 1], bests[ST_ASP_BUILD + 1];
	is[ST_ASP_HELP] = g_tfoes[side] >= 2;
	to[ST_ASP_HELP] = g_tat[side];
	is[ST_ASP_ATTACK] = g_op[side] == ST_AIO_GATHER || g_op[side] == ST_AIO_SPLIT || g_op[side] == ST_AIO_GO;
	to[ST_ASP_ATTACK] = g_oat[side];
	if (g_frn[side] > 0 && pev_valid(g_fre[side][0]))
	{
		is[ST_ASP_BUILD] = true;
		pev(g_fre[side][0], pev_origin, to[ST_ASP_BUILD]);
	}
	// the front: the enemy's base, for those with nothing else to come back for
	new Float:eb[3], Float:yaw, Float:bb[4], Float:r;
	st_base_info(foe_of(side), eb, yaw, bb, r);
	to[ST_ASP_FRONT] = eb;
	for (new i = 0; i < n; i++)
	{
		new s, kind, bool:ready, Float:o[3], left = -1, cap;
		if (!st_spawn_info(list[i], s, kind, ready, o) || s != side)
		{
			continue;
		}
		if (ready)
		{
			g_spd[side][ST_ASP_FRONT] = (g_spd[side][ST_ASP_FRONT] < 0) ? floatround(flat(o, eb)) : min(g_spd[side][ST_ASP_FRONT], floatround(flat(o, eb)));
		}
		if (!st_supply_barracks(list[i], left, cap))
		{
			left = -1;
		}
		new foes = foes_near(side, o, 900.0);
		for (new w = ST_ASP_HELP; w <= ST_ASP_BUILD; w++)
		{
			new d = floatround(flat(o, to[w])), v = is[w] ? StAp_SpawnWorth(d, foes, left) : -1;
			if (v >= 0 && (!g_spn[side][w] || v > bests[w]))
			{
				g_spn[side][w] = list[i];
				bests[w] = v;
				g_spd[side][w] = d;
				if (w == ST_ASP_HELP)
				{
					g_spdist[side] = d;
				}
			}
		}
	}
}

/// The zone nearest each thing its dead bots can come back for (st_zone_spawns), after spawn_job.
zone_job(side)
{
	if (oldplan(side) || g_spd[side][ST_ASP_FRONT] < 0)
	{
		return;
	}
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		new name[4], Float:at[3], Float:radius, Float:height, base, start;
		if (st_zone_owner(z) != side || !st_zone_info(z, name, charsmax(name), at, radius, height, base, start) || foes_near(side, at, 2000.0) > 0 || !st_zone_opens(z, side))
		{
			continue;
		}
		for (new w = 0; w <= ST_ASP_BUILD; w++)
		{
			new Float:to[3], Float:yaw, Float:bb[4], Float:r;
			if (w == ST_ASP_FRONT)
			{
				st_base_info(foe_of(side), to, yaw, bb, r);
			}
			else if (!g_spn[side][w])
			{
				continue;
			}
			else if (w == ST_ASP_HELP)
			{
				to = g_tat[side];
			}
			else if (w == ST_ASP_ATTACK)
			{
				to = g_oat[side];
			}
			else if (g_frn[side] > 0 && pev_valid(g_fre[side][0]))
			{
				pev(g_fre[side][0], pev_origin, to);
			}
			new d = floatround(flat(at, to));
			if (!g_zsp[side][w] || d < g_zspd[side][w])
			{
				g_zsp[side][w] = z;
				g_zspd[side][w] = d;
			}
		}
	}
}

/// The commander's respawn wave (.forcewave, st_forcewave), when half the side lies dead and it is needed now.
wave_job(side)
{
	new cost, left, waiting, living = 0;
	if (!st_force_wave_state(side, cost, left, waiting))
	{
		return;
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_user_alive(id) && st_side(id) == side)
		{
			living++;
		}
	}
	new spare = purse(side, 700) - cost;
	if ((StAi_ForceWave(waiting, living, spare, g_danger[side], g_op[side] == ST_AIO_GO) || (!oldplan(side) && StAp_IdleWave(waiting, spare, g_op[side] == ST_AIO_GO))
		|| (g_push[side] && StAp_PushWave(waiting, living, spare))
		|| (g_spdist[side] >= 0 && StAp_RescueWave(waiting, units_near(side, g_tat[side], 1500.0), g_tfoes[side], spare, g_spdist[side]))) && st_force_wave(side))
	{
		ailog(side, "calls a respawn wave (%d waited, %d alive, danger %d, pool %d)", waiting, living, g_danger[side], st_pool_get(side));
	}
}

squad_job(side)
{
	new alive, queued, most, cost, size;
	if (g_bar[side] < 1 || !st_squad_state(side, alive, queued, most, cost, size) || most < 1 || queued > 0)
	{
		return;
	}
	new rank = alive < 4 ? 610 : (alive < 9 ? 400 : 230);
	if (g_danger[side] >= 40)
	{
		rank += 150;
	}
	g_missing = false;
	if (purse(side, rank) >= cost && st_ai_squad(side) == ST_SQUAD_OK && !g_missing)
	{
		g_count[side][2]++;
		ailog(side, "orders a squad (%d of %d soldiers, pool %d)", alive, most, st_pool_get(side));
	}
}

/* ---- the vehicles ------------------------------------------------------------------------------------------------------------- */

/// Who drives a vehicle: a bot or a soldier of ours (0 nobody); human: a person sits in it.
driver_of(side, veh, &bool:human)
{
	human = false;
	new who = 0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		new seat;
		if (!is_user_alive(p) || st_vehicle_seat(p, seat) != veh)
		{
			continue;
		}
		if (!is_user_bot(p))
		{
			human = true;
		}
		else if (seat == 1)
		{
			who = p;
		}
	}
	if (!who)
	{
		new Float:v[3];
		pev(veh, pev_vuser4, v);
		who = floatround(v[1]);
		if (who < 1 || who >= SA_ENTS || !in_list(g_ul[side], g_un[side], who))
		{
			who = 0;
		}
	}
	return who;
}

/// Whether a person stands near a vehicle, as if to climb in.
bool:human_near(side, const Float:at[3], Float:reach)
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_alive(p) && !is_user_bot(p) && st_side(p) == side && !st_vehicle_seat(p))
		{
			new Float:o[3];
			pev(p, pev_origin, o);
			if (flat(o, at) <= reach)
			{
				return true;
			}
		}
	}
	return false;
}

/// The nearest unit for a vehicle's seat: a soldier or a bot for the wheel, a bot for the gun. 0 none.
crew_pick(side, const Float:at[3], bool:gunner, Float:now, bool:ground = false)
{
	new best = 0, Float:bd = 0.0, bool:room = !ground || seat_room(side);
	if (gunner && !room)
	{
		return 0;
	}
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i], role = g_role[e];
		new bool:bot = g_uk[side][i] == ST_UNIT_BOT;
		if ((gunner && !bot) || (bot && !room) || role >= SA_R_BUILD || (bot && st_vehicle_seat(e)))
		{
			continue;
		}
		if (!gunner && g_dtry[e] > 0.0 && now >= g_dtry[e] && now - g_dtry[e] < 120.0)
		{
			continue;   // it was sent to a wheel a moment ago and did not get there: another one goes
		}
		new Float:o[3];
		pev(e, pev_origin, o);
		if ((role == SA_R_OP || role == SA_R_FLANK) && g_op[side] >= ST_AIO_SPLIT && g_rop[e] == g_oser[side]
			&& (oldplan(side) || flat(o, at) > 3000.0 || flat(o, g_oat[side]) < 6000.0))
		{
			continue;   // in the fight; one who has only just set out may turn round, and drives there
		}
		new Float:d = flat(o, at) + (bot && !gunner ? 1500.0 : 0.0);   // a bot at the gun is worth more than at the wheel
		if (d < 7000.0 && (!best || d < bd))
		{
			best = e;
			bd = d;
		}
	}
	return best;
}

/// Whether one more bot of the side may take a seat in a ground vehicle (StAp_SeatRoom): those at a wheel or a gun, and those on their way to one.
bool:seat_room(side)
{
	if (!tempo(side))
	{
		return true;
	}
	new bots = 0, seated = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		if (g_uk[side][i] == ST_UNIT_BOT)
		{
			new role = g_role[g_ul[side][i]];
			bots++;
			seated += (role == SA_R_DRIVE || role == SA_R_GUN) ? 1 : 0;
		}
	}
	return StAp_SeatRoom(bots, seated);
}

/// Whether some unit is on its way to a vehicle in a role.
crew_coming(side, veh, role)
{
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (g_role[e] == role && g_rarg[e] == veh)
		{
			return e;
		}
	}
	return 0;
}

/// The pilot's state of a vehicle, as reTS publishes it (0 off, 1 drives, 2 there, 3 holds, 4 stuck, 5 no way).
vehicle_pilot(veh)
{
	new Float:v[3];
	pev(veh, pev_vuser4, v);
	return floatround(v[0]);
}

/// The bots in a vehicle get out (and its driver, when that is meant, an AI soldier too): they are free men then.
crew_leaves(side, veh, bool:driver)
{
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i], seat;
		if (e > g_maxplayers || !is_user_bot(e) || st_vehicle_seat(e, seat) != veh || (seat == 1 && !driver))
		{
			continue;
		}
		st_vehicle_unboard(e);
		g_ride[e] = 0;
		g_vleft[side]++;
		set_role(e, SA_R_FREE);
	}
	new bool:human, drv = driver ? driver_of(side, veh, human) : 0;
	if (drv > g_maxplayers && pev_valid(drv))
	{
		new Float:at[3];
		pev(veh, pev_origin, at);
		if (order_to(drv, ST_ORDER_RELEASE, at) == ST_ORDER_GIVEN)   // (st_units puts him out beside it)
		{
			g_vleft[side]++;
			set_role(drv, SA_R_FREE);
		}
	}
}

/// Whether the side's AI uses the Mech walker: the cvars, the new plan, and st_mech there.
bool:ai_walks(side)
{
	return !oldplan(side) && get_pcvar_num(g_cv_veh) && get_pcvar_num(g_cv_walker) && get_cvar_num("st_tech_walker") && LibraryExists("st_mech", LibType_Library);
}

/// Whether the side's AI may fly: the cvars, the new plan, and an mp.dll whose pilot can (it registers h9_heli_pilot; without it nobody flies).
bool:ai_flies(side, bool:gunship)
{
	if (oldplan(side) || !get_pcvar_num(g_cv_veh) || !get_pcvar_num(g_cv_heli) || !get_cvar_num("st_tech_heli") || !cvar_exists("h9_heli_pilot") || !get_cvar_num("h9_heli_pilot"))
	{
		return false;
	}
	return !gunship || (get_pcvar_num(g_cv_gship) && get_cvar_num("st_tech_gunship"));
}

/* ---- aircraft (8.11.8): the pilot is st_units' (it flies him, waits for those coming aboard, brings him home hurt or empty) ------------------- */

/// Whether a unit is in an aircraft: 1 as its pilot, 2 at a gun or riding, 0 not.
air_in(e, veh)
{
	new seat;
	if (!pev_valid(veh) || !pev_valid(e))
	{
		return 0;
	}
	if (e <= g_maxplayers)
	{
		return st_vehicle_seat(e, seat) == veh ? (seat == 1 ? 1 : 2) : 0;
	}
	new Float:v[3], s, order, groups, Float:pt[3];
	pev(veh, pev_vuser4, v);
	if (floatround(v[1]) == e)
	{
		return 1;
	}
	return (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_BOARD && (pev(e, pev_effects) & EF_NODRAW)) ? 2 : 0;
}

/// Whether the straight way from a to b keeps clear of every Anti-Air Tower the side knows.
bool:air_clear(side, const Float:a[3], const Float:b[3])
{
	new Float:reach = get_cvar_float("st_aa_range"), Float:dx = b[0] - a[0], Float:dy = b[1] - a[1], Float:len = dx * dx + dy * dy;
	for (new i = 0; i < g_aan[side]; i++)
	{
		new Float:px = g_aaat[side][i][0] - a[0], Float:py = g_aaat[side][i][1] - a[1];
		new Float:t = len > 1.0 ? floatclamp((px * dx + py * dy) / len, 0.0, 1.0) : 0.0;
		px -= dx * t;
		py -= dy * t;
		if (px * px + py * py < reach * reach)
		{
			return false;
		}
	}
	return true;
}

/// Where an aircraft is wanted now: the gunship at an enemy vehicle seen in the last 20 seconds, at the attack or where the side is attacked; the
/// transport short of the attack, on its own side of it. false: nowhere.
bool:air_target(side, bool:gunship, const Float:from[3], Float:now, Float:out[3])
{
	new bool:attack = g_op[side] == ST_AIO_GO;
	if (gunship && g_avt[side] > 0.0 && now - g_avt[side] < 20.0 && now >= g_avt[side])
	{
		out = g_avat[side];
		if (air_clear(side, from, out))
		{
			return true;
		}
	}
	if (gunship && g_tfoes[side] >= 3)
	{
		out = g_tat[side];
		return true;
	}
	if (!attack)
	{
		return false;
	}
	out = g_oat[side];
	if (gunship)
	{
		return true;
	}
	new Float:base[3], Float:d;
	base = g_hpos[side];
	d = flat(base, out);
	if (d < 5000.0)
	{
		return false;   // that is a walk
	}
	for (new i = 0; i < 2; i++)
	{
		out[i] += (base[i] - out[i]) * 1500.0 / d;
	}
	return true;
}

/// The side's finished Helipad nearest a point. false: none.
bool:air_pad(side, const Float:from[3], Float:at[3])
{
	new most = min(st_building_max(), ST_MAX_BUILDINGS), Float:bd = 0.0, bool:found = false;
	for (new b = 1; b <= most; b++)
	{
		new bs, e, kind, bool:alive, bool:ready, Float:o[3];
		if (!st_building_info(b, bs, e, kind, alive, ready) || bs != side || kind != ST_BLD_HELIPAD || !alive || !ready || !pev_valid(e))
		{
			continue;
		}
		pev(e, pev_origin, o);
		new Float:d = flat(o, from);
		if (!found || d < bd)
		{
			found = true;
			bd = d;
			at[0] = o[0];
			at[1] = o[1];
			at[2] = o[2];
		}
	}
	return found;
}

/// The AI leaves the chair while a pilot of its is in the air: he flies to the nearest Helipad, or home, and lands (a hold would leave him hovering
/// until he is shot down). He keeps his seat, those who ride get out there. false: he is on the ground, or somebody else has him.
bool:air_comes_down(side, e, veh)
{
	new Float:height, Float:at[3], Float:to[3], s, order, Float:pt[3], groups;
	pev(veh, pev_fuser4, height);
	if (height <= 0.0)
	{
		return false;
	}
	pev(veh, pev_origin, at);
	if (!air_pad(side, at, to))
	{
		to = g_hpos[side];
	}
	if (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_UNLOAD && flat(pt, to) < 1500.0)
	{
		return true;   // on his way there already
	}
	return order_to(e, ST_ORDER_UNLOAD, to) == ST_ORDER_GIVEN;
}

air_stage(h, what, Float:now)
{
	g_ast[h] = what;
	g_asince[h] = now;
}

/// The men of an aircraft who got out, or did not get there in a minute, are free for something else; those of a landed attack go on with it.
/// in, coming: those behind the pilot.
air_men(side, veh, bool:landed, Float:now, &in, &coming)
{
	in = coming = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (g_role[e] != SA_R_AIR || g_rarg[e] != veh)
		{
			continue;
		}
		new where = air_in(e, veh), s, order, groups, Float:pt[3];
		if (where == 2)
		{
			in++;
			g_rat[e] = 0.0;   // it was in
		}
		else if (!where && (g_rat[e] <= 0.0 || now - g_rat[e] > 60.0 || !st_unit_info(e, s, order, pt, groups) || (order != ST_ORDER_BOARD && order != ST_ORDER_DRIVE && now - g_rat[e] > 2.0)))
		{
			new bool:fights = landed && g_rat[e] <= 0.0 && g_op[side] == ST_AIO_GO;
			set_role(e, fights ? SA_R_OP : SA_R_FREE);
			if (fights)
			{
				g_rop[e] = g_oser[side];
			}
		}
		else if (!where)
		{
			coming++;
		}
	}
}

/// The persons aboard an aircraft; stick: one of them flies it.
air_people(veh, &bool:stick)
{
	new n = 0;
	stick = false;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		new seat;
		if (is_user_alive(p) && !is_user_bot(p) && st_vehicle_seat(p, seat) == veh)
		{
			n++;
			if (seat == 1)
			{
				stick = true;
			}
		}
	}
	return n;
}

/// One line to the persons aboard an aircraft the AI flies.
air_tell(side, veh, const fmt[], any:...)
{
	new text[160];
	vformat(text, charsmax(text), fmt, 4);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_alive(p) && !is_user_bot(p) && st_vehicle_seat(p) == veh)
		{
			st_notify(p, ST_NK_VEHICLE, ST_NL_INFO | ST_NF_PERSONAL, side, "AI pilot", "", "%s", text);
		}
	}
}

/// An aircraft with no person at its stick: a pilot, its guns, riders for an attack, and what it flies for. A person at a gun or in the cabin flies
/// along: he counts as one of its men, hears where it goes, and has time to get in and out on the ground.
air_job(side, h, ent, type, hull, Float:now)
{
	new bool:gunship = type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL, bool:human, drv = driver_of(side, ent, human);
	new bool:stick, people = air_people(ent, stick);
	if (people > g_apeople[h])
	{
		g_ahello[h] = now + 6.0;
	}
	g_apeople[h] = people;
	if (stick)
	{
		g_astick[h] = now;
	}
	if (stick || !ai_flies(side, gunship))
	{
		return;   // a person flies it: never touched
	}
	new Float:at[3], Float:height, Float:pad[3], in, coming;
	pev(ent, pev_origin, at);
	pev(ent, pev_fuser4, height);
	new few = type == ST_VEH_VTOL ? 2 : 0;   // the VTOL has one gun behind its pilot, not three
	new bool:down = height <= 0.0, bool:haspad = air_pad(side, at, pad);
	air_men(side, ent, down && g_ast[h] != ST_AIR_READY, now, in, coming);
	in += people;
	if (!down || !human_near(side, at, 200.0))
	{
		g_anear[h] = 0.0;
	}
	else if (g_anear[h] <= 0.0)
	{
		g_anear[h] = now;
	}
	if (!drv)
	{
		// one who has just left the stick for another seat, or for a moment, may want it back
		if (down && coming < 1 && (g_astick[h] <= 0.0 || now - g_astick[h] >= 20.0) && now >= g_vheld[h] && !human_near(side, at, 350.0) && !pev(ent, pev_iuser4))
		{
			new e = crew_pick(side, at, false, now);
			if (e && order_to(e, ST_ORDER_DRIVE, at, ent) == ST_ORDER_GIVEN)
			{
				set_role(e, SA_R_AIR, ent);
				g_dtry[e] = now;
				air_stage(h, ST_AIR_READY, now);
				ailog(side, "unit %d is to fly aircraft %d (type %d)", e, ent, type);
			}
		}
		return;
	}
	if (g_role[drv] != SA_R_AIR || g_rarg[drv] != ent)
	{
		set_role(drv, SA_R_AIR, ent);
		air_stage(h, ST_AIR_READY, now);
	}
	g_vforce[side] += gunship ? StAi_VehicleForce(type) : 0;
	new s, order, groups, Float:pt[3], Float:to[3], secs = floatround(now - g_asince[h], floatround_floor);
	if (!st_unit_info(drv, s, order, pt, groups) || now - g_atold[h] < 3.0)
	{
		return;
	}
	new bool:target = air_target(side, gunship, at, now, to), bool:clear = target && air_clear(side, at, to);
	switch (g_ast[h])
	{
		case ST_AIR_READY:
		{
			if (!down)
			{
				if (order == ST_ORDER_HOLD || order == ST_ORDER_NONE)
				{
					air_stage(h, ST_AIR_BACK, now);
				}
				return;
			}
			new bool:group = !gunship && g_op[side] != ST_AIO_NONE && g_op[side] != ST_AIO_BACK && flat(g_hpos[side], g_oat[side]) >= 5000.0;
			new want = StAp_AirCrew(gunship, group) - few - in - coming;
			for (new i = 0; i < 2 && i < want && hull >= 60; i++)
			{
				new e = crew_pick(side, at, false, now), Float:o[3];
				if (e)
				{
					pev(e, pev_origin, o);
				}
				if (!e || flat(o, at) > 3500.0 || order_to(e, ST_ORDER_BOARD, at, ent) != ST_ORDER_GIVEN)
				{
					break;
				}
				set_role(e, SA_R_AIR, ent);
				g_dtry[e] = now;
			}
			if (people > 0 && !target && g_ahello[h] > 0.0 && now >= g_ahello[h])
			{
				g_ahello[h] = 0.0;
				air_tell(side, ent, gunship ? "The AI flies this gunship: it takes off when there is something to attack." : "The AI flies this transport: it takes off with the next attack.");
			}
			if (StAp_AirHolds(g_anear[h] > 0.0 ? floatround(now - g_anear[h], floatround_floor) : -1))
			{
				return;   // somebody is about to climb in
			}
			if (StAp_AirGoes(gunship, target, clear, hull, in + few, secs))
			{
				g_apt[h] = to;
				g_aland[h] = 0.0;
				if (order_to(drv, gunship ? ST_ORDER_ATTACKMOVE : ST_ORDER_UNLOAD, to) == ST_ORDER_GIVEN)
				{
					g_atold[h] = now;
					air_stage(h, gunship ? ST_AIR_FIGHT : ST_AIR_DROP, now);
					ailog(side, "%s %d takes off for %.0f %.0f with %d men and its pilot", gunship ? "gunship" : "transport", ent, to[0], to[1], in);
					g_ahello[h] = 0.0;
					new far = floatround(flat(at, to) / 40.0);
					if (!gunship)
					{
						air_tell(side, ent, "We take off for the attack on %s, %d metres. We land short of it: get out there, or stay and fly home.", g_oname[side], far);
					}
					else if (g_op[side] == ST_AIO_GO && flat(to, g_oat[side]) < 100.0)
					{
						air_tell(side, ent, "We take off to support the attack on %s, %d metres.", g_oname[side], far);
					}
					else
					{
						air_tell(side, ent, "We take off against the enemy %d metres from here.", far);
					}
				}
			}
			else if (haspad && hull < 90 && secs >= 30 && flat(at, pad) >= 260.0)
			{
				g_atold[h] = now;
				g_asince[h] = now;
				if (order_to(drv, ST_ORDER_UNLOAD, pad) == ST_ORDER_GIVEN)   // to be mended, once somebody else has left it
				{
					air_tell(side, ent, "We fly to the Helipad to be repaired.");
				}
			}
			else if (haspad && StAp_AirParks(flat(at, pad) < 260.0, hull, secs) && coming < 1 && people < 1)
			{
				// beside the pad: the next one is made on it
				new Float:d = floatmax(flat(pad, g_hpos[side]), 1.0);
				for (new i = 0; i < 2; i++)
				{
					to[i] = pad[i] + (pad[i] - g_hpos[side][i]) / d * 1100.0;
				}
				to[2] = pad[2];
				if (order_to(drv, ST_ORDER_UNLOAD, to) == ST_ORDER_GIVEN)
				{
					g_atold[h] = now;
					g_asince[h] = now + 30.0;
				}
			}
		}
		case ST_AIR_DROP:
		{
			new bool:landed = down && (order == ST_ORDER_HOLD || order == ST_ORDER_NONE);
			if (landed && people > 0 && g_aland[h] <= 0.0)
			{
				g_aland[h] = now;
				air_tell(side, ent, "We are down short of %s. Get out now, or stay: in 10 seconds we fly home.", g_oname[side]);
			}
			if (landed && StAp_AirLetsOut(people, floatround(now - g_aland[h], floatround_floor)))
			{
				return;
			}
			if (order == ST_ORDER_HOLD || order == ST_ORDER_NONE || secs > 200 || !air_clear(side, at, g_apt[h]))
			{
				ailog(side, "transport %d %s, and turns back", ent, down ? "put its group down" : "could not put its group down");
				air_stage(h, ST_AIR_BACK, now);
			}
		}
		case ST_AIR_FIGHT:
		{
			if (!clear)
			{
				ailog(side, "gunship %d turns back: %s", ent, target ? "an Anti-Air Tower stands by the way" : "nothing to attack");
				air_stage(h, ST_AIR_BACK, now);
			}
			else if (flat(to, g_apt[h]) > 800.0 || order == ST_ORDER_HOLD || order == ST_ORDER_NONE)
			{
				g_apt[h] = to;
				g_atold[h] = now;
				order_to(drv, ST_ORDER_ATTACKMOVE, to);
			}
		}
		case ST_AIR_BACK:
		{
			if (down && flat(at, haspad ? pad : g_hpos[side]) < 2500.0)
			{
				air_stage(h, ST_AIR_READY, now);
				return;
			}
			if (gunship && clear && hull >= 60 && StAp_AirGoes(true, target, clear, hull, 3, 0))
			{
				air_stage(h, ST_AIR_FIGHT, now);   // called again on its way home
				g_apt[h] = at;
				return;
			}
			to = haspad ? pad : g_hpos[side];
			if (order != ST_ORDER_UNLOAD || flat(pt, to) > 1500.0)
			{
				g_atold[h] = now + 5.0;
				order_to(drv, ST_ORDER_UNLOAD, to);   // on the pad when it is free, else beside it
			}
		}
	}
}

vehicle_job(side, Float:now)
{
	new most = min(st_vehicle_max(), ST_VEH_MAX);
	g_vn[side] = 0;
	g_vfly[side] = 0;
	g_vforce[side] = 0;
	g_vidle[side] = 0;
	for (new h = 1; h <= most; h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax;
		if (!st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive || vs != side || type == ST_VEH_TRUCK || !pev_valid(ent))
		{
			continue;
		}
		g_vn[side]++;
		g_vfly[side] += (type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL) ? 1 : 0;
		if (g_vent[h] != ent)
		{
			g_vent[h] = ent;
			g_vsince[h] = now;
			g_vstill[h] = now;
			g_vman[h] = 0.0;
			g_vaway[h] = false;
			g_vrep[h] = false;
			g_vjam[h] = g_vpark[h] = 0;
			g_vgain[h] = now;
			g_vbest[h] = 999999.0;
			g_vaside[h] = g_vrepoff[h] = 0.0;
			g_vout[h] = 0;
			g_vbat[h] = 0.0;
			g_vbmove[h] = 0;
			g_vgun[h] = 0.0;
			g_ast[h] = ST_AIR_READY;
			g_asince[h] = now;
			g_atold[h] = 0.0;
			g_astick[h] = 0.0;
			g_anear[h] = 0.0;
			g_aland[h] = 0.0;
			g_ahello[h] = 0.0;
			g_apeople[h] = 0;
		}
		new Float:stood[3];
		pev(ent, pev_origin, stood);
		if (flat(stood, g_vwas[h]) > 120.0)
		{
			g_vwas[h] = stood;
			g_vstill[h] = now;
			g_vout[h] = 0;
		}
		if (type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL)
		{
			air_job(side, h, ent, type, hpmax > 0.0 ? floatround(hp * 100.0 / hpmax) : 100, now);
			continue;
		}
		if (type == ST_VEH_WALKER)
		{
			if (ai_walks(side))
			{
				walker_job(side, h, ent, hpmax > 0.0 ? floatround(hp * 100.0 / hpmax) : 100, now);
			}
			continue;   // else a player's to use
		}
		new bool:human, drv = driver_of(side, ent, human);
		if (!drv || human)
		{
			g_vbat[h] = 0.0;
		}
		if (human && (!drv || (drv <= g_maxplayers && st_seat_busy(drv))))
		{
			continue;   // a person's, at its wheel or with a crew he called: never touched. Where he only rides, its driver goes on with his job
		}
		if (type == ST_VEH_SUPPLY && get_cvar_num("st_supply_ai"))
		{
			if (drv)
			{
				set_role(drv, SA_R_DRIVE, ent);   // his job: nothing else is given to him
			}
			continue;   // st_supply finds its driver and drives it
		}
		new Float:at[3];
		pev(ent, pev_origin, at);
		veh_stand(side, h, ent, type, drv, at, now);
		new pct = hpmax > 0.0 ? floatround(hp * 100.0 / hpmax) : 100;
		new bool:rep = StAi_Repair(g_vrep[h], pct);
		if (!oldplan(side))
		{
			new bool:fit = StAp_VehMends(rep, g_dep[side], g_vrep[h] ? floatround(now - g_vrepat[h]) : 0, (g_vrepoff[h] > 0.0 && now >= g_vrepoff[h]) ? floatround(now - g_vrepoff[h]) : -1);
			if (rep && !fit && g_vrep[h])
			{
				g_vrepoff[h] = now;   // it cannot get to the pad: back into the fight as it is
			}
			rep = fit;
		}
		if (rep != g_vrep[h])
		{
			g_vrep[h] = rep;
			g_vrepat[h] = now;
			ailog(side, "vehicle %d (%d%%) %s", ent, pct, rep ? "goes back for repairs" : "returns to the fight");
		}
		if (!drv)
		{
			new e = crew_coming(side, ent, SA_R_DRIVE);
			if (e && now - g_rat[e] > 100.0)
			{
				set_role(e, SA_R_FREE);
				e = 0;
			}
			if (!e && now >= g_vheld[h] && !human_near(side, at, 350.0) && !pev(ent, pev_iuser4))
			{
				e = crew_pick(side, at, false, now, true);
				if (e && order_to(e, ST_ORDER_DRIVE, at, ent) == ST_ORDER_GIVEN)
				{
					set_role(e, SA_R_DRIVE, ent);
					g_dtry[e] = now;
					ailog(side, "unit %d takes the wheel of vehicle %d (type %d)", e, ent, type);
				}
				else if (flat(at, g_hpos[side]) < SA_HOME && seat_room(side))
				{
					g_vidle[side]++;   // it waits for a man at the base (st_zone_spawns)
				}
			}
			continue;
		}
		if (g_role[drv] != SA_R_DRIVE || g_rarg[drv] != ent)
		{
			set_role(drv, SA_R_DRIVE, ent);
		}
		if (in_packs(side) && pct <= 15)
		{
			new Float:pad[3];
			repair_place(side, pad, g_hpos[side], ent);
			if (StAp_PackBails(pct, foes_near(side, at, SA_VREACH), rep, floatround(flat(at, pad))))
			{
				g_vheld[h] = now + 45.0;
				ailog(side, "vehicle %d (type %d, %d%%) will not last at %.0f %.0f: its crew gets out", ent, type, pct, at[0], at[1]);
				crew_leaves(side, ent, true);
				continue;
			}
		}
		if (veh_holds(side, h, ent, type, drv, at, human, rep, now))
		{
			continue;
		}
		if (!oldplan(side) && veh_jam(side, h, ent, drv, at, now))
		{
			continue;
		}
		new still = floatround(now - g_vstill[h]), foes = foes_near(side, at, SA_VREACH), wait = get_pcvar_num(g_cv_vwait), s, order, Float:pt[3], groups;
		new bool:sent = st_unit_info(drv, s, order, pt, groups) && order != ST_ORDER_NONE && order != ST_ORDER_HOLD && flat(pt, at) > 700.0;
		if (still >= 3 && vehicle_pilot(ent) == ST_PILOT_DRIVE)
		{
			make_way(side, ent, at, now);
		}
		if (StAi_CrewOut(still, wait, foes, true, sent, rep))
		{
			// stuck: the whole crew goes on foot, and nobody gets in again for a while
			g_vheld[h] = now + float(StAi_CrewStays(++g_vout[h]));
			g_vstill[h] = now;
			ailog(side, "vehicle %d (type %d) stands at %.0f %.0f for %d s on its way to %.0f %.0f (pilot %d): its crew goes on foot", ent, type, at[0], at[1], still, pt[0], pt[1], vehicle_pilot(ent));
			crew_leaves(side, ent, true);
			continue;
		}
		if ((crew & 2) && StAi_CrewOut(still, wait, foes, false, sent, rep))
		{
			g_vgun[h] = now + 20.0;
			crew_leaves(side, ent, false);
		}
		else if (still >= wait && wait > 0 && foes < 1)
		{
			g_vgun[h] = now + 1.0;   // nobody walks to the gun of one that only stands there
		}
		g_vforce[side] += StAi_VehicleForce(type);
		if (!(crew & 2))
		{
			new e = crew_coming(side, ent, SA_R_GUN);
			new bool:goes = vehicle_pilot(ent) == ST_PILOT_DRIVE;
			if (e && (now - g_rat[e] > 60.0 || (goes && pev_valid(e) && out_of_reach(e, at))))
			{
				set_role(e, SA_R_FREE);   // it does not come, or the vehicle has gone without it: on foot
				e = 0;
			}
			if (!e && !goes && st_gun_man(ent) < 1 && now >= g_vheld[h] && now >= g_vgun[h] && !human_near(side, at, 350.0))
			{
				e = crew_pick(side, at, true, now, true);
				new Float:o[3];
				if (e)
				{
					pev(e, pev_origin, o);
				}
				if (e && flat(o, at) < (flat(at, g_hpos[side]) < SA_HOME ? 6000.0 : 3000.0) && order_to(e, ST_ORDER_BOARD, at, ent) == ST_ORDER_GIVEN)
				{
					set_role(e, SA_R_GUN, ent);
				}
			}
		}
	}
	vehicle_orders(side, now);
}

/* ---- the Mech walker (st_ai_walker): a bot wears it, no vehicle's pilot steers it; its orders are a man's (walker_one) -------------------- */

/// Whether something stands on a pad where it is rearmed.
bool:at_pad(side, veh, const Float:at[3])
{
	new Float:pad[3];
	return repair_place(side, pad, g_hpos[side], veh) && flat(at, pad) < 200.0;   // st_factory's ST_PAD_REACH is 260
}

/// A walker with nobody in it gets a bot; hurt or empty it goes back to a pad, where its bot climbs out while its arms are filled.
walker_job(side, h, ent, pct, Float:now)
{
	new bool:human, drv = driver_of(side, ent, human), e = crew_coming(side, ent, SA_R_WALKER), Float:at[3];
	if (human)
	{
		if (e)
		{
			set_role(e, SA_R_FREE);
		}
		return;   // a person's: never touched
	}
	pev(ent, pev_origin, at);
	g_missing = false;
	new ammo = st_walker_ammo(ent);
	if (g_missing)
	{
		g_missing = false;
		ammo = 100;   // an older st_mech does not say
	}
	new bool:back = StAp_WalkerBack(g_vrep[h], pct, ammo, g_dep[side], g_dep[side] + g_fac[side], g_vrep[h] ? floatround(now - g_vrepat[h]) : 0,
		(g_vrepoff[h] > 0.0 && now >= g_vrepoff[h]) ? floatround(now - g_vrepoff[h]) : -1);
	if (back != g_vrep[h])
	{
		g_vrep[h] = back;
		g_vrepat[h] = now;
		g_vrepoff[h] = back ? g_vrepoff[h] : now;
		if (drv)
		{
			g_onext[drv] = 0.0;
		}
		ailog(side, "walker %d (%d%%, arms %d%%) %s", ent, pct, ammo, back ? "goes back to a pad" : "returns to the fight");
	}
	if (!drv)
	{
		if (e && now - g_rat[e] > (back ? 260.0 : 100.0))
		{
			set_role(e, SA_R_FREE);
			e = 0;
		}
		if (!e && !back && now >= g_vheld[h] && !human_near(side, at, 350.0) && !pev(ent, pev_iuser4))
		{
			e = walker_pick(side, at, now);
			if (e && order_to(e, ST_ORDER_DRIVE, at, ent) == ST_ORDER_GIVEN)
			{
				set_role(e, SA_R_WALKER, ent);
				g_dtry[e] = now;
				ailog(side, "unit %d gets into walker %d", e, ent);
			}
		}
		return;
	}
	if (g_role[drv] != SA_R_WALKER || g_rarg[drv] != ent)
	{
		set_role(drv, SA_R_WALKER, ent);
	}
	if (back && ammo < 80 && !taken_up(drv) && at_pad(side, ent, at) && foes_near(side, at, SA_VREACH) < 1)
	{
		// only a walker nobody is in is rearmed: he waits beside it (walker_one)
		st_vehicle_unboard(drv);
		g_rat[drv] = now;
		g_onext[drv] = 0.0;
		return;
	}
	g_vforce[side] += ST_WALKER_FORCE;
}

/// The nearest bot for a walker: no Medic or Combat Engineer, whose kit stays outside, nobody with a job and nobody in the fight.
walker_pick(side, const Float:at[3], Float:now)
{
	new best = 0, Float:bd = 0.0, medic = tsm_class_of_perk(TSM_PERK_MEDIC), engineer = tsm_class_of_perk(TSM_PERK_ENGINEER);
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i], role = g_role[e];
		if (g_uk[side][i] != ST_UNIT_BOT || role >= SA_R_BUILD || !is_user_alive(e) || taken_up(e) || st_vehicle_seat(e)
			|| (g_dtry[e] > 0.0 && now >= g_dtry[e] && now - g_dtry[e] < 120.0)
			|| ((role == SA_R_OP || role == SA_R_FLANK) && g_op[side] >= ST_AIO_SPLIT && g_rop[e] == g_oser[side]))
		{
			continue;
		}
		new cls = tsm_class_of(e), Float:o[3];
		if (cls > 0 && (cls == medic || cls == engineer))
		{
			continue;
		}
		pev(e, pev_origin, o);
		new Float:d = flat(o, at);
		if (d < 7000.0 && (!best || d < bd))
		{
			best = e;
			bd = d;
		}
	}
	return best;
}

/// What a walker's bot does now: to it, back to a pad, or with the operation as its heavy man.
bool:walker_one(side, e, i, Float:now, const Float:home[3], const Float:front[3])
{
	new veh = g_rarg[e], h = pev_valid(veh) ? st_vehicle_of(veh) : 0, bool:human, Float:at[3];
	if (!h)
	{
		return false;
	}
	new drv = driver_of(side, veh, human);
	pev(veh, pev_origin, at);
	if (drv != e)
	{
		if (drv || human)
		{
			return false;
		}
		if (g_vrep[h])
		{
			return has_order(e, ST_ORDER_DEFEND, at, 300.0) ? false : order_to(e, ST_ORDER_DEFEND, at) == ST_ORDER_GIVEN;   // it is being rearmed
		}
		new s, order, Float:pt[3], groups;
		if (now >= g_sback[e] && st_unit_info(e, s, order, pt, groups) && order != ST_ORDER_DRIVE)
		{
			return order_to(e, ST_ORDER_DRIVE, at, veh) == ST_ORDER_GIVEN;
		}
		return false;
	}
	new f = SA_F_OP + side - 1, Float:o[3];
	o = at;
	if (g_vrep[h])
	{
		repair_place(side, at, home, veh);
		return send(e, ST_ORDER_MOVE, at, 0, SA_F_BASE + side - 1, 100.0);
	}
	if (g_rop[e] != g_oser[side] || g_op[side] == ST_AIO_NONE)
	{
		if (g_tfoes[side] >= 3)
		{
			return send(e, ST_ORDER_ATTACKMOVE, g_tat[side], 0, SA_F_DEF + side - 1, 500.0);
		}
		spread(front, i, 90.0, at);
		return send(e, ST_ORDER_DEFEND, at, 0, SA_F_DEF + side - 1, 900.0);
	}
	if (g_op[side] == ST_AIO_GO)
	{
		return closes_up(side, e, f, o, now) ? false : attack_with(side, e, i, f);
	}
	spread(g_orally[side], i, 60.0, at);
	return send(e, g_op[side] == ST_AIO_BACK ? ST_ORDER_DEFEND : ST_ORDER_ATTACKMOVE, at, 0, f, 500.0);
}

/// The side's walkers out with an operation, each a post for two men who go beside it.
walker_posts(side)
{
	if (!ai_walks(side) || g_op[side] == ST_AIO_NONE)
	{
		return;
	}
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i], Float:at[3];
		if (g_role[e] != SA_R_WALKER || g_rop[e] != g_oser[side] || !pev_valid(g_rarg[e]) || st_vehicle_seat(e) != g_rarg[e])
		{
			continue;
		}
		new h = st_vehicle_of(g_rarg[e]);
		if (h && !g_vrep[h])
		{
			pev(e, pev_origin, at);
			post_add(side, g_rarg[e], ST_AJ_ESCORT, at, 0, 1, false);
		}
	}
}

/// A vehicle that was told to drive and gets no nearer: to a place beside its way, twice, then its crew goes on foot. true when the crew left it.
bool:veh_jam(side, h, ent, drv, const Float:at[3], Float:now)
{
	new s, order, Float:pt[3], groups, pilot = vehicle_pilot(ent);
	if (now < g_vaside[h] && g_vaside[h] < now + 60.0)
	{
		if (pilot == ST_PILOT_DRIVE)
		{
			return false;
		}
		g_vaside[h] = 0.0;       // there (or no farther): on again
		g_onext[drv] = 0.0;
		g_vgain[h] = now;
		return false;
	}
	new bool:gaveup = pilot == ST_PILOT_STUCK || pilot == ST_PILOT_NOWAY;
	if (!st_unit_info(drv, s, order, pt, groups) || g_mend[drv] == ent)
	{
		return false;
	}
	if (!gaveup && (pilot != ST_PILOT_DRIVE || foes_near(side, at, SA_VREACH) > 0))
	{
		g_vgain[h] = now;        // it stands because it is there, held, or fighting
		return false;
	}
	new Float:goal[3];
	pev(ent, pev_vuser3, goal);
	new Float:left = flat(at, goal);
	if (flat(goal, g_vgoal[h]) > 700.0)
	{
		g_vgoal[h] = goal;
		g_vbest[h] = left;
		g_vgain[h] = gaveup ? g_vgain[h] : now;
	}
	else if (left < g_vbest[h] - 250.0)
	{
		g_vbest[h] = left;
		g_vgain[h] = now;
		g_vjam[h] = 0;
	}
	switch (StAp_VehJam(gaveup, floatround(now - g_vgain[h]), g_vjam[h]))
	{
		case 1:
		{
			// the net's point some way off, another way each time; a move there, then what it was doing
			new n = node_near(at), Float:to[3], Float:far = 0.0, bestn = 0;
			for (new k = 0; k < 6 && n; k++)
			{
				new q = n;
				for (new i = 0; i < 4 && q; i++)
				{
					new l = g_nhead[q];
					for (new j = random(6); j > 0 && l && g_lnext[l]; j--)
					{
						l = g_lnext[l];
					}
					q = l ? g_lto[l] : 0;
				}
				if (q)
				{
					node_at(q, to);
					if (flat(to, at) > far)
					{
						far = flat(to, at);
						bestn = q;
					}
				}
			}
			g_vjam[h]++;
			g_vgain[h] = now;
			if (bestn && far > 400.0)
			{
				node_at(bestn, to);
				if (order_to(drv, ST_ORDER_MOVE, to) == ST_ORDER_GIVEN)
				{
					g_vaside[h] = now + 25.0;
					ailog(side, "vehicle %d gets no nearer at %.0f %.0f (%.0f left, pilot %d): to %.0f %.0f first, time %d", ent, at[0], at[1], left, pilot, to[0], to[1], g_vjam[h]);
				}
			}
		}
		case 2:
		{
			g_vheld[h] = now + float(StAi_CrewStays(++g_vout[h]));
			g_vjam[h] = 0;
			g_vgain[h] = now;
			g_vstill[h] = now;
			ailog(side, "vehicle %d stands at %.0f %.0f and gets nowhere (%.0f left, pilot %d): its crew goes on foot", ent, at[0], at[1], left, pilot);
			crew_leaves(side, ent, true);
			return true;
		}
	}
	return false;
}

bool:out_of_reach(e, const Float:at[3])
{
	new Float:o[3];
	pev(e, pev_origin, o);
	return flat(o, at) > 700.0;
}

/// A vehicle that should drive and stands: its own men on foot about it step to the side, away from its long axis.
make_way(side, ent, const Float:at[3], Float:now)
{
	new Float:ang[3], Float:sx, Float:sy, n = 0;
	pev(ent, pev_angles, ang);
	sx = -floatsin(ang[1], degrees);
	sy = floatcos(ang[1], degrees);
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i], Float:o[3];
		if (!pev_valid(e) || (e <= g_maxplayers && st_vehicle_seat(e)) || (pev(e, pev_effects) & EF_NODRAW) || g_role[e] == SA_R_BUILD)
		{
			continue;
		}
		pev(e, pev_origin, o);
		if (flat(o, at) > 270.0 || floatabs(o[2] - at[2]) > 150.0)
		{
			continue;
		}
		new Float:to = (o[0] - at[0]) * sx + (o[1] - at[1]) * sy < 0.0 ? -300.0 : 300.0;
		o[0] = o[0] + sx * to;
		o[1] = o[1] + sy * to;
		if (order_to(e, ST_ORDER_MOVE, o) == ST_ORDER_GIVEN)
		{
			g_onext[e] = now + 3.0;
			n++;
		}
	}
	if (n)
	{
		ailog(side, "vehicle %d cannot get on at %.0f %.0f: %d of its own men step aside", ent, at[0], at[1], n);
	}
}

/// How far a vehicle could go from a place in a direction before the world stops it (up to 800); 0 in a wall.
veh_free(const Float:at[3], Float:yaw)
{
	new Float:a[3], Float:b[3], Float:frac;
	a = at;
	a[2] += 80.0;
	b = a;
	b[0] += floatcos(yaw, degrees) * 800.0;
	b[1] += floatsin(yaw, degrees) * 800.0;
	engfunc(EngFunc_TraceHull, a, b, IGNORE_MONSTERS, HULL_LARGE, 0, 0);
	get_tr2(0, TR_flFraction, frac);
	return get_tr2(0, TR_StartSolid) ? 0 : floatround(frac * 800.0);
}

/// The floor under a place, no more than 100 below it or above it: false where there is none.
bool:veh_floor(const Float:at[3], Float:out[3])
{
	new Float:a[3], Float:b[3], Float:frac;
	a = at;
	a[2] += 100.0;
	b = at;
	b[2] -= 100.0;
	engfunc(EngFunc_TraceLine, a, b, IGNORE_MONSTERS, 0, 0);
	get_tr2(0, TR_flFraction, frac);
	get_tr2(0, TR_vecEndPos, out);
	return frac < 1.0 && !get_tr2(0, TR_StartSolid);
}

/// Whether a factory that looks along yaw has a pad its vehicles can drive off: open ahead and to a side, and no drop in front of it.
bool:pad_room(const Float:pad[3], Float:yaw)
{
	new Float:p[3], Float:q[3], Float:end[3];
	if (!veh_floor(pad, p) || !StAp_PadRoom(veh_free(p, yaw), max(veh_free(p, yaw + 90.0), veh_free(p, yaw - 90.0))))
	{
		return false;
	}
	q = p;
	q[0] += floatcos(yaw, degrees) * 330.0;
	q[1] += floatsin(yaw, degrees) * 330.0;
	return veh_floor(q, end);
}

/// A free place of the base for a vehicle that cannot get away: the nearest point of the net with room all round it, off buildings, vehicles and men,
/// from where there is a way to the enemy. (It keeps its heading, which is reTS's own: room all round it.) false: none.
bool:veh_spot(side, veh, const Float:at[3], Float:out[3])
{
	new f = SA_F_BASE + foe_of(side) - 1, list[ST_VEH_MAX], bool:found = false, Float:bd = 1800.0;
	if (!g_net || !g_fready[f])
	{
		return false;
	}
	new vn = st_vehicle_list(0, list, ST_VEH_MAX, true), most = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new n = 1; n <= g_nn; n++)
	{
		new Float:p[3], Float:o[3], Float:d, bool:clear = true;
		node_at(n, p);
		d = flat(p, at);
		if (d < 350.0 || d >= bd || g_field[f][n] < 1 || flat(p, g_hpos[side]) > SA_HOME || !veh_floor(p, o))
		{
			continue;
		}
		p = o;
		for (new b = 0; b <= most && clear; b++)
		{
			new bs, ent = st_truck_ent(side), kind, bool:alive = true, bool:ready;
			if ((b && !st_building_info(b, bs, ent, kind, alive, ready)) || !alive || ent <= 0 || !pev_valid(ent))
			{
				continue;
			}
			new Float:low[3], Float:high[3];
			pev(ent, pev_absmin, low);
			pev(ent, pev_absmax, high);
			clear = p[0] < low[0] - 260.0 || p[0] > high[0] + 260.0 || p[1] < low[1] - 260.0 || p[1] > high[1] + 260.0;
		}
		for (new i = 0; i < vn && clear; i++)
		{
			if (list[i] != veh && pev_valid(list[i]))
			{
				pev(list[i], pev_origin, o);
				clear = flat(o, p) > 360.0;
			}
		}
		for (new i = 1; i <= g_maxplayers && clear; i++)
		{
			if (is_user_alive(i) && !st_vehicle_seat(i))
			{
				pev(i, pev_origin, o);
				clear = flat(o, p) > (is_user_bot(i) ? 260.0 : 600.0);
			}
		}
		for (new i = 0; i < g_un[side] && clear; i++)
		{
			if (g_ul[side][i] > g_maxplayers && pev_valid(g_ul[side][i]))
			{
				pev(g_ul[side][i], pev_origin, o);
				clear = flat(o, p) > 260.0;
			}
		}
		for (new k = 0; k < 8 && clear; k++)
		{
			clear = veh_free(p, 45.0 * float(k)) >= 260;
		}
		if (clear)
		{
			found = true;
			bd = d;
			out = p;
		}
	}
	if (!found)
	{
		return false;
	}
	out[2] += 4.0;
	return true;
}

/// The last resort, whatever holds it: a vehicle that does not get away from one place of its base with somebody at its wheel is set down on a free
/// place there, twice; then its crew gets out and nobody takes it for a while. Never a person's. true: its crew is out.
bool:veh_holds(side, h, ent, type, drv, const Float:at[3], bool:human, bool:mending, Float:now)
{
	new bool:off = flat(at, g_vbfrom[h]) > 400.0;
	if (off || g_vbat[h] <= 0.0 || type == ST_VEH_ARTY || flat(at, g_hpos[side]) > SA_HOME)
	{
		if (off)
		{
			g_vbmove[h] = 0;   // it got away by itself
		}
		g_vbat[h] = now;
		g_vbfrom[h] = at;
		return false;
	}
	new s, order, Float:pt[3], groups, stood = floatround(now - g_vbat[h]);
	new bool:sent = st_unit_info(drv, s, order, pt, groups) && order != ST_ORDER_NONE && order != ST_ORDER_HOLD && flat(pt, at) > 700.0;
	new does = StAp_BaseHold(stood, sent, human || human_near(side, at, 600.0) || taken_up(drv), foes_near(side, at, SA_VREACH), mending, g_vbmove[h]);
	if (!does)
	{
		return false;
	}
	new Float:to[3];
	if (does == 1 && veh_spot(side, ent, at, to))
	{
		engfunc(EngFunc_SetOrigin, ent, to);
		g_vbmove[h]++;
		g_vbat[h] = g_vstill[h] = g_vgain[h] = now;
		g_vbfrom[h] = to;
		g_vwas[h] = to;
		g_vjam[h] = 0;
		g_vaside[h] = 0.0;
		g_onext[drv] = 0.0;
		ailog(side, "vehicle %d (type %d) has not got away from %.0f %.0f for %d s (pilot %d): set down at %.0f %.0f, time %d", ent, type, at[0], at[1], stood, vehicle_pilot(ent), to[0], to[1], g_vbmove[h]);
		return false;
	}
	g_vheld[h] = now + 360.0;
	g_vbat[h] = 0.0;
	g_vstill[h] = now;
	ailog(side, "vehicle %d (type %d) held its crew at %.0f %.0f for %d s (pilot %d, %s): out, and nobody takes it for a while", ent, type, at[0], at[1], stood, vehicle_pilot(ent), sent ? "sent" : "no job");
	crew_leaves(side, ent, true);
	return true;
}

/// How long a vehicle stands at the base with somebody at its wheel, and what for: into the log as it leaves, and each half minute it does not.
veh_stand(side, h, ent, type, drv, const Float:at[3], Float:now)
{
	if (g_vaway[h])
	{
		return;
	}
	if (!drv || g_vman[h] <= 0.0)
	{
		g_vman[h] = drv ? now : 0.0;
		g_vfrom[h] = at;
		g_vtold[h] = 0;
		if (flat(at, g_hpos[side]) > SA_HOME)
		{
			g_vaway[h] = true;
		}
		return;
	}
	if (type == ST_VEH_ARTY)
	{
		return;
	}
	new stood = floatround(now - g_vman[h]), bool:off = flat(at, g_vfrom[h]) > 500.0;
	if (!off && stood < (g_vtold[h] + 1) * 30)
	{
		return;
	}
	new s, order, Float:pt[3], groups, n = 0, line[256];
	st_unit_info(drv, s, order, pt, groups);
	for (new p = 1; p <= g_maxplayers && !off; p++)
	{
		new Float:o[3];
		if (is_user_alive(p) && st_side(p) == side && !st_vehicle_seat(p))
		{
			pev(p, pev_origin, o);
			if (flat(o, at) < 260.0)
			{
				new ps, porder, Float:ppt[3], pg;
				st_unit_info(p, ps, porder, ppt, pg);
				n += formatex(line[n], charsmax(line) - n, " %d(role %d order %d, %.0f to go, %d s)", p, g_role[p], porder, flat(ppt, o), g_ride[p] == ent ? floatround(now - g_ridet[p]) : -1);
			}
		}
	}
	ailog(side, "vehicle %d (type %d) %s the base %d s after its driver got in: order %d, pilot %d, seats %d, soldiers %d;%s", ent, type, off ? "left" : "STANDS at", stood, order, vehicle_pilot(ent),
		pev(ent, pev_iuser2), st_riders(ent), line);
	g_vaway[h] = off;
	g_vtold[h]++;
}

/// Where a vehicle without a job waits: down the way to the front, each at a place of its own, off the factory's pad and the depot's. true when it was sent.
bool:veh_parks(side, e, h, const Float:at[3], const Float:home[3], Float:now)
{
	new bool:beside = false, f = SA_F_DEF + side - 1;
	for (new b = 1; b <= ST_MAX_BUILDINGS && !beside; b++)
	{
		beside = g_bown[b] == side && (g_bokind[b] == ST_BLD_FACTORY || g_bokind[b] == ST_BLD_DEPOT) && flat(at, g_bopos[b]) < 800.0;
	}
	if (!g_fready[f] || !StAp_VehParks(beside, flat(at, home) < 1800.0, floatround(now - g_vstill[h])))
	{
		return false;
	}
	new n = node_near(home), Float:to[3], steps = 6 + (g_vpark[h] + h) % 7;
	for (new i = 0; i < steps && n; i++)
	{
		new q = field_next(f, n);
		if (!q)
		{
			break;
		}
		n = q;
	}
	if (!n)
	{
		return false;
	}
	node_at(n, to);
	to[0] += (h & 1) ? 190.0 : -190.0;
	to[1] += (h & 2) ? 190.0 : -190.0;
	if (flat(to, at) < 700.0)
	{
		return false;
	}
	g_vpark[h]++;
	return order_to(e, ST_ORDER_MOVE, to) == ST_ORDER_GIVEN;
}

/// Orders new vehicles and answers the players' requests (st_factory's designs, 8.2).
vehicle_orders(side, Float:now)
{
	if (now < g_vnext[side] || g_fac[side] < 1)
	{
		return;
	}
	g_vnext[side] = now + 8.0;
	new reserve = max(get_cvar_num("st_respawn_reserve"), 0);
	new asked = st_request_count(side);
	if (asked > 0)
	{
		new who, name[32], cost;
		if (st_request_info(side, 0, who, name, charsmax(name), cost))
		{
			new urgent = g_wscore[side] >= 600 && g_want[side] ? 350 : 0;
			if (StAi_Approve(st_pool_get(side), cost, reserve, urgent, 0, 0))
			{
				new ok = st_ai_answer(side, 0, ST_ANSWER_APPROVE);
				ailog(side, "request for a %s (%d): %s", name, cost, ok ? "granted" : "waits");
			}
			return;
		}
	}
	new bool:full = g_vn[side] - g_vfly[side] >= vehicle_most(side);   // aircraft have their own number (StAp_Flyer)
	if (full && !ai_flies(side, false))
	{
		return;
	}
	new crews = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		if (g_role[g_ul[side][i]] < SA_R_BUILD)
		{
			crews++;
		}
	}
	new best = 0, bs = 0, bcost, bname[32], count = st_ai_design_count(side);
	for (new d = 1; d <= count; d++)
	{
		new name[32], chassis, cost, have, queued;
		if (st_ai_design(side, d, name, charsmax(name), chassis, cost, have, queued) != ST_FAC_OK)
		{
			continue;
		}
		if (queued > 0)
		{
			return;   // one at a time
		}
		new s;
		if (chassis == ST_CH_TRANSPORT || chassis == ST_CH_GUNSHIP || chassis == ST_CH_VTOL)
		{
			new bool:armed = chassis != ST_CH_TRANSPORT;
			s = !ai_flies(side, armed) || (chassis == ST_CH_VTOL && st_pool_get(side) < 3000) ? 0 : StAp_Flyer(armed, have, g_vn[side] - g_vfly[side], crews, g_flost[side], g_flost[side] ? floatround(now - g_flostat[side]) : -1, g_arm[side], g_aan[side],
				g_op[side] != ST_AIO_NONE, st_pool_get(side));
		}
		else if (chassis == ST_CH_WALKER && ai_walks(side))
		{
			s = full ? 0 : StAp_WalkerScore(have, g_vn[side] - g_vfly[side] - have, crews, g_wlost[side], g_op[side] != ST_AIO_NONE, st_pool_get(side));
		}
		else
		{
			s = full ? 0 : StAi_VehicleScore(chassis, have, g_vn[side] - g_vfly[side], g_arm[side], g_foot[side], crews, g_op[side] != ST_AIO_NONE, StAi_Rich(st_pool_get(side)));
		}
		s = s * 2 + min(cost, 1200) / 40;
		if (s > bs && s > 40)
		{
			best = d;
			bs = s;
			bcost = cost;
			copy(bname, charsmax(bname), name);
		}
	}
	new money = purse(side, bs + 60 + (!oldplan(side) && g_vn[side] < 1 ? 250 : 0));   // the first vehicle before one more tower
	if (!best || money < bcost)
	{
		return;
	}
	g_missing = false;
	new bool:fitted = !oldplan(side) && get_pcvar_num(g_cv_designs) > 0, why = ST_FAC_DESIGN;
	if (fitted)
	{
		why = st_ai_order_for(side, best, g_arm[side], g_fly[side], g_foot[side], money, bname, charsmax(bname), bcost);
	}
	if (!fitted || g_missing)   // the factory's plugin is an older one
	{
		g_missing = false;
		why = st_ai_order(side, best);
	}
	if (why == ST_FAC_OK && !g_missing)
	{
		g_count[side][3]++;
		g_vorder[side] = get_gametime();
		ailog(side, "orders a %s (%d credits, score %d; %d vehicles)", bname, bcost, bs, g_vn[side]);
	}
}

public st_vehicle_built(ent, side, requester)
{
	new h = st_vehicle_of(ent);
	new made = pev_valid(ent) ? pev(ent, pev_iuser1) : 0;
	if (St_IsSide(side) && (made == ST_VEH_HELI || made == ST_VEH_GUNSHIP || made == ST_VEH_VTOL))
	{
		g_flown[side]++;
	}
	if (h >= 1 && h <= ST_VEH_MAX && requester)
	{
		g_vheld[h] = get_gametime() + floatmax(get_cvar_float("st_veh_reserve"), 0.0) + 5.0;
	}
	else if (h >= 1 && h <= ST_VEH_MAX)
	{
		g_vheld[h] = 0.0;
	}
}

public st_vehicle_destroyed(ent, type, side, killer)
{
	if (St_IsSide(side) && g_on[side])
	{
		g_losses[side]++;
		if (type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL)
		{
			g_flost[side]++;
			g_flostat[side] = get_gametime();
		}
		if (type == ST_VEH_WALKER)
		{
			g_wlost[side]++;
			g_wlostat[side] = get_gametime();
		}
		ailog(side, "vehicle %d (type %d) lost", ent, type);
	}
}

/* ---- the operation ------------------------------------------------------------------------------------------------------------- */

fail_count(side, key)
{
	new Float:now = get_gametime();
	for (new i = 0; i < SA_FAILS; i++)
	{
		if (g_xkey[side][i] == key && now < g_xuntil[side][i])
		{
			return g_xn[side][i];
		}
	}
	return 0;
}

fail_add(side, key)
{
	new Float:now = get_gametime(), slot = 0, n = fail_count(side, key);
	for (new i = 0; i < SA_FAILS; i++)
	{
		if (g_xkey[side][i] == key)
		{
			slot = i;
			break;
		}
		if (g_xuntil[side][i] < g_xuntil[side][slot])
		{
			slot = i;
		}
	}
	g_xkey[side][slot] = key;
	g_xn[side][slot] = n + 1;
	g_xuntil[side][slot] = now + (oldplan(side) ? 240.0 : 480.0);
	g_xforce[side][slot] = max(n ? g_xforce[side][slot] : 0, g_ostart[side]);
	g_xfoes[side][slot] = max(n ? g_xfoes[side][slot] : 0, g_apeak[side]);
}

/// What the failed attacks on a target were made with (force), and the most enemies seen there (foes); 0 for none lately.
fail_force(side, key, &foes)
{
	foes = 0;
	for (new i = 0; i < SA_FAILS; i++)
	{
		if (g_xkey[side][i] == key && get_gametime() < g_xuntil[side][i])
		{
			foes = g_xfoes[side][i];
			return g_xforce[side][i];
		}
	}
	return 0;
}

/// What a target's strength takes off its score: too strong for what the side could send now, or it beat the side lately and the side is no stronger.
/// foes grows to what stood there then.
odds(side, key, own, &foes)
{
	if (oldplan(side))
	{
		return 0;
	}
	new then, before = fail_force(side, key, then);
	foes = max(foes, then);
	return StAp_OddsCost(own, foes) + (StAp_NotAgain(fail_count(side, key), before, own) ? 500 : 0);
}

op_key(kind, id)
{
	return kind * 1000 + id;
}

/// The straight way in the net's steps from the nearest thing of ours (a zone, the base) to a place.
steps_from_ours(side, const Float:at[3])
{
	new Float:o[3], Float:yaw, Float:bb[4], Float:r, Float:best;
	st_base_info(side, o, yaw, bb, r);
	best = flat(o, at);
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) == side)
		{
			new name[4], Float:radius, Float:height, base, start;
			st_zone_info(z, name, charsmax(name), o, radius, height, base, start);
			best = floatmin(best, flat(o, at));
		}
	}
	return floatround(best / 384.0);
}

/// Everybody goes: the attack with everybody (StAi_Storms) or the final push.
bool:storms(side)
{
	return g_stormto[side] > 0.0 || g_push[side];
}

/// The final push begins, ends, and begins again after four minutes (StAp_Pushes, StAp_PushEnds). One lost attack does not end it.
push_job(side, Float:now)
{
	if (oldplan(side) || (now < g_pushck[side] && g_pushck[side] < now + 10.0))
	{
		return;
	}
	g_pushck[side] = now + 5.0;
	new foe = foe_of(side), own = g_un[side] + g_vforce[side], left = st_building_count(foe) + (st_truck_alive(foe) ? 1 : 0);
	if (g_push[side])
	{
		if (get_pcvar_num(g_cv_push) < 1 || StAp_PushEnds(g_bar[side], g_danger[side], own, g_fseen[side], g_pdry[side]))
		{
			g_push[side] = false;
			g_chain[side] = false;
			g_pushoff[side] = now;
			ailog(side, "THE FINAL PUSH stops: %d waves, the last %d brought nothing down; barracks %d, danger %d, own force %d, enemies seen %d", g_waves[side], g_pdry[side], g_bar[side], g_danger[side], own, g_fseen[side]);
			tell(side, false, "Commander: that is enough for now. We gather again.");
		}
		return;
	}
	if (get_pcvar_num(g_cv_push) < 1 || (g_pushoff[side] > 0.0 && now - g_pushoff[side] < 240.0 && now >= g_pushoff[side]))
	{
		return;
	}
	new bool:goes = StAp_Pushes(st_play_seconds() / 60, g_bar[side], g_danger[side], own, g_fseen[side], g_zown[side], g_ztheirs[side], left);
	if (!goes && by_tickets())
	{
		new start, mine = st_score(side, start);
		goes = StAp_ScorePushes(st_play_seconds() / 60, g_bar[side], g_danger[side], own, g_fseen[side], foe_falls(foe), mine, st_score(foe), start, st_score_left());
	}
	if (!goes)
	{
		return;
	}
	g_push[side] = true;
	g_stormto[side] = 0.0;
	g_pdry[side] = g_waves[side] = 0;
	g_pwait[side] = now - 1000.0;
	ailog(side, "THE FINAL PUSH: %d min, own force %d, enemies seen %d, zones %d to %d, %d of the enemy's buildings left, danger %d", st_play_seconds() / 60, own, g_fseen[side], g_zown[side], g_ztheirs[side], left, g_danger[side]);
	if (by_tickets())
	{
		tell(side, true, "Everybody, the final push: their command truck and their barracks (%d). With both gone we win.", st_base_barracks(foe));
	}
	else
	{
		tell(side, true, "Everybody, the final push: wave after wave until nothing of theirs stands. %d buildings to go.", left);
	}
}

/// The men and vehicles an operation could be made of now.
own_force(side)
{
	new own = g_vforce[side];
	for (new i = 0; i < g_un[side]; i++)
	{
		new role = g_role[g_ul[side][i]];
		own += (role == SA_R_OP || role == SA_R_FLANK || role == SA_R_FREE) ? 1 : 0;
	}
	return own;
}

/// Zones as the bleeding counts them: the key zone double.
zones_count(side, zones)
{
	new key = st_key_zone();
	return St_ZoneWeight(zones, key > 0 && st_zone_owner(key) == side, 2);
}

/// By tickets: whether it goes for the enemy's base with everybody now (StAp_Assaults).
bool:assaults(side, own, Float:now)
{
	if (!by_tickets() || oldplan(side) || many() || get_pcvar_num(g_cv_assault) < 1)
	{
		return false;
	}
	new foe = foe_of(side), start, mine = st_score(side, start);
	new since = g_stormnext[side] > 0.0 && g_stormnext[side] < now + 900.0 ? floatround(now - (g_stormnext[side] - 480.0)) : -1;   // storm_end sets it 480 s on
	new bool:go = StAp_Assaults(g_phase[side] >= ST_PH_ARMY, since, g_bar[side], g_danger[side], own, g_fseen[side], zones_count(side, g_zown[side]), zones_count(foe, g_ztheirs[side]), mine, st_score(foe), start,
		st_score_left());
	if (!go && g_phase[side] >= ST_PH_ARMY && random(6) == 0)
	{
		ailog(side, "no assault yet: last %d s ago, barracks %d, danger %d, own force %d, enemies seen %d, zones %d to %d, tickets %d to %d", since, g_bar[side], g_danger[side], own, g_fseen[side],
			zones_count(side, g_zown[side]), zones_count(foe, g_ztheirs[side]), mine, st_score(foe));
	}
	return go;
}

/// Where the men of an assault are, for the log: their steps to the target, nearest, middle and last, and how many have an enemy near them.
assault_where(side)
{
	new steps[SA_UNITS], n = 0, fights = 0, walks = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if ((g_role[e] != SA_R_OP && g_role[e] != SA_R_FLANK) || g_rop[e] != g_oser[side] || !pev_valid(e))
		{
			continue;
		}
		new Float:o[3], Float:pt[3], s, order, groups;
		pev(e, pev_origin, o);
		fights += foes_near(side, o, 1600.0) > 0 ? 1 : 0;
		walks += (st_unit_info(e, s, order, pt, groups) && (order == ST_ORDER_ATTACKMOVE || order == ST_ORDER_ATTACK) && flat(o, pt) > 400.0) ? 1 : 0;
		new k = n++;
		while (k > 0 && steps[k - 1] > g_mst[e])
		{
			steps[k] = steps[k - 1];
			k--;
		}
		steps[k] = g_mst[e];
	}
	ailog(side, "assault %s: %d men, %d to %d steps from the target, half of them within %d, the rally point %d; %d walk, %d have enemies near", g_opname[g_op[side]], n, n ? steps[0] : 0, n ? steps[n - 1] : 0,
		n ? steps[n / 2] : 0, way_steps(SA_F_OP + side - 1, g_orally[side], g_oat[side]), walks, fights);
}

/// Looks every ten seconds while no attack is under way, and begins it: an attack that only gathers for a zone makes way for it.
assault_job(side, Float:now)
{
	if (now < g_asnext[side] && g_asnext[side] < now + 60.0)
	{
		return;
	}
	g_asnext[side] = now + 10.0;
	if (storms(side) || g_oplan[side] || !(g_op[side] == ST_AIO_NONE || (g_op[side] == ST_AIO_GATHER && g_okind[side] == ST_AIT_ZONE)) || !assaults(side, own_force(side), now))
	{
		return;
	}
	new foe = foe_of(side);
	ailog(side, "THE ASSAULT on the enemy's base: tickets %d to %d, zones %d to %d, own force %d, enemies seen %d", st_score(side), st_score(foe), g_zown[side], g_ztheirs[side], own_force(side), g_fseen[side]);
	if (g_op[side] != ST_AIO_NONE)
	{
		g_op[side] = ST_AIO_NONE;   // neither won nor failed
		op_stage(side, ST_AIO_NONE);
	}
	g_onext_op[side] = now;
	g_stormto[side] = now + 720.0;
	tell(side, true, "Everybody: their command truck and their barracks. We go together.");
}

op_pick(side)
{
	new bool:each = many(), foe = foe_of(side), best = 0, bs = -9999;   // however poor, the best there is: a side that waits never wins
	new Float:now = get_gametime();
	if (g_stormto[side] > 0.0 && (now >= g_stormto[side] || g_stormto[side] > now + 900.0))
	{
		storm_end(side, "its time is up");
	}
	if (!storms(side) && StAi_Storms(StAi_Rich(st_pool_get(side)), g_idle[side], StAi_Armed(g_vn[side], vehicle_most(side), floatround(now - g_vorder[side])), g_zown[side], g_danger[side]) && (now >= g_stormnext[side] || g_stormnext[side] > now + 900.0))
	{
		g_stormto[side] = now + 720.0;
		ailog(side, "EVERYBODY against the enemy's base: %d credits, nothing left to build, %d vehicles", st_pool_get(side), g_vn[side]);
		tell(side, false, "Everybody: we attack the enemy's base together.");
	}
	new bool:storm = storms(side), bool:push = g_push[side], Float:last[3], bool:base_yet = storm || oldplan(side) || (g_phase[side] >= ST_PH_ARMY && g_stance[side] != ST_AIS_EXPAND);   // the enemy's base only once it has an army
	last = g_oat[side];
	new own = own_force(side);
	new bool:assault = assaulting(side), Float:mid[3], Float:myaw, Float:mbb[4], Float:mr;
	st_base_info(foe, mid, myaw, mbb, mr);
	if (!storm && StAi_Rich(st_pool_get(side)) >= 2)
	{
		ailog(side, "no all-out attack yet: idle %d, vehicles %d of %d, last ordered %d s ago, zones %d, danger %d", g_idle[side], g_vn[side], vehicle_most(side), floatround(now - g_vorder[side]), g_zown[side], g_danger[side]);
	}
	new aggr = StAi_Push(aggression(), StAi_Rich(st_pool_get(side))), zones = min(st_zone_count(), ST_MAX_ZONES), theirs = 0;
	for (new z = 1; z <= zones; z++)
	{
		if (St_IsFoe(side, st_zone_owner(z)) && (!each || st_zone_owner(z) == foe))
		{
			theirs++;
		}
	}
	new lead = clamp(g_zown[side] - theirs + 20, 0, 40);
	new bool:tickets = by_tickets(), bool:stands = st_truck_alive(foe) != 0, standing = st_base_barracks(foe);
	new foes_best = 0;
	for (new z = 1; z <= zones; z++)
	{
		new owner = st_zone_owner(z);
		if (owner == side || (z == g_2zone[side] && !g_2van[side]) || (!st_zone_can_take(z, side) && !(owner == 0 && st_zone_defenders(z) > 0)))
		{
			continue;
		}
		new name[40], Float:at[3], Float:radius, Float:height, base, start;
		st_zone_info(z, name, charsmax(name), at, radius, height, base, start);
		new bool:linked = false, links = st_zone_links(z);
		for (new y = 1; y <= zones && !linked; y++)
		{
			linked = (links & (1 << (y - 1))) != 0 && st_zone_owner(y) == side;
		}
		if (!linked && links && !st_zone_can_take(z, side))
		{
			continue;   // it could not be taken when cleared
		}
		if (!oldplan(side) && !tempo(side) && g_phase[side] <= ST_PH_OPENING && St_IsFoe(side, owner) && g_zfree[side] > 0)
		{
			continue;   // the free ones first
		}
		new worth = St_IsFoe(side, owner) ? 70 : 30, nodes = st_node_count();
		if (each && St_IsFoe(side, owner))
		{
			worth = StAp_ZoneOf(owner == foe, foe_lives(side, owner));
		}
		for (new n = 1; n <= nodes; n++)
		{
			new Float:na[3], Float:rich, nz, home, nm[4];
			if (st_node_info(n, na, rich, nz, home, nm, charsmax(nm)) && nz == z)
			{
				worth += 30;
			}
		}
		worth += tempo(side) ? StAp_TempoWorth(St_IsFoe(side, owner) || St_IsFoe(side, st_zone_taker(z)) || g_zmem[side][z] >= 20, person_near(side, at, 3000.0),
			g_2van[side] && z == g_2zone[side], fail_count(side, op_key(ST_AIT_ZONE, z))) : 0;
		if (St_IsFoe(side, base))
		{
			worth += 20 + aggr / 2;
		}
		if (tickets)
		{
			worth += StAp_ScoreZone(zones_count(side, g_zown[side]), zones_count(foe, g_ztheirs[side]), St_IsFoe(side, owner));
			worth += z == st_key_zone() ? StAp_KeyZone(St_IsFoe(side, owner)) : 0;
		}
		new bars = st_zone_barring(z, side);   // the enemy's buildings there have to go first (12.2)
		worth = max(worth - min(bars, 6) * 5, 20);
		new foes = max(g_zmem[side][z] / 10, st_zone_defenders(z)) + min(bars, 5);
		new far = odds(side, op_key(ST_AIT_ZONE, z), own, foes);
		new fails = (z == st_key_zone() && retakes(side)) ? 0 : fail_count(side, op_key(ST_AIT_ZONE, z));   // it is tried again: the match is lost with it
		new s = StAi_TargetScore(ST_AIT_ZONE, worth, steps_from_ours(side, at), foes, fails, lead, aggr) + random(12) - far;
		if (push && (g_pdry[side] & 1))
		{
			s += 700;   // the last wave got nowhere against his base: this one takes ground from him, the next goes there again
		}
		if (s > bs)
		{
			best = op_key(ST_AIT_ZONE, z);
			bs = s;
			foes_best = foes;
			op_target(side, ST_AIT_ZONE, z, 0, at, name);
		}
	}
	new most = min(st_building_max(), ST_MAX_BUILDINGS), known = base_yet ? 0 : 1;
	for (new b = 1; b <= most && base_yet; b++)
	{
		new bside, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, bside, ent, kind, alive, ready) || !alive || !St_IsFoe(side, bside) || !pev_valid(ent))
		{
			continue;
		}
		if (!st_side_knows_building(side, b) && g_zown[side] < zones)
		{
			continue;   // with every zone its own there is nowhere left to hide a building
		}
		new Float:at[3], worth = 60, name[40];
		pev(ent, pev_origin, at);
		if (each && bside != foe && (push || storm || !foe_lives(side, bside) || steps_from_ours(side, at) > ST_AF_NEAR))
		{
			continue;   // one enemy at a time: another's only where it stands by its own ground, one of a side that is out never
		}
		known += ((!each || bside == foe) && (!assault || (kind == ST_BLD_BARRACKS && ready))) ? 1 : 0;   // an assault with neither known goes and looks at the base
		switch (kind)
		{
			case ST_BLD_BARRACKS:
			{
				worth = 170;
				copy(name, charsmax(name), "the enemy Barracks");
			}
			case ST_BLD_FACTORY:
			{
				worth = 150;
				copy(name, charsmax(name), "the enemy Factory");
			}
			case ST_BLD_REFINERY:
			{
				worth = 150;
				copy(name, charsmax(name), "the enemy Refinery");
			}
			case ST_BLD_LAB:
			{
				worth = 110;
				copy(name, charsmax(name), "the enemy Research Lab");
			}
			case ST_BLD_RADAR:
			{
				worth = 90;
				copy(name, charsmax(name), "the enemy Radar Mast");
			}
			case ST_BLD_SENTRY, ST_BLD_PAD:
			{
				continue;   // they do not count for the win (13.1): shot when met, never a plan of their own
			}
			default:
			{
				copy(name, charsmax(name), "an enemy building");
			}
		}
		new foes = foes_near(side, at, 2000.0) + g_bmem[side] / 10;
		new far = odds(side, op_key(ST_AIT_BUILDING, b), own, foes), fails = fail_count(side, op_key(ST_AIT_BUILDING, b));
		if (push)
		{
			far = -StAp_PushWorth(kind == ST_BLD_BARRACKS, g_chain[side], floatround(flat(at, last)));   // it has to go: how hard it is, or was, keeps nobody away
			fails = min(fails, 1);
		}
		new s = StAi_TargetScore(ST_AIT_BUILDING, worth, steps_from_ours(side, at), foes, fails, lead, aggr) + random(12) - far;
		s += storm ? 600 + min(steps_from_ours(side, at), 200) : 0;
		s += tickets ? StAp_ScoreBase(false, kind == ST_BLD_BARRACKS && ready, stands, standing) : 0;
		s += assault ? StAp_AssaultWorth(false, kind == ST_BLD_BARRACKS && ready, floatround(flat(at, mid))) : 0;
		if (s > bs)
		{
			best = op_key(ST_AIT_BUILDING, b);
			bs = s;
			foes_best = foes;
			op_target(side, ST_AIT_BUILDING, b, ent, at, name);
		}
	}
	new truck = st_truck_ent(foe);
	if (base_yet && truck > 0 && pev_valid(truck) && st_truck_alive(foe) && (!each || foe_lives(side, foe)) && (truck_known(side) || (g_zown[side] >= zones && !oldplan(side))))   // with every zone its own there is nowhere left to hide it
	{
		known++;
		new Float:at[3];
		pev(truck, pev_origin, at);
		new foes = foes_near(side, at, 2000.0) + g_bmem[side] / 10;
		new far = odds(side, op_key(ST_AIT_TRUCK, foe_id(side)), own, foes), fails = fail_count(side, op_key(ST_AIT_TRUCK, foe_id(side)));
		if (push)
		{
			far = -StAp_PushWorth(false, g_chain[side], floatround(flat(at, last)));
			fails = min(fails, 1);
		}
		new s = StAi_TargetScore(ST_AIT_TRUCK, 180, steps_from_ours(side, at), foes, fails, lead, aggr) + random(12) - far;
		s += storm ? 650 + min(steps_from_ours(side, at), 200) : 0;
		s += tickets ? StAp_ScoreBase(true, false, stands, standing) : 0;
		s += assault ? StAp_AssaultWorth(true, false, floatround(flat(at, mid))) : 0;
		if (s > bs)
		{
			best = op_key(ST_AIT_TRUCK, foe_id(side));
			bs = s;
			foes_best = foes;
			op_target(side, ST_AIT_TRUCK, foe_id(side), truck, at, "the enemy command truck");
		}
	}
	// nothing of his stands any more, or his base was searched and what is left stands elsewhere: the zones, not a walk to an empty base again and again
	new bool:look = oldplan(side) || ((st_building_count(foe) > 0 || st_truck_alive(foe)) && (now - g_searched[side] > 300.0 || now < g_searched[side]));
	look = look && (!each || foe_lives(side, foe));
	if (base_yet && look && (!known || !best))
	{
		// nothing of the enemy's base found yet: go and look (where that base lies is on everybody's map)
		new Float:at[3], Float:yaw, Float:bb[4], Float:r;
		if (st_base_info(foe, at, yaw, bb, r))
		{
			new s = StAi_TargetScore(ST_AIT_SCOUT, 140, steps_from_ours(side, at), g_bmem[side] / 10, fail_count(side, op_key(ST_AIT_SCOUT, foe_id(side))), lead, aggr);
			s += storm ? 600 : 0;
			if (s > bs || !best)
			{
				best = op_key(ST_AIT_SCOUT, foe_id(side));
				bs = s;
				foes_best = g_bmem[side] / 10;
				op_target(side, ST_AIT_SCOUT, foe_id(side), 0, at, "the enemy base");
			}
		}
	}
	if (!best)
	{
		return 0;
	}
	if (g_chain[side] && flat(g_oat[side], last) > 6000.0)
	{
		g_chain[side] = false;   // not next door: together again first, or they arrive one by one
	}
	new men = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		if (g_role[g_ul[side][i]] == SA_R_OP || g_role[g_ul[side][i]] == SA_R_FLANK)
		{
			men++;
		}
	}
	g_oneed[side] = StAi_NeedForce(g_okind[side], foes_best, fail_count(side, best), aggr, men + g_vforce[side]);
	if (!oldplan(side))
	{
		new then, before = fail_force(side, best, then);
		g_oneed[side] = StAp_NeedMore(g_oneed[side], fail_count(side, best), before, g_okind[side] != ST_AIT_ZONE, g_vforce[side] > 0, g_fac[side], men + g_vforce[side]);
		if (push)
		{
			g_oneed[side] = StAp_PushNeed(g_oneed[side], men + g_vforce[side]);
		}
		else if (in_packs(side))
		{
			g_oneed[side] = StAp_PackNeed(g_oneed[side], men + g_vforce[side]);
		}
		if (men + g_vforce[side] < StAp_Min(g_oneed[side], 3))
		{
			return 0;   // everybody has another job just now: no attack of nobody
		}
	}
	ailog(side, "plans to attack %s (score %d, foes %d, needs %d of %d + %d in vehicles)", g_oname[side], bs, foes_best, g_oneed[side], men, g_vforce[side]);
	return best;
}

/// How many vehicles it wants to have now.
vehicle_most(side)
{
	new most = StAi_VehicleMost(difficulty(side), g_bots[side], get_cvar_num("st_veh_max"), st_pool_get(side));
	if (oldplan(side))
	{
		return st_pool_get(side) > 1500 ? min(most + 3, max(get_cvar_num("st_veh_max"), 1)) : most;
	}
	return StAp_Vehicles(most, max(get_cvar_num("st_veh_max"), 1), st_pool_get(side));
}

/// The attack with everybody is over: normal play again, and not another one for eight minutes.
storm_end(side, const why[])
{
	g_stormto[side] = 0.0;
	g_stormnext[side] = get_gametime() + 480.0;
	g_chain[side] = false;
	ailog(side, "the attack with everybody is over: %s", why);
}

/// The number of the enemy it makes war on for the targets that have none of their own (his truck, his base), so that what failed against one is
/// not held against the next. 1 with two sides.
foe_id(side)
{
	return many() ? foe_of(side) : 1;
}

/// Whether its people have found that enemy's command truck.
bool:truck_known(side)
{
	return st_side_knows_truck(side, many() ? foe_of(side) : 0);
}

op_target(side, kind, id, ent, const Float:at[3], const name[])
{
	g_okind[side] = kind;
	g_oid[side] = id;
	g_oent[side] = ent;
	g_oat[side][0] = at[0];
	g_oat[side][1] = at[1];
	g_oat[side][2] = at[2];
	copy(g_oname[side], charsmax(g_oname[]), name);
}

/// Three or four sides: whether the side an attack on a base goes against still fights.
bool:op_lives(side)
{
	new bs = foe_of(side), ent, kind, bool:alive, bool:ready;
	if (g_okind[side] == ST_AIT_BUILDING)
	{
		st_building_info(g_oid[side], bs, ent, kind, alive, ready);
	}
	return foe_lives(side, bs);
}

/// Whether the enemy holds the key zone of a match by tickets and the side goes for it all together (st_ai_retake).
bool:retakes(side)
{
	new z = st_key_zone();
	return z > 0 && !oldplan(side) && by_tickets() && get_pcvar_num(g_cv_retake) > 0 && St_IsFoe(side, st_zone_owner(z));
}

/// Whether it goes for the enemy's truck and barracks now, by tickets (assault_job).
bool:assaulting(side)
{
	return storms(side) && by_tickets() && get_pcvar_num(g_cv_assault) > 0;
}

/// Whether it knows a finished barracks of the enemy's.
bool:barracks_known(side)
{
	new most = min(st_building_max(), ST_MAX_BUILDINGS), foe = foe_of(side);
	for (new b = 1; b <= most; b++)
	{
		new bside, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bside, ent, kind, alive, ready) && alive && ready && bside == foe && kind == ST_BLD_BARRACKS && st_side_knows_building(side, b))
		{
			return true;
		}
	}
	return false;
}

/// Whether the operation's target is won (or gone by itself).
bool:op_done(side)
{
	switch (g_okind[side])
	{
		case ST_AIT_ZONE:
		{
			return st_zone_owner(g_oid[side]) == side;
		}
		case ST_AIT_BUILDING:
		{
			new bs, ent, kind, bool:alive, bool:ready;
			return !st_building_info(g_oid[side], bs, ent, kind, alive, ready) || !alive || !St_IsFoe(side, bs);
		}
		case ST_AIT_TRUCK:
		{
			return !st_truck_alive(foe_of(side));   // the one it was chosen for: choose_foe keeps it while an attack runs
		}
		case ST_AIT_SCOUT:
		{
			return (assaulting(side) ? barracks_known(side) : g_kfoe[side] > 0) || truck_known(side) || (g_searched[side] >= g_osince[side] && g_op[side] == ST_AIO_GO);
		}
	}
	return true;
}

/// The operation's force: how many are in it, how many at its rally point, how many of the flank at theirs.
op_measure(side)
{
	new line[96], ln = 0;   // how many of the attack's men stand so many steps from the target
	new have = 0, near = 0, flank = 0, fnear = 0, mid = 0, foot = 0, men = 0, there = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i], role = g_role[e], w = 1;
		if (role == SA_R_DRIVE)
		{
			new veh = g_rarg[e];
			if (!pev_valid(veh) || pev(veh, pev_iuser1) == ST_VEH_ARTY)
			{
				continue;
			}
			new h = st_vehicle_of(veh);
			if (!h || g_vrep[h] || g_rop[e] != g_oser[side] || in_second(side, e))
			{
				continue;
			}
			w = StAi_VehicleForce(pev(veh, pev_iuser1));
		}
		else if (role == SA_R_WALKER)
		{
			new h = pev_valid(g_rarg[e]) ? st_vehicle_of(g_rarg[e]) : 0;
			if (!h || g_vrep[h] || g_rop[e] != g_oser[side] || st_vehicle_seat(e) != g_rarg[e])
			{
				continue;
			}
			w = ST_WALKER_FORCE;
		}
		else if ((role != SA_R_OP && role != SA_R_FLANK) || g_rop[e] != g_oser[side])
		{
			continue;
		}
		new Float:o[3];
		pev(e, pev_origin, o);
		if (role == SA_R_DRIVE)
		{
			pev(g_rarg[e], pev_origin, o);
		}
		if (role == SA_R_FLANK)
		{
			flank += w;
			if (flat(o, g_ofpt[side]) < SA_NEAR)
			{
				fnear += w;
			}
		}
		have += w;
		if (flat(o, g_orally[side]) < (assaulting(side) ? 2500.0 : SA_NEAR))
		{
			near += w;
			there += role != SA_R_DRIVE ? 1 : 0;
		}
		men += role != SA_R_DRIVE ? 1 : 0;
		if (role != SA_R_DRIVE && g_op[side] == ST_AIO_GO)
		{
			line[clamp(way_steps(SA_F_OP + side - 1, o, g_oat[side]), 0, sizeof line - 1)]++;
			ln++;
		}
		if (role != SA_R_DRIVE)
		{
			g_mst[e] = way_steps(SA_F_OP + side - 1, o, g_oat[side]);
			if (g_mser[e] != g_oser[side])
			{
				g_mser[e] = g_oser[side];
				g_mwait[e] = g_mlook[e] = g_mfight[e] = 0.0;
			}
		}
		mid += flat(o, g_orally[side]) < 5000.0 ? w : 0;
		new bool:came = role != SA_R_DRIVE && flat(o, g_oat[side]) < 1500.0 && !(e <= g_maxplayers && st_vehicle_seat(e));
		foot += came ? 1 : 0;
		if (came && g_op[side] == ST_AIO_GO && g_arr[e] != g_oser[side])
		{
			g_arr[e] = g_oser[side];
			g_acame[side]++;
		}
	}
	if (g_op[side] == ST_AIO_GATHER && in_packs(side))
	{
		packs_make(side);
	}
	g_pack[side] = 0;
	if (g_op[side] == ST_AIO_GO)
	{
		for (new sum = 0; g_pack[side] < sizeof line - 1 && ln >= 4; g_pack[side]++)
		{
			sum += line[g_pack[side]];
			if (sum * 10 >= ln * 6)
			{
				break;
			}
		}
		g_onfoot[side] = max(g_onfoot[side], foot);
		g_anow[side] = foot;
		g_apeak[side] = max(g_apeak[side], foes_near(side, g_oat[side], 2500.0));
		if (g_okind[side] == ST_AIT_ZONE && st_zone_taker(g_oid[side]) == side)
		{
			g_aprog[side] = get_gametime();
		}
		if (g_okind[side] == ST_AIT_SCOUT && !oldplan(side))
		{
			// three men in the middle of his base for 15 seconds: what they do not see there is not there
			new Float:t = get_gametime();
			if (foot < 3)
			{
				g_srat[side] = 0.0;
			}
			else if (g_srat[side] <= 0.0 || g_srat[side] > t)
			{
				g_srat[side] = t;
			}
			else if (t - g_srat[side] > 15.0 && g_searched[side] < g_srat[side])
			{
				g_searched[side] = t;
				ailog(side, "the enemy base is searched: nothing stands there");
			}
		}
		target_health(side, 0);
	}
	g_ohave[side] = have;
	g_omen[side] = men;
	g_othere[side] = there;
	g_omid[side] = mid;
	g_ofl[side] = flank;
	g_onear[side] = g_op[side] == ST_AIO_SPLIT ? fnear : near;
}

/// What the enemy's buildings within 2500 of the target lose while the attack runs (how 0: once a second; 1: as it goes in, their health is only noted; 2: the last look).
target_health(side, how)
{
	new Float:now = get_gametime(), most = min(st_building_max(), ST_MAX_BUILDINGS), Float:lost = 0.0;
	if (!how && now < g_anext[side] && g_anext[side] < now + 5.0)
	{
		return;
	}
	g_anext[side] = now + 1.0;
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready, Float:at[3], Float:hp = 0.0;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && bs != side && pev_valid(ent))
		{
			pev(ent, pev_origin, at);
			if (flat(at, g_oat[side]) < 2500.0)
			{
				pev(ent, pev_health, hp);
			}
		}
		if (how != 1 && g_ahp[side][b] > hp + 0.5)
		{
			lost += g_ahp[side][b] - hp;
			g_afell[side] += hp <= 0.0 ? 1 : 0;
		}
		g_ahp[side][b] = hp;
	}
	if (lost > 0.0)
	{
		g_asec[side]++;
		g_admg[side] += lost;
		g_aprog[side] = now;
	}
}

attack_report(side)
{
	ailog(side, "%s: %s: %d men on foot set out, %d came within 1500 of it, %d there at once at the most (waited for the others %d times so far); its buildings under fire for %d s, %.0f damage, %d fell",
		g_oname[side], g_okind[side] == ST_AIT_ZONE ? "attack on a zone" : "ATTACK ON THE BASE", g_aset[side], g_acame[side], g_onfoot[side], g_closed[side], g_asec[side], g_admg[side], g_afell[side]);
}

/// Where the men of an attack are when it goes in, for the log: by their distance to its target, and how many of the far ones stand still.
attack_where(side)
{
	new part[4], still = 0, seated = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if ((g_role[e] != SA_R_OP && g_role[e] != SA_R_FLANK) || !pev_valid(e))
		{
			continue;
		}
		if (e <= g_maxplayers && st_vehicle_seat(e))
		{
			seated++;
			continue;
		}
		new Float:o[3], Float:v[3];
		pev(e, pev_origin, o);
		pev(e, pev_velocity, v);
		new Float:d = flat(o, g_oat[side]), k = d < 2500.0 ? 0 : (d < 5000.0 ? 1 : (d < 10000.0 ? 2 : 3));
		part[k]++;
		still += (k > 1 && vector_length(v) < 40.0) ? 1 : 0;
	}
	ailog(side, "%s: its men are within 2500: %d, 5000: %d, 10000: %d, farther: %d (%d of those past 5000 stand still), seated %d", g_oname[side], part[0], part[1], part[2], part[3], still, seated);
}

op_stage(side, stage)
{
	new was = g_op[side];
	g_op[side] = stage;
	g_osince[side] = get_gametime();
	ailog(side, "%s: %s (force %d, %d near, %d of %d men there, %d within 5000, need %d; flank %d; so far %d walked back, %d moved on, %d joined an attack under way, %d rode there)", g_oname[side], g_opname[stage],
		g_ohave[side], g_onear[side], g_othere[side], g_omen[side], g_omid[side], g_oneed[side], g_ofl[side], g_hung[side], g_hops[side], g_joined[side], g_rode[side]);
	if (was == ST_AIO_GO || (stage == ST_AIO_NONE && was == ST_AIO_NONE))
	{
		if (was == ST_AIO_GO)
		{
			attack_report(side);
		}
		g_onfoot[side] = 0;
	}
	if ((stage == ST_AIO_BACK || (stage == ST_AIO_NONE && was != ST_AIO_NONE)) && g_stormto[side] > 0.0)   // a won one comes with was NONE
	{
		storm_end(side, stage == ST_AIO_BACK ? "it fell back" : "it came to nothing");
	}
	if (stage == ST_AIO_GO)
	{
		if (!oldplan(side))
		{
			attack_where(side);
		}
		g_aset[side] = g_omen[side];
		g_aprog[side] = get_gametime();
		g_apeak[side] = g_anow[side] = 0;
		g_acame[side] = g_asec[side] = g_afell[side] = 0;
		g_admg[side] = 0.0;
		target_health(side, 1);
		g_onfoot[side] = 0;
		g_obars[side] = 0;
		g_ostart[side] = max(g_ohave[side], 1);
		mark(side, SA_M_RALLY, 0, g_orally[side]);
		if (g_vforce[side] > 0)
		{
			tell(side, true, "Attack %s now: %d troops with vehicles are going in.", g_oname[side], g_ohave[side]);
		}
		else
		{
			tell(side, true, "Attack %s now: %d troops are going in.", g_oname[side], g_ohave[side]);
		}
	}
	else if (stage == ST_AIO_BACK)
	{
		tell(side, true, "Fall back from %s: the attack is broken. We regroup.", g_oname[side]);
	}
	if (StAi_OpFailed(was, stage))
	{
		fail_add(side, op_key(g_okind[side], g_oid[side]));
		g_count[side][6]++;
	}
	if (g_push[side] && stage != ST_AIO_GO && was != ST_AIO_NONE && (stage == ST_AIO_BACK || stage == ST_AIO_NONE) && was != ST_AIO_BACK)
	{
		g_waves[side]++;
		g_pdry[side] = (was == ST_AIO_GO && g_afell[side] > 0) ? 0 : g_pdry[side] + 1;
		g_pwait[side] = get_gametime();
		ailog(side, "wave %d of the final push is over: %d buildings fell, %d waves in a row without one", g_waves[side], was == ST_AIO_GO ? g_afell[side] : 0, g_pdry[side]);
	}
	if (stage == ST_AIO_NONE)
	{
		mark(side, SA_M_ATTACK, 0, g_oat[side]);
		mark(side, SA_M_RALLY, 0, g_orally[side]);
		g_onext_op[side] = get_gametime() + (g_chain[side] && g_push[side] ? 0.5 : (g_bots[side] > 0 ? 3.0 : 8.0));
		g_oser[side]++;
	}
}

op_job(side, Float:now)
{
	push_job(side, now);
	assault_job(side, now);
	if (g_okind[side] == ST_AIT_BUILDING || g_okind[side] == ST_AIT_TRUCK || g_okind[side] == ST_AIT_SCOUT)
	{
		if (g_op[side] == ST_AIO_GO)
		{
			g_bmem[side] = max(foes_near(side, g_oat[side], 2500.0) * 10, g_bmem[side]);
		}
	}
	g_bmem[side] = g_bmem[side] * 97 / 100;
	if (g_okind[side] == ST_AIT_TRUCK && g_op[side] != ST_AIO_NONE && !oldplan(side) && pev_valid(g_oent[side]) && truck_known(side))
	{
		// it drove on: after it
		new Float:p[3];
		pev(g_oent[side], pev_origin, p);
		if (flat(p, g_oat[side]) > 1500.0)
		{
			g_oat[side][0] = p[0];
			g_oat[side][1] = p[1];
			g_oat[side][2] = p[2];
			field_ask(SA_F_OP + side - 1, g_oat[side]);
			mark(side, SA_M_ATTACK, ST_MARK_ATTACK, g_oat[side]);
		}
	}
	if (g_op[side] == ST_AIO_NONE)
	{
		if (g_oplan[side])
		{
			new f = SA_F_OP + side - 1;
			if (g_net && !g_fready[f] && (g_fwant[f] || g_bf == f) && now - g_osince[side] < 15.0)
			{
				return;   // its ways are not known yet
			}
			g_oplan[side] = false;
			op_begin(side);
			return;
		}
		if (now < g_onext_op[side])
		{
			return;
		}
		if (g_push[side] && !g_chain[side] && !StAp_PushReady(g_alive[side], floatround(now - g_pwait[side])))
		{
			g_onext_op[side] = now + 3.0;   // the next wave: when most are back
			return;
		}
		if (!oldplan(side) && !storms(side) && now >= g_waitat[side] && StAp_Waits(g_stance[side], floatround(now - g_waitat[side])))
		{
			g_onext_op[side] = now + 5.0;
			return;
		}
		if (!op_pick(side))
		{
			g_chain[side] = false;
			g_onext_op[side] = now + 15.0;
			g_count[side][7]++;
			ailog(side, "finds nothing to attack");
			return;
		}
		g_oplan[side] = true;
		g_osince[side] = now;
		field_ask(SA_F_OP + side - 1, g_oat[side]);
		return;
	}
	if (op_done(side))
	{
		g_count[side][5]++;
		ailog(side, "won: %s", g_oname[side]);
		g_chain[side] = storms(side) && g_op[side] == ST_AIO_GO;
		if (g_push[side] && g_okind[side] != ST_AIT_SCOUT)
		{
			g_pdry[side] = 0;
		}
		if (g_op[side] == ST_AIO_GO)
		{
			target_health(side, 2);
			attack_report(side);
		}
		tell(side, false, "%s %s", g_oname[side], g_okind[side] == ST_AIT_ZONE ? "is ours." : (g_okind[side] == ST_AIT_SCOUT ? ((g_kfoe[side] > 0 || truck_known(side)) ? "is found." : "is searched: nothing stands there.") : "is down."));
		g_op[side] = ST_AIO_NONE;
		op_stage(side, ST_AIO_NONE);
		return;
	}
	if (g_okind[side] != ST_AIT_ZONE && many() && !op_lives(side))
	{
		ailog(side, "%s: that side is out, the attack is called off", g_oname[side]);
		g_op[side] = ST_AIO_NONE;   // neither won nor failed
		op_stage(side, ST_AIO_NONE);
		return;
	}
	if (g_okind[side] == ST_AIT_ZONE && g_op[side] == ST_AIO_GATHER && !st_zone_can_take(g_oid[side], side) && st_zone_defenders(g_oid[side]) <= 0)
	{
		op_stage(side, ST_AIO_NONE);   // the front moved: it cannot be taken any more
		return;
	}
	op_measure(side);
	if (assaulting(side) && (now >= g_aslog[side] || g_aslog[side] > now + 60.0))
	{
		g_aslog[side] = now + 30.0;
		assault_where(side);
	}
	if (g_op[side] == ST_AIO_GO && g_okind[side] == ST_AIT_ZONE)
	{
		new ent, bars = st_zone_barring(g_oid[side], side, 0, ent);
		if (bars < g_obars[side])
		{
			g_osince[side] = floatmin(g_osince[side] + 60.0 * float(g_obars[side] - bars), now);   // it gets on: more time
			g_aprog[side] = now;
			ailog(side, "%s: %d enemy building(s) left in it", g_oname[side], bars);
		}
		g_obars[side] = bars;
		if (ent > 0 && pev_valid(ent))
		{
			new Float:at[3];
			pev(ent, pev_origin, at);
			mark(side, SA_M_ATTACK, ST_MARK_ATTACK, at);   // the artillery and the players see which
		}
	}
	new waited = floatround(now - g_osince[side]);
	new near = g_onear[side];
	if (g_op[side] == ST_AIO_GATHER)
	{
		near = StAi_NearWithMen(near, g_othere[side], g_omen[side], waited, floatround(g_gather[side]));
		if (g_omus[side])
		{
			if (waited < 10 || !StAi_Mustered(near, g_ohave[side], g_oneed[side], waited, floatround(g_gather[side])))
			{
				return;
			}
			// together, or long enough waited: on to the rally point
			g_omus[side] = false;
			ailog(side, "%s: off to the rally point after %d s (%d of %d men, force %d of %d)", g_oname[side], waited, g_othere[side], g_omen[side], g_onear[side], g_ohave[side]);
			g_orally[side] = g_ogo[side];
			g_gather[side] = g_ogop[side];
			g_osince[side] = now;
			mark(side, SA_M_RALLY, ST_MARK_RALLY, g_orally[side]);
			return;
		}
	}
	new next = StAi_OpNext(g_op[side], g_ohave[side], near, g_ostart[side], g_oneed[side], waited, floatround(g_gather[side]),
		g_oflank[side] ? g_ofl[side] : 0, foes_near(side, g_oat[side], 2500.0));
	if (!oldplan(side) && g_op[side] == ST_AIO_GATHER && (next == ST_AIO_GO || next == ST_AIO_SPLIT) && !StAp_Together(near, g_ohave[side], tempo(side) ? waited * 2 : waited, floatround(g_gather[side]))
		&& !(in_packs(side) && StAp_PackGoes(near, g_oneed[side], waited, floatround(g_gather[side]))))
	{
		next = ST_AIO_GATHER;   // the others are still on their way
	}
	if (!oldplan(side) && g_op[side] == ST_AIO_GO && next == ST_AIO_GO && g_acame[side] > 0)
	{
		new quiet = floatround(now - g_aprog[side]), foes = foes_near(side, g_oat[side], 2500.0);
		if (StAp_CallOff(g_acame[side], g_anow[side], foes, quiet, waited, tempo(side) ? max(g_omen[side] - g_anow[side], 0) : 0))
		{
			ailog(side, "%s: called off: %d came, %d there now against %d seen, nothing won for %d s", g_oname[side], g_acame[side], g_anow[side], foes, quiet);
			next = ST_AIO_BACK;
		}
	}
	if ((g_push[side] || assaulting(side)) && g_op[side] == ST_AIO_GO && next == ST_AIO_BACK && StAp_PushStays(floatround(now - g_aprog[side]), g_anow[side], foes_near(side, g_oat[side], 2500.0), g_acame[side]) && g_ohave[side] > 2)
	{
		next = ST_AIO_GO;
		g_osince[side] = floatmax(g_osince[side], now - 140.0);   // it gets on: those who come back go after the others
	}
	new bool:zoned = tempo(side) && g_okind[side] == ST_AIT_ZONE;
	if (zoned && g_op[side] == ST_AIO_GO && next == ST_AIO_BACK)
	{
		next = ST_AIO_NONE;          // nobody walks back: those who live hold at the front until the next target, a moment later
	}
	if (assaulting(side) && g_op[side] == ST_AIO_GO && next == ST_AIO_BACK && StAp_AssaultWalks(g_acame[side], g_ohave[side], g_ostart[side], waited))
	{
		next = ST_AIO_GO;            // his base is a walk of minutes: they are on their way
	}
	if ((g_push[side] || zoned || assaulting(side)) && g_op[side] == ST_AIO_GATHER && next == ST_AIO_NONE && (near >= (g_retake[side] ? ST_RETAKE_MEN : 3) || (assaulting(side) && g_ohave[side] >= 8)))
	{
		next = ST_AIO_GO;            // it never came together: who is there goes, the others after them
	}
	if (next != g_op[side])
	{
		op_stage(side, next);
	}
}

/// The second group's zone: 0 when no zone but the operation's can be taken by so many men.
second_pick(side, men)
{
	new zones = min(st_zone_count(), ST_MAX_ZONES), best = 0, bs = -9999;
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) == side || !st_zone_can_take(z, side) || (g_okind[side] == ST_AIT_ZONE && z == g_oid[side]))
		{
			continue;
		}
		new name[40], Float:at[3], Float:radius, Float:height, base, start;
		st_zone_info(z, name, charsmax(name), at, radius, height, base, start);
		new fails = fail_count(side, op_key(ST_AIT_ZONE, z)), bars = min(st_zone_barring(z, side), 6);
		new foes = max(g_zmem[side][z] / 10, st_zone_defenders(z)) + min(bars, 5);
		if (StAi_NeedForce(ST_AIT_ZONE, foes, fails, aggression(), 40) > men)
		{
			continue;   // too much for them
		}
		new s = StAi_TargetScore(ST_AIT_ZONE, 60 - bars * 5, steps_from_ours(side, at), foes, fails, 20, aggression());
		s += tempo(side) ? StAp_TempoWorth(false, person_near(side, at, 3000.0), false, 0) : 0;   // the free ground is its business, the enemy the attack's
		if (s > bs)
		{
			best = z;
			bs = s;
			g_2at[side] = at;
			copy(g_2name[side], charsmax(g_2name[]), name);
		}
	}
	return best;
}

/// Whether a living person of the side is near a place.
bool:person_near(side, const Float:at[3], Float:reach)
{
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_user_alive(id) && !is_user_bot(id) && st_side(id) == side)
		{
			new Float:o[3];
			pev(id, pev_origin, o);
			if (flat(at, o) <= reach)
			{
				return true;
			}
		}
	}
	return false;
}

/// The second front's building when no zone can be taken: one of the enemy's refineries or barracks away from his base, known and weakly held. Its number, 0 none.
second_raid(side, men)
{
	new most = min(st_building_max(), ST_MAX_BUILDINGS), best = 0, bs = 0;
	for (new b = 1; b <= most; b++)
	{
		new bs2, ent, kind, bool:alive, bool:ready, Float:at[3];
		if (!st_building_info(b, bs2, ent, kind, alive, ready) || !alive || !foe_lives(side, bs2) || !pev_valid(ent) || !st_side_knows_building(side, b))
		{
			continue;
		}
		if (g_okind[side] == ST_AIT_BUILDING && g_oid[side] == b)
		{
			continue;
		}
		pev(ent, pev_origin, at);
		new foes = foes_near(side, at, 2000.0);
		if (flat(at, g_oat[side]) < 4000.0 || StAi_NeedForce(ST_AIT_ZONE, foes, fail_count(side, op_key(ST_AIT_BUILDING, b)), aggression(), 40) > men)
		{
			continue;   // the attack is there already, or too much for them
		}
		new s = StAp_RaidWorth(kind == ST_BLD_REFINERY ? 2 : (kind == ST_BLD_BARRACKS ? 1 : 0), foes, steps_from_ours(side, at));
		if (s > bs)
		{
			best = b;
			bs = s;
			g_2at[side][0] = at[0];
			g_2at[side][1] = at[1];
			g_2at[side][2] = at[2];
			g_2ent[side] = ent;
			copy(g_2name[side], charsmax(g_2name[]), kind == ST_BLD_REFINERY ? "an enemy Refinery" : "an enemy Barracks");
		}
	}
	return best;
}

/// The vehicles of the second front: those nearest its target that are not in the fight for the other already (g_v2; drive_one, op_measure leave them to it).
second_cars(side)
{
	new most = min(st_vehicle_max(), ST_VEH_MAX), have = 0;
	for (new pass = 0; pass < 4; pass++)
	{
		new best = 0, Float:bd = 0.0;
		for (new h = 1; h <= most; h++)
		{
			new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax, Float:at[3];
			if (!st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax))
			{
				g_v2[h] = false;   // its number may come back as another vehicle
				continue;
			}
			if (vs != side)
			{
				continue;
			}
			if (!g_2zone[side] || !alive || !pev_valid(ent) || !(crew & 1) || g_vrep[h] || (type != ST_VEH_TANK && type != ST_VEH_APC && type != ST_VEH_BUGGY))
			{
				g_v2[h] = false;
				continue;
			}
			if (g_v2[h])
			{
				have += pass ? 0 : 1;
				continue;
			}
			pev(ent, pev_origin, at);
			if (g_op[side] == ST_AIO_GO && flat(at, g_oat[side]) < 3500.0)
			{
				continue;
			}
			new Float:d = flat(at, g_2at[side]);
			if (!best || d < bd)
			{
				best = h;
				bd = d;
			}
		}
		if (!best || have >= g_2cars[side])
		{
			return;
		}
		g_v2[best] = true;
		have++;
	}
}

/// Whether a driver's vehicle belongs to the second front.
bool:in_second(side, e)
{
	new h = pev_valid(g_rarg[e]) ? st_vehicle_of(g_rarg[e]) : 0;
	return h >= 1 && h <= ST_VEH_MAX && g_v2[h] && g_2zone[side] != 0;
}

/// The second group is done (won, lost or not needed): its men go with the operation again (role_job).
second_end(side, const why[], Float:pause)
{
	ailog(side, "second group: %s %s", g_2name[side], why);
	g_2zone[side] = 0;
	g_2ent[side] = g_2cars[side] = 0;
	second_cars(side);
	g_2next[side] = get_gametime() + pause;
	g_2van[side] = false;
}

/// The vanguard's zone: linked to the neutral zone the attack is after, not to be taken yet, and of those the one that lies most between the bases, so
/// that both sides meet at it. 0: none.
van_pick(side)
{
	new z1 = g_oid[side], best = 0, Float:bd = 0.0;
	if (g_okind[side] != ST_AIT_ZONE || st_zone_owner(z1) != 0 || St_IsFoe(side, st_zone_taker(z1)))
	{
		return 0;
	}
	new links = st_zone_links(z1), zones = min(st_zone_count(), ST_MAX_ZONES), Float:eb[3], Float:yaw, Float:bb[4], Float:r;
	st_base_info(foe_of(side), eb, yaw, bb, r);
	bd = floatmax(flat(g_oat[side], g_hpos[side]), flat(g_oat[side], eb));   // more between the bases than the attack's own, or nobody goes: he would leave the fight
	for (new z = 1; z <= zones; z++)
	{
		new name[40], Float:at[3], Float:radius, Float:height, base, start;
		if (!(links & St_ZoneBit(z)) || st_zone_owner(z) == side || st_zone_can_take(z, side) || !st_zone_info(z, name, charsmax(name), at, radius, height, base, start) || base)
		{
			continue;
		}
		new Float:d = floatmax(flat(at, g_hpos[side]), flat(at, eb));
		if (d < bd)
		{
			best = z;
			bd = d;
			g_2at[side] = at;
			copy(g_2name[side], charsmax(g_2name[]), name);
		}
	}
	return best;
}

second_job(side, Float:now)
{
	new men = 0, second = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new role = g_role[g_ul[side][i]];
		men += (role == SA_R_OP || role == SA_R_FLANK) ? 1 : 0;
		second += role == SA_R_SECOND ? 1 : 0;
	}
	new z = g_2zone[side];
	if (!z)
	{
		if (g_retake[side] || g_stormto[side] > 0.0 || (g_push[side] && g_okind[side] != ST_AIT_ZONE) || now < g_2next[side] || (g_op[side] != ST_AIO_GATHER && g_op[side] != ST_AIO_GO) || g_danger[side] >= 40)
		{
			return;
		}
		g_2next[side] = now + ((tempo(side) && st_play_seconds() < 90) ? 5.0 : 15.0);   // the first minute counts most
		new van = tempo(side) ? StAp_Vanguard(men, g_oneed[side], foes_near(side, g_oat[side], 2500.0) - st_zone_defenders(g_okind[side] == ST_AIT_ZONE ? g_oid[side] : 0)) : 0;
		z = van > 0 ? van_pick(side) : 0;
		if (z)
		{
			g_2van[side] = true;
			g_2zone[side] = z;
			g_2size[side] = van;
			g_2since[side] = now;
			g_2bars[side] = 99;
			g_2cars[side] = 0;
			field_ask(SA_F_SECOND + side - 1, g_2at[side]);
			ailog(side, "vanguard: %d of %d men go ahead to %s, which opens when %s falls", van, men, g_2name[side], g_oname[side]);
			tell(side, false, "A vanguard goes ahead to %s.", g_2name[side]);
			return;
		}
		new size = StAi_SecondSize(men, g_oneed[side], difficulty(side)), front = 0;
		if (!oldplan(side) && difficulty(side) >= 2)
		{
			front = StAp_SecondFront(men, g_oneed[side], g_phase[side], st_pool_get(side), g_vn[side] - g_vfly[side], g_danger[side]);
			size = max(size, front);
		}
		size = in_packs(side) ? StAp_PackSecond(size, men, g_oneed[side]) : size;
		if (size <= 0)
		{
			return;
		}
		g_2cars[side] = front > 0 ? StAp_SecondCars(g_vn[side] - g_vfly[side]) : 0;
		z = second_pick(side, size + g_2cars[side] * 3);
		if (!z && front > 0)
		{
			z = second_raid(side, size + g_2cars[side] * 3);
			z += z ? ST_MAX_ZONES : 0;
		}
		if (!z)
		{
			g_2cars[side] = 0;
			return;
		}
		g_2zone[side] = z;
		g_2size[side] = size;
		g_2since[side] = now;
		g_2bars[side] = 99;
		field_ask(SA_F_SECOND + side - 1, g_2at[side]);
		second_cars(side);
		ailog(side, "second group: %d of %d men and %d vehicles go to %s meanwhile (%d credits)", size, men, g_2cars[side], g_2name[side], st_pool_get(side));
		tell(side, false, "A second %s goes to %s meanwhile.", g_2cars[side] > 0 ? "front: a group with vehicles" : "group", g_2name[side]);
		return;
	}
	if (g_2cars[side] > 0)
	{
		second_cars(side);      // a lost one is replaced
	}
	if (z > ST_MAX_ZONES)
	{
		new bs, bent, kind, bool:alive, bool:ready;
		if (!st_building_info(z - ST_MAX_ZONES, bs, bent, kind, alive, ready) || !alive || bs == side || bent != g_2ent[side])
		{
			tell(side, false, "%s is down.", g_2name[side]);
			second_end(side, "is down", 5.0);
			return;
		}
		if (now - g_2since[side] > 300.0 || (!second && now - g_2since[side] > 40.0))
		{
			fail_add(side, op_key(ST_AIT_BUILDING, z - ST_MAX_ZONES));
			second_end(side, second ? "takes too long" : "has lost its men", 45.0);
		}
		return;
	}
	if (st_zone_owner(z) == side)
	{
		tell(side, false, "%s is ours.", g_2name[side]);
		second_end(side, "is won", 5.0);
		return;
	}
	if (g_okind[side] == ST_AIT_ZONE && g_oid[side] == z && g_op[side] != ST_AIO_NONE)
	{
		second_end(side, "is the attack's target now: they join it", 20.0);
		return;
	}
	if (!st_zone_can_take(z, side) && !(g_2van[side] && now - g_2since[side] < 240.0))
	{
		second_end(side, "cannot be taken any more", 10.0);
		return;
	}
	new ent, bars = st_zone_barring(z, side, 0, ent);
	if (bars < g_2bars[side] && g_2bars[side] < 99)
	{
		g_2since[side] = floatmin(g_2since[side] + 60.0, now);   // it gets on: more time
	}
	g_2bars[side] = bars;
	if (now - g_2since[side] > 300.0 || (!second && now - g_2since[side] > 40.0))
	{
		fail_add(side, op_key(ST_AIT_ZONE, z));
		second_end(side, second ? "takes too long" : "has lost its men", 45.0);
	}
}

/// How far a side's men are from a place together, each counted for 12000 at the most (who is farther comes later anyway).
Float:men_walk(side, const Float:at[3])
{
	new Float:sum = 0.0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (g_role[e] >= SA_R_BUILD || !pev_valid(e))
		{
			continue;
		}
		new Float:o[3];
		pev(e, pev_origin, o);
		sum += floatmin(flat(o, at), 12000.0);
	}
	return sum;
}

/// The rally point, the flank, and the start of the gathering.
op_begin(side)
{
	new f = SA_F_OP + side - 1, Float:from[3];
	// from the foremost thing of ours on the way: the zone (or the base) with the shortest way to it
	new Float:yaw, Float:bb[4], Float:r, best = 0;
	st_base_info(side, from, yaw, bb, r);
	best = way_steps(f, from, g_oat[side]);
	new Float:base[3];
	base = from;
	new zones = min(st_zone_count(), ST_MAX_ZONES), bool:assault = assaulting(side), Float:walk = -1.0, home[40];
	copy(home, charsmax(home), "the base");
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) == side && !(g_okind[side] == ST_AIT_ZONE && z == g_oid[side]))
		{
			new full[40], Float:at[3], Float:radius, Float:height, zb, start;
			st_zone_info(z, full, charsmax(full), at, radius, height, zb, start);
			new s = way_steps(f, at, g_oat[side]);
			if (assault)
			{
				// where most of its men are nearest, not the foremost: that one may lie at the other end of the front
				// (and not at home, where the fallen come back: the front would walk home for it)
				new Float:w = men_walk(side, at);
				if (!zb && (walk < 0.0 || w < walk))
				{
					walk = w;
					best = s;
					from = at;
				}
			}
			else if (s < best)
			{
				best = s;
				from = at;
				copy(home, charsmax(home), full);
			}
		}
	}
	g_retake[side] = retakes(side) && g_okind[side] == ST_AIT_ZONE && g_oid[side] == st_key_zone();
	// so many steps short of the target; an assault gathers on its own ground, a little before a zone of its own: two minutes further on, outside his
	// base, not one of 26 men came in five and a half minutes, because the enemy's zones lie between
	new keep = g_retake[side] ? StAp_RetakeKeep(best) : g_okind[side] == ST_AIT_ZONE ? 8 : (assaulting(side) ? max(best - 4, 22) : 11);
	if (g_fready[f])
	{
		new n = node_near(from);
		while (n && g_field[f][n] > keep)
		{
			n = field_next(f, n);
		}
		if (n)
		{
			node_at(n, from);
		}
	}
	else
	{
		new Float:d = flat(from, g_oat[side]), Float:k = d > 3200.0 ? (d - 3200.0) / d : 0.0;
		for (new i = 0; i < 3; i++)
		{
			from[i] += (g_oat[side][i] - from[i]) * k;
		}
	}
	g_orally[side][0] = from[0];
	g_orally[side][1] = from[1];
	g_orally[side][2] = from[2];
	g_oser[side]++;
	if (g_chain[side] && storms(side))
	{
		// they stand in the enemy's base: straight on to the next, nobody walks back to gather
		g_chain[side] = g_omus[side] = g_oflank[side] = false;
		g_count[side][4]++;
		op_measure(side);
		op_stage(side, ST_AIO_GO);
		mark(side, SA_M_ATTACK, ST_MARK_ATTACK, g_oat[side]);
		return;
	}
	g_chain[side] = false;
	if (tempo(side) && g_okind[side] == ST_AIT_ZONE && StAp_GoesStraight(friends_near(side, g_oat[side], 2500.0), foes_near(side, g_oat[side], 2500.0) - st_zone_defenders(g_oid[side]),
		st_zone_owner(g_oid[side]) == 0 && !St_IsFoe(side, st_zone_taker(g_oid[side]))))
	{
		g_omus[side] = g_oflank[side] = false;
		g_count[side][4]++;
		ailog(side, "%s: nobody gathers first (it is free, or enough men are there)", g_oname[side]);
		for (new i = 0; i < g_un[side]; i++)
		{
			new e = g_ul[side][i];
			if (g_role[e] == SA_R_OP || g_role[e] == SA_R_FLANK)
			{
				g_rop[e] = g_oser[side];   // all of its men, now: nobody is late for it
				g_onext[e] = 0.0;
			}
		}
		op_measure(side);
		op_stage(side, ST_AIO_GO);
		mark(side, SA_M_ATTACK, ST_MARK_ATTACK, g_oat[side]);
		return;
	}
	g_op[side] = ST_AIO_GATHER;
	g_osince[side] = get_gametime();
	g_count[side][4]++;
	// patience: the walk from the base, and some
	g_gather[side] = floatclamp(float(way_steps(SA_F_BASE + side - 1, from, base)) * 384.0 / 230.0 + 20.0, 45.0, 130.0);
	if (tempo(side))
	{
		g_gather[side] = floatclamp(float(max(best - keep, 0)) * 384.0 / 230.0 + 15.0, 20.0, 60.0);   // from the foremost of our places: that is where they come back
	}
	if (assault || g_retake[side])
	{
		g_gather[side] = 75.0;   // then who is there goes, and at twice that everybody from where he is (op_job)
	}
	g_oflank[side] = !assaulting(side) && !g_retake[side] && (fail_count(side, op_key(g_okind[side], g_oid[side])) > 0 || g_oneed[side] >= 12) && flank_point(side);
	g_omus[side] = !assault && !g_retake[side] && muster_point(side, keep);
	if (g_omus[side])
	{
		ailog(side, "%s: first together at the barracks, %.0f %.0f", g_oname[side], g_orally[side][0], g_orally[side][1]);
	}
	new w[3], bool:tanks = g_vforce[side] > 0;
	#pragma unused w
	ailog(side, "%s: gathering at %.0f %.0f %.0f (need %d, patience %.0f, flank %d)", g_oname[side], from[0], from[1], from[2], g_oneed[side], g_gather[side], g_oflank[side]);
	mark(side, SA_M_ATTACK, ST_MARK_ATTACK, g_oat[side]);
	mark(side, SA_M_RALLY, ST_MARK_RALLY, g_orally[side]);
	if (g_retake[side])
	{
		ailog(side, "%s: retake, all together from %s, %d steps away", g_oname[side], home, keep);
		tell(side, false, "Retaking %s: gather at %s.", g_oname[side], home);
		return;
	}
	tell(side, false, "Next: %s. We gather at the rally mark%s.", g_oname[side], tanks ? ", the vehicles too" : "");
}

/// Where the force musters before it walks to the rally point: a little down the way from the barracks nearest the target, where those who fell
/// come back. One by one on the long way the mutants get them. false when the rally point is near enough to it.
bool:muster_point(side, keep)
{
	new f = SA_F_OP + side - 1, bn = 0, bf = 0, most = min(st_building_max(), ST_MAX_BUILDINGS);
	if (!g_fready[f] || get_pcvar_num(g_cv_muster) < 1)
	{
		return false;
	}
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready, Float:p[3];
		if (!st_building_info(b, bs, ent, kind, alive, ready) || bs != side || !alive || !ready || kind != ST_BLD_BARRACKS || !pev_valid(ent))
		{
			continue;
		}
		pev(ent, pev_origin, p);
		new q = node_near(p), steps = q ? g_field[f][q] : -1;
		if (steps > 0 && (!bn || steps < bf))
		{
			bn = q;
			bf = steps;
		}
	}
	if (!bn || !StAi_Musters(bf, keep))
	{
		return false;
	}
	// only when most of the men on foot are there already: in match 8 those in the field walked all the way back, and after 90 s hardly one was there
	new home = 0, afoot = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		if (g_role[g_ul[side][i]] >= SA_R_BUILD || !pev_valid(g_ul[side][i]))
		{
			continue;
		}
		new Float:at[3], Float:bar[3];
		pev(g_ul[side][i], pev_origin, at);
		bar[0] = g_nx[bn];
		bar[1] = g_ny[bn];
		bar[2] = g_nz[bn];
		afoot++;
		home += flat(at, bar) < 2500.0 ? 1 : 0;
	}
	if (home * 10 < afoot * 6)
	{
		return false;
	}
	for (new i = 0; i < 4 && bn; i++)
	{
		bn = field_next(f, bn);
	}
	if (!bn)
	{
		return false;
	}
	g_ogo[side] = g_orally[side];
	g_ogop[side] = floatclamp(float(bf - 4 - keep) * 384.0 / 230.0 * 1.25 + 20.0, 45.0, 180.0);
	node_at(bn, g_orally[side]);
	return true;
}

/// Whether somebody has a shorter way to a field's goal than a place has.
bool:nearer(e, f, const Float:at[3])
{
	new Float:o[3];
	pev(e, pev_origin, o);
	new a = node_near(o), b = node_near(at);
	return g_fready[f] && a && b && g_field[f][a] >= 0 && g_field[f][b] >= 0 && g_field[f][a] < g_field[f][b];
}

/// A point from which the target can be reached from another direction: false when the ground has none.
bool:flank_point(side)
{
	new f = SA_F_OP + side - 1;
	if (!g_fready[f])
	{
		return false;
	}
	new Float:mx = g_orally[side][0] - g_oat[side][0], Float:my = g_orally[side][1] - g_oat[side][1];
	new Float:ml = floatmax(floatsqroot(mx * mx + my * my), 1.0);
	new Float:bs = 0.45, best = 0;   // the cosine between the two ways in: at least 63 degrees apart
	for (new i = 0; i < 24; i++)
	{
		new Float:a = random_float(0.0, 360.0), Float:p[3];
		p[0] = g_oat[side][0] + floatcos(a, degrees) * 2900.0;
		p[1] = g_oat[side][1] + floatsin(a, degrees) * 2900.0;
		p[2] = g_oat[side][2];
		new n = node_near(p);
		if (!n || g_field[f][n] < 5 || g_field[f][n] > 13)
		{
			continue;
		}
		new Float:x = g_nx[n] - g_oat[side][0], Float:y = g_ny[n] - g_oat[side][1];
		new Float:c = (x * mx + y * my) / (floatmax(floatsqroot(x * x + y * y), 1.0) * ml);
		if (c < bs && c > -0.6)   // not from behind: that is through the enemy's ground
		{
			bs = c;
			best = n;
		}
	}
	if (!best)
	{
		return false;
	}
	new Float:p[3];
	node_at(best, p);
	g_ofpt[side][0] = p[0];
	g_ofpt[side][1] = p[1];
	g_ofpt[side][2] = p[2];
	field_ask(SA_F_FLANK + side - 1, p);
	return true;
}

/* ---- the roles -------------------------------------------------------------------------------------------------------------------- */

/// Whether a builder does not get to its frame: it sits in a vehicle, or has stood 20 s away from it. Another one is sent, this one not again
/// for a minute.
bool:builder_hangs(e, Float:now)
{
	new Float:o[3], Float:a[3], Float:b[3];
	if (e <= g_maxplayers && st_vehicle_seat(e))
	{
		return true;
	}
	pev(e, pev_origin, o);
	pev(g_rarg[e], pev_absmin, a);
	pev(g_rarg[e], pev_absmax, b);
	new Float:dx = floatmax(floatmax(a[0] - o[0], o[0] - b[0]), 0.0), Float:dy = floatmax(floatmax(a[1] - o[1], o[1] - b[1]), 0.0);
	new Float:mx = o[0] - g_bat[e][0], Float:my = o[1] - g_bat[e][1];
	if (floatsqroot(dx * dx + dy * dy) < 160.0 || floatsqroot(mx * mx + my * my) > 120.0 || g_bsince[e] < g_rat[e] || g_bsince[e] > now)
	{
		g_bat[e][0] = o[0];
		g_bat[e][1] = o[1];
		g_bsince[e] = now;
		return false;
	}
	if (now - g_bsince[e] < 20.0)
	{
		return false;
	}
	g_bno[e] = now + 60.0;
	return true;
}

role_job(side, Float:now)
{
	new n = g_un[side], bots = 0, movable[SA_UNITS], m = 0, freeb = 0, builders = 0;
	for (new i = 0; i < n; i++)
	{
		new e = g_ul[side][i], role = g_role[e];
		new bool:bot = g_uk[side][i] == ST_UNIT_BOT;
		if (bot && st_vehicle_seat(e))
		{
			seated(side, e);
			role = g_role[e];
		}
		if (role == SA_R_BUILD)
		{
			if (!in_list(g_fre[side], g_frn[side], g_rarg[e]) || now - g_rat[e] > 150.0 || builder_hangs(e, now))
			{
				set_role(e, SA_R_FREE);
				role = SA_R_FREE;
			}
			else
			{
				builders++;
				bots += bot ? 1 : 0;
				continue;
			}
		}
		if (role == SA_R_DRIVE || role == SA_R_GUN || role == SA_R_AIR || role == SA_R_WALKER)
		{
			new veh = g_rarg[e];
			new h = pev_valid(veh) ? st_vehicle_of(veh) : 0;
			new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax;
			if (!h || !st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive || (role == SA_R_WALKER && !ai_walks(side)))
			{
				set_role(e, SA_R_FREE);
				role = SA_R_FREE;
			}
			else
			{
				bots += bot ? 1 : 0;
				continue;
			}
		}
		if (role == SA_R_TRUCK)
		{
			bots += bot ? 1 : 0;
			continue;
		}
		if (role == SA_R_SCOUT)
		{
			if (g_sc[side] == e)
			{
				bots += bot ? 1 : 0;
				continue;
			}
			set_role(e, SA_R_FREE);
			role = SA_R_FREE;
		}
		if (role == SA_R_POST && !post_of(side, g_rarg[e]))
		{
			set_role(e, SA_R_FREE);   // that post is gone, or others hold it now
			role = SA_R_FREE;
		}
		if (bot)
		{
			bots++;
			if (st_vehicle_seat(e))
			{
				// with a person, who has the say; or in an AI's vehicle, to the operation
				if ((role == SA_R_OP || role == SA_R_FLANK) && g_rop[e] != g_oser[side] && StAi_Joins(g_op[side], floatround(now - g_osince[side]), true))
				{
					g_rop[e] = g_oser[side];
				}
				continue;
			}
		}
		movable[m++] = e;
		if (role == SA_R_FREE && bot)
		{
			freeb++;
		}
	}
	// builders: the free bots nearest the frames, a Combat Engineer (who builds twice as fast) before others not 4000 units nearer
	new engineer = tsm_class_of_perk(TSM_PERK_ENGINEER);
	new want = StAi_BuilderSize(g_frn[side], oldplan(side) ? bots : n), each = oldplan(side) ? 2 : clamp(get_cvar_num("st_build_workers"), 2, 4);
	want = oldplan(side) ? want : max(want, StAi_Min((g_frn[side] - g_frwall[side]) * each + g_frwall[side], n / 3));
	want = in_packs(side) ? StAp_PackBuilders(want, n) : want;
	for (new k = 0; k < g_frn[side] && builders < want; k++)
	{
		new fr = g_fre[side][k], at_it = 0;
		if (!pev_valid(fr))
		{
			continue;
		}
		for (new i = 0; i < n; i++)
		{
			if (g_role[g_ul[side][i]] == SA_R_BUILD && g_rarg[g_ul[side][i]] == fr)
			{
				at_it++;
			}
		}
		new Float:fo[3], most = k >= g_frn[side] - g_frwall[side] ? 1 : each;   // a barricade is up in seconds: one man
		pev(fr, pev_origin, fo);
		while (at_it < most && builders < want)
		{
			new best = -1, Float:bd = 0.0, Float:bs = 0.0;
			for (new i = 0; i < m; i++)
			{
				new e = movable[i];
				if (!e || (e > g_maxplayers && oldplan(side)) || g_role[e] == SA_R_SECOND || ((g_role[e] == SA_R_OP || g_role[e] == SA_R_FLANK) && g_op[side] >= ST_AIO_SPLIT && g_rop[e] == g_oser[side]))
				{
					continue;
				}
				new Float:o[3];
				pev(e, pev_origin, o);
				new Float:d = flat(o, fo);
				if (now < g_bno[e] && g_bno[e] < now + 61.0)
				{
					continue;   // it did not get to a frame just now
				}
				if ((at_it >= 2 && d > 4000.0) || (e > g_maxplayers && d > 9000.0))
				{
					continue;   // the third and fourth only when they are near
				}
				if (d > 14000.0 && (at_it || now < g_farok[side]))
				{
					continue;   // a walk of minutes: one who comes nearer does it, or a single one now and then
				}
				new Float:score = (engineer > 0 && tsm_class_of(e) == engineer) ? d - 4000.0 : d;
				score += (in_packs(side) && g_op[side] == ST_AIO_GATHER && g_rop[e] == g_oser[side] && (g_role[e] == SA_R_OP || g_role[e] == SA_R_FLANK)) ? 3000.0 : 0.0;   // not out of a pack when another is near
				if (best < 0 || score < bs)
				{
					best = i;
					bd = d;
					bs = score;
				}
			}
			if (best < 0)
			{
				break;
			}
			if (g_role[movable[best]] == SA_R_FREE)
			{
				freeb--;
			}
			set_role(movable[best], SA_R_BUILD, fr);
			if (bd > 14000.0)
			{
				g_farok[side] = now + 60.0;
				g_rat[movable[best]] = now + 120.0;   // time for the walk
			}
			movable[best] = 0;
			at_it++;
			builders++;
		}
	}
	// the jobs before the fight: guards, zone holders, escorts
	posts_job(side, movable, m, now);
	// the free ones, the reserve, the operation. Nobody is left to his own ideas: whoever has no job fights with the others
	new rich = StAi_Rich(st_pool_get(side)), wfree = oldplan(side) ? StAi_FreeSize(bots, StAi_Rich(st_pool_get(side))) : 0, left = 0, res = 0;
	freeb = 0;
	for (new i = 0; i < m; i++)
	{
		freeb += (movable[i] && movable[i] <= g_maxplayers && g_role[movable[i]] == SA_R_FREE) ? 1 : 0;
	}
	for (new i = 0; i < m; i++)
	{
		if (movable[i])
		{
			left++;
			res += g_role[movable[i]] == SA_R_RES ? 1 : 0;
		}
	}
	new wres = StAi_ReserveSize(max(left - wfree, 0), g_danger[side], StAi_Push(aggression(), rich));
	if (storms(side))
	{
		wfree = 0;                       // everybody goes, a small guard stays
		wres = StAi_Min(wres, 3);
	}
	new bool:open = g_op[side] <= ST_AIO_GATHER;
	new running = floatround(now - g_osince[side]);
	new late = 0, bool:go = !in_groups(side) || g_op[side] != ST_AIO_GO || StAp_LateGo(g_late[side], floatround(now - g_lateat[side]), tempo(side) ? ST_TEMPO_WAIT : 25);
	new flank = 0, wflank = g_oflank[side] ? (left - wfree - wres) / 3 : 0;
	for (new i = 0; i < m; i++)
	{
		flank += movable[i] && g_role[movable[i]] == SA_R_FLANK ? 1 : 0;
	}
	for (new i = 0; i < m; i++)
	{
		new e = movable[i];
		if (!e)
		{
			continue;
		}
		new role = g_role[e];
		new bool:bot = e <= g_maxplayers;
		if (role == SA_R_FREE && (!bot || freeb > wfree))
		{
			// one too many free: to the reserve or the operation
			if (bot)
			{
				freeb--;
			}
			if (res < wres)
			{
				set_role(e, SA_R_RES);
				res++;
			}
			else
			{
				set_role(e, SA_R_OP);
			}
		}
		else if (role == SA_R_RES && res > wres + 2)
		{
			set_role(e, SA_R_OP);
			res--;
		}
		else if ((role == SA_R_OP || role == SA_R_FLANK) && res < wres && (open || g_rop[e] != g_oser[side]))
		{
			set_role(e, SA_R_RES);
			res++;
		}
		else if ((role == SA_R_OP || role == SA_R_FLANK) && bot && freeb < wfree && open)
		{
			set_role(e, SA_R_FREE);
			freeb++;
		}
		role = g_role[e];
		if (g_op[side] == ST_AIO_GATHER && (role == SA_R_OP || role == SA_R_FLANK))
		{
			g_rop[e] = g_oser[side];
			if (role == SA_R_OP && flank < wflank)
			{
				set_role(e, SA_R_FLANK);
				g_rop[e] = g_oser[side];
				flank++;
			}
			else if (role == SA_R_FLANK && !g_oflank[side])
			{
				set_role(e, SA_R_OP);
				g_rop[e] = g_oser[side];
			}
		}
		else if (role == SA_R_OP && g_rop[e] != g_oser[side] && !go && StAi_Joins(g_op[side], running, false))
		{
			late++;                    // he waits for two more like him
		}
		else if (role == SA_R_OP && g_rop[e] != g_oser[side] && StAi_Joins(g_op[side], running, false))
		{
			g_rop[e] = g_oser[side];   // back from the dead: after the others
			g_onext[e] = 0.0;
			g_joined[side]++;
		}
	}
	g_lateat[side] = late ? (g_late[side] ? g_lateat[side] : now) : 0.0;
	g_late[side] = late;
	second_roles(side, movable, m);
	// the crews join too
	if (StAi_Joins(g_op[side], running, true))
	{
		for (new i = 0; i < n; i++)
		{
			new e = g_ul[side][i];
			if ((g_role[e] == SA_R_WALKER || (g_role[e] == SA_R_DRIVE && !in_second(side, e))) && g_rop[e] != g_oser[side])
			{
				g_rop[e] = g_oser[side];
				g_joined[side] += g_op[side] == ST_AIO_GO ? 1 : 0;
			}
		}
	}
	ride_job(side, now);
}

/* ---- the scout (st_ai_scout) ------------------------------------------------------------------------------------------------------ */

/// The health of its scout, or of his buggy, per cent; -1 when he is dead, taken up by somebody or something else, or out of his buggy.
scout_health(side, Float:at[3])
{
	new e = g_sc[side], veh = g_scveh[side];
	if (!in_list(g_ul[side], g_un[side], e) || !pev_valid(e) || taken_up(e))
	{
		return -1;
	}
	if (veh)
	{
		new h = pev_valid(veh) ? st_vehicle_of(veh) : 0, ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax, bool:human;
		if (!h || !st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive || ent != veh || g_vrep[h] || driver_of(side, veh, human) != e || human)
		{
			return -1;
		}
		pev(veh, pev_origin, at);
		return hpmax > 0.0 ? floatround(hp * 100.0 / hpmax) : 100;
	}
	if (g_role[e] != SA_R_SCOUT)
	{
		return -1;
	}
	new Float:hp, Float:most;
	pev(e, pev_origin, at);
	pev(e, pev_health, hp);
	pev(e, pev_max_health, most);
	return floatround(hp * 100.0 / floatmax(most, 100.0));
}

/// An AI's buggy that has nothing to do just now: its driver, 0 none.
scout_buggy(side, Float:now, &veh, Float:at[3])
{
	for (new h = 1; h <= min(st_vehicle_max(), ST_VEH_MAX); h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax, bool:human;
		if (!st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive || vs != side || type != ST_VEH_BUGGY || !pev_valid(ent) || g_vrep[h] || now < g_vaside[h] || hp < hpmax * 0.7)
		{
			continue;
		}
		new e = driver_of(side, ent, human);
		if (!e || human || g_role[e] != SA_R_DRIVE || taken_up(e) || in_second(side, e) || (g_op[side] >= ST_AIO_SPLIT && g_rop[e] == g_oser[side]))
		{
			continue;
		}
		veh = ent;
		pev(ent, pev_origin, at);
		return e;
	}
	return 0;
}

/// One man of the side for the trip: not in a fight, on no post, in no vehicle; a bot before a soldier, who costs a squad's place.
scout_man(side, const Float:at[3])
{
	new best = 0, Float:bd = 0.0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i], role = g_role[e];
		new bool:bot = g_uk[side][i] == ST_UNIT_BOT;
		if (role >= SA_R_BUILD || (role == SA_R_FLANK) || (role == SA_R_OP && g_op[side] >= ST_AIO_SPLIT && g_rop[e] == g_oser[side]) || !pev_valid(e) || taken_up(e) || (bot && st_vehicle_seat(e)))
		{
			continue;
		}
		new Float:o[3];
		pev(e, pev_origin, o);
		new Float:d = flat(o, at) + (bot ? 0.0 : 2500.0);
		if (d < 9000.0 && (!best || d < bd))
		{
			best = e;
			bd = d;
		}
	}
	return best;
}

/// Its scout: how the trip stands, or whether one goes. What he sees his side sees by its own rules (fog, haze, distance): nothing is told to it here.
scout_job(side, Float:now)
{
	new bool:off = !get_pcvar_num(g_cv_scout) || oldplan(side), e = g_sc[side], Float:at[3];
	if (e)
	{
		new left = scout_health(side, at), secs = floatround(now - g_scat[side]), how = ST_SO_GONE;
		if (left >= 0 && !off)
		{
			how = StAp_ScoutStep(secs, st_duty_looked(side, g_scplace[side]), foes_near(side, at, 1200.0), g_schp[side] - left, g_scveh[side] != 0);
		}
		if (how == ST_SO_ON)
		{
			return;
		}
		ailog(side, "scout %d at %.0f %.0f: %s after %d s (%d enemies seen there)", e, g_scpos[side][0], g_scpos[side][1],
			how == ST_SO_SEEN ? "the place is seen" : (how == ST_SO_BACK ? "turns back" : (how == ST_SO_LATE ? "does not get there" : "is gone")), secs, foes_near(side, g_scpos[side], 1500.0));
		g_scn[side][how]++;
		g_scskip[side] = how == ST_SO_SEEN ? 0 : g_scplace[side];
		g_scnext[side] = now + float(StAp_ScoutPause(how));
		if (g_role[e] == SA_R_SCOUT)
		{
			set_role(e, SA_R_FREE);
		}
		g_onext[e] = 0.0;
		g_sc[side] = g_scveh[side] = g_scplace[side] = 0;
		return;
	}
	if (off || (now < g_scnext[side] && g_scnext[side] < now + 200.0))
	{
		return;
	}
	g_scnext[side] = now + 10.0;
	if (!StAp_ScoutWanted(g_un[side], g_danger[side], storms(side)))
	{
		return;
	}
	new veh, age, driver = scout_buggy(side, now, veh, at);
	if (!driver)
	{
		at = g_hpos[side];
		new name[4], Float:radius, Float:height, base, start;
		if (g_front[side])
		{
			st_zone_info(g_front[side], name, charsmax(name), at, radius, height, base, start);
		}
	}
	new Float:to[3], place = st_duty_unseen(side, at, driver ? 16000 : 9000, g_scskip[side], to, age);
	g_scskip[side] = 0;
	if (!place || age < ST_SCOUT_AGE)
	{
		return;
	}
	if (foes_near(side, to, 1500.0) > 0)
	{
		g_scskip[side] = place;   // it sees enemies there already: another place next time
		return;
	}
	e = driver ? driver : scout_man(side, to);
	if (!e)
	{
		return;
	}
	g_sc[side] = e;
	g_scveh[side] = driver ? veh : 0;
	g_scplace[side] = place;
	g_scpos[side] = to;
	g_scat[side] = now;
	if (!driver)
	{
		set_role(e, SA_R_SCOUT);
	}
	g_onext[e] = 0.0;
	g_schp[side] = max(scout_health(side, at), 1);
	g_scn[side][0]++;
	ailog(side, "%s %d goes to look at %.0f %.0f, unseen for %d s (trip %d)", driver ? "a buggy, driver" : (e <= g_maxplayers ? "bot" : "soldier"), e, to[0], to[1], age, g_scn[side][0]);
}

/* ---- the posts: jobs that are filled before anybody goes to fight ---------------------------------------------------------------- */

/// A post's place in the list + 1, 0 when it is none any more.
post_of(side, key)
{
	for (new i = 0; i < g_pn[side]; i++)
	{
		if (g_pkey[side][i] == key)
		{
			return g_pwant[side][i] > 0 ? i + 1 : 0;
		}
	}
	return 0;
}

post_add(side, key, kind, const Float:at[3], foes, lost, bool:front)
{
	new i = g_pn[side], want = StAp_PostWant(kind, g_phase[side], foes, lost, front);
	if (i >= SA_POSTS || want < 1)
	{
		return;
	}
	g_pn[side]++;
	g_pkey[side][i] = key;
	g_pkind[side][i] = kind;
	g_pwant[side][i] = want;
	g_phave[side][i] = 0;
	g_prank[side][i] = StAp_PostRank(kind, foes, lost, front);
	g_ppt[side][i][0] = at[0];
	g_ppt[side][i][1] = at[1];
	g_ppt[side][i][2] = at[2];
}

/// Whether those who come late to an attack follow it together.
bool:in_groups(side)
{
	return !oldplan(side) && get_pcvar_num(g_cv_groups) > 0;
}

/// Whether the side's AI keeps the fight going (st_ai_tempo).
bool:tempo(side)
{
	return !oldplan(side) && get_pcvar_num(g_cv_tempo) > 0;
}

/// Where the one of its own people is who needs help now; false: nobody.
bool:cry_at(side, Float:now, Float:at[3])
{
	new e = g_cry[side];
	if (!e || now >= g_cryend[side] || !pev_valid(e) || pev(e, pev_deadflag) != DEAD_NO)
	{
		return false;
	}
	pev(e, pev_origin, at);
	return true;
}

/// The person of its side who has it worst comes before all the others (st_ai_tempo): true while one needs help.
bool:cry_person(side, Float:now)
{
	new best = 0, worst = 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_alive(id) || is_user_bot(id) || st_side(id) != side)
		{
			continue;
		}
		new Float:o[3];
		pev(id, pev_origin, o);
		new more = StAp_PersonNeeds(foes_near(side, o, 1500.0), friends_near(side, o, 1000.0));
		if (more > worst)
		{
			best = id;
			worst = more;
		}
	}
	if (!best)
	{
		return false;
	}
	if (g_cry[side] != best || now >= g_cryend[side])
	{
		g_cries[side]++;
		ailog(side, "person %d is under fire and short of %d: those free and near go there (time %d)", best, worst, g_cries[side]);
	}
	g_cry[side] = best;
	g_crymore[side] = worst;
	g_cryend[side] = now + 8.0;
	return true;
}

/// A few of its own people in turn (its AI men on foot, then the persons): has one more enemies about him, of those the side sees, than friends? The one who
/// has it worst is remembered for some seconds, and posts_job sends those who are free and near. Those at the target of an attack are the attack's.
cry_look(side, Float:now)
{
	if (oldplan(side) || get_pcvar_num(g_cv_help) < 1 || g_fn[side] < 1)
	{
		return;
	}
	if (tempo(side) && cry_person(side, now))
	{
		return;
	}
	new most = g_un[side] + g_maxplayers;
	for (new k = 0, looked = 0; k < most && looked < SA_CRYLOOK; k++)
	{
		new i = g_crynext[side]++;
		if (g_crynext[side] >= most)
		{
			g_crynext[side] = 0;
		}
		if (i >= most)
		{
			continue;
		}
		new e = i < g_un[side] ? g_ul[side][i] : i - g_un[side] + 1;
		if (i >= g_un[side] && (!is_user_alive(e) || is_user_bot(e) || st_side(e) != side || st_vehicle_seat(e)))
		{
			continue;
		}
		if (i < g_un[side] && (g_role[e] == SA_R_DRIVE || g_role[e] == SA_R_GUN || g_role[e] == SA_R_AIR || g_role[e] == SA_R_TRUCK || !pev_valid(e) || pev(e, pev_deadflag) != DEAD_NO))
		{
			continue;
		}
		looked++;
		new Float:o[3];
		pev(e, pev_origin, o);
		new foes = foes_near(side, o, 1200.0), more = 0;
		if (foes >= 2 && !(g_op[side] == ST_AIO_GO && flat(o, g_oat[side]) < 2000.0) && !(g_tfoes[side] >= 2 && flat(o, g_tat[side]) < 1500.0))
		{
			more = StAp_NeedsHelp(foes, friends_near(side, o, 1000.0));
		}
		if (more > 0 && (e == g_cry[side] || now >= g_cryend[side] || more > g_crymore[side]))
		{
			if (now >= g_cryend[side])
			{
				g_cries[side]++;
				ailog(side, "%s %d has %d enemies more about him than friends: those free and near go there (time %d)", e <= g_maxplayers ? "player" : "soldier", e, more, g_cries[side]);
			}
			g_cry[side] = e;
			g_crymore[side] = more;
			g_cryend[side] = now + 8.0;
		}
	}
}

/// The side's people on foot near a place, persons too.
friends_near(side, const Float:at[3], Float:reach)
{
	new n = 0, Float:o[3];
	for (new i = 0; i < g_un[side]; i++)
	{
		if (pev_valid(g_ul[side][i]) && pev(g_ul[side][i], pev_deadflag) == DEAD_NO)
		{
			pev(g_ul[side][i], pev_origin, o);
			n += flat(at, o) <= reach ? 1 : 0;
		}
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_user_alive(id) && !is_user_bot(id) && st_side(id) == side)
		{
			pev(id, pev_origin, o);
			n += flat(at, o) <= reach ? 1 : 0;
		}
	}
	return n;
}

/// What has to be held now: the zones, the buildings far from home, the supply trucks after one was lost. Keys: a building's or truck's entity, SA_K_ZONE + a zone.
posts_list(side, Float:now)
{
	g_pn[side] = 0;
	if (oldplan(side))
	{
		return;
	}
	if (g_tfoes[side] >= 2)
	{
		post_add(side, SA_K_HELP, ST_AJ_HELP, g_tat[side], g_tfoes[side], 0, false);
	}
	new Float:mate[3];
	if (cry_at(side, now, mate))
	{
		post_add(side, SA_K_MATES, ST_AJ_MATES, mate, g_crymore[side], 0, false);
	}
	new Float:at[3], trucks[8], n = g_supon[side] ? st_supply_trucks(side, trucks, sizeof trucks) : 0;
	if (g_nguard[side])
	{
		new Float:rich, zone, base, nn[8];
		if (st_node_info(g_nguard[side], at, rich, zone, base, nn, charsmax(nn)) && st_node_owner(g_nguard[side]) == 0 && lost_here(side, at, now) == 1)
		{
			post_add(side, SA_K_SITE + g_nguard[side], ST_AJ_GUARD, at, 0, 0, false);
		}
		else
		{
			g_nguard[side] = 0;
		}
	}
	new lost = (g_trucklost[side] > 0 && now >= g_trucklostat[side] && now - g_trucklostat[side] < 420.0) ? 1 : 0;
	for (new i = 0; i < n; i++)
	{
		new load, cap, driver, from, to;
		if (pev_valid(trucks[i]) && st_supply_truck(trucks[i], load, cap, driver, from, to) && driver && to >= 0)
		{
			pev(trucks[i], pev_origin, at);
			post_add(side, trucks[i], ST_AJ_ESCORT, at, 0, lost, false);
		}
	}
	walker_posts(side);
	new most = min(st_building_max(), ST_MAX_BUILDINGS), bool:plants = get_pcvar_num(g_cv_posts) > 0;
	for (new b = 1; b <= most; b++)
	{
		if (plants && g_bown[b] == side && g_bokind[b] == ST_BLD_REFINERY && pev_valid(g_boent[b]) && flat(g_bopos[b], g_hpos[side]) >= SA_HOME)
		{
			new foes = foes_near(side, g_bopos[b], SA_THREAT), gone = min(lost_here(side, g_bopos[b], now), 2);
			if (foes > 0 || gone > 0 || !zone_guards(side, g_bopos[b]))
			{
				post_add(side, g_boent[b], ST_AJ_PLANT, g_bopos[b], foes, gone, false);
			}
			continue;
		}
		if (g_bown[b] != side || !pev_valid(g_boent[b]) || (g_bokind[b] != ST_BLD_BARRACKS && g_bokind[b] != ST_BLD_SUPPLYDEPOT && g_bokind[b] != ST_BLD_FACTORY) || flat(g_bopos[b], g_hpos[side]) < SA_HOME)
		{
			continue;
		}
		post_add(side, g_boent[b], ST_AJ_GUARD, g_bopos[b], foes_near(side, g_bopos[b], SA_THREAT), min(lost_here(side, g_bopos[b], now), 2), false);
	}
	for (new z = 1; z <= min(st_zone_count(), ST_MAX_ZONES); z++)
	{
		new name[4], Float:radius, Float:height, base, start;
		if (st_zone_owner(z) == side && st_zone_info(z, name, charsmax(name), at, radius, height, base, start) && flat(at, g_hpos[side]) > 2500.0)
		{
			if (St_IsFoe(side, st_zone_taker(z)) && flat(at, g_tat[side]) > 600.0)
			{
				post_add(side, SA_K_HELP + z, ST_AJ_HELP, at, g_zmem[side][z] / 10, 0, true);
			}
			post_add(side, SA_K_ZONE + z, ST_AJ_ZONE, at, g_zmem[side][z] / 10, 0, z == g_front[side] || z == g_front2[side]);
		}
	}
}

/// Whether a place lies in a zone the side holds, so that the zone's own guard is about.
bool:zone_guards(side, const Float:at[3])
{
	for (new z = 1; z <= min(st_zone_count(), ST_MAX_ZONES); z++)
	{
		new name[4], Float:o[3], Float:radius, Float:height, base, start;
		if (st_zone_owner(z) == side && st_zone_info(z, name, charsmax(name), o, radius, height, base, start) && flat(at, o) < radius + 500.0)
		{
			return true;
		}
	}
	return false;
}

/* ---- where the men of a post stand (st_ai_posts) ----------------------------------------------------------------------------------------- */

/// A post's spots, their place in the side's list, -1 none known.
spots_of(side, key)
{
	for (new k = 0; k < SA_SKEEP; k++)
	{
		if (g_sk[side][k] == key && key)
		{
			return k;
		}
	}
	return -1;
}

/// The way the enemy comes to a place: along the net from there toward his base, some 1500 units on, in degrees.
Float:comes_from(side, const Float:at[3])
{
	new foe = near_foe(side, at), f = SA_F_BASE + foe - 1, start = node_near(at), n = start, Float:to[3];
	for (new i = 0; i < 4 && n && g_fready[f]; i++)
	{
		new m = field_next(f, n);
		if (!m)
		{
			break;
		}
		n = m;
	}
	if (n && n != start)
	{
		return floatatan2(g_ny[n] - at[1], g_nx[n] - at[0], degrees);
	}
	new Float:yaw, Float:bb[4], Float:r;
	st_base_info(foe, to, yaw, bb, r);
	return floatatan2(to[1] - at[1], to[0] - at[0], degrees);
}

/// Looks for good spots for one manned post at a time, three tries every 0.4 seconds; those of a post are kept for five minutes.
spots_job(side, Float:now)
{
	if (oldplan(side) || get_pcvar_num(g_cv_posts) < 1)
	{
		return;
	}
	if (!g_sj[side])
	{
		for (new i = 0; i < g_pn[side] && !g_sj[side]; i++)
		{
			new kind = g_pkind[side][i];
			if (g_phave[side][i] < 1 || (kind != ST_AJ_GUARD && kind != ST_AJ_ZONE && kind != ST_AJ_PLANT))
			{
				continue;
			}
			new k = spots_of(side, g_pkey[side][i]);
			if (k >= 0 && now >= g_skt[side][k] && now - g_skt[side][k] < 300.0)
			{
				continue;
			}
			for (new j = 0; k < 0 && j < SA_SKEEP; j++)
			{
				if (!g_sk[side][j])
				{
					k = j;
				}
			}
			for (new j = 0; k < 0 && j < SA_SKEEP; j++)
			{
				if (!post_of(side, g_sk[side][j]))
				{
					k = j;   // a post that is none any more
				}
			}
			if (k < 0)
			{
				return;
			}
			if (g_sk[side][k] != g_pkey[side][i])
			{
				g_sk[side][k] = g_pkey[side][i];
				g_skn[side][k] = 0;
			}
			g_skt[side][k] = now;
			g_sj[side] = k + 1;
			g_sji[side] = 0;
			for (new n = 0; n < 3; n++)
			{
				g_sjat[side][n] = g_ppt[side][i][n];
			}
			arrayset(g_sjs[side], -1, SA_SMEN);
			g_skyaw[side][k] = comes_from(side, g_sjat[side]);
		}
		return;
	}
	new k = g_sj[side] - 1;
	for (new i = 0; i < 3; i++)
	{
		spot_try(side, g_sji[side]++, g_skyaw[side][k]);
	}
	if (g_sji[side] < SA_STRY)
	{
		return;
	}
	g_sj[side] = 0;
	g_skn[side][k] = 0;
	for (new i = 0; i < SA_SMEN; i++)
	{
		if (g_sjs[side][i] > 0)
		{
			new to = (side * SA_SKEEP + k) * SA_SMEN + g_skn[side][k]++, from = side * SA_SMEN + i;
			for (new n = 0; n < 3; n++)
			{
				g_skp[to][n] = g_sjp[from][n];
			}
		}
	}
}

/// One spot by the post under search, at most eight short looks: kept when it is among the best four, two never within 110 units.
spot_try(side, i, Float:yaw)
{
	static const Float:turns[] = { 0.0, 35.0, -35.0, 70.0, -70.0, 105.0, -105.0, 180.0 };
	new Float:turn = turns[i % sizeof turns], Float:out = 190.0 + float(i / sizeof turns) * 150.0, Float:p[3], Float:end[3], Float:frac, Float:up[3];
	p[0] = g_sjat[side][0] + floatcos(yaw + turn, degrees) * out;
	p[1] = g_sjat[side][1] + floatsin(yaw + turn, degrees) * out;
	p[2] = g_sjat[side][2] + 90.0;
	end = p;
	end[2] -= 350.0;
	engfunc(EngFunc_TraceLine, p, end, IGNORE_MONSTERS, 0, 0);
	get_tr2(0, TR_flFraction, frac);
	get_tr2(0, TR_vecPlaneNormal, up);
	if (get_tr2(0, TR_StartSolid) || frac >= 1.0 || up[2] < 0.8)
	{
		return;
	}
	new Float:spot[3];
	get_tr2(0, TR_vecEndPos, spot);
	if (floatabs(spot[2] - g_sjat[side][2]) > 200.0)
	{
		return;
	}
	p = spot;
	p[2] += 46.0;
	engfunc(EngFunc_TraceHull, p, p, 0, 1, 0, 0);
	if ((get_tr2(0, TR_StartSolid) || get_tr2(0, TR_AllSolid)) && !walks_off(get_tr2(0, TR_pHit)))
	{
		return;
	}
	p[2] = spot[2] + 64.0;
	new free = floatround(look_free(p, yaw, 1000.0, false)), sides = 0;
	if (free < 400)
	{
		return;
	}
	for (new l = 0; l < g_ln[side]; l++)
	{
		if (!StAi_WayOpen(g_lane[side][l][0], g_lane[side][l][1], g_lane[side][l][2], g_lane[side][l][3], floatround(spot[0]), floatround(spot[1]), 16, 90))
		{
			return;   // its vehicles drive there
		}
	}
	p[2] = spot[2] + 20.0;
	new bool:low = look_free(p, yaw, 90.0, true) < 89.0;
	p[2] = spot[2] + 40.0;
	sides += look_free(p, yaw + 90.0, 70.0, true) < 69.0 ? 1 : 0;
	sides += look_free(p, yaw - 90.0, 70.0, true) < 69.0 ? 1 : 0;
	new s = StAp_GuardSpot(low, sides, free, floatround(floatabs(turn))), worst = 0;
	for (new n = 0; n < SA_SMEN; n++)
	{
		new q = side * SA_SMEN + n;
		if (g_sjs[side][n] > 0 && flat(g_sjp[q], spot) < 110.0)
		{
			if (s <= g_sjs[side][n])
			{
				return;
			}
			worst = n;
			break;
		}
		if (g_sjs[side][n] < g_sjs[side][worst])
		{
			worst = n;
		}
	}
	if (s <= g_sjs[side][worst])
	{
		return;
	}
	g_sjs[side][worst] = s;
	worst += side * SA_SMEN;
	g_sjp[worst][0] = spot[0];
	g_sjp[worst][1] = spot[1];
	g_sjp[worst][2] = spot[2] + 36.0;
}

/// How far it is free from a point in a direction, at most so far. things: what stands about counts too (sandbags, a wreck), but nobody who can walk away.
Float:look_free(const Float:from[3], Float:yaw, Float:most, bool:things)
{
	new Float:end[3], Float:frac;
	end[0] = from[0] + floatcos(yaw, degrees) * most;
	end[1] = from[1] + floatsin(yaw, degrees) * most;
	end[2] = from[2];
	engfunc(EngFunc_TraceLine, from, end, things ? DONT_IGNORE_MONSTERS : IGNORE_MONSTERS, 0, 0);
	get_tr2(0, TR_flFraction, frac);
	return things && walks_off(get_tr2(0, TR_pHit)) ? most : frac * most;
}

/// A man, a soldier, a mutant or a vehicle: nothing to count on as cover or as a wall.
bool:walks_off(hit)
{
	return hit > 0 && (hit <= g_maxplayers || (pev_valid(hit) && ((pev(hit, pev_flags) & FL_MONSTER) || st_vehicle_of(hit))));
}

/// A man of a post: where he stands. false: no spot for him, the others have them.
bool:guard_spot(side, e, key, Float:at[3])
{
	new k = get_pcvar_num(g_cv_posts) > 0 ? spots_of(side, key) : -1, no = 0;
	if (k < 0 || !g_skn[side][k])
	{
		return false;
	}
	for (new i = 0; i < g_un[side]; i++)
	{
		new o = g_ul[side][i];
		no += (o < e && g_role[o] == SA_R_POST && g_rarg[o] == key) ? 1 : 0;
	}
	if (no >= g_skn[side][k])
	{
		return false;
	}
	new q = (side * SA_SKEEP + k) * SA_SMEN + no;
	at[0] = g_skp[q][0];
	at[1] = g_skp[q][1];
	at[2] = g_skp[q][2];
	return true;
}

/// A soldier who stands on his post with nobody to shoot at turns to where the enemy comes from, 40 degrees at each of his side's order rounds. (A bot's
/// look is rcbot's.)
guard_turns(side, e, key, const Float:at[3], const Float:o[3])
{
	new k = spots_of(side, key), Float:v[3], Float:a[3];
	pev(e, pev_velocity, v);
	if (k < 0 || flat(o, at) > 110.0 || v[0] * v[0] + v[1] * v[1] > 25.0 || foes_near(side, o, 1500.0) > 0)
	{
		return;
	}
	pev(e, pev_angles, a);
	new Float:d = g_skyaw[side][k] - a[1];
	while (d > 180.0)
	{
		d -= 360.0;
	}
	while (d < -180.0)
	{
		d += 360.0;
	}
	if (floatabs(d) < 12.0)
	{
		return;
	}
	a[1] += floatclamp(d, -40.0, 40.0);
	set_pev(e, pev_ideal_yaw, a[1]);
	set_pev(e, pev_angles, a);
}

/// Fills the posts, the most urgent first, with the nearest men who have no job in an attack that runs. A soldier rather than a bot on a guard: it holds a
/// place well and does little else; the escort is for bots.
posts_job(side, movable[], m, Float:now)
{
	posts_list(side, now);
	new afoot = 0, on = 0;
	for (new i = 0; i < m; i++)
	{
		new e = movable[i];
		if (!e)
		{
			continue;
		}
		afoot++;
		if (g_role[e] != SA_R_POST)
		{
			continue;
		}
		new p = post_of(side, g_rarg[e]);
		if (!p || g_phave[side][p - 1] >= g_pwant[side][p - 1])
		{
			set_role(e, SA_R_FREE);
			continue;
		}
		g_phave[side][p - 1]++;
		on++;
	}
	new room = StAp_PostRoom(afoot, StAp_StanceShare(StAp_AttackShare(g_phase[side], g_danger[side]), g_stance[side]), StAp_Min((afoot) / 6, 4));
	if (storms(side))
	{
		room = StAp_Min(room, (afoot) / 10);
	}
	if (g_cry[side] && now < g_cryend[side] && g_cry[side] <= g_maxplayers && !is_user_bot(g_cry[side]) && tempo(side))
	{
		room = StAp_Max(room, StAp_Min(4, (afoot) / 4));   // a person under fire: there is always somebody for him
	}
	// more on posts than the phase leaves: from the least urgent up
	while (on > room)
	{
		new low = -1;
		for (new i = 0; i < g_pn[side]; i++)
		{
			if (g_phave[side][i] > 0 && (low < 0 || g_prank[side][i] < g_prank[side][low]))
			{
				low = i;
			}
		}
		if (low < 0)
		{
			break;
		}
		for (new i = 0; i < m; i++)
		{
			if (movable[i] && g_role[movable[i]] == SA_R_POST && g_rarg[movable[i]] == g_pkey[side][low])
			{
				set_role(movable[i], SA_R_FREE);
				break;
			}
		}
		g_phave[side][low]--;
		on--;
	}
	new bool:tried[SA_POSTS];
	while (on < room)
	{
		new top = -1;
		for (new i = 0; i < g_pn[side]; i++)
		{
			if (!tried[i] && g_phave[side][i] < g_pwant[side][i] && (top < 0 || g_prank[side][i] > g_prank[side][top]))
			{
				top = i;
			}
		}
		if (top < 0)
		{
			break;
		}
		new best = -1, Float:bd = 0.0;
		for (new i = 0; i < m; i++)
		{
			new e = movable[i];
			if (!e || g_role[e] == SA_R_POST || g_role[e] == SA_R_SECOND || ((g_role[e] == SA_R_OP || g_role[e] == SA_R_FLANK) && g_op[side] >= ST_AIO_SPLIT && g_rop[e] == g_oser[side]))
			{
				continue;
			}
			new Float:o[3], Float:at[3];
			pev(e, pev_origin, o);
			at = g_ppt[side][top];
			new Float:d = flat(o, at);
			if (g_pkind[side][top] == ST_AJ_MATES)
			{
				if (d > SA_CRYREACH || e == g_cry[side])
				{
					continue;          // too far to be there in time
				}
			}
			else if ((e > g_maxplayers) == (g_pkind[side][top] == ST_AJ_ESCORT))
			{
				d += 3000.0;
			}
			if (best < 0 || d < bd)
			{
				best = i;
				bd = d;
			}
		}
		if (best < 0 || bd > 16000.0)
		{
			tried[top] = true;
			continue;
		}
		set_role(movable[best], SA_R_POST, g_pkey[side][top]);
		g_phave[side][top]++;
		on++;
	}
	// those on posts are out of what is shared out next
	for (new i = 0; i < m; i++)
	{
		if (movable[i] && g_role[movable[i]] == SA_R_POST)
		{
			movable[i] = 0;
		}
	}
}

/// A bot in a vehicle no person is in: the gun comes first, whichever seat it got; the others are the operation's men and ride to it.
seated(side, e)
{
	new seat, veh = st_vehicle_seat(e, seat), bool:human;
	if (!veh || seat == 1 || g_role[e] == SA_R_TRUCK || g_role[e] == SA_R_AIR)
	{
		return;
	}
	driver_of(side, veh, human);
	if (human)
	{
		return;
	}
	if (seat > 2 && !(pev(veh, pev_iuser2) & 2) && st_vehicle_board(e, veh, 2))
	{
		seat = 2;
	}
	if (seat == 2 || pev(veh, pev_iuser1) != ST_VEH_APC)
	{
		if (g_role[e] != SA_R_GUN || g_rarg[e] != veh)
		{
			set_role(e, SA_R_GUN, veh);
		}
		return;
	}
	if (g_role[e] != SA_R_OP && g_role[e] != SA_R_FLANK)
	{
		set_role(e, SA_R_OP);
		g_rop[e] = 0;
	}
}

/// Men of the operation at an APC that is still at the base ride with it: faster, and the mutants on the way do not get them.
ride_job(side, Float:now)
{
	if (!StAi_Joins(g_op[side], floatround(now - g_osince[side]), true))
	{
		return;
	}
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (g_role[e] != SA_R_DRIVE || !pev_valid(g_rarg[e]) || pev(g_rarg[e], pev_iuser1) != ST_VEH_APC)
		{
			continue;
		}
		new veh = g_rarg[e], h = st_vehicle_of(veh), Float:at[3], bool:human;
		pev(veh, pev_origin, at);
		if (!h || g_vrep[h] || flat(at, g_hpos[side]) > SA_HOME || flat(at, g_oat[side]) < 6000.0 || driver_of(side, veh, human) != e || human)
		{
			continue;
		}
		new taken = 0, crew = pev(veh, pev_iuser2);
		for (new s = 2; s < 8; s++)
		{
			taken += (crew >> s) & 1;
		}
		new want = StAi_Riders(true, taken + riders_coming(side, veh, now));
		for (new k = 0; k < g_un[side] && want > 0; k++)
		{
			new m = g_ul[side][k];
			if (m > g_maxplayers || g_role[m] != SA_R_OP || st_vehicle_seat(m) || (g_ride[m] && now - g_ridet[m] < 60.0))
			{
				continue;
			}
			new Float:o[3];
			pev(m, pev_origin, o);
			if (flat(o, at) < 1500.0 && order_to(m, ST_ORDER_BOARD, at, veh) == ST_ORDER_GIVEN)
			{
				g_ride[m] = veh;
				g_ridet[m] = now;
				want--;
			}
		}
	}
}

/// How many are on their way to ride in a vehicle: 20 seconds each, then it is not waited for.
riders_coming(side, veh, Float:now)
{
	new n = 0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (e <= g_maxplayers && g_ride[e] == veh && now - g_ridet[e] < 20.0 && now >= g_ridet[e] && !st_vehicle_seat(e))
		{
			n++;
		}
	}
	return n;
}

/// The second group's men: those of the operation nearest its zone, but nobody who is at the operation's target already.
second_roles(side, const movable[], m)
{
	new have = 0;
	for (new i = 0; i < m; i++)
	{
		new e = movable[i];
		if (e && g_role[e] == SA_R_SECOND)
		{
			if (!g_2zone[side])
			{
				set_role(e, SA_R_OP);
				continue;
			}
			have++;
		}
	}
	while (g_2zone[side] && have < g_2size[side])
	{
		new best = 0, Float:bd = 0.0;
		for (new i = 0; i < m; i++)
		{
			new e = movable[i];
			if (!e || (g_role[e] != SA_R_OP && g_role[e] != SA_R_FLANK) || !pev_valid(e))
			{
				continue;
			}
			new Float:o[3];
			pev(e, pev_origin, o);
			new Float:d = flat(o, g_2at[side]);
			if (g_op[side] == ST_AIO_GO && g_rop[e] == g_oser[side] && flat(o, g_oat[side]) < 2500.0)
			{
				continue;
			}
			if (!best || d < bd)
			{
				best = e;
				bd = d;
			}
		}
		if (!best)
		{
			return;
		}
		set_role(best, SA_R_SECOND);
		have++;
	}
}

/* ---- the orders ---------------------------------------------------------------------------------------------------------------------- */

/// Whether a unit has this order already (or has done it and stands there).
bool:has_order(e, kind, const Float:at[3], Float:slack)
{
	new side, order, Float:pt[3], groups;
	if (!st_unit_info(e, side, order, pt, groups))
	{
		return true;   // no unit any more
	}
	if (order == ST_ORDER_NONE)
	{
		return false;
	}
	if (flat(pt, at) > slack)
	{
		return false;
	}
	return order == kind || order == ST_ORDER_HOLD || order == ST_ORDER_DEFEND;
}

/// A unit's side (0 when it is none any more).
unit_side(e)
{
	new s, order, Float:pt[3], groups;
	return st_unit_info(e, s, order, pt, groups) ? clamp(s, 0, St_Sides()) : 0;
}

/// Where a unit stands, as a standing player's origin (a soldier's own origin may be at its feet).
walk_origin(e, Float:o[3])
{
	pev(e, pev_origin, o);
	new Float:low[3];
	pev(e, pev_absmin, low);
	o[2] = low[2] + 37.0;
}

/// Whether somebody else has a unit just now: a duty (st_duty: it helps a comrade) or a person's order. The list of units is up to two seconds old.
bool:taken_up(e)
{
	return st_unit_person(e) != 0 || (e <= g_maxplayers && st_duty_has(e) != 0);
}

/// st_unit_order for every order of the AI commander: never over a duty or a person's order that began since the units were listed.
order_to(e, kind, const Float:at[3], target = 0)
{
	return taken_up(e) ? 0 : st_unit_order(e, kind, at, target);
}

/// Sends a unit to a place (kind, target as st_unit_order's); a soldier with a long way goes leg by leg down field f, and so does a bot for a
/// while after it hung (its own way there led into the wall). true: an order went out.
bool:send(e, kind, const Float:at[3], target, f, Float:slack = 250.0)
{
	new Float:to[3];
	to = at;
	new want = kind, aim = target, bool:legged;
	new role = g_role[e];
	if (f < SA_FIELDS && ((e > g_maxplayers && role != SA_R_DRIVE) || (e <= g_maxplayers && get_gametime() < g_sshort[e] && (role == SA_R_OP || role == SA_R_FLANK || role == SA_R_RES || role == SA_R_SECOND))))
	{
		new Float:o[3], bool:last;
		walk_origin(e, o);
		// near home in short legs too: a base has walls and one gate, and a long leg ends at the wall
		new hs = unit_side(e), Float:leg = (get_gametime() < g_sshort[e] || flat(o, g_hpos[hs]) < 3200.0) ? 1000.0 : SA_LEG;
		if (flat(o, at) > leg || (flat(o, at) > (kind == ST_ORDER_ATTACK ? 1300.0 : 500.0) && g_fready[f] && !walk_clear(e, o, at)))
		{
			// a leg under way is walked until near its end before the next: a soldier walks the last 400 units of an order, so the next comes
			// while it still runs
			new s, order, Float:pt[3], groups;
			if (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_ATTACKMOVE && g_rarg[e] == f + 1 && flat(o, pt) > (leg < SA_LEG || flat(o, at) < SA_LEG ? 420.0 : 500.0) && flat(o, pt) < leg + 900.0)
			{
				return false;
			}
			if (field_leg(f, o, leg, to, last, e) && !last)
			{
				want = ST_ORDER_ATTACKMOVE;
				aim = 0;
				legged = true;
				g_rarg[e] = f + 1;
			}
			else if (!last)
			{
				// no way known: the straight line's next stretch
				new Float:k = floatmin(leg / flat(o, at), 1.0);
				for (new i = 0; i < 3; i++)
				{
					to[i] = o[i] + (at[i] - o[i]) * k;
				}
				want = ST_ORDER_ATTACKMOVE;
				aim = 0;
				legged = true;
				g_rarg[e] = f + 1;
			}
			else
			{
				to = at;
			}
		}
	}
	new s, order, Float:pt[3], groups;
	if (legged && st_unit_info(e, s, order, pt, groups))
	{
		// who stands somewhere near a leg's end is not on his way: soldiers of an attack stood in the barracks' yard for all of it
		if (StAp_LegGoes(order == ST_ORDER_ATTACKMOVE, floatround(flat(pt, to))))
		{
			return false;
		}
	}
	else if (has_order(e, want, to, slack))
	{
		return false;
	}
	return order_to(e, want, to, aim) == ST_ORDER_GIVEN;
}

/// A place near a point for the i-th of a group, so that it does not stand on one spot.
spread(const Float:at[3], i, Float:gap, Float:out[3])
{
	new Float:a = float(i) * 137.5, Float:r = gap * floatsqroot(float(i % 24));
	out[0] = at[0] + floatcos(a, degrees) * r;
	out[1] = at[1] + floatsin(a, degrees) * r;
	out[2] = at[2] + 32.0;
}

order_job(side, Float:now)
{
	new n = g_un[side], given = 0;
	new Float:home[3], Float:front[3];
	new truck = st_truck_ent(side);
	if (truck > 0 && pev_valid(truck))
	{
		pev(truck, pev_origin, home);
	}
	else
	{
		new Float:yaw, Float:bb[4], Float:r;
		st_base_info(side, home, yaw, bb, r);
	}
	g_hpos[side] = home;
	front = home;
	if (g_front[side])
	{
		new name[4], Float:radius, Float:height, base, start;
		st_zone_info(g_front[side], name, charsmax(name), front, radius, height, base, start);
	}
	for (new k = 0; k < n && given < SA_ORDERS; k++)
	{
		new i = g_ocur[side]++ % n;
		new e = g_ul[side][i];
		if (now < g_onext[e] || !pev_valid(e))
		{
			continue;
		}
		// its own number, not its place in the list: that changes with every death, and half the reserve went to and fro
		if (order_one(side, e, e, now, home, front))
		{
			given++;
			// when it could be there: a man with a short leg stood for the rest of a fixed 4 seconds
			new s, order, Float:pt[3], groups, Float:o[3];
			pev(e, pev_origin, o);
			g_onext[e] = now + (st_unit_info(e, s, order, pt, groups) ? float(StAi_OrderWait(floatround(flat(o, pt)))) * 0.1 : 4.0);
		}
	}
}

/// A soldier that has not got on for some seconds hangs on a wall or a rock: it gets a nearer goal first, and if it still hangs it is walked back
/// (home when that is near, else some way back down the road it came), and then goes on in short legs. true while that has the say.
bool:unstick(e, i, side, Float:now, const Float:home[3])
{
	if (now < g_sback[e])
	{
		return true;
	}
	new Float:o[3], s, order, Float:pt[3], groups;
	pev(e, pev_origin, o);
	new Float:dx = o[0] - g_sat[e][0], Float:dy = o[1] - g_sat[e][1];
	if (floatsqroot(dx * dx + dy * dy) > 90.0 || !st_unit_info(e, s, order, pt, groups) || order == ST_ORDER_NONE || order == ST_ORDER_HOLD || (g_role[e] == SA_R_DRIVE && order != ST_ORDER_DRIVE)
		|| flat(o, pt) < 350.0 || (order == ST_ORDER_DEFEND && flat(o, pt) < 900.0) || foes_near(side, o, 2500.0) > 0)
	{
		g_sat[e][0] = o[0];
		g_sat[e][1] = o[1];
		g_ssince[e] = now;
		g_slev[e] = 0;
		g_hsince[e] = now;
		g_hsaid[e] = false;
		return false;
	}
	if (now < g_hsince[e])
	{
		g_hsince[e] = now;   // another map's
	}
	if (!g_hsaid[e] && now - g_hsince[e] >= 20.0)
	{
		g_hsaid[e] = true;
		g_hangs[side]++;
		new clip, ammo, bool:bot = e <= g_maxplayers;
		new gun = bot ? get_user_weapon(e, clip, ammo) : 0, ent = g_maxplayers, mark[16], beasts = 0, Float:hp;
		pev(e, pev_health, hp);
		while ((ent = st_sphere_next(ent, o, 900.0)) > 0)
		{
			pev(ent, pev_noise3, mark, charsmax(mark));
			beasts += (equal(mark, "ms_hostile") && pev(ent, pev_deadflag) == DEAD_NO) ? 1 : 0;
		}
		ailog(side, "unit %d (role %d, order %d, class %d, gun %d) has not got on for 20 s at %.0f %.0f %.0f, to %.0f %.0f: health %d, clip %d, ammo %d, buttons %d, flags %d, mutants near %d; %s",
			e, g_role[e], order, bot ? tsm_class_of(e) : 0, gun, o[0], o[1], o[2], pt[0], pt[1], floatround(hp), clip, ammo, pev(e, pev_button), pev(e, pev_flags), beasts, ahead(e, o, pt));
	}
	if (now - g_ssince[e] < 10.0)
	{
		return false;
	}
	if (++g_slev[e] == 1)
	{
		// first only a nearer goal. The walk back sets it free and the same road brings it to the same rock again: so the places are remembered
		new Float:hx = o[0] - g_hplace[e][0], Float:hy = o[1] - g_hplace[e][1];
		g_htimes[e] = StAi_HangsHere(g_htimes[e], floatround(floatsqroot(hx * hx + hy * hy)), g_hlast[e] > now ? 9999 : floatround(now - g_hlast[e]));
		g_hplace[e][0] = o[0];
		g_hplace[e][1] = o[1];
		g_hlast[e] = now;
		g_ssince[e] = now;
		g_sshort[e] = now + (g_htimes[e] > 1 ? 240.0 : 60.0);
		g_rarg[e] = g_role[e] == SA_R_WALKER ? g_rarg[e] : 0;   // his walker, no leg of a way
		return false;
	}
	if (StAi_Hops(g_slev[e], g_htimes[e]) && hop(side, e, o))
	{
		g_htimes[e] = 0;
		g_ssince[e] = now;
		g_slev[e] = 0;
		return false;
	}
	if (g_slev[e] >= 2 && flat(o, home) < 3000.0 && hop_home(e, o, home))
	{
		ailog(side, "unit %d put down at the rally place from %.0f %.0f", e, o[0], o[1]);
		g_htimes[e] = 0;
		g_ssince[e] = now;
		g_slev[e] = 0;
		g_hops[side]++;
		return false;
	}
	new Float:to[3], bool:last;
	if (flat(o, home) < 3000.0)
	{
		spread(home, 6 + i % 18, 110.0, to);
	}
	else if (!field_leg(SA_F_BASE + side - 1, o, 1500.0, to, last, e))
	{
		return false;
	}
	to[0] += random_float(-150.0, 150.0);
	to[1] += random_float(-150.0, 150.0);
	g_ssince[e] = now;
	g_sback[e] = now + 9.0;
	g_sshort[e] = floatmax(g_sshort[e], now + 75.0);
	g_hung[side]++;
	order_to(e, ST_ORDER_MOVE, to);
	return true;
}

/// For the log: how fast a unit goes, where it looks, and what stands within 64 units of it on the way to its goal and where it looks.
ahead(e, const Float:o[3], const Float:pt[3])
{
	static s[160];
	new Float:v[3], Float:a[3], Float:to[3], Float:f, Float:yaw, tr = create_tr2(), what[24], hit;
	pev(e, pev_velocity, v);
	pev(e, e <= g_maxplayers ? pev_v_angle : pev_angles, a);
	yaw = floatatan2(pt[1] - o[1], pt[0] - o[0], degrees);
	new n = formatex(s, charsmax(s), "speed %.0f %.0f %.0f, looks %.0f, goal %.0f", v[0], v[1], v[2], a[1], yaw);
	for (new k = 0; k < 2; k++)
	{
		to[0] = o[0] + floatcos(k ? a[1] : yaw, degrees) * 64.0;
		to[1] = o[1] + floatsin(k ? a[1] : yaw, degrees) * 64.0;
		to[2] = o[2] + 18.0;
		new Float:from[3];
		from = o;
		from[2] += 18.0;
		engfunc(EngFunc_TraceHull, from, to, DONT_IGNORE_MONSTERS, HULL_HUMAN, e, tr);
		get_tr2(tr, TR_flFraction, f);
		hit = get_tr2(tr, TR_pHit);
		what[0] = 0;
		if (hit > 0 && pev_valid(hit))
		{
			pev(hit, pev_classname, what, charsmax(what));
		}
		n += formatex(s[n], charsmax(s) - n, ", %s %d%%%s %s", k ? "there" : "ahead", floatround(f * 100.0), get_tr2(tr, TR_StartSolid) ? " IN SOLID" : "", f < 1.0 ? (hit > 0 ? what : "world") : "free");
	}
	free_tr2(tr);
	return s;
}

/// Whether a person could see a place: nothing of the map between the eyes and it.
bool:in_view(id, const Float:q[3], const Float:at[3])
{
	new Float:eye[3], Float:to[3], Float:frac, tr = create_tr2();
	eye = q;
	eye[2] += 28.0;
	to = at;
	to[2] += 20.0;
	engfunc(EngFunc_TraceLine, eye, to, IGNORE_MONSTERS, id, tr);
	get_tr2(tr, TR_flFraction, frac);
	free_tr2(tr);
	return frac >= 0.99;
}

/// Whether no person, a spectator neither, is near enough to see a unit moved from this place.
bool:unseen(e, const Float:o[3])
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		// spectators too: from where they fly, or through the eyes of whom they watch
		if (is_user_connected(p) && !is_user_bot(p))
		{
			new Float:q[3], who = pev(p, pev_iuser1) ? pev(p, pev_iuser2) : 0;
			if (who == e)
			{
				return false;
			}
			pev(who > 0 && pev_valid(who) ? who : p, pev_origin, q);
			if (flat(q, o) < 600.0 || (flat(q, o) < 3500.0 && in_view(p, q, o)))
			{
				return false;
			}
		}
	}
	return true;
}

/// The same help near its own base, where the walk back leads through what it hangs on (the back wall of a barracks): put down at the rally place.
/// false when somebody would see it (for the first minute), or no place there is free.
bool:hop_home(e, const Float:o[3], const Float:home[3])
{
	if (g_slev[e] < 4 && !unseen(e, o))   // somebody sees it: only after a minute of it
	{
		return false;
	}
	new Float:low[3], Float:at[3], Float:down[3], Float:frac, tr = create_tr2(), bool:done = false;
	pev(e, pev_absmin, low);
	for (new i = 0; i < 18 && !done; i++)
	{
		spread(home, 6 + (i + e) % 18, 110.0, at);
		if (flat(at, o) < 250.0)
		{
			continue;
		}
		at[2] = home[2] + 80.0;
		down = at;
		down[2] -= 300.0;
		engfunc(EngFunc_TraceHull, at, down, DONT_IGNORE_MONSTERS, HULL_HUMAN, e, tr);
		get_tr2(tr, TR_flFraction, frac);
		if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid) || frac >= 1.0 || get_tr2(tr, TR_pHit) > 0)
		{
			continue;
		}
		get_tr2(tr, TR_vecEndPos, at);
		at[2] += 1.0 - 36.0 + (o[2] - low[2]);
		new Float:still[3];
		engfunc(EngFunc_SetOrigin, e, at);
		set_pev(e, pev_velocity, still);
		g_sat[e][0] = at[0];
		g_sat[e][1] = at[1];
		done = true;
	}
	free_tr2(tr);
	return done;
}

/// The last help for a unit that neither a nearer goal nor the walk back got loose: some way further down its road, while no person and no
/// enemy is near enough to see it. false when there is no place, or somebody would see it.
bool:hop(side, e, const Float:o[3])
{
	if (!unseen(e, o))
	{
		return false;
	}
	new s, order, Float:pt[3], groups;
	if (!st_unit_info(e, s, order, pt, groups))
	{
		return false;
	}
	new f = SA_F_OP + side - 1;
	if (g_role[e] == SA_R_RES)
	{
		f = SA_F_DEF + side - 1;
	}
	else if (g_role[e] == SA_R_SECOND)
	{
		f = SA_F_SECOND + side - 1;
	}
	if (!g_fready[f])
	{
		return false;
	}
	new n = node_near(o), Float:low[3], Float:at[3], tr = create_tr2(), bool:done = false;
	pev(e, pev_absmin, low);
	for (new i = 0; n && i < 12 && !done; i++)
	{
		n = field_next(f, n);
		if (!n || i < 2)
		{
			continue;
		}
		node_at(n, at);
		at[0] += random_float(-120.0, 120.0);
		at[1] += random_float(-120.0, 120.0);
		at[2] += 60.0;
		new Float:down[3];
		down = at;
		down[2] -= 260.0;
		engfunc(EngFunc_TraceHull, at, down, DONT_IGNORE_MONSTERS, HULL_HUMAN, e, tr);
		new Float:frac;
		get_tr2(tr, TR_flFraction, frac);
		if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid) || frac >= 1.0 || get_tr2(tr, TR_pHit) > 0)
		{
			continue;
		}
		get_tr2(tr, TR_vecEndPos, at);
		at[2] += 1.0 - 36.0 + (o[2] - low[2]);   // the floor there, and its own origin over its feet
		new Float:still[3];
		engfunc(EngFunc_SetOrigin, e, at);
		set_pev(e, pev_velocity, still);
		g_sat[e][0] = at[0];
		g_sat[e][1] = at[1];
		g_rarg[e] = g_role[e] == SA_R_BUILD ? g_rarg[e] : 0;
		done = true;
	}
	free_tr2(tr);
	if (done)
	{
		g_hops[side]++;
	}
	return done;
}

/// What one unit should be doing now. true when it was told something.
bool:order_one(side, e, i, Float:now, const Float:home[3], const Float:front[3])
{
	if (taken_up(e))
	{
		return false;
	}
	new Float:at[3], Float:o[3], Float:none[3], role = g_role[e];
	pev(e, pev_origin, o);
	if (e <= g_maxplayers && role != SA_R_DRIVE && role != SA_R_GUN && role != SA_R_TRUCK && role != SA_R_AIR && role != SA_R_WALKER)
	{
		new veh = st_vehicle_seat(e), bool:human;
		if (veh && (pev(veh, pev_iuser1) == ST_VEH_HELI || pev(veh, pev_iuser1) == ST_VEH_GUNSHIP || pev(veh, pev_iuser1) == ST_VEH_VTOL))
		{
			return false;   // it rides until the pilot puts it out
		}
		if (veh)
		{
			new drv = driver_of(side, veh, human), h = st_vehicle_of(veh);
			pev(veh, pev_origin, at);
			if (human || !h || (!(tempo(side) && flat(at, home) > SA_HOME && StAp_RiderOut(floatround(flat(at, g_oat[side])), foes_near(side, at, 1800.0))) && !StAi_GetsOut(g_op[side], g_rop[e] == g_oser[side], floatround(flat(at, g_oat[side])), floatround(now - g_vstill[h]), drv > 0, g_vrep[h])))
			{
				return false;   // it rides
			}
			g_ride[e] = 0;
			g_rode[side]++;
			st_vehicle_unboard(e);
			g_onext[e] = 0.0;
			return false;   // its order follows, on its feet
		}
		new s, order, Float:pt[3], groups;
		if (g_ride[e] && now - g_ridet[e] < 20.0 && now >= g_ridet[e] && st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_BOARD)
		{
			return false;   // on its way to the vehicle
		}
	}
	if (((role == SA_R_WALKER && !st_duty_has(e)) || ((role == SA_R_OP || role == SA_R_FLANK || role == SA_R_RES || role == SA_R_SECOND || role == SA_R_POST || role == SA_R_SCOUT || (role == SA_R_DRIVE && e > g_maxplayers)) && !(e <= g_maxplayers && st_vehicle_seat(e)))) && unstick(e, i, side, now, home))
	{
		return false;
	}
	switch (role)
	{
		case SA_R_FREE:
		{
			new s, order, Float:pt[3], groups;
			if (e <= g_maxplayers && st_unit_info(e, s, order, pt, groups) && order != ST_ORDER_NONE)
			{
				return order_to(e, ST_ORDER_RELEASE, none) == ST_ORDER_GIVEN;
			}
			return false;
		}
		case SA_R_BUILD:
		{
			new fr = g_rarg[e];
			if (!pev_valid(fr))
			{
				return false;
			}
			// the nearest spot beside the frame's box
			new Float:a[3], Float:b[3], Float:d[2];
			pev(fr, pev_absmin, a);
			pev(fr, pev_absmax, b);
			at[0] = floatclamp(o[0], a[0], b[0]);
			at[1] = floatclamp(o[1], a[1], b[1]);
			at[2] = a[2] + 40.0;
			d[0] = o[0] - at[0];
			d[1] = o[1] - at[1];
			new Float:l = floatsqroot(d[0] * d[0] + d[1] * d[1]);
			if (l < 70.0)
			{
				return false;   // at it: build_strokes works
			}
			at[0] += d[0] / l * 34.0;
			at[1] += d[1] / l * 34.0;
			// far from it with a mutant about he shoots as he goes; else a move, which a bot walks without looking for a fight
			new s, order, Float:pt[3], groups, kind = (l > 500.0 && beast_near(side, o, 1200.0)) ? ST_ORDER_ATTACKMOVE : ST_ORDER_MOVE;
			if (st_unit_info(e, s, order, pt, groups) && order == kind && pt[0] > a[0] - 80.0 && pt[0] < b[0] + 80.0 && pt[1] > a[1] - 80.0 && pt[1] < b[1] + 80.0)
			{
				return false;
			}
			return order_to(e, kind, at) == ST_ORDER_GIVEN;
		}
		case SA_R_GUN, SA_R_TRUCK, SA_R_AIR:
		{
			return false;   // the vehicle's own jobs
		}
		case SA_R_DRIVE:
		{
			return drive_one(side, e, i, now, home);
		}
		case SA_R_WALKER:
		{
			return walker_one(side, e, i, now, home, front);
		}
		case SA_R_SCOUT:
		{
			if (g_sc[side] != e)
			{
				return false;
			}
			// he looks, he does not fight: a plain move, but not past a mutant
			return send(e, beast_near(side, o, 1200.0) ? ST_ORDER_ATTACKMOVE : ST_ORDER_MOVE, g_scpos[side], 0, SA_FIELDS, 300.0);
		}
		case SA_R_POST:
		{
			new p = post_of(side, g_rarg[e]) - 1;
			if (p < 0)
			{
				return false;
			}
			at = g_ppt[side][p];
			if (g_pkind[side][p] == ST_AJ_ESCORT)
			{
				if (pev_valid(g_rarg[e]))
				{
					pev(g_rarg[e], pev_origin, at);   // where it is now: it drives on
				}
				spread(at, i, 60.0, at);
				return send(e, ST_ORDER_ATTACKMOVE, at, 0, SA_FIELDS, 600.0);
			}
			if (g_pkind[side][p] == ST_AJ_MATES)
			{
				spread(at, i, 100.0, at);
				return send(e, ST_ORDER_ATTACKMOVE, at, 0, SA_FIELDS, 600.0);
			}
			if (g_pkind[side][p] == ST_AJ_HELP)
			{
				spread(at, i, 80.0, at);
				return send(e, ST_ORDER_ATTACKMOVE, at, 0, g_rarg[e] == SA_K_HELP ? SA_F_DEF + side - 1 : SA_FIELDS, 500.0);
			}
			if (guard_spot(side, e, g_rarg[e], at))
			{
				if (e > g_maxplayers)
				{
					guard_turns(side, e, g_rarg[e], at, o);
				}
				return send(e, ST_ORDER_DEFEND, at, 0, SA_FIELDS, 48.0);
			}
			spread(at, i, g_pkind[side][p] == ST_AJ_ZONE ? 80.0 : 110.0, at);
			return send(e, ST_ORDER_DEFEND, at, 0, SA_FIELDS, 250.0);
		}
		case SA_R_RES:
		{
			if (g_tfoes[side] > 0)
			{
				spread(g_tat[side], i, 60.0, at);
				return send(e, ST_ORDER_ATTACKMOVE, at, 0, SA_F_DEF + side - 1, 700.0);
			}
			if (StAp_ReserveHome(i, g_danger[side], tempo(side)))
			{
				spread(home, i, 110.0, at);
				return send(e, ST_ORDER_DEFEND, at, 0, SA_F_BASE + side - 1, 700.0);
			}
			spread(front, i, 90.0, at);
			return send(e, ST_ORDER_DEFEND, at, 0, SA_F_DEF + side - 1, 700.0);
		}
		case SA_R_OP, SA_R_FLANK:
		{
			new bool:in = g_rop[e] == g_oser[side] && g_op[side] != ST_AIO_NONE;
			new f = SA_F_OP + side - 1;
			if (!in && g_chain[side] && g_push[side])
			{
				return false;   // the next target comes in a moment: nobody walks back
			}
			if (!in && g_late[side] && in_groups(side) && StAi_Joins(g_op[side], floatround(now - g_osince[side]), false))
			{
				// late for the attack: where he is, until two more are there (those who came back in one wave are together already)
				return has_order(e, ST_ORDER_DEFEND, o, 700.0) ? false : order_to(e, ST_ORDER_DEFEND, o) == ST_ORDER_GIVEN;
			}
			if (!in)
			{
				// between two operations: forward, at the front
				spread(front, i, 90.0, at);
				return send(e, ST_ORDER_DEFEND, at, 0, SA_F_DEF + side - 1, 900.0);
			}
			if (g_op[side] == ST_AIO_BACK)
			{
				// a defend, not a move: under a move a bot shoots at nothing on its way until it is hit, and a mutant hits first
				spread(g_orally[side], i, 60.0, at);
				return send(e, ST_ORDER_DEFEND, at, 0, SA_F_BASE + side - 1, 500.0);
			}
			if (marches(side, e, o, now))
			{
				return false;
			}
			if (g_op[side] == ST_AIO_GATHER || (g_op[side] == ST_AIO_SPLIT && role == SA_R_OP))
			{
				// while the others muster at the barracks, one who is nearer the target than that goes to the rally point: nobody is called back
				spread(g_omus[side] && nearer(e, f, g_orally[side]) ? g_ogo[side] : g_orally[side], i, 60.0, at);
				return send(e, ST_ORDER_ATTACKMOVE, at, 0, f, 500.0);
			}
			if (g_op[side] == ST_AIO_SPLIT)
			{
				spread(g_ofpt[side], i, 60.0, at);
				return send(e, ST_ORDER_DEFEND, at, 0, SA_F_FLANK + side - 1, 500.0);   // see ST_AIO_BACK
			}
			if (closes_up(side, e, f, o, now))
			{
				return false;
			}
			return attack_with(side, e, i, f);
		}
		case SA_R_SECOND:
		{
			if (!g_2zone[side])
			{
				return false;
			}
			return second_with(side, e, i);
		}
	}
	return false;
}

/// A man of an attack on his way, before the target: he turns on a mutant near him together with those about him, or waits for those behind him.
/// true: that has the say now.
bool:marches(side, e, const Float:o[3], Float:now)
{
	if (!marching(side) || g_mser[e] != g_oser[side] || (storms(side) && !assaulting(side)))
	{
		return false;
	}
	new Float:past = (g_mlook[e] > 0.0 && now >= g_mlook[e] && now - g_mlook[e] < 5.0) ? now - g_mlook[e] : 1.0;
	new foes = foes_near(side, o, 1800.0), best = -1, Float:bd = 0.0;
	for (new k = 0; k < g_ben[side]; k++)
	{
		new Float:d = flat(o, g_bepos[side][k]);
		if (floatabs(o[2] - g_bepos[side][k][2]) < 500.0 && (best < 0 || d < bd))
		{
			best = k;
			bd = d;
		}
	}
	if (best >= 0 && StAp_MarchFights(floatround(bd), g_mst[e], foes, floatround(g_mfight[e])))
	{
		g_mfought[side] += g_mfight[e] > 0.0 ? 0 : 1;
		g_mfight[e] += past;
		g_mlook[e] = now;
		if (!has_order(e, ST_ORDER_ATTACKMOVE, g_bepos[side][best], 400.0))
		{
			order_to(e, ST_ORDER_ATTACKMOVE, g_bepos[side][best]);
			g_rarg[e] = 0;   // no leg of the way
		}
		return true;
	}
	if (g_op[side] != ST_AIO_GATHER || g_omus[side])
	{
		return false;   // in the attack itself closes_up has them wait
	}
	new left = g_mst[e] - way_steps(SA_F_OP + side - 1, g_orally[side], g_oat[side]), mates = 0, behind = 0, bool:packs = in_packs(side);
	for (new i = 0; i < g_un[side] && !packs; i++)
	{
		new m = g_ul[side][i];
		if (m == e || (g_role[m] != SA_R_OP && g_role[m] != SA_R_FLANK) || g_mser[m] != g_oser[side] || !pev_valid(m))
		{
			continue;
		}
		new Float:p[3];
		pev(m, pev_origin, p);
		if (flat(o, p) < 900.0)
		{
			mates++;
		}
		else if (g_mst[m] >= g_mst[e] && g_mst[m] <= g_mst[e] + 8)
		{
			behind++;
		}
	}
	if (packs ? !StAp_PackWaits(left, pack_gap(side, e), foes, floatround(g_mwait[e])) : !StAp_MarchWaits(left, mates, behind, foes, floatround(g_mwait[e])))
	{
		return false;
	}
	g_mheld[side] += g_mwait[e] > 0.0 ? 0 : 1;
	g_mwait[e] += past;
	g_mlook[e] = now;
	if (!has_order(e, ST_ORDER_DEFEND, o, 500.0))
	{
		order_to(e, ST_ORDER_DEFEND, o);
	}
	return true;
}

/// A man's or a driver's part in the second front.
bool:second_with(side, e, i)
{
	if (g_2zone[side] <= ST_MAX_ZONES)
	{
		return attack_zone(side, e, i, SA_F_SECOND + side - 1, g_2zone[side], g_2at[side]);
	}
	new s, order, Float:pt[3], groups;
	if (!pev_valid(g_2ent[side]) || (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_ATTACK && flat(pt, g_2at[side]) < 300.0))
	{
		return false;
	}
	return send(e, ST_ORDER_ATTACK, g_2at[side], g_2ent[side], SA_F_SECOND + side - 1, 1.0);
}

/// One man's (or driver's) part in the attack on a zone: the enemy's buildings that bar it, then the zone.
bool:attack_zone(side, e, i, f, z, const Float:where[3])
{
	new Float:at[3], ent, bars = st_zone_barring(z, side, 0, ent);
	at = where;
	if (bars > 1 && i % 4 == 3)
	{
		st_zone_barring(z, side, 1, ent);   // every fourth at the next one
	}
	if (ent > 0 && pev_valid(ent) && st_zone_defenders(z) <= 0)
	{
		new s, order, Float:pt[3], groups;
		pev(ent, pev_origin, at);
		if (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_ATTACK && flat(pt, at) < 300.0)
		{
			return false;
		}
		return send(e, ST_ORDER_ATTACK, at, ent, f, 1.0);
	}
	return send(e, g_role[e] == SA_R_DRIVE ? ST_ORDER_ATTACKMOVE : ST_ORDER_CAPTURE, at, z, f, 300.0);
}

/// Whether a man (or a driver, at: his vehicle's place) of an attack that goes in waits for those behind him (StAp_CloseUp); told to defend where he is.
bool:closes_up(side, e, f, const Float:at[3], Float:now)
{
	if (oldplan(side) || g_pack[side] <= 0)
	{
		return false;
	}
	if (g_cser[e] != g_oser[side])
	{
		g_cser[e] = g_oser[side];
		g_cwait[e] = 0.0;
		g_cat[e] = 0.0;
	}
	if (!StAp_CloseUp(way_steps(f, at, g_oat[side]), g_pack[side], foes_near(side, at, 1600.0), floatround(g_cwait[e]), tempo(side) ? ST_TEMPO_WAIT : 25))
	{
		return false;
	}
	g_closed[side] += g_cat[e] > 0.0 ? 0 : 1;
	g_cwait[e] += (g_cat[e] > 0.0 && now - g_cat[e] < 5.0) ? now - g_cat[e] : 1.0;
	g_cat[e] = now;
	new s, order, Float:pt[3], groups;
	if (!st_unit_info(e, s, order, pt, groups) || order != ST_ORDER_DEFEND || flat(pt, at) > 500.0)
	{
		order_to(e, ST_ORDER_DEFEND, at);
	}
	return true;
}

/// The attack itself, for a man or a driver.
bool:attack_with(side, e, i, f)
{
	new Float:at[3];
	at = g_oat[side];
	switch (g_okind[side])
	{
		case ST_AIT_ZONE:
		{
			return attack_zone(side, e, i, f, g_oid[side], g_oat[side]);
		}
		case ST_AIT_BUILDING, ST_AIT_TRUCK:
		{
			new s, order, Float:pt[3], groups;
			if (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_ATTACK && flat(pt, at) < 300.0)
			{
				return false;
			}
			return send(e, ST_ORDER_ATTACK, at, g_oent[side], f, 1.0);
		}
	}
	spread(at, i, 120.0, at);
	return send(e, ST_ORDER_ATTACKMOVE, at, 0, f, 700.0);
}

/// A driver's vehicle: repairs first, artillery behind the attack, the rest with the operation.
bool:drive_one(side, e, i, Float:now, const Float:home[3])
{
	new veh = g_rarg[e], h = pev_valid(veh) ? st_vehicle_of(veh) : 0, bool:human;
	if (!h || driver_of(side, veh, human) != e)
	{
		// still on the way to it; walked out of a corner meanwhile it is told again
		new s, order, Float:pt[3], groups;
		if (h && !human && now >= g_sback[e] && !driver_of(side, veh, human) && st_unit_info(e, s, order, pt, groups) && order != ST_ORDER_DRIVE)
		{
			pev(veh, pev_origin, pt);
			return order_to(e, ST_ORDER_DRIVE, pt, veh) == ST_ORDER_GIVEN;
		}
		return false;
	}
	new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax, Float:at[3];
	st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax);
	if (type == ST_VEH_SUPPLY && get_cvar_num("st_supply_ai"))
	{
		return false;   // st_supply drives it
	}
	if (now < g_vaside[h])
	{
		return false;   // on its way round what held it up (veh_jam)
	}
	if (g_vrep[h])
	{
		new pad = repair_place(side, at, home, veh);
		#pragma unused pad
		return send(e, ST_ORDER_MOVE, at, 0, SA_F_BASE + side - 1, 200.0);
	}
	if (g_sc[side] == e && g_scveh[side] == veh)
	{
		return send(e, ST_ORDER_MOVE, g_scpos[side], 0, SA_FIELDS, 400.0);   // it looks at a place and comes back
	}
	new gunner = crew_coming(side, veh, SA_R_GUN);
	if (gunner && g_mend[gunner] == veh)
	{
		new s, order, Float:pt[3], groups;
		if (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_HOLD)
		{
			return false;
		}
		pev(veh, pev_origin, at);
		return order_to(e, ST_ORDER_HOLD, at) == ST_ORDER_GIVEN;   // it stands while its gunner mends a track
	}
	pev(veh, pev_origin, at);
	new bool:goes = StAp_VehGoes(flat(at, home) < SA_HOME, g_vman[h] > 0.0 ? floatround(now - g_vman[h]) : 0);   // whoever is still on his way to it
	if (goes || st_gun_man(veh) > 0)
	{
		crew |= 2;   // no wait for a gunner: it has stood long enough, or a soldier has the gun (he takes no seat)
	}
	if (!(crew & 2) && gunner && now - g_rat[gunner] < (oldplan(side) ? 45.0 : 25.0))
	{
		return false;   // it waits for its gunner
	}
	if (!(crew & 2) && type != ST_VEH_ARTY && now - g_vsince[h] < (oldplan(side) ? 75.0 : 20.0) && pev_valid(veh) && seat_room(side))   // with nobody at it the vehicle lays its gun itself
	{
		pev(veh, pev_origin, at);
		if (flat(at, home) < SA_HOME)
		{
			return false;   // new and still at the base: the next wave brings a bot for the gun
		}
	}
	if (type == ST_VEH_APC && !goes && riders_coming(side, veh, now) > 0)
	{
		pev(veh, pev_origin, at);
		if (flat(at, home) < SA_HOME)
		{
			return false;   // men are climbing in
		}
	}
	if (in_second(side, e))
	{
		return second_with(side, e, i);
	}
	new f = SA_F_OP + side - 1;
	if (g_rop[e] != g_oser[side] || g_op[side] == ST_AIO_NONE)
	{
		pev(veh, pev_origin, at);
		if (type == ST_VEH_ARTY && !oldplan(side))
		{
			if (foes_near(side, at, 1800.0) >= 2 && flat(at, home) > 2500.0)
			{
				return send(e, ST_ORDER_MOVE, home, 0, SA_F_BASE + side - 1, 900.0);   // it is no gun for a fight close by
			}
			return vehicle_pilot(veh) != ST_PILOT_DRIVE && veh_parks(side, e, h, at, home, now);   // else it stands and shells what is marked
		}
		if (g_tfoes[side] >= 3)
		{
			at = g_tat[side];
			return send(e, ST_ORDER_ATTACKMOVE, at, 0, f, 500.0);
		}
		if (!oldplan(side) && g_front[side] && type != ST_VEH_SUPPLY)
		{
			// no attack it could join: to the side's foremost zone, to fight what comes there, and the next attack takes it along from there. It
			// stood at the factory until then, for minutes
			new zn[4], Float:front[3], Float:zr, Float:zh, zb, zs;
			if (st_zone_info(g_front[side], zn, charsmax(zn), front, zr, zh, zb, zs))
			{
				front[0] += float((i % 3) - 1) * 380.0;
				front[1] += float((i % 5) - 2) * 330.0;
				return flat(front, at) > 1300.0 && send(e, ST_ORDER_ATTACKMOVE, front, 0, f, 900.0);
			}
		}
		return !oldplan(side) && vehicle_pilot(veh) != ST_PILOT_DRIVE && veh_parks(side, e, h, at, home, now);
	}
	if (type == ST_VEH_ARTY)
	{
		pev(veh, pev_origin, at);
		if (!oldplan(side) && vehicle_pilot(veh) != ST_PILOT_DRIVE
			&& StAp_ArtyStays(floatround(flat(at, g_oat[side])), get_cvar_num("st_arty_min"), get_cvar_num("st_arty_max"), foes_near(side, at, 1800.0)))
		{
			return veh_parks(side, e, h, at, home, now);   // it reaches it from here (only off the factory's pad): each move costs it the time to pack up and to deploy again
		}
		// within its range, well behind: about 6000 from the target on the way there
		at = g_orally[side];
		new n = g_fready[f] ? node_near(home) : 0;
		while (n && g_field[f][n] > 15)
		{
			n = field_next(f, n);
		}
		if (n)
		{
			node_at(n, at);
		}
		return send(e, ST_ORDER_MOVE, at, 0, f, 600.0);
	}
	switch (g_op[side])
	{
		case ST_AIO_GATHER, ST_AIO_SPLIT, ST_AIO_BACK:
		{
			at = g_orally[side];
			at[0] += float((i % 3) - 1) * (oldplan(side) ? 220.0 : 380.0);   // a tank is over 300 long: not into each other
			at[1] += float((i % 5) - 2) * (oldplan(side) ? 160.0 : 330.0);
			return send(e, g_op[side] == ST_AIO_BACK ? ST_ORDER_MOVE : ST_ORDER_ATTACKMOVE, at, 0, f, 600.0);
		}
		case ST_AIO_GO:
		{
			pev(veh, pev_origin, at);
			if (closes_up(side, e, f, at, now))
			{
				return false;   // the armour goes in with the men, not alone ahead of them
			}
			if (type == ST_VEH_APC && tempo(side) && g_okind[side] == ST_AIT_ZONE && StAp_CarrierStops(floatround(flat(at, g_oat[side]))))
			{
				new s, order, Float:pt[3], groups;
				if (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_HOLD)
				{
					return false;
				}
				return order_to(e, ST_ORDER_HOLD, at) == ST_ORDER_GIVEN;   // its men go on on foot; after a while its crew too (StAi_CrewOut)
			}
			return attack_with(side, e, i, f);
		}
	}
	return false;
}

/// Whether another of the side's vehicles stands at a depot (its pad), or is on its way there already.
bool:pad_taken(side, const Float:at[3], veh)
{
	for (new h = 1; h <= min(st_vehicle_max(), ST_VEH_MAX); h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax, Float:o[3];
		if (st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) && alive && vs == side && ent != veh && pev_valid(ent) && g_vrep[h])
		{
			pev(ent, pev_origin, o);
			if (flat(o, at) < 700.0)
			{
				return true;
			}
		}
	}
	return false;
}

/// Where a vehicle is mended: a depot's bay, a factory's pad, else beside the truck. 1 at a pad.
repair_place(side, Float:out[3], const Float:home[3], veh = 0)
{
	new most = min(st_building_max(), ST_MAX_BUILDINGS), pick = 0, pk = 0, Float:from[3], Float:bd = 0.0;
	if (veh)
	{
		pev(veh, pev_origin, from);
	}
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && bs == side && alive && ready && pev_valid(ent)
			&& (kind == ST_BLD_DEPOT || (kind == ST_BLD_FACTORY && pk != ST_BLD_DEPOT)))
		{
			new Float:o[3];
			pev(ent, pev_origin, o);
			new Float:d = flat(o, from) + (pad_taken(side, o, veh) ? 6000.0 : 0.0);   // the nearest depot, one with nobody on its pad first
			if (veh && pick && pk == kind && d >= bd)
			{
				continue;
			}
			bd = d;
			pick = ent;
			pk = kind;
		}
	}
	if (!pick)
	{
		out[0] = home[0] + 300.0;
		out[1] = home[1];
		out[2] = home[2];
		return 0;
	}
	new Float:ang[3], Float:d = pk == ST_BLD_DEPOT ? float(ST_DEPOT_PAD) : float(ST_FACTORY_PAD);
	pev(pick, pev_origin, out);
	pev(pick, pev_angles, ang);
	out[0] += floatcos(ang[1], degrees) * d;
	out[1] += floatsin(ang[1], degrees) * d;
	out[2] += 40.0;
	return 1;
}

/* ---- the command truck, the Lance ------------------------------------------------------------------------------------------------------ */

/// The artillery's own mark, put down (on) or taken away. A designator's or a person's mark is never touched.
bool:shell_mark(side, bool:on, const Float:at[3], what)
{
	new Float:o[3], slot = g_shslot[side] - 1;
	if (slot >= 0 && (st_mark_info(side, slot, o) != ST_MARK_ORDER || flat(o, g_shat[side]) > 2.0))
	{
		slot = -1;   // its time is over, or somebody took it away
	}
	g_shslot[side] = 0;
	if (!on)
	{
		if (slot >= 0)
		{
			st_mark_clear(side, slot);
		}
		return false;
	}
	for (new s = SA_SHSLOT; s < ST_MARK_SLOTS && slot < 0; s++)
	{
		if (!st_mark_info(side, s, o))
		{
			slot = s;
		}
	}
	if (slot < 0 || st_mark_set(side, ST_MARK_ORDER, at, slot, 0) != slot)
	{
		return false;
	}
	g_shslot[side] = slot + 1;
	g_shat[side] = at;
	g_shon[side] = what;
	g_shsince[side] = get_gametime();
	return true;
}

/// Whether a shell at a place would reach somebody or something of the side's own.
bool:shell_ours(side, const Float:at[3])
{
	if (units_near(side, at, 750.0) > 0)
	{
		return true;
	}
	for (new b = 1; b <= ST_MAX_BUILDINGS; b++)
	{
		if (g_bown[b] == side && flat(g_bopos[b], at) < 750.0)
		{
			return true;
		}
	}
	for (new h = 1; h <= min(st_vehicle_max(), ST_VEH_MAX); h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax, Float:o[3];
		if (st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) && alive && vs == side && pev_valid(ent))
		{
			pev(ent, pev_origin, o);
			if (flat(o, at) < 750.0)
			{
				return true;
			}
		}
	}
	return false;
}

/// What the side's artillery shells: an enemy building it knows, or men and vehicles it sees together, that a manned piece which stands reaches and
/// nobody of its own is near. The mark is a player's kind: it sends no unit anywhere.
shell_job(side, Float:now)
{
	new Float:guns[6][3], n = 0, Float:least = floatmax(get_cvar_float("st_arty_min"), 0.0), Float:most = get_cvar_float("st_arty_max");
	for (new h = 1; h <= min(st_vehicle_max(), ST_VEH_MAX) && n < 6; h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax;
		if (st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) && alive && vs == side && type == ST_VEH_ARTY && (crew & 3) && pev_valid(ent) && vehicle_pilot(ent) != ST_PILOT_DRIVE)
		{
			pev(ent, pev_origin, guns[n++]);
		}
	}
	// st_arty_radar 1: a commander's mark is no target for the artillery, so this one is not either
	if (!n || oldplan(side) || get_pcvar_num(g_cv_shells) < 1 || get_cvar_num("st_arty_radar") > 0)
	{
		if (g_shslot[side])
		{
			shell_mark(side, false, g_shat[side], 0);
		}
		return;
	}
	new best = -1, bs = 0, Float:bat[3], whom[32], blds = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new i = 1; i <= blds + g_fn[side]; i++)
	{
		new Float:at[3], what = ST_SH_GROUP, foes, bool:reached = false, id = 0, kind = 0;
		if (i <= blds)
		{
			new bs2, ent, bool:alive, bool:ready;
			if (!st_building_info(i, bs2, ent, kind, alive, ready) || !alive || !foe_lives(side, bs2) || !pev_valid(ent) || !st_side_knows_building(side, i))
			{
				continue;
			}
			pev(ent, pev_origin, at);
			what = (kind == ST_BLD_MG_TOWER || kind == ST_BLD_ROCKET_TOWER || kind == ST_BLD_SENTRY || kind == ST_BLD_ATGUN) ? ST_SH_TOWER : ((kind == ST_BLD_BARRACKS || kind == ST_BLD_REFINERY) ? ST_SH_BARRACKS : ST_SH_BUILDING);
			id = i;
		}
		else
		{
			at = g_fpos[side][i - blds - 1];
		}
		for (new k = 0; k < n && !reached; k++)
		{
			new Float:d = flat(at, guns[k]);
			reached = d >= least + 100.0 && d <= most - 200.0;
		}
		if (!reached)
		{
			continue;
		}
		foes = foes_near(side, at, 400.0);
		new bool:laid = g_shslot[side] > 0 && (id ? g_shon[side] == id : (!g_shon[side] && flat(at, g_shat[side]) < 400.0));
		new s = StAp_ShellWorth(what, reached, false, g_op[side] != ST_AIO_NONE && flat(at, g_oat[side]) < 2500.0, foes, laid);
		if (s > bs && !shell_ours(side, at))   // the dear look last
		{
			best = id;
			bs = s;
			bat = at;
			copy(whom, charsmax(whom), id ? g_bname[clamp(kind, 0, sizeof g_bname - 1)] : "men or vehicles");
		}
	}
	if (best < 0)
	{
		if (g_shslot[side])
		{
			shell_mark(side, false, g_shat[side], 0);
		}
		return;
	}
	new Float:o[3], bool:stands = g_shslot[side] > 0 && st_mark_info(side, g_shslot[side] - 1, o) == ST_MARK_ORDER && flat(o, g_shat[side]) < 2.0;
	if (stands && best == g_shon[side] && flat(bat, g_shat[side]) < 300.0)
	{
		return;   // it is on it
	}
	if (stands && now - g_shsince[side] < 14.0 && now >= g_shsince[side] && !shell_ours(side, g_shat[side]))
	{
		return;   // two shells before it lays anew
	}
	if (shell_mark(side, true, bat, best))
	{
		g_shells[side]++;
		ailog(side, "the artillery shells: %s at %.0f %.0f (%d points, %d pieces)", whom, bat[0], bat[1], bs, n);
	}
}

truck_job(side, Float:now)
{
	new truck = st_truck_ent(side), st = st_truck_state(side);
	if (truck <= 0 || !pev_valid(truck) || st < 0 || !st_vehicle_of(truck))
	{
		if (g_tdrv[side])
		{
			truck_free(side);
		}
		return;
	}
	new Float:at[3];
	pev(truck, pev_origin, at);
	if (st == ST_TRUCK_DEPLOYED)
	{
		if (g_tdrv[side])
		{
			truck_free(side);
			ailog(side, "the truck stands deployed at %.0f %.0f", at[0], at[1]);
		}
		g_tgo[side] = false;
		// away only when it is being lost: half gone, and more enemies round it than men of ours
		new Float:hp, Float:most;
		pev(truck, pev_health, hp);
		new h = st_vehicle_of(truck), ent, type, vs, bool:alive, crew, Float:hh;
		if (st_vehicle_info(h, ent, type, vs, alive, crew, hh, most))
		{
			hp = hh;
		}
		if (now < g_tnext[side] || most <= 0.0 || hp > most * 0.5)
		{
			return;
		}
		new foes = foes_near(side, at, 2200.0), ours = 0;
		for (new i = 0; i < g_un[side]; i++)
		{
			new Float:o[3];
			pev(g_ul[side][i], pev_origin, o);
			ours += flat(o, at) < 2200.0 ? 1 : 0;
		}
		if (foes < 3 || foes <= ours || !truck_refuge(side, at))
		{
			return;
		}
		if (st_ai_truck(side, false) == ST_TDEP_OK)
		{
			g_tgo[side] = true;
			g_tnext[side] = now + 300.0;
			g_tsince[side] = now;
			g_ttry[side] = 0;
			ailog(side, "moves the truck away from %d enemies (%.0f%% left) to %.0f %.0f", foes, hp * 100.0 / most, g_tto[side][0], g_tto[side][1]);
		}
		return;
	}
	if (st != ST_TRUCK_DRIVING)
	{
		return;
	}
	// packed up: a new one from the factory, a human's half-done move, or its own: a bot drives it to a place and it deploys
	if (!g_tgo[side])
	{
		new Float:yaw, Float:bb[4], Float:r, Float:b[3];
		st_base_info(side, b, yaw, bb, r);
		g_tto[side][0] = b[0];
		g_tto[side][1] = b[1];
		g_tto[side][2] = b[2];
		g_tgo[side] = true;
		g_tsince[side] = now;
		g_ttry[side] = 0;
		ailog(side, "the truck is packed up: to the base's spot");
	}
	new d = g_tdrv[side];
	if (d && (!is_user_alive(d) || st_side(d) != side || g_role[d] != SA_R_TRUCK))
	{
		d = 0;
		g_tdrv[side] = 0;
	}
	new Float:away = flat(at, g_tto[side]);
	if (away < 500.0 || now - g_tsince[side] > 150.0)
	{
		if (d && st_vehicle_seat(d) == truck)
		{
			new Float:none[3];
			order_to(d, ST_ORDER_HOLD, none);
		}
		new why = st_ai_truck(side, true);
		if (why == ST_TDEP_OK)
		{
			return;
		}
		if (why != ST_TDEP_MOVING && ++g_ttry[side] % 4 == 0)
		{
			// not here: a little farther
			new n = node_near(at);
			for (new i = 0; i < 4 && n; i++)
			{
				new l = g_nhead[n];
				for (new k = random(4); k > 0 && l && g_lnext[l]; k--)
				{
					l = g_lnext[l];
				}
				n = l ? g_lto[l] : 0;
			}
			if (n)
			{
				node_at(n, at);
				g_tto[side][0] = at[0];
				g_tto[side][1] = at[1];
				g_tto[side][2] = at[2];
				g_tsince[side] = now;
			}
			ailog(side, "the truck cannot deploy here (reason %d)", why);
		}
		if (why == ST_TDEP_MOVING || away < 500.0)
		{
			return;
		}
	}
	if (!d)
	{
		new Float:bd = 0.0;
		for (new i = 0; i < g_un[side]; i++)
		{
			new e = g_ul[side][i];
			if (g_uk[side][i] != ST_UNIT_BOT || g_role[e] >= SA_R_DRIVE || st_vehicle_seat(e))
			{
				continue;
			}
			new Float:o[3];
			pev(e, pev_origin, o);
			if (!d || flat(o, at) < bd)
			{
				d = e;
				bd = flat(o, at);
			}
		}
		if (!d)
		{
			return;
		}
		set_role(d, SA_R_TRUCK, truck);
		g_tdrv[side] = d;
		st_ai_truck_driver(side, d);
	}
	if (st_vehicle_seat(d) != truck)
	{
		new Float:o[3];
		pev(d, pev_origin, o);
		if (flat(o, at) < 220.0)
		{
			st_vehicle_board(d, truck, 1);
		}
		else if (!has_order(d, ST_ORDER_MOVE, at, 200.0))
		{
			order_to(d, ST_ORDER_MOVE, at);
		}
		return;
	}
	new Float:to[3];
	to = g_tto[side];
	if (!has_order(d, ST_ORDER_MOVE, to, 200.0))
	{
		order_to(d, ST_ORDER_MOVE, to);
	}
}

truck_free(side)
{
	new d = g_tdrv[side], Float:none[3];
	if (d && is_user_connected(d))
	{
		if (st_vehicle_seat(d))
		{
			st_vehicle_unboard(d);
		}
		if (g_role[d] == SA_R_TRUCK)
		{
			set_role(d, SA_R_FREE);
			order_to(d, ST_ORDER_RELEASE, none);
		}
	}
	g_tdrv[side] = 0;
	st_ai_truck_driver(side, 0);
}

/// Where the truck would be safe: a zone or a barracks of ours far enough from the enemies it sees. false: nowhere better.
bool:truck_refuge(side, const Float:from[3])
{
	new bool:found = false, Float:bd = 0.0, zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) != side)
		{
			continue;
		}
		new name[4], Float:at[3], Float:radius, Float:height, base, start;
		st_zone_info(z, name, charsmax(name), at, radius, height, base, start);
		new Float:d = flat(from, at);
		if (d < 3000.0 || d > 20000.0 || foes_near(side, at, 4000.0) > 0)
		{
			continue;
		}
		if (!found || d < bd)
		{
			found = true;
			bd = d;
			g_tto[side][0] = at[0];
			g_tto[side][1] = at[1];
			g_tto[side][2] = at[2];
		}
	}
	return found;
}

lance_job(side, Float:now)
{
	new cooling;
	if (now < g_lnext_try[side] || !st_research_done(side, ST_RES_LANCE) || st_lance_state(side, cooling) != ST_LANCE_OK)
	{
		return;
	}
	g_lnext_try[side] = now + 6.0;
	if (st_pool_get(side) < get_cvar_num("st_barrage_cost") + max(get_cvar_num("st_respawn_reserve"), 0) + 200)
	{
		return;
	}
	new Float:at[3];
	// a building it attacks, else the thickest crowd it sees away from its own men
	if (g_op[side] == ST_AIO_SPLIT || g_op[side] == ST_AIO_GATHER || g_op[side] == ST_AIO_GO)
	{
		if (g_okind[side] == ST_AIT_BUILDING || g_okind[side] == ST_AIT_TRUCK)
		{
			at = g_oat[side];
			if (ours_near(side, at, 700.0) < 2 && lance_at(side, at, g_oname[side]))
			{
				return;
			}
		}
	}
	for (new i = 0; i < g_fn[side]; i++)
	{
		at[0] = g_fpos[side][i][0];
		at[1] = g_fpos[side][i][1];
		at[2] = g_fpos[side][i][2];
		if (foes_near(side, at, 450.0) >= 6 && ours_near(side, at, 700.0) < 2 && lance_at(side, at, "their troops"))
		{
			return;
		}
	}
}

bool:lance_at(side, const Float:at[3], const what[])
{
	g_missing = false;
	if (st_ai_lance(side, at) != ST_LANCE_OK || g_missing)
	{
		return false;
	}
	ailog(side, "fires the Orbital Lance at %s", what);
	tell(side, true, "The Orbital Lance strikes %s: keep clear.", what);
	return true;
}

ours_near(side, const Float:at[3], Float:reach)
{
	new n = 0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_alive(p) && st_side(p) == side)
		{
			new Float:o[3];
			pev(p, pev_origin, o);
			n += flat(o, at) <= reach ? 1 : 0;
		}
	}
	return n;
}

/* ---- the humans ------------------------------------------------------------------------------------------------------------------------- */

/// A line of the plan to the side's people: at most one every st_ai_notice_every seconds, a big one (now) at half that.
tell(side, bool:big, const fmt[], any:...)
{
	new Float:now = get_gametime(), Float:every = floatmax(get_pcvar_float(g_cv_every), 0.0);
	new text[160];
	vformat(text, charsmax(text), fmt, 4);
	if (now < g_say[side] - (big ? every * 0.5 : 0.0))
	{
		return;
	}
	g_say[side] = now + every;
	st_notify(ST_TO_SIDE(side), big ? ST_NK_ATTACK : ST_NK_COMMAND, big ? ST_NL_WARN : ST_NL_INFO, side, "AI Commander", "", "%s", text);
}

/// A mark in one of its slots, sent only when it changes (kind 0: away).
mark(side, slot, kind, const Float:at[3])
{
	new Float:was[3];
	was = g_mat[side][slot];
	if (kind == g_mkind[side][slot] && (kind == 0 || flat(was, at) < 300.0))
	{
		return;
	}
	if (kind == 0)
	{
		st_mark_clear(side, slot);
	}
	else if (st_mark_set(side, kind, at, slot, 0) < 0)
	{
		return;
	}
	g_mkind[side][slot] = kind;
	g_mat[side][slot][0] = at[0];
	g_mat[side][slot][1] = at[1];
	g_mat[side][slot][2] = at[2];
}

human_job(side, Float:now)
{
	if (g_tfoes[side] >= 3)
	{
		if (!g_mkind[side][SA_M_DEFEND])
		{
			tell(side, true, "Defend %s: %d enemies are there.", g_tname[side], g_tfoes[side]);
		}
		mark(side, SA_M_DEFEND, ST_MARK_DEFEND, g_tat[side]);
	}
	else if (g_tfoes[side] == 0 && g_danger[side] < 30)
	{
		mark(side, SA_M_DEFEND, 0, g_tat[side]);
	}
	new Float:every = get_pcvar_float(g_cv_hints);
	if (every <= 0.0)
	{
		return;
	}
	for (new id = 1; id <= g_maxplayers && id < sizeof(g_hint_at); id++)
	{
		if (is_user_alive(id) && !is_user_bot(id) && st_side(id) == side && !g_hints_off[id] && now >= g_hint_at[id] && !st_goal_on(id))   // st_guide's goal says it better
		{
			g_hint_at[id] = now + floatmax(every, 15.0);
			hint(side, id);
			return;   // one player a round
		}
	}
}

/// A job that suits a player's class and place: a suggestion, never the same one twice running.
hint(side, id)
{
	if (st_vehicle_seat(id))
	{
		return;
	}
	new Float:o[3], pick = 0, Float:bd = 0.0, text[128];
	pev(id, pev_origin, o);
	new engineer = tsm_class_of_perk(TSM_PERK_ENGINEER);
	if (g_tfoes[side] >= 3)
	{
		pick = 1;
		formatex(text, charsmax(text), "%s is under attack: help defend it (the defend mark).", g_tname[side]);
	}
	if (!pick && g_frn[side] > 0)
	{
		for (new i = 0; i < g_frn[side]; i++)
		{
			new Float:at[3];
			if (!pev_valid(g_fre[side][i]))
			{
				continue;
			}
			pev(g_fre[side][i], pev_origin, at);
			new Float:d = flat(o, at);
			if (d < (engineer > 0 && tsm_class_of(id) == engineer ? 6000.0 : 1500.0) && (!pick || d < bd))
			{
				bd = d;
				pick = 2;
			}
		}
		if (pick)
		{
			formatex(text, charsmax(text), "A frame %d metres away needs a builder: your build tool, or hold E on it.", floatround(bd / 40.0));
		}
	}
	if (!pick || pick == g_hint_last[id])
	{
		new most = min(st_vehicle_max(), ST_VEH_MAX);
		for (new h = 1; h <= most; h++)
		{
			new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax, Float:at[3];
			if (!st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive || vs != side || type == ST_VEH_TRUCK || (crew & 2) || !pev_valid(ent)
				|| type == ST_VEH_WALKER || type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL)
			{
				continue;
			}
			pev(ent, pev_origin, at);
			if (flat(o, at) < 1500.0)
			{
				pick = 3;
				formatex(text, charsmax(text), "A vehicle %d metres away has no gunner: its second seat is free.", floatround(flat(o, at) / 40.0));
				break;
			}
		}
	}
	if ((!pick || pick == g_hint_last[id]) && g_op[side] != ST_AIO_NONE && g_op[side] != ST_AIO_BACK)
	{
		pick = 4 + (g_oser[side] % 1000) * 8;
		if (g_op[side] == ST_AIO_GO)
		{
			formatex(text, charsmax(text), "Join the attack on %s (the attack mark).", g_oname[side]);
		}
		else
		{
			formatex(text, charsmax(text), "Meet the others at the rally mark: %s is next.", g_oname[side]);
		}
	}
	if (!pick || pick == g_hint_last[id])
	{
		return;
	}
	g_hint_last[id] = pick;
	st_notify(id, ST_NK_COMMAND, ST_NL_INFO | ST_NF_PERSONAL, side, "Suggestion", "", "%s", text);
}

public cmd_hints(id)
{
	if (!g_core || !st_active())
	{
		return PLUGIN_CONTINUE;
	}
	if (id >= 1 && id < sizeof(g_hints_off))
	{
		g_hints_off[id] = !g_hints_off[id];
		st_notify(id, ST_NK_COMMAND, ST_NF_PERSONAL, 0, "Suggestions", "", g_hints_off[id] ? "The AI commander's suggestions to you are off (.aihints)." : "The AI commander's suggestions to you are on (.aihints).");
	}
	return PLUGIN_HANDLED;
}

public client_putinserver(id)
{
	if (id >= 1 && id < sizeof(g_hints_off))
	{
		g_hints_off[id] = false;
		g_hint_at[id] = get_gametime() + 40.0;
		g_hint_last[id] = 0;
	}
}

public ev_death()
{
	new v = read_data(2);
	if (v >= 1 && v < SA_ENTS)
	{
		g_role[v] = SA_R_FREE;
		g_rser[v] = -1;   // a new body, a new role
	}
}

/* ---- what it thinks, for an admin and the tests -------------------------------------------------------------------------------------------- */

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	console_print(id, "[ST AI] net: %d points, %d links%s", g_nn, g_nl, g_net ? "" : (g_file ? " (reading)" : " (none: straight lines)"));
	for (new side = 1; side <= St_Sides(); side++)
	{
		if (!g_on[side])
		{
			console_print(id, "[ST AI] side %d: not the AI's", side);
			continue;
		}
		new roles[8];
		for (new i = 0; i < g_un[side]; i++)
		{
			roles[clamp(g_role[g_ul[side][i]], 0, 7)]++;
		}
		console_print(id, "[ST AI] side %d: difficulty %d, pool %d, zones %d (free %d), barracks %d refineries %d factories %d labs %d depots %d, frames %d",
			side, difficulty(side), st_pool_get(side), g_zown[side], g_zfree[side], g_bar[side], g_ref[side], g_fac[side], g_lab[side], g_dep[side], g_frn[side]);
		console_print(id, "[ST AI]   wants: %s (score %d, try %d%s); nodes free %d; danger %d%s%s", g_kname[g_want[side]], g_wscore[side], g_wtry[side],
			g_wspot[side] ? ", saving for it" : "", g_nnow[side], g_danger[side], g_tfoes[side] > 0 ? " at " : "", g_tfoes[side] > 0 ? g_tname[side] : "");
		console_print(id, "[ST AI]   %s %s: force %d, near %d, need %d; sees %d enemies, armour lately %d", g_opname[g_op[side]], g_op[side] ? g_oname[side] : "",
			g_ohave[side], g_onear[side], g_oneed[side], g_fn[side], g_arm[side]);
		new line[160], len = 0;
		for (new r = 0; r < 8; r++)
		{
			len += formatex(line[len], charsmax(line) - len, " %s %d", g_rolename[r], roles[r]);
		}
		console_print(id, "[ST AI]   units %d:%s; vehicles %d", g_un[side], line, g_vn[side]);
		if (St_Sides() > 2)
		{
			console_print(id, "[ST AI]   its war goes against side %d, for %d s; %d of his buildings known", foe_of(side), floatround(get_gametime() - g_foeat[side]), g_kfoe[side]);
		}
		console_print(id, "[ST AI]   so far: placed %d, researched %d, squads %d, vehicles %d, operations %d (won %d, failed %d), stalls %d, men walked back %d, moved on %d",
			g_count[side][0], g_count[side][1], g_count[side][2], g_count[side][3], g_count[side][4], g_count[side][5], g_count[side][6], g_count[side][7], g_hung[side], g_hops[side]);
	}
	new line[190], len = 0;
	for (new i = 0; i < SA_JOBS + 2; i++)
	{
		len += formatex(line[len], charsmax(line) - len, " %d:%d/%.1f", i, g_cworst[i], g_ccount[i] ? float(g_csum[i]) / float(g_ccount[i]) : 0.0);
	}
	console_print(id, "[ST AI] cost by job, worst/mean ms:%s", line);
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	if (equali(arg, "units"))
	{
		units_print(id);
	}
	return PLUGIN_HANDLED;
}

/// amx_st_ai units: every unit it leads, where it is, what it is for and what it was told.
units_print(id)
{
	for (new side = 1; side <= St_Sides(); side++)
	{
		for (new i = 0; g_on[side] && i < g_un[side]; i++)
		{
			new e = g_ul[side][i], s, order, Float:pt[3], groups;
			if (!pev_valid(e))
			{
				continue;
			}
			new Float:o[3], Float:v[3], Float:hp;
			pev(e, pev_origin, o);
			pev(e, pev_velocity, v);
			pev(e, pev_health, hp);
			st_unit_info(e, s, order, pt, groups);
			console_print(id, "  %d #%d %s %s hp %.0f at %.0f %.0f %.0f speed %.0f order %d to %.0f %.0f (%.0f away)", side, e, e <= g_maxplayers ? "bot" : "soldier",
				g_rolename[clamp(g_role[e], 0, sizeof g_rolename - 1)], hp, o[0], o[1], o[2], vector_length(v), order, pt[0], pt[1], flat(o, pt));
		}
	}
}

/// st_ai_log(side, const text[]): a line in the AI's log (st_ai_log 1).
public nat_log(plugin, params)
{
	new text[220];
	get_string(2, text, charsmax(text));
	ailog(get_param(1), "%s", text);
	return 1;
}

/// st_ai_state(side, what): 0 to 7 its counts (placed, researched, squads, vehicles, operations, won, failed, stalls), 8 the operation's stage, 9 its danger.
public nat_state(plugin, params)
{
	new side = get_param(1), what = get_param(2);
	if (!St_IsSide(side))
	{
		return 0;
	}
	if (what >= 0 && what < 8)
	{
		return g_count[side][what];
	}
	return what == 8 ? g_op[side] : (what == 9 ? g_danger[side] : 0);
}

/// st_ai_bridge(n, at, yaw): the map's n-th bridge, its middle and the way over it. 0: no such bridge.
public nat_bridge(plugin, params)
{
	new b = get_param(1) - 1;
	if (b < 0 || b >= g_brn || !g_net)
	{
		return 0;
	}
	set_array_f(2, g_brat[b], 3);
	set_float_byref(3, g_bryaw[b]);
	return 1;
}

/// st_ai_on_way(side, at, room): 1 when a point lies on one of the ways the side's vehicles take out of its base.
public nat_on_way(plugin, params)
{
	new side = get_param(1), room = get_param(3), Float:at[3];
	if (!St_IsSide(side))
	{
		return 0;
	}
	get_array_f(2, at, 3);
	for (new i = 0; i < g_ln[side]; i++)
	{
		if (!StAi_WayOpen(g_lane[side][i][0], g_lane[side][i][1], g_lane[side][i][2], g_lane[side][i][3], floatround(at[0]), floatround(at[1]), 24, room))
		{
			return 1;
		}
	}
	return 0;
}

/// st_ai_met(side, &armour, &air, &foot, &siege): what it has seen of the enemy lately, for its bots' classes (st_bots); 0 when a person leads.
public nat_met(plugin, params)
{
	new side = get_param(1);
	if (!St_IsSide(side) || !st_ai_commander(side) || oldplan(side) || get_pcvar_num(g_cv_classes) < 1)
	{
		return 0;
	}
	new Float:car = get_gametime() - g_avt[side];
	set_param_byref(2, max(g_arm[side], (g_avt[side] > 0.0 && car >= 0.0 && car < 120.0) ? 1 : 0));   // a buggy is one too: on foot only the Heavies stop it
	set_param_byref(3, g_fly[side]);
	set_param_byref(4, g_foot[side]);
	set_param_byref(5, (g_op[side] != ST_AIO_NONE && g_op[side] != ST_AIO_BACK && g_okind[side] == ST_AIT_BUILDING) ? 1 : 0);
	return 1;
}

/// st_ai_spawn(id): the spawn point a dead bot of an AI-led side is wanted at, 0 the front's. A person is never asked for.
public nat_spawn(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id > g_maxplayers || !is_user_bot(id))
	{
		return 0;
	}
	new side = st_side(id);
	if (!St_IsSide(side) || !st_ai_commander(side))
	{
		return 0;
	}
	return g_spn[side][back_for(id, side)];
}

/// What a dead bot of the side comes back for: ST_ASP_*.
back_for(id, side)
{
	return StAp_SpawnFor(id, tsm_class_of(id) == tsm_class_of_perk(TSM_PERK_ENGINEER), g_spn[side][ST_ASP_HELP] ? g_tfoes[side] : 0, g_spn[side][ST_ASP_ATTACK] != 0,
		g_spn[side][ST_ASP_BUILD] != 0);
}

public nat_zone(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id > g_maxplayers || !is_user_bot(id))
	{
		return 0;
	}
	new side = st_side(id);
	if (!St_IsSide(side) || !st_ai_commander(side))
	{
		return 0;
	}
	new w = back_for(id, side), z = g_zsp[side][w];
	if (!z || !StAp_ZoneBack(id, g_zspd[side][w], g_spd[side][w], g_vidle[side]))
	{
		return 0;
	}
	g_zback[side]++;
	return z;
}
