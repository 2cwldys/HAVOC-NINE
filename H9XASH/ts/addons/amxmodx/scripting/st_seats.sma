/*
 * st_seats.sma -- STRATEGY: people and bots share a vehicle's seats (docs\STRATEGY.txt 8.18).
 *   TAKE A SEAT   a person takes the seat a bot or soldier of his side holds: the bot moves to a free seat, else it gets out and does
 *                 not climb back for a while. Never a person's seat, never an enemy's vehicle.
 *   E GETS IN     a person who boards with E gets the best seat there is: the wheel, else a gun, else a place. The game library gives a
 *                 free one (h9_vehicle.cpp, st_veh_best_seat); a bot in a better one changes places with him here, under way too.
 *   PASSENGERS    the AI passengers of a vehicle with a person in it get out where it stops for a fight, and at that person's word (T).
 *   CALL A CREW   the free seats behind the wheel are offered to the side's nearest idle bots; the people near are told.
 * Menu rows: st_menu. Keys: st_takeseat, st_botsout, st_crew, st_passengers (also .takeseat, .botsout, .crew, .passengers in chat).
 * ASCII only, explicit braces, no warnings. GPLv3.
 */

#include <amxmodx>
#include <fakemeta>
#include <st_api>
#include <st_factory>
#include <st_seats>
#include <st_side>

#define PLUGIN  "ST Seats"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define ST_PEOPLE  129     // player ids 1..128

new const g_count[]  = { 0, 3, 8, 4, 3, 2, 6, 1, 6, 2, 2 };   // seats of a type, as st_menu
new const g_names[][] = { "", "Tank", "APC", "Truck", "Buggy", "Artillery", "Helicopter", "Mech walker", "Gunship", "Supply truck", "VTOL gunship" };

new g_cv_take, g_cv_call, g_cv_radius, g_cv_cool;
new g_maxplayers;
new g_spr_mark;              // the arrow over a vehicle that wants a crew
new Float:g_held[ST_PEOPLE];          // a bot put out: not before this
new g_n_bots;                      // of the last call or getting out: how many were bots
new g_why[96];                     // the last refusal, for whoever asked through a native
new g_last_veh[ST_PEOPLE];         // the vehicle a person sat in last
new g_call_veh[ST_PEOPLE];          // a called bot: the vehicle it was called to (0 none)
new g_call_by[ST_PEOPLE];           // its caller
new Float:g_call_at[ST_PEOPLE];
new bool:g_call_in[ST_PEOPLE];      // the caller has sat in it since
new Float:g_use_at[ST_PEOPLE];      // the use key went down (0: not held, or he sat then)
new Float:g_board_at[ST_PEOPLE];    // it went down on foot: if he sits a moment later, he boarded with it
new Float:g_truck_said[ST_PEOPLE];  // when he was last told about the command truck's wheel
new g_cv_best;
new Float:g_call_from[ST_PEOPLE][3];
new Float:g_next_call[ST_PEOPLE];
new g_cv_auto;                      // st_veh_passengers_out
new g_out_of[ST_PEOPLE], Float:g_out_at[ST_PEOPLE];   // a bot passenger that got out for a person: of which vehicle, when
new g_out_men[ST_VEH_MAX + 1][8];   // ... and the soldiers, by vehicle
new Float:g_hat[ST_VEH_MAX + 1][3], g_halves[ST_VEH_MAX + 1], g_hent[ST_VEH_MAX + 1], bool:g_kept[ST_VEH_MAX + 1], Float:g_keptat[ST_VEH_MAX + 1][3];   // half seconds it has stood; which vehicle that is; they were told to get in here

public plugin_precache()
{
	g_spr_mark = precache_model("sprites/downarrow.spr");
}

/// An arrow over the vehicle, for this player only, ST_SEATS_MARK_SECS long.
mark_vehicle(p, const Float:at[3])
{
	new Float:over[3];
	over = at;
	over[2] += 110.0;
	message_begin_f(MSG_ONE, SVC_TEMPENTITY, over, p);
	write_byte(TE_GLOWSPRITE);
	write_coord_f(over[0]);
	write_coord_f(over[1]);
	write_coord_f(over[2]);
	write_short(g_spr_mark);
	write_byte(ST_SEATS_MARK_SECS * 10);
	write_byte(8);
	write_byte(220);
	message_end();
}

public plugin_natives()
{
	register_library("st_seats");
	register_native("st_seat_holder", "nat_holder");
	register_native("st_seat_take", "nat_take");
	register_native("st_seat_bots_out", "nat_out");
	register_native("st_seat_call", "nat_call");
	register_native("st_seat_call_near", "nat_call_near");
	register_native("st_seat_call_party", "nat_call_party");
	register_native("st_seat_busy", "nat_busy");
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	return (equal(name, "st_party_", 9) || (equal(name, "st_", 3) && !trap)) ? PLUGIN_HANDLED : PLUGIN_CONTINUE;   // no st_party: nobody has a squad
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_take   = register_cvar("st_veh_take_bot_seat", "1");      // 1: a person may take a bot's seat
	g_cv_best   = register_cvar("st_veh_best_seat",     "1");      // 1: E gives a person the wheel, else a gun, else a place; 0: the nearest seat
	g_cv_call   = register_cvar("st_veh_call",          "1");      // 1: "Call a crew"
	g_cv_radius = register_cvar("st_veh_call_radius",   "1500");   // how far a bot hears it
	g_cv_cool   = register_cvar("st_veh_call_cooldown", "10");     // seconds between two calls of one player
	g_maxplayers = get_maxplayers();
	register_clcmd("st_takeseat", "cmd_take");
	register_clcmd("h9_veh_seat", "cmd_key");
	register_clcmd("st_botsout", "cmd_out");
	register_clcmd("st_crew", "cmd_crew");
	register_clcmd("say .takeseat", "cmd_take");
	register_clcmd("say .botsout", "cmd_out");
	register_clcmd("say .crew", "cmd_crew");
	g_cv_auto = register_cvar("st_veh_passengers_out", "1");   // 1: the AI passengers of a person's vehicle get out where it stops for a fight
	register_clcmd("st_passengers", "cmd_passengers");
	register_clcmd("say .passengers", "cmd_passengers");
	set_task(0.5, "watch", _, _, _, "b");
	register_forward(FM_PlayerPreThink, "fw_think");
}

