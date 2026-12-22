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
#include <st_field>
#include <st_squads>
#include <st_lance>
#include <st_aicmdr>
#include <st_side>

#pragma semicolon 1

#define PLUGIN  "Strategy AI Commander"
#define VERSION "1.0"
#define AUTHOR  "HAVOC 9"

#define SA_TICK     0.1
#define SA_TASK     77310
#define SA_NODES    16000          // points of the drive net
#define SA_LINKS    130000         // its links, each way one
#define SA_LINES    500            // lines of its file read a tick
#define SA_SPREAD   900            // points a way field grows by a tick
#define SA_CELL     512.0          // the grid the nearest point is looked up in
#define SA_GRID     128
#define SA_ENTS     8192
#define SA_UNITS    96
#define SA_FOES     48
#define SA_FRAMES   8
#define SA_SPOTS    64
#define SA_FAILS    8
#define ST_SLOTS    129            // player ids 1..128
#define SA_LEG      3200.0         // a soldier's leg
#define SA_NEAR     900.0          // at the rally point
#define SA_LANES    128            // pieces of the ways out of the base it keeps open
#define SA_LANE     14             // ... so many of the net's steps long
#define SA_ROOM     200            // half of what a way out needs: the tank is 170 wide and turns
#define SA_THREAT   1800.0         // an enemy this near a thing of ours threatens it
#define SA_PROBES   4              // places tried a job
#define SA_HOME     4500.0         // this near the truck a vehicle is still at the base
#define SA_FORWARD  14             // no barracks of its own nearer the enemy's base than so many of the net's steps
#define SA_ORDERS   16             // orders given a job, at the most

// the way fields
#define SA_F_BASE   0              // + side - 1: to that side's base
#define SA_F_OP     2              // + side - 1: to its operation's target
#define SA_F_FLANK  4              // ... to its flank's point
#define SA_F_DEF    6              // ... to what its reserve defends
#define SA_F_SECOND 8              // ... to its second group's zone
#define SA_FIELDS   10

// a unit's role
#define SA_R_FREE   0
#define SA_R_OP     1
#define SA_R_FLANK  2
#define SA_R_RES    3
#define SA_R_BUILD  4
#define SA_R_DRIVE  5
#define SA_R_GUN    6
#define SA_R_TRUCK  7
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
new bool:g_on[3];
new Float:g_next[3];
new g_job[3];
new Float:g_began[3];
new g_cycle[3];
// what stands
new g_zown[3], g_zfree[3];         // zones held, zones nobody holds
new g_bar[3], g_ref[3], g_fac[3], g_lab[3], g_dep[3];   // finished ones
new g_frn[3], g_fre[3][SA_FRAMES];
new g_front[3];                    // its zone nearest the enemy's base
new g_kbld[3];                     // enemy buildings it knows
new Float:g_bhp[ST_MAX_BUILDINGS + 1];
new Float:g_fsince[ST_MAX_BUILDINGS + 1];   // since when it is a frame (0: it is none), for the log
// what threatens it
new g_danger[3];                   // 0 to 100
new g_tfoes[3];                    // the worst threat: enemies there (0 none), its place and name
new Float:g_tat[3][3];
new g_tname[3][40];
// the enemy as the side sees it
new g_fn[3], Float:g_fpos[3][SA_FOES][3], g_fwt[3][SA_FOES];
new g_zmem[3][ST_MAX_ZONES + 1];   // enemies remembered in a zone (tenths)
new g_bmem[3];                     // ... round the enemy's buildings
new g_arm[3], g_foot[3];           // armour and infantry seen lately
new Float:g_decay[3];
new g_losses[3];
// its men
new g_un[3], g_ul[3][SA_UNITS], g_uk[3][SA_UNITS];
new g_bots[3];
new g_role[SA_ENTS], g_rser[SA_ENTS], g_rarg[SA_ENTS], g_rop[SA_ENTS];
new Float:g_rat[SA_ENTS];          // when it got the role
new Float:g_bat[130][2], Float:g_bsince[130], Float:g_bno[130];   // a builder: where it stood last, since when, not one again before
new Float:g_sat[SA_ENTS][2];       // where it stood when it last got on, and when
new Float:g_ssince[SA_ENTS];
new Float:g_hpos[3][3];           // where a side's home is (its truck)
new g_slev[SA_ENTS];              // how often in a row it was found hanging there
new Float:g_sback[SA_ENTS];        // on its way out of a corner until then
new Float:g_sshort[SA_ENTS];       // short legs until then
new Float:g_onext[SA_ENTS];        // its next order at the earliest
new g_ser[3];
new g_ocur[3];                     // the orders' round robin
// building
new g_want[3], g_wscore[3], g_wkind[3], g_wtry[3], Float:g_wsince[3];
new Float:g_wblock[3][ST_AIW_KINDS + 1];
new bool:g_wspot[3], Float:g_wat[3][3], Float:g_wyaw[3];
new g_ncur[3], g_nbest[3], Float:g_nbestd[3], g_nfree[3], g_nnow[3];
new g_sn[3], g_snode[3][SA_SPOTS], g_scount[3][SA_SPOTS], bool:g_sused[3][SA_SPOTS], Float:g_syaw[3][SA_SPOTS];
// a barracks toward the front: the points it could stand at, from the foremost one; why the last places tried were refused
new g_fw[ST_SIDES + 1][SA_SPOTS], g_fwn[ST_SIDES + 1], g_wwhy[ST_SIDES + 1][32], Float:g_leap[ST_SIDES + 1];
// the operation
new g_op[3], g_okind[3], g_oid[3], g_oent[3], Float:g_oat[3][3], g_oname[3][40];
new bool:g_oplan[3];               // the target is chosen, its field grows
new Float:g_osince[3], g_oser[3], g_ostart[3], g_oneed[3], Float:g_orally[3][3], bool:g_oflank[3], Float:g_ofpt[3][3];
new g_obars[3];                     // enemy buildings left in the zone it attacks (12.2)
new Float:g_idle_log[3];
new Float:g_onext_op[3];
new g_ohave[3], g_onear[3], g_ofl[3];
new bool:g_omus[ST_SIDES + 1], Float:g_ogo[ST_SIDES + 1][3], Float:g_ogop[ST_SIDES + 1];   // it musters at its barracks first; then the rally point, and the patience there
new g_omen[ST_SIDES + 1], g_othere[ST_SIDES + 1];   // of the force: the men on their feet, and those of them at the rally point
new g_xkey[3][SA_FAILS], g_xn[3][SA_FAILS], Float:g_xuntil[3][SA_FAILS];
new Float:g_gather[3];
// the second group: with men to spare a part of them goes against another zone meanwhile
new g_2zone[ST_SIDES + 1], g_2size[ST_SIDES + 1], Float:g_2since[ST_SIDES + 1], Float:g_2next[ST_SIDES + 1], Float:g_2at[ST_SIDES + 1][3];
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
new Float:g_vsince[ST_VEH_MAX + 1], g_vent[ST_VEH_MAX + 1], bool:g_vrep[ST_VEH_MAX + 1], Float:g_vheld[ST_VEH_MAX + 1];
new g_vn[3], g_vforce[3];
new Float:g_vnext[3];
// the truck
new g_tdrv[3], Float:g_tnext[3], bool:g_tgo[3], Float:g_tto[3][3], g_ttry[3], Float:g_tsince[3];
new Float:g_lnext_try[3];
// words
new Float:g_say[3];
new bool:g_hints_off[ST_SLOTS], Float:g_hint_at[ST_SLOTS], g_hint_last[ST_SLOTS];
new g_mkind[3][3], Float:g_mat[3][3][3];
new g_cworst[SA_JOBS + 2], g_csum[SA_JOBS + 2], g_ccount[SA_JOBS + 2];   // cost_note's
new Float:g_farok[3];              // from when one builder may be sent far away again
new g_omid[3], g_hung[3], g_hops[3];           // men walked back from a corner they hung on, and moved on from one
new g_mend[SA_ENTS];                           // the vehicle whose track a gunner is out to put back
new g_onfoot[3];                               // of the attack under way: the most men on foot near its target at once
new Float:g_ridet[SA_ENTS], g_ride[SA_ENTS];    // a man sent to ride in a vehicle: when, and in which
new Float:g_vstill[ST_VEH_MAX + 1], Float:g_vwas[ST_VEH_MAX + 1][3], g_rode[3];   // since when a vehicle stands, where it was; men who rode
new g_joined[3];                               // men and vehicles who joined an attack under way
new g_count[3][8];                 // for amx_st_ai: buildings, research, squads, vehicles, operations, won, lost, stalls

