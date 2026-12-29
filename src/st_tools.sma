/*
 * st_tools.sma -- STRATEGY: the held tools (docs\STRATEGY.txt 5.2), the game's side handed to st_build (include\st_api.inc).
 *
 * THE TOOLS are weapons of H9's reTS, made only on a Strategy map (a map named h9_st_: reTS precaches them nowhere else and its
 * arsenal takes them nowhere else). st_loadout hands them out at each spawn, outside the kit's slots (st_tool_weapon,
 * st_kit_weapon):
 *   47  the SAPPER'S TORCH, every player's: the left mouse button held works on what its flame touches (building a frame up,
 *       repairing a damaged building); the right one is a light whack with it.
 *   48  the CONSTRUCTION KIT, the commander's and every Combat Engineer's: the left mouse button opens the build menu.
 *
 *   50  the SENTRY KIT, of whoever carries sentry kits (st_sentry_kits: a Combat Engineer, and with st_sentry_commander 1 his side's
 *       commander): while it is held st_build shows the turret's ghost, the left mouse button places it, the right one or R turns it.
 *       Its weapon count follows his kits: this plugin looks every TL_KITS_TICK seconds and tells reTS with its server command
 *       h9_sentrykit_set. Never a bot's: a bot places through st_build and has no use for it in its hands.
 *   53  the TELEPORTER, of whoever carries one (st_tpad_kits): the same way, with h9_teleporter_set; st_build shows the pad's ghost.
 *
 * HOW THE GAME TELLS US. reTS (SDK-licensed) and the plugins (GPL) meet only through messages, cvars, natives and forwards, never
 * shared code. Neither tool fires a round: each stroke of the torch (every 0.2 seconds while the trigger is held) and each press
 * of the kit plays the event events/h9_stwork.sc, which every client near draws (the torch's flame and sparks, the kit's chirp)
 * and which this plugin reads as the game library plays it (fakemeta's FM_PlaybackEvent):
 *     invoker   the player
 *     iparam1   the entity the torch's stroke touched along his look, within 96 units of his eye (0: the world or nothing)
 *     iparam2   1 a stroke of the torch, 2 a press of the kit (dlls\ts_weapon_info.h TS_STWORK_*)
 *     origin    the point the stroke touched; bparam1 1 when it touched something
 * A stroke on a sentry is st_sentry_torch (st_sentry repairs it), on a teleporter pad st_tpad_torch. A stroke is st_build_work(id, ent, 0) (ent 0 when it touched no entity: st_build then finds the building along his look itself, as
 * a tank trap, which is not solid, is never touched): st_build decides whether it counts (his side's frame or damaged building,
 * within st_eng_range, in play) and how fast (rate 0: st_build_eng_rate for an Engineer, 100 for anyone else), and holds the
 * stroke for 0.3 seconds, longer than the torch's 0.2 between strokes. A stroke on a vehicle (h9_veh_*, M3) is st_vehicle_repair(id,
 * ent) instead: st_vehicles repairs his side's vehicle at st_repair_rate_vehicle a second (8.2). A press of the kit is st_build_menu(id): st_build opens
 * the menu with what he may place, or tells him why not. Nothing a client sends reaches this: the event is the server's own.
 *
 * THE TOOLS' HANDS. ts_matchmode draws every weapon's view model with the side's (or the generated) hands, h9_customhands, from
 * its copies under models/matchmode/<set>/; the Strategy tools (47 to 50 and 53: the medpack, the sentry kit and the teleporter too) are not in its list, so this
 * plugin does the same for them, the same way (FM_UpdateClientData: the view model's index in what goes to the player): their
 * copies are precached here, on a Strategy map and where the game library has the tool, from the sets h9_customhands asks for
 * (2: msr, insurgent and default; 0: none; any other: default), and a player holding one sees his side's copy (2: msr for side 1,
 * insurgent for side 2) or the default set's; a set without the copy leaves the stock hands. A droid's or a Mech's own hands are
 * not looked for: the tools show the default set's there.
 *
 * ONLY IN STRATEGY. Off an h9_st_ map the event is not precached, the hook is not made and nothing here runs; with ts_strategy or
 * st_build missing the native filter lets it load, inert.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 * Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <fakemeta>
#include <st_api>
#include <tsm_api>
#include <st_side>

#define PLUGIN  "ST Tools"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define TL_EVENT        "events/h9_stwork.sc"
#define TL_TORCH        1       // iparam2: a stroke of the Sapper's Torch
#define TL_PAD_REACH    128.0   // units from the eye the torch reaches a teleporter pad at
#define TL_KIT          2       // iparam2: a press of the construction kit

new g_event;                    // the event's index; 0 off a Strategy map
new g_maxplayers;
new bool:g_have_build = true;   // cleared by the native filter when st_build (or the core) is missing
new bool:g_have_veh = true;     // cleared by the native filter when st_vehicles is missing
new bool:g_have_tsm = true;     // cleared by the native filter when ts_matchmode is missing
new bool:g_have_sentry = true;  // cleared by the native filter when st_sentry is missing
new bool:g_have_tpad = true;    // cleared by the native filter when st_tpad is missing

#define TL_HAND_SETS    3       // the sets of hands a tool's view model is copied into: TL_SET_*
#define TL_SET_MSR      0
#define TL_SET_INS      1
#define TL_SET_DEFAULT  2
#define TL_TOOLS        5
new const g_tool_view[TL_TOOLS][] = { "h9/v_sapperstorch.mdl", "h9/v_buildkit.mdl", "h9/v_medpack.mdl", "h9/v_sentrykit.mdl", "h9/v_teleporter.mdl" };
new const g_tool_cvar[TL_TOOLS][] = { "h9_sapperstorch", "h9_buildkit", "h9_medpack", "h9_sentrykit", "h9_teleporter" };   // reTS registers each where it has the tool
new const g_set_dir[TL_HAND_SETS][] = { "msr", "insurgent", "default" };
new g_tool_idx[TL_TOOLS];                       // the stock view model's index (0: not precached)
new g_tool_hand[TL_TOOLS][TL_HAND_SETS];        // its copy in each set (0: none)
#define TL_KITS_TICK    0.3     // seconds between two looks at the players' sentry kits and teleporters
#define TL_KITS_AGAIN   2.0     // seconds after which a count is told again: a new life's arsenal starts without the weapon
#define TL_KIT_SENTRY   0
#define TL_KIT_TPAD     1
new const g_kit_cmd[2][] = { "h9_sentrykit_set", "h9_teleporter_set" };
new g_kits_told[2][129];                         // the count reTS was last told; -1 none this life
new Float:g_kits_at[2][129];                     // when
new g_hands_mode;                               // h9_customhands as the precache read it

public plugin_natives()
{
	set_native_filter("native_filter");
}

/// Lets every st_* native be missing instead of refusing to load: a missing one answers 0, which reads as "nothing done".
public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_vehicle_", 11))
	{
		g_have_veh = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_sentry_", 10))
	{
		g_have_sentry = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_tpad_", 8))
	{
		g_have_tpad = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3))
	{
		g_have_build = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "tsm_", 4))
	{
		g_have_tsm = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (equali(map, "h9_st_", 6))
	{
		g_event = engfunc(EngFunc_PrecacheEvent, 1, TL_EVENT);
		precache_hands();
	}
}

/// The tools' copies with the sets' hands, as ts_matchmode's precache_hands does its own list's (existence-gated: a missing model
/// is a fatal error at map load). h9_customhands is ts_matchmode's, registered after this plugin's precache on the first map: 1 then.
precache_hands()
{
	new pc = get_cvar_pointer("h9_customhands");
	g_hands_mode = pc ? get_pcvar_num(pc) : 1;
	if (!g_hands_mode)
	{
		return;
	}
	new path[96];
	for (new t = 0; t < TL_TOOLS; t++)
	{
		formatex(path, charsmax(path), "models/%s", g_tool_view[t]);
		if (!cvar_exists(g_tool_cvar[t]) || !file_exists(path, true))
		{
			continue;
		}
		g_tool_idx[t] = engfunc(EngFunc_PrecacheModel, path);   // reTS's own index: precache answers the one it has
		for (new s = 0; s < TL_HAND_SETS; s++)
		{
			if (g_hands_mode != 2 && s != TL_SET_DEFAULT)
			{
				continue;
			}
			formatex(path, charsmax(path), "models/matchmode/%s/%s", g_set_dir[s], g_tool_view[t]);
			if (file_exists(path, true))
			{
				g_tool_hand[t][s] = engfunc(EngFunc_PrecacheModel, path);
			}
		}
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();
	if (g_event > 0)
	{
		register_forward(FM_PlaybackEvent, "fw_playback");
		for (new t = 0; t < TL_TOOLS; t++)
		{
			if (g_tool_idx[t] > 0)
			{
				register_forward(FM_UpdateClientData, "fw_clientdata_post", 1);
				break;
			}
		}
		if (cvar_exists("h9_sentrykit"))
		{
			set_task(TL_KITS_TICK, "kits_tick", _, _, _, "b");
		}
	}
}

/// The sentry kits and teleporters people carry become the weapons' counts (h9_sentrykit_set, h9_teleporter_set; the same count again is nothing to reTS).
public kits_tick()
{
	new Float:now = get_gametime();
	new bool:play = st_active();
	new bool:pads = g_have_tpad && get_cvar_num("h9_teleporter") != 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id) || !is_user_alive(id))
		{
			g_kits_told[TL_KIT_SENTRY][id] = -1;
			g_kits_told[TL_KIT_TPAD][id] = -1;
			continue;
		}
		kits_tell(id, TL_KIT_SENTRY, (play && g_have_sentry) ? st_sentry_kits(id) : 0, now);
		if (pads)
		{
			kits_tell(id, TL_KIT_TPAD, play ? st_tpad_kits(id) : 0, now);
		}
	}
}

kits_tell(id, kit, kits, Float:now)
{
	if (kits == g_kits_told[kit][id] && now < g_kits_at[kit][id] + TL_KITS_AGAIN)
	{
		return;
	}
	g_kits_told[kit][id] = kits;
	g_kits_at[kit][id] = now;
	server_cmd("%s %d %d", g_kit_cmd[kit], id, kits);
}

/// A tool in his hands: its copy with his side's hands (h9_customhands 2) or the default set's, in place of the stock view model.
public fw_clientdata_post(id, sendweapons, cd)
{
	new idx = get_cd(cd, CD_ViewModel);
	if (idx <= 0)
	{
		return FMRES_IGNORED;
	}
	for (new t = 0; t < TL_TOOLS; t++)
	{
		if (idx != g_tool_idx[t])
		{
			continue;
		}
		new want = 0;
		if (g_hands_mode == 2 && g_have_tsm)
		{
			new side = tsm_side_of(id);
			if (St_IsSide(side))
			{
				want = g_tool_hand[t][(side == 1 || side == 3) ? TL_SET_MSR : TL_SET_INS];
			}
		}
		if (want <= 0)
		{
			want = g_tool_hand[t][TL_SET_DEFAULT];
		}
		if (want > 0)
		{
			set_cd(cd, CD_ViewModel, want);
		}
		break;
	}
	return FMRES_IGNORED;
}

/// A stroke of the torch goes to st_build_work (to st_vehicle_repair on a vehicle), a press of the kit to st_build_menu.
public fw_playback(flags, invoker, eventid, Float:delay, Float:origin[3], Float:angles[3], Float:f1, Float:f2, i1, i2, b1, b2)
{
	if (eventid != g_event || g_event <= 0 || invoker < 1 || invoker > g_maxplayers)
	{
		return FMRES_IGNORED;
	}
	if (!is_user_alive(invoker) || !st_active())
	{
		return FMRES_IGNORED;
	}
	if (i2 == TL_TORCH)
	{
		if (is_user_bot(invoker))
		{
			return FMRES_IGNORED;   // only seen and heard: whose order it works on has counted the stroke (st_botwork.inc)
		}
		if (b1 == 0 && g_have_tpad && g_have_tsm)
		{
			new pad = pad_ahead(invoker);   // it lies on the floor, just past the flame's 96 units from where its owner laid it
			if (pad)
			{
				st_tpad_torch(invoker, pad);
				return FMRES_IGNORED;
			}
		}
		if (i1 > g_maxplayers && b1 != 0 && pev_valid(i1) && g_have_sentry && st_sentry_is(i1))
		{
			st_sentry_torch(invoker, i1);   // a sentry (st_sentry): its repair, by anyone of its side
		}
		else if (i1 > g_maxplayers && b1 != 0 && pev_valid(i1) && g_have_tpad && g_have_tsm && tsm_tpad_owner(i1))
		{
			st_tpad_torch(invoker, i1);    // a teleporter pad (st_tpad): the same
		}
		else if (i1 > g_maxplayers && b1 != 0 && pev_valid(i1) && is_vehicle(i1))
		{
			if (g_have_veh)
			{
				st_vehicle_repair(invoker, i1);
			}
		}
		else if (g_have_build)
		{
			// a building it touched; else (the world, nothing, a tank trap no trace meets) st_build looks along his look itself
			st_build_work(invoker, (i1 > g_maxplayers && b1 != 0 && pev_valid(i1)) ? i1 : 0, 0);
		}
	}
	else if (i2 == TL_KIT && g_have_build)
	{
		st_build_menu(invoker);
	}
	return FMRES_IGNORED;
}

/// The teleporter pad he looks at within E's reach of it (TL_PAD_REACH from his eye), 0 for none.
pad_ahead(id)
{
	new Float:eye[3], Float:ofs[3], Float:to[3], Float:look[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	pev(id, pev_v_angle, look);
	angle_vector(look, ANGLEVECTOR_FORWARD, look);
	for (new i = 0; i < 3; i++)
	{
		eye[i] += ofs[i];
		to[i] = eye[i] + look[i] * TL_PAD_REACH;
	}
	engfunc(EngFunc_TraceLine, eye, to, DONT_IGNORE_MONSTERS, id, 0);
	new hit = get_tr2(0, TR_pHit);
	return (hit > g_maxplayers && pev_valid(hit) && tsm_tpad_owner(hit)) ? hit : 0;
}

/// A Strategy vehicle of reTS (h9_veh_tank, h9_veh_apc, h9_veh_truck; not its shell).
bool:is_vehicle(ent)
{
	new cls[16];
	pev(ent, pev_classname, cls, charsmax(cls));
	return equal(cls, "h9_veh_", 7) && !equal(cls, "h9_veh_shell");
}