public client_disconnected(id)
{
	g_held[id] = 0.0;
	g_call_veh[id] = 0;
	g_next_call[id] = 0.0;
	g_last_veh[id] = 0;
	g_use_at[id] = 0.0;
	g_board_at[id] = 0.0;
	g_truck_said[id] = 0.0;
	g_out_of[id] = 0;
}

public plugin_end()
{
	arrayset(g_call_veh, 0, sizeof g_call_veh);
}

/* ---- what is where ------------------------------------------------------------------------------------------------------------ */

/// The vehicle's type and crew bits when it stands and is the player's side's, else 0. Nobody's becomes his side's (st_vehicle_claim).
own_vehicle(id, ent, &crew)
{
	if (!st_active() || ent <= g_maxplayers || !pev_valid(ent) || !is_user_alive(id))
	{
		return 0;
	}
	new h = st_vehicle_of(ent);
	new vent, type, side, bool:alive, taken, Float:hp, Float:maxhp;
	if (!h || !st_vehicle_info(h, vent, type, side, alive, taken, hp, maxhp) || !alive || (side != st_side(id) && (side || !st_vehicle_claim(ent, st_side(id)))) || type < 1 || type == ST_VEH_WALKER || type > ST_VEH_TYPES)
	{
		return 0;
	}
	crew = taken;
	return type;
}

/// Who sits in a seat: a player, 0 nobody, -1 one who is no player (a soldier).
holder(ent, seat, crew)
{
	if (!(crew & (1 << (seat - 1))))
	{
		return 0;
	}
	for (new p = 1; p <= g_maxplayers; p++)
	{
		new s;
		if (is_user_connected(p) && st_vehicle_seat(p, s) == ent && s == seat)
		{
			return p;
		}
	}
	return -1;
}

/// The vehicle he sits in, else the one his crosshair is near (200 units).
his_vehicle(id)
{
	new seat;
	new ent = st_vehicle_seat(id, seat);
	if (ent)
	{
		return ent;
	}
	new list[ST_VEH_MAX];
	new mine = st_side(id), n = st_vehicle_list(0, list, ST_VEH_MAX);
	new best = 0, Float:bestd = 200.0;
	new Float:me[3];
	pev(id, pev_origin, me);
	for (new i = 0; i < n; i++)
	{
		new his = pev(list[i], pev_team);
		if (his && his != mine)
		{
			continue;   // his side's, or nobody's
		}
		new Float:a[3], Float:b[3], Float:d[3];
		pev(list[i], pev_absmin, a);
		pev(list[i], pev_absmax, b);
		for (new k = 0; k < 3; k++)
		{
			d[k] = floatmax(floatmax(a[k] - me[k], me[k] - b[k]), 0.0);
		}
		new Float:dist = vector_length(d);
		if (dist < bestd)
		{
			bestd = dist;
			best = list[i];
		}
	}
	return best;
}

/// The vehicle an order to get in means: the one he sits in or stands beside, else the one he left last or the nearest within 800 that no other person drives.
call_vehicle(id)
{
	new ent = his_vehicle(id), crew;
	if (ent)
	{
		return ent;
	}
	new Float:me[3], Float:o[3];
	pev(id, pev_origin, me);
	if (own_vehicle(id, g_last_veh[id], crew))
	{
		pev(g_last_veh[id], pev_origin, o);
		if (get_distance_f(me, o) < 1500.0)
		{
			return g_last_veh[id];
		}
	}
	new list[ST_VEH_MAX], best = 0, Float:bestd = 800.0;
	new n = st_vehicle_list(st_side(id), list, ST_VEH_MAX);
	for (new i = 0; i < n; i++)
	{
		new p = own_vehicle(id, list[i], crew) ? holder(list[i], 1, crew) : -1;
		if (p < 0 || (p > 0 && !is_user_bot(p)))
		{
			continue;
		}
		pev(list[i], pev_origin, o);
		new Float:d = get_distance_f(me, o);
		if (d < bestd)
		{
			bestd = d;
			best = list[i];
		}
	}
	return best;
}

bool:airborne(ent)
{
	new Float:a[3], Float:b[3], Float:hit[3];
	if (cvar_exists("h9_heli_pilot"))
	{
		new Float:height;
		pev(ent, pev_fuser4, height);   // mp.dll says it: 0 on its skids
		return height > 0.0;
	}
	pev(ent, pev_origin, a);
	b = a;
	b[2] -= 4000.0;
	engfunc(EngFunc_TraceLine, a, b, IGNORE_MONSTERS, ent, 0);
	get_tr2(0, TR_vecEndPos, hit);
	return a[2] - hit[2] > 200.0;
}

/// Ends a bot's or soldier's order (it would seat itself again).
release(unit)
{
	new Float:o[3];
	pev(unit, pev_origin, o);
	st_unit_order(unit, ST_ORDER_RELEASE, o, 0);
}

bool:flyer(type)
{
	return type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL;
}

/// A bot or soldier leaves its seat: to a free seat behind the wheel, else out beside the vehicle. 0 when it cannot.
move_off(bot, ent, type, crew)
{
	new to = St_AiSeat(type, crew, 0, false);
	if (bot <= 0)
	{
		return 0;
	}
	if (to <= 0 && flyer(type) && airborne(ent))
	{
		return 0;   // nobody is put out in the air
	}
	release(bot);
	new s;
	if (st_vehicle_seat(bot, s) == ent)
	{
		st_vehicle_unboard(bot);
	}
	if (to > 0 && st_vehicle_board(bot, ent, to))
	{
		return 1;
	}
	g_held[bot] = get_gametime() + float(ST_SEATS_HOLD_SECS);
	return 1;
}