new g_cv_diff, g_cv_sdiff[3], g_cv_aggr, g_cv_hints, g_cv_every, g_cv_log, g_cv_veh;
new g_maxplayers, bool:g_core = true, bool:g_missing;
new g_logfile[96];

new const g_kname[ST_AIW_KINDS + 1][] = { "nothing", "barracks", "refinery", "armory", "tower", "lab", "factory", "depot", "forward barracks", "barricade", "radar mast" };
// by ST_BLD_* (st_building_info's kinds, not the ST_KIND_* of the place menu)
new const g_bname[13][] = { "building", "barracks", "refinery", "armory", "factory", "lab", "radar mast", "depot", "helipad", "tower", "rocket tower", "sentry", "pad" };
new const g_kkind[ST_AIW_KINDS + 1] = { 0, ST_KIND_BARRACKS, ST_KIND_REFINERY, ST_KIND_ARMORY, ST_KIND_TOWER, ST_KIND_LAB, ST_KIND_FACTORY,
	ST_KIND_DEPOT, ST_KIND_BARRACKS, ST_KIND_BARRIER, ST_KIND_RADAR };
new const g_opname[][] = { "no operation", "gathering", "flanking", "attacking", "falling back" };
new const g_rolename[][] = { "free", "attack", "flank", "reserve", "build", "driver", "gunner", "truck" };

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_aicmdr");
	register_native("st_ai_log", "nat_log");
	register_native("st_ai_state", "nat_state");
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
	g_cv_aggr     = register_cvar("st_ai_aggression",   "50");   // 0 careful to 100 bold
	g_cv_hints    = register_cvar("st_ai_hints",        "60");   // seconds between two hints to a player (0: none)
	g_cv_every    = register_cvar("st_ai_notice_every", "25");   // seconds between two lines of its plan to a side
	g_cv_log      = register_cvar("st_ai_log",          "0");    // 1: its decisions to logs\st_ai
	g_cv_veh      = register_cvar("st_ai_vehicles",     "1");    // 0: it orders and crews no vehicles
	register_clcmd("say .aihints", "cmd_hints");
	register_clcmd("say_team .aihints", "cmd_hints");
	register_clcmd("st_aihints", "cmd_hints", 0, "- the AI commander's hints to you, on or off");
	register_concmd("amx_st_ai", "cmd_status", ADMIN_KICK, "- STRATEGY: what the AI commanders see, want and do");
	register_event("DeathMsg", "ev_death", "a");
	set_task(SA_TICK, "task_tick", SA_TASK, _, _, "b");
	net_open();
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
	new text[256];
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
			for (new side = 1; side <= 2; side++)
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
		}
	}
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
	if (g_fgoal[f] == n && (g_fready[f] || g_fwant[f] || g_bf == f))
	{
		return;
	}
	g_fgoal[f] = n;
	g_fready[f] = false;
	g_fwant[f] = true;
	if (g_bf == f)
	{
		g_bf = -1;   // begun for the old goal
	}
}

/// Grows the field at work by some points, or takes up the next one asked for.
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
	for (new i = 0; i < SA_SPREAD && g_bhead < g_btail; i++)
	{
		new n = g_bq[g_bhead++], d = g_field[f][n] + 1;
		for (new l = g_nhead[n]; l; l = g_lnext[l])
		{
			new m = g_lto[l];
			if (g_field[f][m] < 0)
			{
				g_field[f][m] = d;
				g_bq[g_btail++] = m;
			}
		}
	}
	if (g_bhead >= g_btail)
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
	for (new l = g_nhead[n]; l; l = g_lnext[l])
	{
		if (g_field[f][g_lto[l]] == d - 1)
		{
			return g_lto[l];
		}
	}
	return 0;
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
	static ticks;
	ticks++;
	new side = 1 + (ticks & 1);
	if (!g_on[side])
	{
		if (!st_ai_commander(side))
		{
			return;
		}
		side_begin(side);   // it held the chair as play began
	}
	if (ticks % 4 < 2)
	{
		ms = tickcount();
		build_strokes(side);
		mend_tracks(side, now);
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
			return (w == ST_AIW_TOWER || w == ST_AIW_BARRICADE) ? SA_C_GUARD : SA_C_BASE;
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
	ailog(side, "vehicles with a driver still at the base: %d of %d", crewed, g_vn[side]);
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
			research_job(side);
		}
		case SA_J_SQUADS:
		{
			new pool = st_pool_get(side);
			squad_job(side);
			paid(side, SA_C_SQUAD, pool);
			pool = st_pool_get(side);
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
			op_job(side, now);
			second_job(side, now);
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
	g_oplan[side] = false;
	g_oser[side]++;
	g_onext_op[side] = now + 20.0;
	g_2zone[side] = 0;
	g_2next[side] = now + 60.0;
	g_want[side] = 0;
	g_wspot[side] = false;
	g_wtry[side] = 0;
	g_nnow[side] = 0;
	g_nfree[side] = 0;
	g_ncur[side] = 0;
	g_nbest[side] = 0;
	g_danger[side] = 0;
	g_tfoes[side] = 0;
	g_arm[side] = 0;
	g_foot[side] = 0;
	g_bmem[side] = 0;
	g_losses[side] = 0;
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
	g_paidmin[side] = 0;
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
	new Float:none[3];
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i];
		if (g_role[e] == SA_R_DRIVE)
		{
			st_unit_order(e, ST_ORDER_HOLD, none);
		}
		else if (g_role[e] != SA_R_FREE && g_role[e] != SA_R_GUN)
		{
			st_unit_order(e, ST_ORDER_RELEASE, none);
		}
		g_role[e] = SA_R_FREE;
	}
	st_ai_truck_driver(side, 0);
	ailog(side, "the AI leaves the chair");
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
		side_end(1, false);
		side_end(2, false);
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