/// A soldier at the wheel is hidden in the vehicle: its order ends and msscript puts it out.
bool:soldiers_off(ent, side)
{
	new list[64];
	new n = st_units_list(side, list, sizeof list, ST_UNIT_SOLDIER);
	new Float:v[3], Float:o[3], bool:any = false;
	pev(ent, pev_origin, v);
	for (new i = 0; i < n; i++)
	{
		pev(list[i], pev_origin, o);
		if (get_distance_f(o, v) < 96.0)
		{
			release(list[i]);
			any = true;
		}
	}
	return any;
}

/* ---- taking a seat ------------------------------------------------------------------------------------------------------------ */

new bool:g_quiet;   // his squad's call (st_party): nothing is said

refuse(id, const why[])
{
	copy(g_why, charsmax(g_why), why);
	if (g_quiet)
	{
		return 0;
	}
	st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No seat", "", "%s", why);
	return 0;
}

/// id takes the seat (0: the best one a bot holds). 1 when he sits there.
take(id, ent, seat)
{
	new crew;
	new type = own_vehicle(id, ent, crew);
	if (!type || !get_pcvar_num(g_cv_take))
	{
		return refuse(id, "No seat to take here.");
	}
	if (seat <= 0)
	{
		for (new s = 1; s <= g_count[type] && seat <= 0; s++)
		{
			new p = holder(ent, s, crew);
			if ((p < 0 || (p > 0 && is_user_bot(p))) && St_SeatMayTake(true, type == ST_VEH_TRUCK, s, st_is_commander(id) != false))
			{
				seat = s;
			}
		}
	}
	if (seat < 1 || seat > g_count[type] || !St_SeatMayTake(true, type == ST_VEH_TRUCK, seat, st_is_commander(id) != false))
	{
		return refuse(id, "That seat cannot take you.");
	}
	new bot = holder(ent, seat, crew);
	if (bot > 0 && !is_user_bot(bot))
	{
		return refuse(id, "A person sits there.");
	}
	new mine = 0;
	new inveh = st_vehicle_seat(id, mine);
	if (inveh && inveh != ent)
	{
		return refuse(id, "Leave your own vehicle first.");
	}
	new bool:gunman = bot < 0 && ((seat == 2 && st_gun_man(ent)) || (flyer(type) && seat >= 2 && St_VehSeatRole(type, seat) != ST_ROLE_PASSENGER));
	if (bot < 0 && !gunman)   // (the soldier at a gun makes room by itself)
	{
		if (flyer(type) && airborne(ent))
		{
			return refuse(id, "It cannot be put out in the air.");
		}
		if (!soldiers_off(ent, st_side(id)))
		{
			return refuse(id, "That seat cannot be freed.");
		}
		if (inveh)
		{
			st_vehicle_unboard(id);
		}
		return st_vehicle_board(id, ent, seat);
	}
	if (inveh)
	{
		// both in the same vehicle: they change places
		if (bot > 0)
		{
			release(bot);
			st_vehicle_unboard(bot);
		}
		st_vehicle_unboard(id);
		new ok = st_vehicle_board(id, ent, seat);
		if (bot > 0)
		{
			st_vehicle_board(bot, ent, mine > 1 ? mine : St_AiSeat(type, crew | (1 << (seat - 1)), 0, false));
		}
		return ok;
	}
	if (bot > 0 && !move_off(bot, ent, type, crew))
	{
		return refuse(id, "It cannot be put out in the air.");
	}
	return st_vehicle_board(id, ent, seat);
}

/// Every bot and soldier out of the vehicle. How many seats were freed.
bots_out(id, ent)
{
	new crew;
	new type = own_vehicle(id, ent, crew);
	if (!type || !get_pcvar_num(g_cv_take))
	{
		return 0;
	}
	if (flyer(type) && airborne(ent))
	{
		return refuse(id, "Nobody gets out in the air.");
	}
	new n = st_riders(ent, true);
	g_n_bots = 0;
	own_vehicle(id, ent, crew);   // the gun's seat is free now if a soldier had it
	for (new s = 1; s <= g_count[type]; s++)
	{
		if (type == ST_VEH_TRUCK && s == 1 && !st_is_commander(id))
		{
			continue;
		}
		new p = holder(ent, s, crew);
		if (p > 0 && is_user_bot(p))
		{
			release(p);
			st_vehicle_unboard(p);
			g_held[p] = get_gametime() + float(ST_SEATS_HOLD_SECS);
			g_call_veh[p] = 0;
			g_n_bots++;
			n++;
		}
		else if (p < 0 && soldiers_off(ent, st_side(id)))
		{
			n++;
		}
	}
	return n;
}

/* THE NUMBER KEYS in a vehicle (h9_veh_seat 1..8): the game library moves him to a free seat; one a bot or soldier holds is taken from it here, as
 * st_takeseat does. A person's seat, and all else, is the library's to answer. */
public cmd_key(id)
{
	new seat, crew;
	new ent = st_vehicle_seat(id, seat);
	new type = ent ? own_vehicle(id, ent, crew) : 0;
	if (!type || !get_pcvar_num(g_cv_take))
	{
		return PLUGIN_CONTINUE;
	}
	new arg[4];
	read_argv(1, arg, charsmax(arg));
	new want = str_to_num(arg);
	if (want < 1 || want > g_count[type] || want == seat)
	{
		return PLUGIN_CONTINUE;
	}
	if (!St_SeatMayTake(true, type == ST_VEH_TRUCK, want, st_is_commander(id) != false))
	{
		refuse(id, "Only the commander drives the command truck: say .command to take the empty chair, or drive another vehicle.");
		return PLUGIN_HANDLED;
	}
	new p = holder(ent, want, crew);
	if (!p || (p > 0 && !is_user_bot(p)))
	{
		return PLUGIN_CONTINUE;
	}
	take(id, ent, want);
	return PLUGIN_HANDLED;
}

/* E ON A VEHICLE OF HIS SIDE. A free seat is the game's own to give, the best one first; once he sits, a bot in a better one changes places
 * with him. A TAP on a full one takes a bot's: a bot passenger gets out (else a gunner), then the same. */
public fw_think(id)
{
	new buttons = pev(id, pev_button), old = pev(id, pev_oldbuttons), seat;
	if (g_board_at[id] > 0.0)
	{
		new ent = st_vehicle_seat(id, seat);
		if (ent)
		{
			g_board_at[id] = 0.0;
			better(id, ent, seat);
		}
		else if (get_gametime() - g_board_at[id] > 0.25)
		{
			g_board_at[id] = 0.0;
		}
	}
	if ((buttons & IN_USE) && !(old & IN_USE))
	{
		g_board_at[id] = (get_pcvar_num(g_cv_best) && st_active() && is_user_alive(id) && !is_user_bot(id) && !st_vehicle_seat(id, seat)) ? get_gametime() : 0.0;
		g_use_at[id] = (st_active() && is_user_alive(id) && !is_user_bot(id) && !st_vehicle_seat(id, seat)) ? get_gametime() : 0.0;
	}
	else if (!(buttons & IN_USE) && (old & IN_USE) && g_use_at[id] > 0.0)
	{
		if (get_gametime() - g_use_at[id] < 0.25 && !st_vehicle_seat(id, seat))
		{
			tap(id);
		}
		g_use_at[id] = 0.0;
	}
}

/// The seats bots hold (a bit each) and the seats with a gun. A soldier at the wheel counts while the vehicle all but stands (he is put out beside it).
seats_of(ent, type, crew, &bots, &guns)
{
	bots = 0;
	guns = 0;
	new Float:speed;
	pev(ent, pev_fuser2, speed);   // a vehicle's pev_velocity is always 0
	for (new s = 1; s <= g_count[type]; s++)
	{
		new role = St_VehSeatRole(type, s);
		if (role == ST_ROLE_GUNNER || role == ST_ROLE_GUN)
		{
			guns |= 1 << (s - 1);
		}
		new p = holder(ent, s, crew);
		if (p > 0 ? is_user_bot(p) != 0 : (p < 0 && (s > 1 || floatabs(speed) < 60.0)))
		{
			bots |= 1 << (s - 1);
		}
	}
}

/// Whether E gives him the wheel: not the command truck's but to the commander, not an aircraft's from its pilot (the number key asks for that).
bool:wheel_his(id, type)
{
	return !flyer(type) && St_SeatMayTake(true, type == ST_VEH_TRUCK, 1, st_is_commander(id) != false);
}

/// He got in with E and sits in `seat`: a better one a bot holds becomes his. The bots aboard stay as his crew until he leaves.
better(id, ent, seat)
{
	new crew;
	new type = own_vehicle(id, ent, crew);
	if (!type)
	{
		return;
	}
	new bots, guns;
	if (get_pcvar_num(g_cv_take))
	{
		seats_of(ent, type, crew, bots, guns);
		new want = St_SeatBetter(g_count[type], seat, bots, guns, wheel_his(id, type));
		if (want && take(id, ent, want))
		{
			seat = want;
		}
		st_vehicle_seat(id, seat);
		if (seat == 1)
		{
			crew_of(id, ent);
		}
	}
	if (type == ST_VEH_TRUCK && seat != 1 && !st_is_commander(id) && (g_truck_said[id] <= 0.0 || get_gametime() - g_truck_said[id] > 30.0))
	{
		g_truck_said[id] = get_gametime();
		st_notify(id, ST_NK_VEHICLE, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Command truck", "",
			"Only the commander drives the command truck; you have %s. To drive: say .command, or take another vehicle.", seat == 2 ? "its gun" : "a place in it");
	}
}

/// The bots aboard are the crew of the person who took the wheel, as if he had called them: the AI commander leaves them to him.
crew_of(id, ent)
{
	new seat, Float:o[3];
	pev(ent, pev_origin, o);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (p != id && is_user_connected(p) && is_user_bot(p) && !g_call_veh[p] && st_vehicle_seat(p, seat) == ent)
		{
			g_call_veh[p] = ent;
			g_call_by[p] = id;
			g_call_at[p] = get_gametime();
			g_call_in[p] = true;
			g_call_from[p] = o;
		}
	}
}

tap(id)
{
	new ent, body;
	get_user_aiming(id, ent, body, 128);
	new crew;
	new type = own_vehicle(id, ent, crew);
	if (!type || !get_pcvar_num(g_cv_take))
	{
		return;
	}
	for (new s = 1; s <= g_count[type]; s++)
	{
		if (!(crew & (1 << (s - 1))))
		{
			return;
		}
	}
	new bots, guns;
	seats_of(ent, type, crew, bots, guns);
	new s = St_SeatGivenUp(g_count[type], bots, guns, wheel_his(id, type));
	if (s && take(id, ent, s) && get_pcvar_num(g_cv_best))
	{
		better(id, ent, s);
	}
}

/* ---- calling a crew ----------------------------------------------------------------------------------------------------------- */

/// The order that keeps a unit from coming: another player's always; a commander's, unless the AI commands or it is id's own; 0 none.
ordered(id, unit, side, order)
{
	new who = st_unit_person(unit);
	if (who == id)
	{
		return 0;
	}
	if (who > 0)
	{
		return max(order, 1);
	}
	if (order == ST_ORDER_DRIVE)
	{
		return order;
	}
	return (st_ai_commander(side) || st_is_commander(id)) ? 0 : order;
}