sense_assets(side, Float:now)
{
	new foe = 3 - side, worst = 0;
	g_zown[side] = 0;
	g_zfree[side] = 0;
	g_bar[side] = g_ref[side] = g_fac[side] = g_lab[side] = g_dep[side] = 0;
	g_frn[side] = 0;
	g_kbld[side] = 0;
	g_front[side] = 0;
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
				g_front[side] = z;
				fd = d;
			}
			threat(side, seen / 10 + (st_zone_taker(z) == foe ? 4 : 0), at, name, worst);
		}
		else if (owner == 0)
		{
			g_zfree[side]++;
		}
	}
	new most = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, bs, ent, kind, alive, ready) || !alive || !pev_valid(ent))
		{
			continue;
		}
		if (bs == foe)
		{
			if (st_side_knows_building(side, b))
			{
				g_kbld[side]++;
			}
			continue;
		}
		if (bs != side)
		{
			continue;
		}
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
			default:
			{
				copy(name, charsmax(name), "our base");
			}
		}
		new foes = foes_near(side, at, SA_THREAT);
		if (hurt)
		{
			foes += 4;   // it is being hit, whoever does it
		}
		threat(side, foes + (foes > 0 && kind == ST_BLD_BARRACKS ? 2 : 0), at, name, worst);
	}
	new truck = st_truck_ent(side);
	if (truck > 0 && pev_valid(truck) && st_truck_alive(side))
	{
		new Float:at[3];
		pev(truck, pev_origin, at);
		new foes = foes_near(side, at, SA_THREAT);
		threat(side, foes > 0 ? foes + 3 : 0, at, "the command truck", worst);
	}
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
	}
}

/* ---- who is there ------------------------------------------------------------------------------------------------------------ */