/// Whether an AI soldier may come: alive and of the side (the list has no other), no guard, in no vehicle.
bool:soldier_comes(id, e, side, const Float:at[3], radius, &dist)
{
	new s, order, groups, Float:pt[3], Float:o[3];
	if (!pev_valid(e) || !st_unit_info(e, s, order, pt, groups) || st_barracks_guard(e) || (pev(e, pev_effects) & EF_NODRAW))
	{
		return false;
	}
	pev(e, pev_origin, o);
	dist = floatround(get_distance_f(o, at));
	return St_SeatMayCome(true, s == side, false, ordered(id, e, side, order), order == ST_ORDER_BOARD, dist, radius);
}

bool:may_come(id, p, side, const Float:at[3], radius, &dist)
{
	if (!is_user_connected(p) || !is_user_bot(p))
	{
		return false;
	}
	new s, order, groups, Float:pt[3], seat;
	if (!st_unit_info(p, s, order, pt, groups))
	{
		return false;
	}
	new Float:o[3];
	pev(p, pev_origin, o);
	dist = floatround(get_distance_f(o, at));
	return St_SeatMayCome(is_user_alive(p) != 0, st_side(p) == side, st_vehicle_seat(p, seat) != 0, ordered(id, p, side, order),
		get_gametime() < g_held[p] || g_call_veh[p] != 0, dist, radius);
}

/// Calls the AI near to the free seats, at most `most`: bots to the guns first, then a soldier to the turret's gun, then bots and soldiers, whoever is
/// nearer, as passengers. How many come; g_why: what to tell when nobody does.
call_crew(id, ent, most = ST_VEH_SEATS, bool:party = false)
{
	new crew;
	g_why[0] = 0;
	g_n_bots = 0;
	new type = own_vehicle(id, ent, crew);
	if (!type || !get_pcvar_num(g_cv_call))
	{
		return refuse(id, "No vehicle of yours to crew here.");
	}
	new Float:now = get_gametime();
	if (!party && now < g_next_call[id])
	{
		return refuse(id, "You called just now.");
	}
	new want = St_SeatsWanted(g_count[type], crew) - st_riders(ent), ride = 0;
	for (new s = 2; s <= g_count[type]; s++)
	{
		ride += (St_VehSeatRole(type, s) == ST_ROLE_PASSENGER && !(crew & (1 << (s - 1)))) ? 1 : 0;
	}
	ride -= st_riders(ent);
	want = min(want, most);
	for (new p = 1; party && p <= g_maxplayers; p++)
	{
		want -= g_call_veh[p] == ent ? 1 : 0;   // on their way already (his squad's calls repeat)
	}
	if (want <= 0)
	{
		return refuse(id, "No free seat.");
	}
	if (!party)
	{
		g_next_call[id] = now + floatmax(get_pcvar_float(g_cv_cool), 0.0);
	}
	new side = st_side(id), radius = get_pcvar_num(g_cv_radius), seat;
	new Float:at[3];
	pev(ent, pev_origin, at);
	new n = 0, guns = St_SeatsWanted(g_count[type], crew) - st_riders(ent) - ride, soldiers[96];
	new gun = (guns > 0 && st_gun_free(ent)) ? (flyer(type) ? guns : 1) : 0;   // the turret's gun, or the door guns, which a soldier can man too
	new count = (!party && (ride > 0 || gun > 0)) ? st_units_list(side, soldiers, sizeof soldiers, ST_UNIT_SOLDIER) : 0;
	while (n < want)
	{
		new best = 0, bestd = 0, dist;
		for (new p = 1; p <= g_maxplayers; p++)
		{
			if (p == id || !may_come(id, p, side, at, radius, dist))
			{
				continue;
			}
			if (st_party_leader(p) == id)
			{
				dist -= 100000;   // his own squad first
			}
			else if (party)
			{
				continue;
			}
			if (!best || dist < bestd)
			{
				best = p;
				bestd = dist;
			}
		}
		if ((guns <= 0 || !best) && (ride > 0 || gun > 0))
		{
			for (new i = 0; i < count; i++)
			{
				if (soldier_comes(id, soldiers[i], side, at, radius, dist) && (!best || dist < bestd))
				{
					best = soldiers[i];
					bestd = dist;
				}
			}
		}
		if (!best || st_unit_order_by(id, best, ST_ORDER_BOARD, at, ent) != ST_ORDER_GIVEN)
		{
			break;
		}
		if (best > g_maxplayers)
		{
			if (gun > 0)   // st_units sees to it from here (ride_step)
			{
				gun--;
				guns--;
			}
			else
			{
				ride--;
			}
			n++;
			continue;
		}
		if (guns > 0)
		{
			guns--;
			gun = min(gun, guns);
		}
		else
		{
			ride--;
		}
		g_call_veh[best] = ent;
		g_call_by[best] = id;
		g_call_at[best] = now;
		g_call_in[best] = st_vehicle_seat(id, seat) == ent;
		g_call_from[best] = at;
		g_n_bots++;
		n++;
	}
	if (party)
	{
		return n;
	}
	new name[32];
	get_user_name(id, name, charsmax(name));
	new Float:me[3];
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (p == id || !is_user_alive(p) || is_user_bot(p) || st_side(p) != side || st_vehicle_seat(p, seat))
		{
			continue;
		}
		pev(p, pev_origin, me);
		if (get_distance_f(me, at) <= float(radius))
		{
			st_notify(p, ST_NK_VEHICLE, ST_NL_INFO, side, "Crew wanted", "", "%s needs a crew: %s, %d seat(s) free.", name, g_names[type], want);
			mark_vehicle(p, at);
		}
	}
	if (is_user_connected(id))
	{
		mark_vehicle(id, at);
	}
	if (n < 1)
	{
		return refuse(id, (ride > 0 || gun > 0) ? "Nobody near is free to come." : "Only the gun is free: that takes a bot or a player, and none near is free.");
	}
	st_notify(id, ST_NK_VEHICLE, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Crew coming", "", "%d coming to your %s.", n, g_names[type]);
	return n;
}

/* ---- the passengers of a person's vehicle -------------------------------------------------------------------------------------- */

/// The persons in a vehicle: a bit a seat; first: the one in the first of those seats.
persons_in(ent, &first)
{
	new bits = 0, best = 99;
	first = 0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		new seat;
		if (is_user_connected(p) && !is_user_bot(p) && st_vehicle_seat(p, seat) == ent && seat > 0)
		{
			bits |= 1 << (seat - 1);
			if (seat < best)
			{
				best = seat;
				first = p;
			}
		}
	}
	return bits;
}

/// The AI in a vehicle's passenger seats, bots and soldiers. The men at the wheel and at the guns are none.
ai_passengers(ent, type, crew, out[], most)
{
	new n = 0, seat;
	for (new p = 1; p <= g_maxplayers && n < most; p++)
	{
		if (is_user_connected(p) && is_user_bot(p) && st_vehicle_seat(p, seat) == ent && seat > 1 && (crew & (1 << (seat - 1))) && St_VehSeatRole(type, seat) == ST_ROLE_PASSENGER)
		{
			out[n++] = p;
		}
	}
	if (st_riders(ent) < 1)
	{
		return n;
	}
	new list[64], Float:v[3], Float:o[3], Float:at[3], gun = st_gun_man(ent);
	new m = st_units_list(pev(ent, pev_team), list, sizeof list, ST_UNIT_SOLDIER);
	pev(ent, pev_vuser4, v);
	pev(ent, pev_origin, at);
	for (new i = 0; i < m && n < most; i++)
	{
		pev(list[i], pev_origin, o);
		if (list[i] != gun && list[i] != floatround(v[1]) && (pev(list[i], pev_effects) & EF_NODRAW) && get_distance_f(o, at) < 96.0)
		{
			out[n++] = list[i];   // hidden in it, as st_units carries a rider
		}
	}
	return n;
}

/// What a vehicle has come to: a zone that is not the side's (its number), else an enemy building it knows (ent). false: neither is near.
bool:place_near(side, const Float:at[3], &zone, &building, name[], len)
{
	zone = building = 0;
	new Float:bd = 99999.0;
	for (new z = 1; z <= st_zone_count(); z++)
	{
		new zname[32], Float:o[3], Float:radius, Float:height, base, start;
		if (!st_zone_info(z, zname, charsmax(zname), o, radius, height, base, start))
		{
			continue;
		}
		o[2] = at[2];
		new Float:d = get_distance_f(o, at);
		if (St_SeatsZone(st_zone_owner(z), side, floatround(d), floatround(radius)) && d < bd)
		{
			bd = d;
			zone = z;
			copy(name, len, zname);
		}
	}
	if (zone)
	{
		return true;
	}
	bd = 1800.0;
	for (new b = 1; b <= st_building_max(); b++)
	{
		new bs, e, kind, bool:alive, bool:ready, Float:o[3];
		if (!st_building_info(b, bs, e, kind, alive, ready) || !alive || bs < 1 || !St_IsFoe(side, bs) || !pev_valid(e) || !st_side_knows_building(side, b))
		{
			continue;
		}
		pev(e, pev_origin, o);
		o[2] = at[2];
		if (get_distance_f(o, at) < bd)
		{
			bd = get_distance_f(o, at);
			building = e;
		}
	}
	copy(name, len, building ? "an enemy building" : "");
	return building > 0;
}

/// The enemies near a point, players and soldiers; where: the nearest one.
foes_at(side, const Float:at[3], Float:reach, Float:where[3])
{
	new n = 0, list[64], Float:o[3], Float:bd = reach;
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		new m = st_units_list(foe, list, sizeof list, ST_UNIT_SOLDIER);
		for (new i = 1; i <= g_maxplayers + m; i++)
		{
			new e = i <= g_maxplayers ? i : list[i - g_maxplayers - 1];
			if (i <= g_maxplayers ? (!is_user_alive(e) || st_side(e) != foe) : !pev_valid(e))
			{
				continue;
			}
			pev(e, pev_origin, o);
			new Float:d = get_distance_f(o, at);
			if (d <= reach)
			{
				n++;
				if (d <= bd)
				{
					bd = d;
					where = o;
				}
			}
		}
	}
	return n;
}

/// The AI passengers get out and fight for what is here; with nothing near they stay about the vehicle. How many; name: for what.
passengers_out(ent, h, type, crew, name[], len)
{
	new who[8], n = ai_passengers(ent, type, crew, who, sizeof who), side = pev(ent, pev_team), zone, building, Float:at[3], Float:foe[3], seat;
	name[0] = 0;
	if (n < 1)
	{
		return 0;
	}
	pev(ent, pev_origin, at);
	place_near(side, at, zone, building, name, len);
	new bool:foes = !zone && !building && foes_at(side, at, 1500.0, foe) > 0;
	new Float:now = get_gametime(), men = 0, out = 0;
	arrayset(g_out_men[h], 0, sizeof g_out_men[]);
	for (new i = 0; i < n; i++)
	{
		new p = who[i];
		if (p <= g_maxplayers)
		{
			g_call_veh[p] = 0;
			release(p);
			if (st_vehicle_seat(p, seat) == ent)
			{
				st_vehicle_unboard(p);
			}
			if (st_vehicle_seat(p, seat) == ent)
			{
				continue;   // no room beside it
			}
			g_out_of[p] = ent;
			g_out_at[p] = now;
			g_held[p] = now + float(ST_SEATS_FIGHT_SECS);   // the AI commander lets them fight here first
		}
		else
		{
			g_out_men[h][men++] = p;
		}
		out++;
		if (zone)
		{
			st_unit_order(p, ST_ORDER_CAPTURE, at, zone);
		}
		else if (building)
		{
			st_unit_order(p, ST_ORDER_ATTACK, at, building);
		}
		else if (foes)
		{
			st_unit_order(p, ST_ORDER_ATTACKMOVE, foe, 0);
		}
		else
		{
			st_unit_order(p, ST_ORDER_DEFEND, at, 0);
		}
	}
	return out;
}