sense_foes(side, Float:now)
{
	#pragma unused now
	new foe = 3 - side, n = 0, foot = 0, armour = 0;
	for (new p = 1; p <= g_maxplayers && n < SA_FOES; p++)
	{
		if (is_user_alive(p) && st_side(p) == foe && st_side_sees(side, p) && !st_vehicle_seat(p))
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
	new most = min(st_vehicle_max(), ST_VEH_MAX);
	for (new h = 1; h <= most && n < SA_FOES; h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax;
		if (!st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive || vs != foe || !st_side_sees_vehicle(side, h) || !pev_valid(ent))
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
		if (type != ST_VEH_BUGGY)
		{
			armour++;
		}
	}
	g_fn[side] = n;
	g_arm[side] = max(g_arm[side], armour);
	g_foot[side] = max(g_foot[side], foot);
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
	new frames, forward_have = 0, best = 0, bs = 0;
	new minutes = st_play_seconds() / 60, pool = st_pool_get(side);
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
		forward_have = have;
		new s = StAi_BuildScore(w, forward_have, cap, g_bar[side], g_ref[side], g_fac[side], g_nnow[side], g_danger[side], g_vn[side], minutes, pool);
		if (s > bs)
		{
			bs = s;
			best = w;
		}
	}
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
			ailog(side, "wants a %s (score %d; pool %d, frames %d)", g_kname[best], bs, pool, frames);
		}
		g_want[side] = best;
		g_wkind[side] = g_kkind[best];
		g_wtry[side] = 0;
		g_wspot[side] = false;
		g_wsince[side] = now;
		g_sn[side] = 0;
		for (new k = 0; k < 32; k++)
		{
			g_wwhy[side][k] = 0;
		}
		if (best == ST_AIW_TOWER || best == ST_AIW_BARRICADE)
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
		if (foes_near(side, at, SA_THREAT) > 0)
		{
			continue;   // not under the enemy's guns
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
	new why = st_ai_place(side, g_wkind[side], at, yaw, true);
	if (why == ST_PLACE_OK)
	{
		g_count[side][0]++;
		ailog(side, "places a %s at %.0f %.0f %.0f (try %d, pool %d)", g_kname[w], at[0], at[1], at[2], g_wtry[side], st_pool_get(side));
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

place_job(side, Float:now)
{
	node_scan(side);
	new w = g_want[side];
	if (!w || st_truck_state(side) != ST_TRUCK_DEPLOYED)
	{
		return;
	}
	new f = SA_F_BASE + 2 - side;
	if (g_net && w != ST_AIW_REFINERY && !g_fready[f] && (g_fwant[f] || g_bf == f))
	{
		return;   // the ways out are not known yet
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
		if (++g_wtry[side] > 120 || !candidate(side, w, g_wtry[side], at, yaw))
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
}

lane_from(side, const Float:from[3])
{
	new start = node_near(from);
	for (new k = 0; k < 2 && start; k++)
	{
		new f = k ? SA_F_OP + side - 1 : SA_F_BASE + 2 - side, n = start;
		if (!g_fready[f])
		{
			continue;
		}
		new x = floatround(from[0]), y = floatround(from[1]);
		for (new i = 0; i < SA_LANE && n && g_ln[side] < SA_LANES; i++)
		{
			new j = g_ln[side]++;
			g_lane[side][j][0] = x;
			g_lane[side][j][1] = y;
			x = floatround(g_nx[n]);
			y = floatround(g_ny[n]);
			g_lane[side][j][2] = x;
			g_lane[side][j][3] = y;
			n = field_next(f, n);
		}
	}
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
		if (!StAi_WayOpen(g_lane[side][i][0], g_lane[side][i][1], g_lane[side][i][2], g_lane[side][i][3], x, y, half, SA_ROOM))
		{
			return false;
		}
	}
	if (w == ST_AIW_BARRICADE)
	{
		return true;
	}
	// a factory's way from its pad to the net and on
	new pn = 0, px[8], py[8];
	if (w == ST_AIW_FACTORY)
	{
		new Float:p[3];
		p = at;
		p[0] += floatcos(yaw, degrees) * float(ST_FACTORY_PAD);
		p[1] += floatsin(yaw, degrees) * float(ST_FACTORY_PAD);
		new f = SA_F_BASE + 2 - side, n = g_fready[f] ? node_near(p) : 0;
		px[pn] = floatround(p[0]);
		py[pn++] = floatround(p[1]);
		while (n && pn < sizeof px)
		{
			px[pn] = floatround(g_nx[n]);
			py[pn++] = floatround(g_ny[n]);
			n = field_next(f, n);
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
		for (new i = 1; i < pn; i++)
		{
			if (!StAi_WayOpen(px[i - 1], py[i - 1], px[i], py[i], ox, oy, oh, 120))
			{
				return false;
			}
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
	new Float:home[3];
	pev(truck, pev_origin, home);
	yaw = float(random(4) * 90);
	if (w == ST_AIW_REFINERY)
	{
		// the best node of the last look, then any other
		new n = (try == 1 && g_nbest[side]) ? g_nbest[side] : try - 1;
		new Float:rich, zone, base, name[8];
		if (n < 1)
		{
			n = 1;
		}
		return n <= st_node_count() && st_node_info(n, at, rich, zone, base, name, charsmax(name)) != 0;
	}
	if (w == ST_AIW_TOWER || w == ST_AIW_BARRICADE)
	{
		if (!g_sn[side])
		{
			// no net: a ring toward the enemy
			if (try > 40)
			{
				return false;
			}
			new Float:eb[3], Float:y, Float:bb[4], Float:r;
			st_base_info(3 - side, eb, y, bb, r);
			new Float:a = floatatan2(eb[1] - home[1], eb[0] - home[0], degrees) + random_float(-60.0, 60.0);
			new Float:d = random_float(600.0, 2200.0);
			at[0] = home[0] + floatcos(a, degrees) * d;
			at[1] = home[1] + floatsin(a, degrees) * d;
			at[2] = home[2] + 64.0;
			yaw = float(floatround(a / 15.0) * 15);
			return true;
		}
		new i = spot_best(side);
		if (i < 0)
		{
			return false;
		}
		node_at(g_snode[side][i], at);
		// beside the way, never on it: the side's own vehicles and men use it too. A barrier not near home at all
		new Float:off = random_float(240.0, 380.0) * (random(2) ? 1.0 : -1.0);
		at[0] += floatcos(g_syaw[side][i] + 90.0, degrees) * off;
		at[1] += floatsin(g_syaw[side][i] + 90.0, degrees) * off;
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
	if (w == ST_AIW_FORWARD && g_fready[SA_F_BASE + 2 - side])
	{
		if (try == 1)
		{
			forward_list(side);
		}
		if (g_fwn[side] < 1 || try > 60)
		{
			return false;
		}
		node_at(g_fw[side][random(g_fwn[side])], at);
		at[0] += random_float(-90.0, 90.0);
		at[1] += random_float(-90.0, 90.0);
		if (foes_near(side, at, 2500.0) > 0)
		{
			at[2] += 9000.0;   // no: the next try
		}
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
		if (g_ndeg[n] < 5)
		{
			at[2] += 9000.0;   // a narrow way: left open for the vehicles
		}
	}
	return true;
}

/// Its finished barracks nearest the enemy's base by the ways (0 none), the one a leap forward can do without (never the start one; 0
/// none), and how many are finished.
foremost(side, &rear, &n)
{
	new f = SA_F_BASE + 2 - side, best = 0, bf = 0, rf = 0, home = 0, hf = -1, most = min(st_building_max(), ST_MAX_BUILDINGS);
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

/// The open points a barracks' reach (st_build_radius_barracks) round the foremost barracks that lie nearest the enemy's base by the ways.
forward_list(side)
{
	new f = SA_F_BASE + 2 - side, rear, n, ent = foremost(side, rear, n);
	g_fwn[side] = 0;
	if (!ent || !g_fready[f])
	{
		return;
	}
	new Float:p[3], Float:reach = floatmax(get_cvar_float("st_build_radius_barracks") - 130.0, 600.0);
	pev(ent, pev_origin, p);
	new q = node_near(p), from = q ? g_field[f][q] : -1, low = from - 1;
	for (new pass = 0; pass < 2; pass++)
	{
		for (new i = 1; i <= g_nn && g_fwn[side] < SA_SPOTS; i++)
		{
			new steps = g_field[f][i];
			if (steps < SA_FORWARD || steps > low + (pass ? 3 : -1) || steps >= from - 1 || g_ndeg[i] < 6 || floatabs(g_nx[i] - p[0]) > reach || floatabs(g_ny[i] - p[1]) > reach)
			{
				continue;
			}
			new Float:x = g_nx[i] - p[0], Float:y = g_ny[i] - p[1];
			if (x * x + y * y > reach * reach)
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

/// The points the enemy's ways to the side's things pass, the last stretch of each, and how many ways pass each.
spots_of_ways(side)
{
	g_sn[side] = 0;
	new f = SA_F_BASE + 2 - side;   // the enemy's base
	if (!g_fready[f])
	{
		return;
	}
	new most = min(st_building_max(), ST_MAX_BUILDINGS), Float:p[3];
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && bs == side && alive && pev_valid(ent) && kind != ST_BLD_MG_TOWER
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
				g_scount[side][k] = 0;
				g_sused[side][k] = false;
				g_syaw[side][k] = floatatan2(g_ny[m] - g_ny[n], g_nx[m] - g_nx[n], degrees);
			}
			g_scount[side][k]++;
		}
		n = m;
	}
}

/// The best spot not used up, -1 none.
spot_best(side)
{
	new best = -1, bs = 0, most = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new i = 0; i < g_sn[side]; i++)
	{
		if (g_sused[side][i])
		{
			continue;
		}
		new Float:at[3], towers = 0;
		node_at(g_snode[side][i], at);
		for (new b = 1; b <= most; b++)
		{
			new bs2, ent, kind, bool:alive, bool:ready;
			if (st_building_info(b, bs2, ent, kind, alive, ready) && alive && bs2 == side && kind == ST_BLD_MG_TOWER && pev_valid(ent))
			{
				new Float:o[3];
				pev(ent, pev_origin, o);
				if (flat(o, at) < 700.0)
				{
					towers++;
				}
			}
		}
		new s = StAi_ChokeScore(g_scount[side][i], g_ndeg[g_snode[side][i]], towers) + 200;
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
		if (e <= g_maxplayers && g_role[e] == SA_R_BUILD && is_user_alive(e) && pev_valid(g_rarg[e]))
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
			if (!human && StAi_MendsTrack(off, foes_near(side, at, 1500.0)) && st_vehicle_unboard(e))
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

research_job(side)
{
	new pct, name[32];
	if (g_lab[side] < 1 || st_build_research(side, pct, name, charsmax(name)))
	{
		return;
	}
	new best = 0, bs = 0, bcost = 0, bname[32];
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
		new s = StAi_ResearchScore(item, g_arm[side], g_foot[side], g_fac[side], g_losses[side], g_kbld[side], g_ref[side]);
		if (s > bs)
		{
			best = item;
			bs = s;
			bcost = cost;
			copy(bname, charsmax(bname), name);
		}
	}
	if (best && purse(side, bs) >= bcost && st_ai_research(side, best) == ST_PLACE_OK)
	{
		g_count[side][1]++;
		ailog(side, "researches %s (score %d; armour seen %d, foot %d)", bname, bs, g_arm[side], g_foot[side]);
	}
}

/* ---- squads ------------------------------------------------------------------------------------------------------------------- */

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
	if (StAi_ForceWave(waiting, living, purse(side, 700) - cost, g_danger[side], g_op[side] == ST_AIO_GO) && st_force_wave(side))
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
crew_pick(side, const Float:at[3], bool:gunner)
{
	new best = 0, Float:bd = 0.0;
	for (new i = 0; i < g_un[side]; i++)
	{
		new e = g_ul[side][i], role = g_role[e];
		new bool:bot = g_uk[side][i] == ST_UNIT_BOT;
		if ((gunner && !bot) || role >= SA_R_BUILD || (bot && st_vehicle_seat(e)))
		{
			continue;
		}
		if ((role == SA_R_OP || role == SA_R_FLANK) && g_op[side] >= ST_AIO_SPLIT && g_rop[e] == g_oser[side])
		{
			continue;   // in the fight
		}
		new Float:o[3];
		pev(e, pev_origin, o);
		new Float:d = flat(o, at) + (bot && !gunner ? 1500.0 : 0.0);   // a bot at the gun is worth more than at the wheel
		if (d < 7000.0 && (!best || d < bd))
		{
			best = e;
			bd = d;
		}
	}
	return best;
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

vehicle_job(side, Float:now)
{
	new most = min(st_vehicle_max(), ST_VEH_MAX);
	g_vn[side] = 0;
	g_vforce[side] = 0;
	for (new h = 1; h <= most; h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax;
		if (!st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive || vs != side || type == ST_VEH_TRUCK || !pev_valid(ent))
		{
			continue;
		}
		g_vn[side]++;
		if (g_vent[h] != ent)
		{
			g_vent[h] = ent;
			g_vsince[h] = now;
			g_vstill[h] = now;
			g_vrep[h] = false;
		}
		new Float:stood[3];
		pev(ent, pev_origin, stood);
		if (flat(stood, g_vwas[h]) > 120.0)
		{
			g_vwas[h] = stood;
			g_vstill[h] = now;
		}
		if (type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_WALKER)
		{
			continue;   // a player's to use
		}
		new bool:human, drv = driver_of(side, ent, human);
		if (human)
		{
			continue;   // a person's: never touched
		}
		new Float:at[3];
		pev(ent, pev_origin, at);
		new pct = hpmax > 0.0 ? floatround(hp * 100.0 / hpmax) : 100;
		new bool:rep = StAi_Repair(g_vrep[h], pct);
		if (rep != g_vrep[h])
		{
			g_vrep[h] = rep;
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
				e = crew_pick(side, at, false);
				if (e && st_unit_order(e, ST_ORDER_DRIVE, at, ent) == ST_ORDER_GIVEN)
				{
					set_role(e, SA_R_DRIVE, ent);
					ailog(side, "unit %d takes the wheel of vehicle %d (type %d)", e, ent, type);
				}
			}
			continue;
		}
		if (g_role[drv] != SA_R_DRIVE || g_rarg[drv] != ent)
		{
			set_role(drv, SA_R_DRIVE, ent);
		}
		g_vforce[side] += StAi_VehicleForce(type);
		if (!(crew & 2))
		{
			new e = crew_coming(side, ent, SA_R_GUN);
			if (e && now - g_rat[e] > 60.0)
			{
				set_role(e, SA_R_FREE);
				e = 0;
			}
			if (!e && now >= g_vheld[h] && !human_near(side, at, 350.0))
			{
				e = crew_pick(side, at, true);
				new Float:o[3];
				if (e)
				{
					pev(e, pev_origin, o);
				}
				if (e && flat(o, at) < (flat(at, g_hpos[side]) < SA_HOME ? 6000.0 : 3000.0) && st_unit_order(e, ST_ORDER_BOARD, at, ent) == ST_ORDER_GIVEN)
				{
					set_role(e, SA_R_GUN, ent);
				}
			}
		}
	}
	vehicle_orders(side, now);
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
	new most = StAi_VehicleMost(difficulty(side), g_bots[side], get_cvar_num("st_veh_max"), st_pool_get(side));
	if (st_pool_get(side) > 1500)
	{
		most = min(most + 3, max(get_cvar_num("st_veh_max"), 1));   // credits to spare
	}
	if (g_vn[side] >= most)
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
		new s = StAi_VehicleScore(chassis, have, g_vn[side], g_arm[side], g_foot[side], crews, g_op[side] != ST_AIO_NONE, StAi_Rich(st_pool_get(side)));
		s = s * 2 + min(cost, 1200) / 40;
		if (s > bs && s > 40)
		{
			best = d;
			bs = s;
			bcost = cost;
			copy(bname, charsmax(bname), name);
		}
	}
	g_missing = false;
	if (best && purse(side, bs + 60) >= bcost && st_ai_order(side, best) == ST_FAC_OK && !g_missing)
	{
		g_count[side][3]++;
		ailog(side, "orders a %s (%d credits, score %d; %d vehicles)", bname, bcost, bs, g_vn[side]);
	}
}

public st_vehicle_built(ent, side, requester)
{
	new h = st_vehicle_of(ent);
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
	if (side >= 1 && side <= 2 && g_on[side])
	{
		g_losses[side]++;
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
	g_xuntil[side][slot] = now + 240.0;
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

op_pick(side)
{
	new foe = 3 - side, best = 0, bs = -9999;   // however poor, the best there is: a side that waits never wins
	new aggr = StAi_Push(aggression(), StAi_Rich(st_pool_get(side))), zones = min(st_zone_count(), ST_MAX_ZONES), theirs = 0;
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) == foe)
		{
			theirs++;
		}
	}
	new lead = clamp(g_zown[side] - theirs + 20, 0, 40);
	new foes_best = 0;
	for (new z = 1; z <= zones; z++)
	{
		new owner = st_zone_owner(z);
		if (owner == side || z == g_2zone[side] || (!st_zone_can_take(z, side) && !(owner == 0 && st_zone_defenders(z) > 0)))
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
		new worth = owner == foe ? 70 : 30, nodes = st_node_count();
		for (new n = 1; n <= nodes; n++)
		{
			new Float:na[3], Float:rich, nz, home, nm[4];
			if (st_node_info(n, na, rich, nz, home, nm, charsmax(nm)) && nz == z)
			{
				worth += 30;
			}
		}
		if (base == foe)
		{
			worth += 20 + aggr / 2;
		}
		new bars = st_zone_barring(z, side);   // the enemy's buildings there have to go first (12.2)
		worth = max(worth - min(bars, 6) * 5, 20);
		new foes = max(g_zmem[side][z] / 10, st_zone_defenders(z)) + min(bars, 5);
		new s = StAi_TargetScore(ST_AIT_ZONE, worth, steps_from_ours(side, at), foes, fail_count(side, op_key(ST_AIT_ZONE, z)), lead, aggr) + random(12);
		if (s > bs)
		{
			best = op_key(ST_AIT_ZONE, z);
			bs = s;
			foes_best = foes;
			op_target(side, ST_AIT_ZONE, z, 0, at, name);
		}
	}
	new most = min(st_building_max(), ST_MAX_BUILDINGS), known = 0;
	for (new b = 1; b <= most; b++)
	{
		new bside, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, bside, ent, kind, alive, ready) || !alive || bside != foe || !pev_valid(ent))
		{
			continue;
		}
		if (!st_side_knows_building(side, b) && g_zown[side] < zones)
		{
			continue;   // with every zone its own there is nowhere left to hide a building
		}
		known++;
		new Float:at[3], worth = 60, name[40];
		pev(ent, pev_origin, at);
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
		new s = StAi_TargetScore(ST_AIT_BUILDING, worth, steps_from_ours(side, at), foes, fail_count(side, op_key(ST_AIT_BUILDING, b)), lead, aggr) + random(12);
		if (s > bs)
		{
			best = op_key(ST_AIT_BUILDING, b);
			bs = s;
			foes_best = foes;
			op_target(side, ST_AIT_BUILDING, b, ent, at, name);
		}
	}
	new truck = st_truck_ent(foe);
	if (truck > 0 && pev_valid(truck) && st_truck_alive(foe) && st_side_knows_truck(side))
	{
		known++;
		new Float:at[3];
		pev(truck, pev_origin, at);
		new foes = foes_near(side, at, 2000.0) + g_bmem[side] / 10;
		new s = StAi_TargetScore(ST_AIT_TRUCK, 180, steps_from_ours(side, at), foes, fail_count(side, op_key(ST_AIT_TRUCK, 1)), lead, aggr) + random(12);
		if (s > bs)
		{
			best = op_key(ST_AIT_TRUCK, 1);
			bs = s;
			foes_best = foes;
			op_target(side, ST_AIT_TRUCK, 1, truck, at, "the enemy command truck");
		}
	}
	if (!known || !best)
	{
		// nothing of the enemy's base found yet: go and look (where that base lies is on everybody's map)
		new Float:at[3], Float:yaw, Float:bb[4], Float:r;
		if (st_base_info(foe, at, yaw, bb, r))
		{
			new s = StAi_TargetScore(ST_AIT_SCOUT, 140, steps_from_ours(side, at), g_bmem[side] / 10, fail_count(side, op_key(ST_AIT_SCOUT, 1)), lead, aggr);
			if (s > bs || !best)
			{
				best = op_key(ST_AIT_SCOUT, 1);
				bs = s;
				foes_best = g_bmem[side] / 10;
				op_target(side, ST_AIT_SCOUT, 1, 0, at, "the enemy base");
			}
		}
	}
	if (!best)
	{
		return 0;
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
	ailog(side, "plans to attack %s (score %d, foes %d, needs %d of %d + %d in vehicles)", g_oname[side], bs, foes_best, g_oneed[side], men, g_vforce[side]);
	return best;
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

/// Whether the operation's target is won (or gone by itself).
bool:op_done(side)
{
	new foe = 3 - side;
	switch (g_okind[side])
	{
		case ST_AIT_ZONE:
		{
			return st_zone_owner(g_oid[side]) == side;
		}
		case ST_AIT_BUILDING:
		{
			new bs, ent, kind, bool:alive, bool:ready;
			return !st_building_info(g_oid[side], bs, ent, kind, alive, ready) || !alive || bs != foe;
		}
		case ST_AIT_TRUCK:
		{
			return !st_truck_alive(foe);
		}
		case ST_AIT_SCOUT:
		{
			return g_kbld[side] > 0 || st_side_knows_truck(side) != false;
		}
	}
	return true;
}

/// The operation's force: how many are in it, how many at its rally point, how many of the flank at theirs.
op_measure(side)
{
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
			if (!h || g_vrep[h] || g_rop[e] != g_oser[side])
			{
				continue;
			}
			w = StAi_VehicleForce(pev(veh, pev_iuser1));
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
		if (flat(o, g_orally[side]) < SA_NEAR)
		{
			near += w;
			there += role != SA_R_DRIVE ? 1 : 0;
		}
		men += role != SA_R_DRIVE ? 1 : 0;
		mid += flat(o, g_orally[side]) < 5000.0 ? w : 0;
		foot += role != SA_R_DRIVE && flat(o, g_oat[side]) < 1500.0 && !(e <= g_maxplayers && st_vehicle_seat(e)) ? 1 : 0;
	}
	if (g_op[side] == ST_AIO_GO)
	{
		g_onfoot[side] = max(g_onfoot[side], foot);
	}
	g_ohave[side] = have;
	g_omen[side] = men;
	g_othere[side] = there;
	g_omid[side] = mid;
	g_ofl[side] = flank;
	g_onear[side] = g_op[side] == ST_AIO_SPLIT ? fnear : near;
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
		ailog(side, "%s: %d men on foot within 1500 of it at the most", g_oname[side], g_onfoot[side]);
		g_onfoot[side] = 0;
	}
	if (stage == ST_AIO_GO)
	{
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
	if (stage == ST_AIO_NONE)
	{
		mark(side, SA_M_ATTACK, 0, g_oat[side]);
		mark(side, SA_M_RALLY, 0, g_orally[side]);
		g_onext_op[side] = get_gametime() + (g_bots[side] > 0 ? 3.0 : 8.0);
		g_oser[side]++;
	}
}

op_job(side, Float:now)
{
	if (g_okind[side] == ST_AIT_BUILDING || g_okind[side] == ST_AIT_TRUCK || g_okind[side] == ST_AIT_SCOUT)
	{
		if (g_op[side] == ST_AIO_GO)
		{
			g_bmem[side] = max(foes_near(side, g_oat[side], 2500.0) * 10, g_bmem[side]);
		}
	}
	g_bmem[side] = g_bmem[side] * 97 / 100;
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
		if (!op_pick(side))
		{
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
		tell(side, false, "%s %s", g_oname[side], g_okind[side] == ST_AIT_ZONE ? "is ours." : (g_okind[side] == ST_AIT_SCOUT ? "is found." : "is down."));
		g_op[side] = ST_AIO_NONE;
		op_stage(side, ST_AIO_NONE);
		return;
	}
	if (g_okind[side] == ST_AIT_ZONE && g_op[side] == ST_AIO_GATHER && !st_zone_can_take(g_oid[side], side) && st_zone_defenders(g_oid[side]) <= 0)
	{
		op_stage(side, ST_AIO_NONE);   // the front moved: it cannot be taken any more
		return;
	}
	op_measure(side);
	if (g_op[side] == ST_AIO_GO && g_okind[side] == ST_AIT_ZONE)
	{
		new ent, bars = st_zone_barring(g_oid[side], side, 0, ent);
		if (bars < g_obars[side])
		{
			g_osince[side] = floatmin(g_osince[side] + 60.0 * float(g_obars[side] - bars), now);   // it gets on: more time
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

/// The second group is done (won, lost or not needed): its men go with the operation again (role_job).
second_end(side, const why[], Float:pause)
{
	ailog(side, "second group: %s %s", g_2name[side], why);
	g_2zone[side] = 0;
	g_2next[side] = get_gametime() + pause;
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
		if (now < g_2next[side] || (g_op[side] != ST_AIO_GATHER && g_op[side] != ST_AIO_GO) || g_danger[side] >= 40)
		{
			return;
		}
		g_2next[side] = now + 15.0;
		new size = StAi_SecondSize(men, g_oneed[side], difficulty(side));
		if (size <= 0)
		{
			return;
		}
		z = second_pick(side, size);
		if (!z)
		{
			return;
		}
		g_2zone[side] = z;
		g_2size[side] = size;
		g_2since[side] = now;
		g_2bars[side] = 99;
		field_ask(SA_F_SECOND + side - 1, g_2at[side]);
		ailog(side, "second group: %d of %d men go to %s meanwhile", size, men, g_2name[side]);
		tell(side, false, "A second group goes to %s meanwhile.", g_2name[side]);
		return;
	}
	if (st_zone_owner(z) == side)
	{
		tell(side, false, "%s is ours.", g_2name[side]);
		second_end(side, "is won", 5.0);
		return;
	}
	if (!st_zone_can_take(z, side))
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
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) == side && !(g_okind[side] == ST_AIT_ZONE && z == g_oid[side]))
		{
			new name[4], Float:at[3], Float:radius, Float:height, zb, start;
			st_zone_info(z, name, charsmax(name), at, radius, height, zb, start);
			new s = way_steps(f, at, g_oat[side]);
			if (s < best)
			{
				best = s;
				from = at;
			}
		}
	}
	new keep = g_okind[side] == ST_AIT_ZONE ? 8 : 11;   // so many steps short of the target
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
	g_op[side] = ST_AIO_GATHER;
	g_osince[side] = get_gametime();
	g_count[side][4]++;
	// patience: the walk from the base, and some
	g_gather[side] = floatclamp(float(way_steps(SA_F_BASE + side - 1, from, base)) * 384.0 / 230.0 + 20.0, 45.0, 130.0);
	g_oflank[side] = (fail_count(side, op_key(g_okind[side], g_oid[side])) > 0 || g_oneed[side] >= 12) && flank_point(side);
	g_omus[side] = muster_point(side, keep);
	if (g_omus[side])
	{
		ailog(side, "%s: first together at the barracks, %.0f %.0f", g_oname[side], g_orally[side][0], g_orally[side][1]);
	}
	new w[3], bool:tanks = g_vforce[side] > 0;
	#pragma unused w
	ailog(side, "%s: gathering at %.0f %.0f %.0f (need %d, patience %.0f, flank %d)", g_oname[side], from[0], from[1], from[2], g_oneed[side], g_gather[side], g_oflank[side]);
	mark(side, SA_M_ATTACK, ST_MARK_ATTACK, g_oat[side]);
	mark(side, SA_M_RALLY, ST_MARK_RALLY, g_orally[side]);
	tell(side, false, "Next: %s. We gather at the rally mark%s.", g_oname[side], tanks ? ", the vehicles too" : "");
}

/// Where the force musters before it walks to the rally point: a little down the way from the barracks nearest the target, where those who fell
/// come back. One by one on the long way the mutants get them. false when the rally point is near enough to it.
bool:muster_point(side, keep)
{
	new f = SA_F_OP + side - 1, bn = 0, bf = 0, most = min(st_building_max(), ST_MAX_BUILDINGS);
	if (!g_fready[f])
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
	if (e > g_maxplayers)
	{
		return false;
	}
	if (st_vehicle_seat(e))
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
			if (!in_list(g_fre[side], g_frn[side], g_rarg[e]) || now - g_rat[e] > 150.0 || (bot && builder_hangs(e, now)))
			{
				set_role(e, SA_R_FREE);
				role = SA_R_FREE;
			}
			else
			{
				builders++;
				bots++;
				continue;
			}
		}
		if (role == SA_R_DRIVE || role == SA_R_GUN)
		{
			new veh = g_rarg[e];
			new h = pev_valid(veh) ? st_vehicle_of(veh) : 0;
			new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax;
			if (!h || !st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax) || !alive)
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
	new want = StAi_BuilderSize(g_frn[side], bots);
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
		new Float:fo[3];
		pev(fr, pev_origin, fo);
		while (at_it < 2 && builders < want)
		{
			new best = -1, Float:bd = 0.0, Float:bs = 0.0;
			for (new i = 0; i < m; i++)
			{
				new e = movable[i];
				if (!e || e > g_maxplayers || g_role[e] == SA_R_SECOND || ((g_role[e] == SA_R_OP || g_role[e] == SA_R_FLANK) && g_op[side] >= ST_AIO_SPLIT && g_rop[e] == g_oser[side]))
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
				if (d > 14000.0 && (at_it || now < g_farok[side]))
				{
					continue;   // a walk of minutes: one who comes nearer does it, or a single one now and then
				}
				new Float:score = (engineer > 0 && tsm_class_of(e) == engineer) ? d - 4000.0 : d;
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
	// the free ones, the reserve, the operation
	new rich = StAi_Rich(st_pool_get(side)), wfree = StAi_FreeSize(bots, rich), left = 0, res = 0;
	for (new i = 0; i < m; i++)
	{
		if (movable[i])
		{
			left++;
			res += g_role[movable[i]] == SA_R_RES ? 1 : 0;
		}
	}
	new wres = StAi_ReserveSize(max(left - wfree, 0), g_danger[side], StAi_Push(aggression(), rich));
	new bool:open = g_op[side] <= ST_AIO_GATHER;
	new running = floatround(now - g_osince[side]);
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
		else if (role == SA_R_OP && g_rop[e] != g_oser[side] && StAi_Joins(g_op[side], running, false))
		{
			g_rop[e] = g_oser[side];   // back from the dead: after the others
			g_onext[e] = 0.0;
			g_joined[side]++;
		}
	}
	second_roles(side, movable, m);
	// the crews join too
	if (StAi_Joins(g_op[side], running, true))
	{
		for (new i = 0; i < n; i++)
		{
			new e = g_ul[side][i];
			if (g_role[e] == SA_R_DRIVE && g_rop[e] != g_oser[side])
			{
				g_rop[e] = g_oser[side];
				g_joined[side] += g_op[side] == ST_AIO_GO ? 1 : 0;
			}
		}
	}
	ride_job(side, now);
}

/// A bot in a vehicle no person is in: the gun comes first, whichever seat it got; the others are the operation's men and ride to it.
seated(side, e)
{
	new seat, veh = st_vehicle_seat(e, seat), bool:human;
	if (!veh || seat == 1 || g_role[e] == SA_R_TRUCK)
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
			if (flat(o, at) < 1500.0 && st_unit_order(m, ST_ORDER_BOARD, at, veh) == ST_ORDER_GIVEN)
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

/// A unit's side, 1 or 2 (0 when it is none any more).
unit_side(e)
{
	new s, order, Float:pt[3], groups;
	return st_unit_info(e, s, order, pt, groups) ? clamp(s, 0, 2) : 0;
}

/// Where a unit stands, as a standing player's origin (a soldier's own origin may be at its feet).
walk_origin(e, Float:o[3])
{
	pev(e, pev_origin, o);
	new Float:low[3];
	pev(e, pev_absmin, low);
	o[2] = low[2] + 37.0;
}

/// Sends a unit to a place (kind, target as st_unit_order's); a soldier with a long way goes leg by leg down field f, and so does a bot for a
/// while after it hung (its own way there led into the wall). true: an order went out.
bool:send(e, kind, const Float:at[3], target, f, Float:slack = 250.0)
{
	new Float:to[3];
	to = at;
	new want = kind, aim = target;
	new role = g_role[e];
	if ((e > g_maxplayers && role != SA_R_DRIVE) || (e <= g_maxplayers && get_gametime() < g_sshort[e] && (role == SA_R_OP || role == SA_R_FLANK || role == SA_R_RES || role == SA_R_SECOND)))
	{
		new Float:o[3], bool:last;
		walk_origin(e, o);
		// near home in short legs too: a base has walls and one gate, and a long leg ends at the wall
		new hs = unit_side(e), Float:leg = (get_gametime() < g_sshort[e] || flat(o, g_hpos[hs]) < 3200.0) ? 1000.0 : SA_LEG;
		if (flat(o, at) > leg || (flat(o, at) > (kind == ST_ORDER_ATTACK ? 1300.0 : 500.0) && g_fready[f] && !walk_clear(e, o, at)))
		{
			// a leg under way is walked to its end before the next
			new s, order, Float:pt[3], groups;
			if (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_ATTACKMOVE && g_rarg[e] == f + 1 && flat(o, pt) > (leg < SA_LEG || flat(o, at) < SA_LEG ? 200.0 : 500.0) && flat(o, pt) < leg + 900.0)
			{
				return false;
			}
			if (field_leg(f, o, leg, to, last, e) && !last)
			{
				want = ST_ORDER_ATTACKMOVE;
				aim = 0;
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
				g_rarg[e] = f + 1;
			}
			else
			{
				to = at;
			}
		}
	}
	if (has_order(e, want, to, slack))
	{
		return false;
	}
	return st_unit_order(e, want, to, aim) == ST_ORDER_GIVEN;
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
			g_onext[e] = now + 4.0;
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
		ailog(side, "unit %d (role %d, order %d, class %d, gun %d) has not got on for 20 s at %.0f %.0f %.0f, to %.0f %.0f", e, g_role[e], order, bot ? tsm_class_of(e) : 0,
			bot ? get_user_weapon(e, clip, ammo) : 0, o[0], o[1], o[2], pt[0], pt[1]);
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
		g_rarg[e] = 0;
		return false;
	}
	if (StAi_Hops(g_slev[e], g_htimes[e]) && hop(side, e, o))
	{
		g_htimes[e] = 0;
		g_ssince[e] = now;
		g_slev[e] = 0;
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
	st_unit_order(e, ST_ORDER_MOVE, to);
	return true;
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

/// The last help for a unit that neither a nearer goal nor the walk back got loose: some way further down its road, while no person and no
/// enemy is near enough to see it. false when there is no place, or somebody would see it.
bool:hop(side, e, const Float:o[3])
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_connected(p) && !is_user_bot(p) && is_user_alive(p))
		{
			new Float:q[3];
			pev(p, pev_origin, q);
			if (flat(q, o) < 600.0 || (flat(q, o) < 3500.0 && in_view(p, q, o)))
			{
				return false;
			}
		}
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
	new Float:at[3], Float:o[3], Float:none[3], role = g_role[e];
	pev(e, pev_origin, o);
	if (e <= g_maxplayers && role != SA_R_DRIVE && role != SA_R_GUN && role != SA_R_TRUCK)
	{
		new veh = st_vehicle_seat(e), bool:human;
		if (veh)
		{
			new drv = driver_of(side, veh, human), h = st_vehicle_of(veh);
			pev(veh, pev_origin, at);
			if (human || !h || !StAi_GetsOut(g_op[side], g_rop[e] == g_oser[side], floatround(flat(at, g_oat[side])), floatround(now - g_vstill[h]), drv > 0, g_vrep[h]))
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
	if ((role == SA_R_OP || role == SA_R_FLANK || role == SA_R_RES || role == SA_R_SECOND || (role == SA_R_DRIVE && e > g_maxplayers)) && !(e <= g_maxplayers && st_vehicle_seat(e)) && unstick(e, i, side, now, home))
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
				return st_unit_order(e, ST_ORDER_RELEASE, none) == ST_ORDER_GIVEN;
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
			new s, order, Float:pt[3], groups;
			if (st_unit_info(e, s, order, pt, groups) && order == ST_ORDER_MOVE && pt[0] > a[0] - 80.0 && pt[0] < b[0] + 80.0 && pt[1] > a[1] - 80.0 && pt[1] < b[1] + 80.0)
			{
				return false;
			}
			return st_unit_order(e, ST_ORDER_MOVE, at) == ST_ORDER_GIVEN;
		}
		case SA_R_GUN, SA_R_TRUCK:
		{
			return false;   // the vehicle's own jobs
		}
		case SA_R_DRIVE:
		{
			return drive_one(side, e, i, now, home);
		}
		case SA_R_RES:
		{
			if (g_tfoes[side] > 0)
			{
				spread(g_tat[side], i, 60.0, at);
				return send(e, ST_ORDER_ATTACKMOVE, at, 0, SA_F_DEF + side - 1, 700.0);
			}
			// half at the front, half at home
			if (i & 1)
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
			if (!in)
			{
				// between two operations: forward, at the front
				spread(front, i, 90.0, at);
				return send(e, ST_ORDER_DEFEND, at, 0, SA_F_DEF + side - 1, 900.0);
			}
			if (g_op[side] == ST_AIO_BACK)
			{
				spread(g_orally[side], i, 60.0, at);
				return send(e, ST_ORDER_MOVE, at, 0, SA_F_BASE + side - 1, 500.0);
			}
			if (g_op[side] == ST_AIO_GATHER || (g_op[side] == ST_AIO_SPLIT && role == SA_R_OP))
			{
				spread(g_orally[side], i, 60.0, at);
				return send(e, ST_ORDER_ATTACKMOVE, at, 0, f, 500.0);
			}
			if (g_op[side] == ST_AIO_SPLIT)
			{
				spread(g_ofpt[side], i, 60.0, at);
				return send(e, ST_ORDER_MOVE, at, 0, SA_F_FLANK + side - 1, 500.0);
			}
			return attack_with(side, e, i, f);
		}
		case SA_R_SECOND:
		{
			if (!g_2zone[side])
			{
				return false;
			}
			return attack_zone(side, e, i, SA_F_SECOND + side - 1, g_2zone[side], g_2at[side]);
		}
	}
	return false;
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
	if (!h || driver_of(side, veh, human) != e || human)
	{
		// still on the way to it; walked out of a corner meanwhile it is told again
		new s, order, Float:pt[3], groups;
		if (h && !human && now >= g_sback[e] && !driver_of(side, veh, human) && st_unit_info(e, s, order, pt, groups) && order != ST_ORDER_DRIVE)
		{
			pev(veh, pev_origin, pt);
			return st_unit_order(e, ST_ORDER_DRIVE, pt, veh) == ST_ORDER_GIVEN;
		}
		return false;
	}
	new ent, type, vs, bool:alive, crew, Float:hp, Float:hpmax, Float:at[3];
	st_vehicle_info(h, ent, type, vs, alive, crew, hp, hpmax);
	if (g_vrep[h])
	{
		new pad = repair_place(side, at, home);
		#pragma unused pad
		return send(e, ST_ORDER_MOVE, at, 0, SA_F_BASE + side - 1, 200.0);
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
		return st_unit_order(e, ST_ORDER_HOLD, at) == ST_ORDER_GIVEN;   // it stands while its gunner mends a track
	}
	if (!(crew & 2) && gunner && now - g_rat[gunner] < 45.0)
	{
		return false;   // it waits for its gunner
	}
	if (!(crew & 2) && type != ST_VEH_ARTY && now - g_vsince[h] < 75.0 && pev_valid(veh))
	{
		pev(veh, pev_origin, at);
		if (flat(at, home) < SA_HOME)
		{
			return false;   // new and still at the base: the next wave brings a bot for the gun
		}
	}
	if (type == ST_VEH_APC && riders_coming(side, veh, now) > 0)
	{
		pev(veh, pev_origin, at);
		if (flat(at, home) < SA_HOME)
		{
			return false;   // men are climbing in
		}
	}
	new f = SA_F_OP + side - 1;
	if (g_rop[e] != g_oser[side] || g_op[side] == ST_AIO_NONE)
	{
		if (g_tfoes[side] >= 3)
		{
			at = g_tat[side];
			return send(e, ST_ORDER_ATTACKMOVE, at, 0, f, 500.0);
		}
		return false;
	}
	if (type == ST_VEH_ARTY)
	{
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
			at[0] += float((i % 3) - 1) * 220.0;
			at[1] += float((i % 5) - 2) * 160.0;
			return send(e, g_op[side] == ST_AIO_BACK ? ST_ORDER_MOVE : ST_ORDER_ATTACKMOVE, at, 0, f, 600.0);
		}
		case ST_AIO_GO:
		{
			return attack_with(side, e, i, f);
		}
	}
	return false;
}

/// Where a vehicle is mended: a depot's bay, a factory's pad, else beside the truck. 1 at a pad.
repair_place(side, Float:out[3], const Float:home[3])
{
	new most = min(st_building_max(), ST_MAX_BUILDINGS), pick = 0, pk = 0;
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && bs == side && alive && ready && pev_valid(ent)
			&& (kind == ST_BLD_DEPOT || (kind == ST_BLD_FACTORY && pk != ST_BLD_DEPOT)))
		{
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
			st_unit_order(d, ST_ORDER_HOLD, none);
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
			st_unit_order(d, ST_ORDER_MOVE, at);
		}
		return;
	}
	new Float:to[3];
	to = g_tto[side];
	if (!has_order(d, ST_ORDER_MOVE, to, 200.0))
	{
		st_unit_order(d, ST_ORDER_MOVE, to);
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
			st_unit_order(d, ST_ORDER_RELEASE, none);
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
		if (is_user_alive(id) && !is_user_bot(id) && st_side(id) == side && !g_hints_off[id] && now >= g_hint_at[id])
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
				|| type == ST_VEH_WALKER || type == ST_VEH_HELI || type == ST_VEH_GUNSHIP)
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
	for (new side = 1; side <= 2; side++)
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
	for (new side = 1; side <= 2; side++)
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
				g_rolename[clamp(g_role[e], 0, 7)], hp, o[0], o[1], o[2], vector_length(v), order, pt[0], pt[1], flat(o, pt));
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
	if (side != 1 && side != 2)
	{
		return 0;
	}
	if (what >= 0 && what < 8)
	{
		return g_count[side][what];
	}
	return what == 8 ? g_op[side] : (what == 9 ? g_danger[side] : 0);
}