/// Those who got out of a vehicle for a person get in again. How many come.
passengers_in(id, ent, h, type, crew)
{
	new n = 0, room = 0, Float:at[3], Float:o[3], Float:now = get_gametime(), seat;
	pev(ent, pev_origin, at);
	for (new s = 2; s <= g_count[type]; s++)
	{
		room += (St_VehSeatRole(type, s) == ST_ROLE_PASSENGER && !(crew & (1 << (s - 1)))) ? 1 : 0;
	}
	room -= st_riders(ent);
	for (new p = 1; p <= g_maxplayers && n < room; p++)
	{
		if (g_out_of[p] != ent || now - g_out_at[p] > 240.0 || !is_user_alive(p) || !is_user_bot(p) || st_side(p) != st_side(id) || st_vehicle_seat(p, seat))
		{
			continue;
		}
		pev(p, pev_origin, o);
		if (get_distance_f(o, at) > 2500.0 || st_unit_order(p, ST_ORDER_BOARD, at, ent) != ST_ORDER_GIVEN)
		{
			continue;
		}
		g_out_of[p] = 0;
		g_held[p] = 0.0;
		g_call_veh[p] = ent;
		g_call_by[p] = id;
		g_call_at[p] = now;
		g_call_in[p] = true;
		g_call_from[p] = at;
		n++;
	}
	for (new i = 0; i < sizeof g_out_men[] && n < room; i++)
	{
		new e = g_out_men[h][i], s, order, groups, Float:pt[3];
		g_out_men[h][i] = 0;
		if (e <= g_maxplayers || !pev_valid(e) || !st_unit_info(e, s, order, pt, groups) || s != st_side(id))
		{
			continue;
		}
		pev(e, pev_origin, o);
		if (get_distance_f(o, at) <= 2500.0 && st_unit_order(e, ST_ORDER_BOARD, at, ent) == ST_ORDER_GIVEN)
		{
			n++;
		}
	}
	return n;
}

/// Every half second: a vehicle with a person and AI passengers in it that stands where there is a fight.
passengers_watch()
{
	new most = min(st_vehicle_max(), ST_VEH_MAX);
	for (new h = 1; h <= most; h++)
	{
		new ent, type, side, bool:alive, crew, Float:hp, Float:maxhp, Float:at[3], first;
		if (!st_vehicle_info(h, ent, type, side, alive, crew, hp, maxhp) || !alive || !pev_valid(ent) || type < 1 || type > ST_VEH_TYPES || type == ST_VEH_WALKER)
		{
			g_hent[h] = 0;
			continue;
		}
		if (g_hent[h] != ent)
		{
			g_hent[h] = ent;
			g_halves[h] = 0;
			pev(ent, pev_origin, g_hat[h]);
			g_kept[h] = false;
			arrayset(g_out_men[h], 0, sizeof g_out_men[]);
		}
		pev(ent, pev_origin, at);
		g_halves[h] = get_distance_f(at, g_hat[h]) < 30.0 ? g_halves[h] + 1 : 0;   // by its way: a vehicle's pev_velocity is always 0
		g_hat[h] = at;
		if (g_kept[h] && get_distance_f(at, g_keptat[h]) > 800.0)
		{
			g_kept[h] = false;
		}
		if (g_halves[h] < 4 || g_kept[h] || !persons_in(ent, first) || (flyer(type) && airborne(ent)))
		{
			continue;
		}
		new who[8];
		if (ai_passengers(ent, type, crew, who, sizeof who) < 1)
		{
			continue;
		}
		new Float:home[3], Float:yaw, Float:bb[4], Float:radius, Float:foe[3], zone, building, name[32];
		st_base_info(side, home, yaw, bb, radius);
		home[2] = at[2];
		new bool:place = place_near(side, at, zone, building, name, charsmax(name)), foes = place ? 0 : foes_at(side, at, 1500.0, foe);
		if (!St_SeatsEmpty(g_halves[h], place, foes, get_distance_f(home, at) < floatmax(radius, 3500.0), g_kept[h]))
		{
			continue;
		}
		new n = passengers_out(ent, h, type, crew, name, charsmax(name));
		if (n > 0)
		{
			tell_out(ent, n, name);
		}
	}
}

/// The persons aboard read who got out, and what for.
tell_out(ent, n, const name[])
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		new seat;
		if (is_user_connected(p) && !is_user_bot(p) && st_vehicle_seat(p, seat) == ent)
		{
			st_notify(p, ST_NK_VEHICLE, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Passengers", "", "%d passenger%s out%s%s.", n, n == 1 ? " gets" : "s get", name[0] ? ": " : "", name);
		}
	}
	log_amx("[STRATEGY] vehicle %d with a person in it: %d passengers out (%s).", ent, n, name[0] ? name : "nothing near");
}

/// T in a seat, st_passengers, .passengers: the AI passengers out, or in again.
public cmd_passengers(id)
{
	new seat, crew, first, name[32];
	new ent = is_user_alive(id) ? st_vehicle_seat(id, seat) : 0;
	new type = ent ? own_vehicle(id, ent, crew) : 0, h = ent ? st_vehicle_of(ent) : 0;
	if (!type || h < 1 || h > ST_VEH_MAX)
	{
		refuse(id, "Sit in a vehicle of your side for that.");
		return PLUGIN_HANDLED;
	}
	new persons = persons_in(ent, first);
	if (!St_SeatsBoss(seat, persons))
	{
		refuse(id, "Whoever sits before you gives that order.");
		return PLUGIN_HANDLED;
	}
	if (flyer(type) && airborne(ent))
	{
		refuse(id, "Nobody gets out in the air.");
		return PLUGIN_HANDLED;
	}
	new who[8];
	if (ai_passengers(ent, type, crew, who, sizeof who) > 0)
	{
		new n = passengers_out(ent, h, type, crew, name, charsmax(name));
		if (n > 0)
		{
			tell_out(ent, n, name);
		}
		else
		{
			refuse(id, "There is no room to get out here.");
		}
		return PLUGIN_HANDLED;
	}
	new n = passengers_in(id, ent, h, type, crew);
	g_kept[h] = true;   // they stay in until it has driven on
	pev(ent, pev_origin, g_keptat[h]);
	if (n > 0)
	{
		st_notify(id, ST_NK_VEHICLE, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Passengers", "", "%d passenger%s in.", n, n == 1 ? " gets" : "s get");
		log_amx("[STRATEGY] vehicle %d: %d passengers told to get in again.", ent, n);
	}
	else
	{
		call_crew(id, ent);   // nobody of its own is about: whoever is near
	}
	return PLUGIN_HANDLED;
}

public watch()
{
	new Float:now = get_gametime();
	if (get_pcvar_num(g_cv_auto) && st_active() && st_phase() == ST_PHASE_PLAY)
	{
		passengers_watch();
	}
	for (new p = 1; p <= g_maxplayers; p++)
	{
		new where, sits = is_user_connected(p) ? st_vehicle_seat(p, where) : 0;
		if (sits)
		{
			g_last_veh[p] = sits;
		}
		new ent = g_call_veh[p];
		if (!ent)
		{
			continue;
		}
		new by = g_call_by[p], seat;
		if (!is_user_connected(p) || !pev_valid(ent) || pev(ent, pev_iuser3) || !is_user_connected(by))
		{
			g_call_veh[p] = 0;
			continue;
		}
		new bool:boarded = st_vehicle_seat(p, seat) == ent;
		new bool:in = st_vehicle_seat(by, seat) == ent;
		new Float:o[3];
		pev(ent, pev_origin, o);
		if (boarded && flyer(pev(ent, pev_iuser1)) && airborne(ent))
		{
			g_call_in[p] = g_call_in[p] || in;
			continue;   // nobody gets out in the air: once it is down
		}
		if (St_SeatLetGo(boarded, g_call_in[p], in, floatround(now - g_call_at[p]), get_distance_f(o, g_call_from[p]) > 300.0))
		{
			release(p);   // out again if aboard
			if (st_vehicle_seat(p, seat) == ent)
			{
				st_vehicle_unboard(p);
			}
			if (boarded && is_user_alive(by) && st_side(by) == st_side(p))
			{
				st_unit_order_by(by, p, ST_ORDER_FOLLOW, o, by);   // they got out together: it stays with whoever called it
			}
			g_call_veh[p] = 0;
			g_held[p] = now + float(ST_SEATS_HOLD_SECS);
			continue;
		}
		if (in)
		{
			g_call_in[p] = true;
		}
	}
}

/* ---- commands and natives ----------------------------------------------------------------------------------------------------- */

public cmd_take(id)
{
	take(id, his_vehicle(id), 0);
	return PLUGIN_HANDLED;
}

public cmd_out(id)
{
	bots_out(id, his_vehicle(id));
	return PLUGIN_HANDLED;
}

public cmd_crew(id)
{
	call_crew(id, his_vehicle(id));
	return PLUGIN_HANDLED;
}

/// st_seat_holder(ent, seat): a player, 0 nobody, -1 a soldier.
public nat_holder(plugin, params)
{
	new ent = get_param(1), seat = get_param(2);
	if (ent <= g_maxplayers || !pev_valid(ent) || seat < 1 || seat > ST_VEH_SEATS)
	{
		return 0;
	}
	new h = st_vehicle_of(ent);
	new vent, type, side, bool:alive, crew, Float:hp, Float:maxhp;
	return (h && st_vehicle_info(h, vent, type, side, alive, crew, hp, maxhp)) ? holder(ent, seat, crew) : 0;
}

public nat_take(plugin, params)
{
	return take(get_param(1), get_param(2), get_param(3));
}

public nat_out(plugin, params)
{
	new id = get_param(1), ent = get_param(2);
	g_n_bots = 0;
	new n = bots_out(id, ent ? ent : (is_user_connected(id) ? his_vehicle(id) : 0));
	set_param_byref(3, g_n_bots);
	return n;
}

public nat_call_near(plugin, params)
{
	new id = get_param(1), ent = is_user_alive(id) ? call_vehicle(id) : 0;
	new n = 0;
	if (ent)
	{
		g_next_call[id] = 0.0;
		n = call_crew(id, ent, get_param(2));
	}
	else
	{
		copy(g_why, charsmax(g_why), "No vehicle of yours is near.");
	}
	set_string(3, n ? "" : g_why, get_param(4));
	set_param_byref(5, n ? g_n_bots : 0);
	return n;
}

public nat_call(plugin, params)
{
	return call_crew(get_param(1), get_param(2));
}

/// st_seat_call_party(id, ent): his own squad's bots to the free seats, without a word to anybody.
public nat_call_party(plugin, params)
{
	new id = get_param(1), ent = get_param(2);
	if (id < 1 || id > g_maxplayers || !is_user_connected(id) || !pev_valid(ent))
	{
		return 0;
	}
	g_quiet = true;
	new n = call_crew(id, ent, ST_VEH_SEATS, true);
	g_quiet = false;
	return n;
}

/// st_seat_busy(bot): called to a vehicle, or just put out of one. The AI commander leaves it alone.
public nat_busy(plugin, params)
{
	new p = get_param(1);
	return (p >= 1 && p <= g_maxplayers && (g_call_veh[p] || get_gametime() < g_held[p])) ? 1 : 0;
}
