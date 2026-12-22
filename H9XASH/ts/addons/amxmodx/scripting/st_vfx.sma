/*
 * st_vfx.sma -- STRATEGY: the vehicles' shot effects, the Mech M60's tracer on every vehicle machine gun and a smoke trail and a
 * cloud for the tank's gun (docs\STRATEGY.txt 8.12).
 *
 * WHAT THE MECH'S M60 DRAWS (ts_matchmode.sma, mech_gun_fx and turret_trail): a bullet, an info_target in models/bullet.mdl, flown
 * from the muzzle to where the shot lands at 2000 units a second, and TE_BEAMFOLLOW on it with H9's own sprite
 * sprites/h9_bullet_trail.spr: life 1 (a tenth of a second, a ribbon about 200 units long behind the bullet), width 2, a warm white
 * (255 247 230), brightness 255. Without the bullet model it is a TE_TRACER. This plugin draws exactly that.
 *
 * WHAT IT HOOKS. The vehicles are reTS's (mp.dll, h9_vehicle.cpp) and fire inside the game library, where no plugin sees a shot as an
 * event; what a plugin sees is the engine's temporary entities, which it may read and hold back (register_message on SVC_TEMPENTITY):
 *   - a machine gun (the tank's coaxial and pintle, the APC's, the truck's, the buggy's, the helicopter's two door guns) sends a
 *     TE_TRACER from its muzzle to the round's end every third round. A TE_TRACER that starts within reach of a vehicle is held back
 *     and the Mech's bullet and ribbon are flown over the same line instead. When the bullet cannot be made (st_vfx_bullets_max
 *     in the air, or the engine is short of entities) the original tracer goes out as it was.
 *   - the tank's gun sends TE_BEAMFOLLOW on its shell (class h9_veh_shell, life 4: the artillery's has life 12). The plugin adds the
 *     H9 rocket's smoke ribbon behind the shell and, at the muzzle, a cloud out of the barrel and a puff of dust off the ground
 *     in front of the tank. mp.dll's own orange tracer, flash, light and first puff stay.
 *   - the artillery's gun sends the same on its shell (class h9_veh_artyshell, life 12: a thin pale trail). The plugin holds it back and
 *     draws the arc itself: TE_BEAMPOINTS pieces along the shell's own path on the server, from the muzzle every 0.2 s, soft at both
 *     ends and ended where the shell burst. (The game's own ribbon began some way out of the barrel.) Clouds at the muzzle and dust round
 *     the gun as the tank's.
 * A message is held back, and what replaces it is sent, within the frame (a 0.01 s task: a message is not begun from inside a message's
 * hook). Everything goes to those who see the muzzle (PVS), the shell's ribbon to everybody as mp.dll's own tracer does.
 *
 * ONLY IN STRATEGY: off an h9_st_ map nothing is precached and no message is hooked; with st_active() false nothing is held back.
 * Without the sprites on disk the effect it needs is left out (the hold-back with it).
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 * The bullet and ribbon are the match mode's own (same GPL), copied here as the sentry's are.
 */

#include <amxmodx>
#include <fakemeta>
#include <st_api>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search

#define PLUGIN  "ST Vfx"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define VX_QUEUE        24      // shots waiting for the frame's task
#define VX_CMD_MG       1
#define VX_CMD_CANNON   2
#define VX_CMD_ARTY     3
#define VX_CMD_ARTYEND  4
#define VX_ARTY_MAX     16      // artillery shells followed at once
#define VX_ARTY_LIFE    40      // tenths of a second its ribbon lasts: a shell flies 4 to 6 s
#define VX_ARTY_WIDTH   22
#define VX_ARTY_STEP    2       // tenths of a second between two points of its ribbon
#define VX_ARTY_ALPHA   95      // a layer's brightness: a segment is drawn twice, its second layer a step later (the head fades in)
#define VX_TASK_ARTY    7502
#define VX_REACH        320.0   // a tracer begun within this of a vehicle is its gun's (the tank's muzzle is 225 out, 81 up)
#define VX_SPEED        2000.0  // a bullet's speed, the engine's own cap (sv_maxvelocity)
#define VX_TRAIL_LIFE   1       // the Mech's: tenths of a second a bullet's ribbon takes to fade behind it
#define VX_TRAIL_WIDTH  2       // the Mech's: units each side of the path

new g_on;                       // 1 on an h9_st_ map (set in plugin_precache)
new bool:g_have_st = true;
new g_spr_trail;                // sprites/h9_bullet_trail.spr
new g_spr_flash;                // sprites/h9_minigun_flash.spr: the Mech's muzzle flash
new g_spr_smoke;                // sprites/h9_rocket_smoke.spr: the shell's ribbon
new g_spr_cloud;                // sprites/h9/st_smoke.spr (mp.dll's own puff), else steam1: the barrel's cloud
new g_spr_dust;                 // sprites/dust.spr: four frames of rock chunks (additive): the blast's debris
new g_spr_dirt;                 // sprites/wood_smoke_add.spr: 17 animated frames of tan cloud (additive): dry ground's and sand's dust
new g_spr_snow;                 // sprites/gun_smoke_add.spr: the same cloud in cool grey-white: snow kicked up
new g_spr_ring;                 // sprites/h9/wx_ring.spr: the weather's own puddle ring
new g_spr_drop;                 // sprites/h9/wx_splash.spr: its splash, for puddles
new g_msg_wx;                   // the id of the weather message ("H9Weather", registered by h9_weather.amxx)
new g_wx_kind, g_wx_snow, g_wx_wet;   // what it last told a game: the weather's kind (9 a sandstorm), snow and water lying, each 0..255
new g_cv_ground;
new bool:g_bullet;              // models/bullet.mdl is on disk
new g_bullets;                  // bullets in the air now
new g_cv_mg, g_cv_cannon, g_cv_max, g_cv_arty;
new g_arty[VX_ARTY_MAX];        // artillery shells in the air, by entity
new g_arty_n;
new Float:g_arty_last[VX_ARTY_MAX][3];  // the ribbon's newest point, from the muzzle on
new Float:g_arty_old[VX_ARTY_MAX][3];   // the one before it
new Float:g_arty_vel[VX_ARTY_MAX][3];   // the shell's velocity at the newest point
new g_arty_segs[VX_ARTY_MAX];           // segments drawn
new g_arty_ticks[VX_ARTY_MAX];

new g_q_kind[VX_QUEUE];
new Float:g_q_a[VX_QUEUE][3];   // an MG's muzzle, a cannon's muzzle
new Float:g_q_b[VX_QUEUE][3];   // an MG's round's end, a cannon's direction
new g_q_ent[VX_QUEUE];          // a cannon's shell
new g_q_veh[VX_QUEUE];          // the vehicle that fired it

// THE HULL'S RECOIL: a damped kick drawn onto the tank's angles in what each client is sent (AddToFullPack), so the hull's real angles,
// position and collision are never touched. Only while a kick is alive is the forward registered.
#define VX_RC_AXLE      110.0   // the artillery truck turns about its rear wheels: lifted by this much times the sine of its pitch
#define VX_RC_MAX       8
#define VX_RC_LIFE      0.9     // seconds a kick is followed (it is 2 percent of itself by 0.7)
#define VX_RC_DECAY     5.5     // 1/s: the spring's damping (zeta 0.35 at 2.5 Hz)
#define VX_RC_OMEGA     14.7    // rad/s: its damped frequency; the first peak is 0.08 s in
#define VX_RC_NORM      1.67    // the response's first peak is 0.6 of the impulse: 1/0.6, so that the amplitudes below are the peaks
new g_rc_ent[VX_RC_MAX];
new Float:g_rc_t0[VX_RC_MAX];
new Float:g_rc_pitch[VX_RC_MAX], Float:g_rc_roll[VX_RC_MAX];
new g_rc_fw;                    // the forward's handle, 0 while no kick is alive
new g_cv_recoil, g_cv_rc_pitch, g_cv_rc_roll, g_cv_rc_apitch, g_cv_rc_aroll;
new Float:g_rc_axle[VX_RC_MAX];
new g_q_n;
new bool:g_task;

public plugin_natives()
{
	register_native("st_vfx_tracer", "nat_tracer");
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3))
	{
		g_have_st = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	g_on = 1;
	g_bullet = file_exists("models/bullet.mdl", true) != 0;
	if (g_bullet)
	{
		precache_model("models/bullet.mdl");
	}
	if (file_exists("sprites/h9_bullet_trail.spr", true))
	{
		g_spr_trail = precache_model("sprites/h9_bullet_trail.spr");
	}
	if (file_exists("sprites/h9_minigun_flash.spr", true))
	{
		g_spr_flash = precache_model("sprites/h9_minigun_flash.spr");
	}
	if (file_exists("sprites/h9_rocket_smoke.spr", true))
	{
		g_spr_smoke = precache_model("sprites/h9_rocket_smoke.spr");
	}
	if (file_exists("sprites/h9/st_smoke.spr", true))
	{
		g_spr_cloud = precache_model("sprites/h9/st_smoke.spr");
	}
	else if (file_exists("sprites/steam1.spr", true))
	{
		g_spr_cloud = precache_model("sprites/steam1.spr");
	}
	if (file_exists("sprites/dust.spr", true))
	{
		g_spr_dust = precache_model("sprites/dust.spr");
	}
	if (file_exists("sprites/wood_smoke_add.spr", true))
	{
		g_spr_dirt = precache_model("sprites/wood_smoke_add.spr");
	}
	if (file_exists("sprites/gun_smoke_add.spr", true))
	{
		g_spr_snow = precache_model("sprites/gun_smoke_add.spr");
	}
	if (file_exists("sprites/h9/wx_ring.spr", true))
	{
		g_spr_ring = precache_model("sprites/h9/wx_ring.spr");
	}
	if (file_exists("sprites/h9/wx_splash.spr", true))
	{
		g_spr_drop = precache_model("sprites/h9/wx_splash.spr");
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_mg     = register_cvar("st_vfx_mg",          "1");    // 1: the vehicles' machine guns draw the Mech M60's bullet and ribbon
	g_cv_cannon = register_cvar("st_vfx_cannon",      "1");    // 1: the tank's shell gets the smoke ribbon, the barrel its cloud and dust
	g_cv_ground   = register_cvar("st_vfx_ground",       "1");    // 1: the tank's blast kicks up the ground round it (dust, snow, sand, puddle rings)
	g_cv_arty     = register_cvar("st_vfx_arty",         "1");    // 1: the artillery's shell draws its arc in smoke, its gun a big cloud and dust
	g_cv_recoil   = register_cvar("st_vfx_recoil",       "1");    // 1: the tank's hull and the artillery truck rock when their gun fires
	g_cv_rc_pitch = register_cvar("st_vfx_recoil_pitch", "2.4");  // degrees at the first peak, a gun fired straight ahead (nose up)
	g_cv_rc_roll  = register_cvar("st_vfx_recoil_roll",  "2.0");  // degrees at the first peak, a gun fired abeam (the hull rolls away from the barrel)
	g_cv_rc_apitch = register_cvar("st_vfx_recoil_arty_pitch", "3.5");  // the artillery truck's: it squats on its rear, however high the barrel
	g_cv_rc_aroll = register_cvar("st_vfx_recoil_arty_roll", "2.5");
	g_cv_max    = register_cvar("st_vfx_bullets_max", "40");   // bullets in the air at once, all vehicles: past it the plain tracer goes out
	if (g_on)
	{
		register_message(SVC_TEMPENTITY, "msg_te");
	}
}

public plugin_cfg()
{
	// the weather's message is registered by h9_weather.amxx in its plugin_init: asked for here, after every plugin's, the engine answers with
	// the number it already has (a name nobody registered would be made here with a variable length: never asked before then)
	if (g_on && cvar_exists("h9_weather"))
	{
		g_msg_wx = engfunc(EngFunc_RegUserMsg, "H9Weather", 14);
		if (g_msg_wx > 0)
		{
			register_message(g_msg_wx, "msg_wx");
		}
	}
}

/// What the weather told a game: its kind, and the snow and the water that lie (what the ground there looks like is the game's; this is what
/// the server knows of it).
public msg_wx(msg_id, msg_dest, msg_entity)
{
	g_wx_kind = get_msg_arg_int(1);
	g_wx_snow = get_msg_arg_int(11);
	g_wx_wet = get_msg_arg_int(12);
	return PLUGIN_CONTINUE;
}

bool:vfx_live()
{
	return g_on && (!g_have_st || st_active());
}

/// 1 while the engine has room for another effect entity (the match mode's rule: more than 64 places free of its limit).
entity_room()
{
	return (engfunc(EngFunc_NumberOfEntities) + 64 < global_get(glb_maxEntities)) ? 1 : 0;
}

/// Whether a vehicle (h9_veh_*, not a shell) stands within VX_REACH of p.
bool:vehicle_near(const Float:p[3])
{
	new ent = -1, cls[24];
	while ((ent = st_sphere_next(ent, p, VX_REACH)) > 0)
	{
		pev(ent, pev_classname, cls, charsmax(cls));
		if (equal(cls, "h9_veh_", 7) && !equal(cls, "h9_veh_shell") && !equal(cls, "h9_veh_artyshell"))
		{
			return true;
		}
	}
	return false;
}

/// The engine's temporary entities, read as they are made.
public msg_te(msg_id, msg_dest, msg_entity)
{
	if (!vfx_live() || g_q_n >= VX_QUEUE)
	{
		return PLUGIN_CONTINUE;
	}
	new te = get_msg_arg_int(1);
	if (te == TE_EXPLOSION && g_arty_n)
	{
		new Float:p[3];
		for (new k = 0; k < 3; k++)
		{
			p[k] = get_msg_arg_float(2 + k);
		}
		arty_struck(p);
		return PLUGIN_CONTINUE;
	}
	if (te == TE_TRACER)
	{
		if (!get_pcvar_num(g_cv_mg) || !g_spr_trail || !g_bullet || g_bullets >= get_pcvar_num(g_cv_max) || !entity_room())
		{
			return PLUGIN_CONTINUE;
		}
		new Float:a[3], Float:b[3];
		for (new k = 0; k < 3; k++)
		{
			a[k] = get_msg_arg_float(2 + k);
			b[k] = get_msg_arg_float(5 + k);
		}
		if (!vehicle_near(a))
		{
			return PLUGIN_CONTINUE;
		}
		g_q_kind[g_q_n] = VX_CMD_MG;
		g_q_a[g_q_n] = a;
		g_q_b[g_q_n] = b;
		g_q_n++;
		arm_task();
		return PLUGIN_HANDLED;
	}
	if (te == TE_BEAMFOLLOW)
	{
		new life = get_msg_arg_int(4);
		new bool:arty = life == 12;
		if (life != 4 && !arty)
		{
			return PLUGIN_CONTINUE;
		}
		if (arty ? (!get_pcvar_num(g_cv_arty) && !get_pcvar_num(g_cv_recoil)) : (!get_pcvar_num(g_cv_cannon) && !get_pcvar_num(g_cv_recoil) && !get_pcvar_num(g_cv_ground)))
		{
			return PLUGIN_CONTINUE;
		}
		new ent = get_msg_arg_int(2);
		if (ent < 1 || !pev_valid(ent))
		{
			return PLUGIN_CONTINUE;
		}
		new cls[24];
		pev(ent, pev_classname, cls, charsmax(cls));
		if (!equal(cls, arty ? "h9_veh_artyshell" : "h9_veh_shell"))
		{
			return PLUGIN_CONTINUE;
		}
		new Float:o[3], Float:v[3], Float:len;
		pev(ent, pev_origin, o);
		pev(ent, pev_velocity, v);
		len = floatsqroot(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
		if (len < 1.0)
		{
			return PLUGIN_CONTINUE;
		}
		for (new k = 0; k < 3; k++)
		{
			v[k] /= len;
		}
		if (arty && !get_pcvar_num(g_cv_arty))
		{
			recoil_start(pev(ent, pev_owner), v, true);   // no ribbon: mp.dll's trail stays, the truck still rocks
			return PLUGIN_CONTINUE;
		}
		g_q_kind[g_q_n] = arty ? VX_CMD_ARTY : VX_CMD_CANNON;
		g_q_a[g_q_n] = o;
		g_q_b[g_q_n] = v;
		g_q_ent[g_q_n] = ent;
		g_q_veh[g_q_n] = pev(ent, pev_owner);
		recoil_start(g_q_veh[g_q_n], v, arty);
		g_q_n++;
		arm_task();
		if (arty)
		{
			return PLUGIN_HANDLED;   // mp.dll's thin trail is begun late by each game: the ribbon from the muzzle stands in for it
		}
	}
	return PLUGIN_CONTINUE;
}

arm_task()
{
	if (!g_task)
	{
		g_task = true;
		set_task(0.01, "fx_flush");
	}
}

public fx_flush()
{
	g_task = false;
	new n = g_q_n;
	g_q_n = 0;
	for (new i = 0; i < n; i++)
	{
		if (g_q_kind[i] == VX_CMD_MG)
		{
			mg_fx(g_q_a[i], g_q_b[i]);
		}
		else if (g_q_kind[i] == VX_CMD_ARTYEND)
		{
			arty_end(g_q_ent[i], g_q_a[i]);
		}
		else if (g_q_kind[i] == VX_CMD_ARTY)
		{
			arty_fx(g_q_veh[i], g_q_ent[i], g_q_a[i], g_q_b[i]);
		}
		else
		{
			if (get_pcvar_num(g_cv_cannon))
			{
				cannon_fx(g_q_ent[i], g_q_a[i], g_q_b[i]);
			}
			if (get_pcvar_num(g_cv_ground) && !dll_blast())
			{
				ground_fx(g_q_veh[i], g_q_b[i]);
			}
		}
	}
}

/// A few bits thrown up from a point. TE_SPRITETRAIL draws them added to the picture, as these additive sprites need
/// (TE_SPRITE_SPRAY draws them with alpha: every bit a black square).
sprite_bits(const Float:from[3], sprite, Float:lift, count, scale, speed, noise)
{
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, from);
	write_byte(TE_SPRITETRAIL);
	write_coord(floatround(from[0]));
	write_coord(floatround(from[1]));
	write_coord(floatround(from[2] + lift));
	write_coord(floatround(from[0]));
	write_coord(floatround(from[1]));
	write_coord(floatround(from[2] + lift + 40.0));
	write_short(sprite);
	write_byte(count);
	write_byte(5);      // life, tenths
	write_byte(scale);  // tenths
	write_byte(speed);  // along the line, tens of units a second
	write_byte(noise);
	message_end();
}

/// Whether the game library draws the tank's ground blast itself (its cvar st_tank_blast, registered by mp.dll alone and read at every
/// shot): this plugin's clouds then stay away, so the two never play together.
bool:dll_blast()
{
	return cvar_exists("st_tank_blast") && get_cvar_float("st_tank_blast") > 0.0;
}

/// The Mech M60's shot over one line: a bullet at 2000 units a second with the ribbon on it (turret_trail in ts_matchmode.sma).
mg_fx(Float:from[3], Float:to[3])
{
	new Float:dir[3], Float:dist;
	for (new k = 0; k < 3; k++)
	{
		dir[k] = to[k] - from[k];
	}
	dist = floatsqroot(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
	new b = 0;
	if (dist > 32.0 && entity_room())
	{
		b = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	}
	if (!b || !pev_valid(b))
	{
		// no bullet to be had: the tracer the game library sent, as it sent it
		message_begin_f(MSG_PVS, SVC_TEMPENTITY, from);
		write_byte(TE_TRACER);
		for (new k = 0; k < 3; k++)
		{
			write_coord(floatround(from[k]));
		}
		for (new k = 0; k < 3; k++)
		{
			write_coord(floatround(to[k]));
		}
		message_end();
		return;
	}
	new Float:vel[3], Float:ang[3];
	for (new k = 0; k < 3; k++)
	{
		vel[k] = dir[k] / dist * VX_SPEED;
	}
	engfunc(EngFunc_VecToAngles, vel, ang);
	ang[0] = -ang[0];   // a studio model's pitch is the other way from a vector's
	set_pev(b, pev_classname, "turret_bullet");
	engfunc(EngFunc_SetModel, b, "models/bullet.mdl");
	engfunc(EngFunc_SetOrigin, b, from);
	set_pev(b, pev_angles, ang);
	set_pev(b, pev_solid, SOLID_NOT);
	set_pev(b, pev_movetype, MOVETYPE_NOCLIP);
	set_pev(b, pev_velocity, vel);
	g_bullets++;
	new Float:life = dist / VX_SPEED;
	set_task((life > 0.1) ? life : 0.1, "remove_bullet", b);
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, from);
	write_byte(TE_BEAMFOLLOW);
	write_short(b);
	write_short(g_spr_trail);
	write_byte(VX_TRAIL_LIFE);
	write_byte(VX_TRAIL_WIDTH);
	write_byte(255);   // r
	write_byte(247);   // g
	write_byte(230);   // b: a warm white
	write_byte(255);   // brightness
	message_end();
}

public remove_bullet(taskid)
{
	if (g_bullets > 0)
	{
		g_bullets--;
	}
	if (pev_valid(taskid))
	{
		engfunc(EngFunc_RemoveEntity, taskid);
	}
}

/// st_vfx_tracer(from, to, bool:flash): another plugin's round (the MG Tower's) drawn as the vehicles' are, with the muzzle flash if
/// asked. 0 when it is not drawn here (off, the files missing, st_vfx_bullets_max in the air): the caller sends its own tracer.
public nat_tracer()
{
	if (!vfx_live() || !get_pcvar_num(g_cv_mg) || !g_spr_trail || !g_bullet || g_bullets >= get_pcvar_num(g_cv_max) || !entity_room())
	{
		return 0;
	}
	new Float:from[3], Float:to[3];
	get_array_f(1, from, 3);
	get_array_f(2, to, 3);
	if (get_param(3) && g_spr_flash)
	{
		message_begin_f(MSG_PVS, SVC_TEMPENTITY, from);
		write_byte(TE_SPRITE);
		write_coord(floatround(from[0]));
		write_coord(floatround(from[1]));
		write_coord(floatround(from[2]));
		write_short(g_spr_flash);
		write_byte(5);     // scale, tenths
		write_byte(220);   // brightness
		message_end();
	}
	mg_fx(from, to);
	return 1;
}

/// The tank's shot: the smoke ribbon behind the shell, a cloud out of the barrel, dust off the ground ahead of the tank.
cannon_fx(ent, Float:muzzle[3], Float:dir[3])
{
	if (g_spr_smoke && pev_valid(ent))
	{
		message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
		write_byte(TE_BEAMFOLLOW);
		write_short(ent);
		write_short(g_spr_smoke);
		write_byte(20);    // life, tenths: the trail lasts 2 s
		write_byte(5);     // width: half the rocket's ribbon
		write_byte(215);   // r
		write_byte(215);   // g
		write_byte(220);   // b
		write_byte(170);   // brightness
		message_end();
	}
	if (g_spr_cloud)
	{
		// out of the barrel: three puffs along the line of fire past the one mp.dll puts 24 units out, each bigger and slower than the last
		for (new p = 0; p < 3; p++)
		{
			new Float:at[3];
			for (new k = 0; k < 3; k++)
			{
				at[k] = muzzle[k] + dir[k] * (50.0 + 45.0 * float(p));
			}
			message_begin_f(MSG_PVS, SVC_TEMPENTITY, muzzle);
			write_byte(TE_SMOKE);
			write_coord(floatround(at[0]));
			write_coord(floatround(at[1]));
			write_coord(floatround(at[2] - 6.0));
			write_short(g_spr_cloud);
			write_byte(36 + 6 * p);   // scale, tenths
			write_byte(9 - p);        // frame rate
			message_end();
		}
	}
}

/// The artillery's shot: the thick ribbon that draws the arc, clouds at the muzzle, the ground round the gun.
arty_fx(veh, ent, Float:muzzle[3], Float:dir[3])
{
	if (g_spr_smoke && pev_valid(ent) && g_arty_n < VX_ARTY_MAX)
	{
		new i = g_arty_n++;
		g_arty[i] = ent;
		g_arty_last[i] = muzzle;
		g_arty_old[i] = muzzle;
		g_arty_vel[i][0] = g_arty_vel[i][1] = g_arty_vel[i][2] = 0.0;
		g_arty_segs[i] = 0;
		g_arty_ticks[i] = 0;
		if (!task_exists(VX_TASK_ARTY))
		{
			set_task(0.1, "arty_tick", VX_TASK_ARTY, _, _, "b");
		}
	}
	if (g_spr_cloud)
	{
		for (new p = 0; p < 3; p++)
		{
			new Float:at[3];
			for (new k = 0; k < 3; k++)
			{
				at[k] = muzzle[k] + dir[k] * (30.0 + 45.0 * float(p));
			}
			message_begin_f(MSG_PVS, SVC_TEMPENTITY, muzzle);
			write_byte(TE_SMOKE);
			write_coord(floatround(at[0]));
			write_coord(floatround(at[1]));
			write_coord(floatround(at[2] - 10.0));
			write_short(g_spr_cloud);
			write_byte(24 + 6 * p);    // scale, tenths
			write_byte(6);             // frame rate: it hangs longer than the tank's
			message_end();
		}
	}
	if (get_pcvar_num(g_cv_ground))
	{
		ground_fx(veh, dir);
	}
}

/**
 * The artillery's ribbon is drawn by the server along the path its shell really flies, from the muzzle to where it strikes: a beam that
 * follows the entity is begun by each game some way out of the barrel. A segment is drawn twice, the second time a step later, so
 * the head is soft; the first two from the muzzle and the last into the blast are thinner.
 */
arty_beam(const Float:from[3], const Float:to[3], width, alpha)
{
	message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
	write_byte(TE_BEAMPOINTS);
	for (new k = 0; k < 3; k++)
	{
		write_coord(floatround(from[k]));
	}
	for (new k = 0; k < 3; k++)
	{
		write_coord(floatround(to[k]));
	}
	write_short(g_spr_smoke);
	write_byte(0);      // first frame
	write_byte(0);      // frame rate
	write_byte(VX_ARTY_LIFE);
	write_byte(width);
	write_byte(0);      // no noise
	write_byte(205);    // r
	write_byte(205);    // g
	write_byte(210);    // b
	write_byte(alpha);
	write_byte(0);      // scroll
	message_end();
}

arty_width(segment)
{
	return segment == 0 ? VX_ARTY_WIDTH * 2 / 5 : segment == 1 ? VX_ARTY_WIDTH * 7 / 10 : VX_ARTY_WIDTH;
}

arty_point(i, const Float:at[3], bool:seen)
{
	if (seen)
	{
		arty_beam(g_arty_last[i], at, arty_width(g_arty_segs[i]), VX_ARTY_ALPHA);
		if (g_arty_segs[i] > 0)
		{
			arty_beam(g_arty_old[i], g_arty_last[i], arty_width(g_arty_segs[i] - 1), VX_ARTY_ALPHA);
		}
	}
	g_arty_old[i] = g_arty_last[i];
	g_arty_last[i] = at;
	g_arty_segs[i]++;
}

arty_drop(i)
{
	g_arty_n--;
	g_arty[i] = g_arty[g_arty_n];
	g_arty_last[i] = g_arty_last[g_arty_n];
	g_arty_old[i] = g_arty_old[g_arty_n];
	g_arty_vel[i] = g_arty_vel[g_arty_n];
	g_arty_segs[i] = g_arty_segs[g_arty_n];
	g_arty_ticks[i] = g_arty_ticks[g_arty_n];
}

/// A blast: the shell that was about to get there ends its ribbon in it (drawn after the message, never inside its hook).
arty_struck(const Float:at[3])
{
	for (new i = 0; i < g_arty_n; i++)
	{
		if (pev_valid(g_arty[i]) && entity_near(g_arty[i], at, 200.0) && g_q_n < VX_QUEUE)
		{
			g_q_kind[g_q_n] = VX_CMD_ARTYEND;
			g_q_ent[g_q_n] = g_arty[i];
			g_q_a[g_q_n] = at;
			g_q_n++;
			arm_task();
			return;
		}
	}
}

bool:entity_near(ent, const Float:at[3], Float:reach)
{
	new Float:o[3];
	pev(ent, pev_origin, o);
	return get_distance_f(o, at) <= reach;
}

arty_end(ent, const Float:at[3])
{
	for (new i = 0; i < g_arty_n; i++)
	{
		if (g_arty[i] != ent)
		{
			continue;
		}
		arty_beam(g_arty_last[i], at, VX_ARTY_WIDTH * 2 / 3, VX_ARTY_ALPHA);
		arty_beam(g_arty_old[i], g_arty_last[i], arty_width(g_arty_segs[i]), VX_ARTY_ALPHA);
		arty_drop(i);
		break;
	}
}

public arty_tick()
{
	new cls[24];
	for (new i = g_arty_n - 1; i >= 0; i--)
	{
		new ent = g_arty[i];
		new bool:there = pev_valid(ent) != 0;
		if (there)
		{
			pev(ent, pev_classname, cls, charsmax(cls));
			there = equal(cls, "h9_veh_artyshell") != 0;
		}
		if (!there)
		{
			arty_drop(i);   // gone with no blast (the sky)
			continue;
		}
		if (++g_arty_ticks[i] < VX_ARTY_STEP)
		{
			continue;
		}
		g_arty_ticks[i] = 0;
		new Float:at[3];
		pev(ent, pev_origin, at);
		arty_point(i, at, (pev(ent, pev_effects) & EF_NODRAW) == 0);   // above the sky: not drawn
	}
	if (!g_arty_n)
	{
		remove_task(VX_TASK_ARTY);
	}
}

/// The ground round the tank kicked up by its blast: a ring of animated clouds, mostly ahead of the barrel, in the colour of what lies there
/// (the weather's: sand in a sandstorm, snow lying, a puddle's rings and drops where water lies), and a few chunks thrown up.
ground_fx(veh, Float:dir[3])
{
	if (veh < 1 || !pev_valid(veh))
	{
		return;
	}
	new Float:org[3], Float:top[3], Float:low[3];
	pev(veh, pev_origin, org);
	top = org;
	low = org;
	low[2] -= 260.0;
	engfunc(EngFunc_TraceLine, top, low, IGNORE_MONSTERS, veh, 0);
	new Float:fr;
	get_tr2(0, TR_flFraction, fr);
	if (fr >= 1.0)
	{
		return;   // up in the air: nothing to kick up
	}
	new Float:base[3];
	get_tr2(0, TR_vecEndPos, base);
	// what lies on the ground: only under the open sky (a line straight up that meets no roof, or ends in sky)
	new kind = 0;   // 0 bare ground, 1 sand, 2 snow, 3 water
	top = base;
	top[2] += 8.0;
	low = top;
	low[2] += 65536.0;
	engfunc(EngFunc_TraceLine, top, low, IGNORE_MONSTERS, veh, 0);
	get_tr2(0, TR_flFraction, fr);
	new bool:open = fr >= 1.0;
	if (!open)
	{
		new Float:e[3];
		get_tr2(0, TR_vecEndPos, e);
		e[2] += 4.0;
		open = engfunc(EngFunc_PointContents, e) == CONTENTS_SKY;
	}
	if (open)
	{
		kind = (g_wx_kind == 9) ? 1 : (g_wx_snow >= 64) ? 2 : (g_wx_wet >= 64) ? 3 : 0;
	}
	new spr = (kind == 2) ? g_spr_snow : g_spr_dirt;
	new Float:yaw = floatatan2(dir[1], dir[0], degrees);
	// where the clouds stand, as angles from the barrel's own direction and units out from the hull's middle: most of them ahead
	new const Float:ang[8] = { 0.0, 26.0, -26.0, 55.0, -55.0, 100.0, -100.0, 180.0 };
	new const Float:out[8] = { 230.0, 210.0, 210.0, 170.0, 170.0, 120.0, 120.0, 110.0 };
	for (new i = 0; i < 8; i++)
	{
		new Float:a = (yaw + ang[i]) * 0.0174533;
		new Float:p[3], Float:q[3];
		p[0] = base[0] + floatcos(a, radian) * out[i];
		p[1] = base[1] + floatsin(a, radian) * out[i];
		p[2] = base[2] + 60.0;
		q = p;
		q[2] -= 200.0;
		engfunc(EngFunc_TraceLine, p, q, IGNORE_MONSTERS, veh, 0);
		get_tr2(0, TR_flFraction, fr);
		if (fr >= 1.0)
		{
			continue;
		}
		new Float:h[3];
		get_tr2(0, TR_vecEndPos, h);
		if (kind == 3 && g_spr_ring)
		{
			// a ripple: a flat ring that spreads over the water and fades
			message_begin_f(MSG_PVS, SVC_TEMPENTITY, h);
			write_byte(TE_BEAMDISK);
			write_coord(floatround(h[0]));
			write_coord(floatround(h[1]));
			write_coord(floatround(h[2] + 2.0));
			write_coord(floatround(h[0]));
			write_coord(floatround(h[1]));
			write_coord(floatround(h[2] + 2.0 + 90.0 + 12.0 * float(i % 3)));   // the axis: its length is the ring's last radius
			write_short(g_spr_ring);
			write_byte(0);     // first frame
			write_byte(0);     // frame rate
			write_byte(8);     // life, tenths: 0.8 s
			write_byte(7);     // width
			write_byte(0);     // no noise
			write_byte(205);   // r
			write_byte(220);   // g
			write_byte(235);   // b
			write_byte(150);   // brightness
			write_byte(0);     // scroll
			message_end();
			if (g_spr_drop && (i % 2) == 0)
			{
				sprite_bits(h, g_spr_drop, 4.0, 5, 3, 7, 4);
			}
		}
		else if (spr)
		{
			// TE_SPRITE draws it additive and animates it once through (17 frames at 10 a second): TE_EXPLOSION drew these sprites as black squares
			message_begin_f(MSG_PVS, SVC_TEMPENTITY, h);
			write_byte(TE_SPRITE);
			write_coord(floatround(h[0]));
			write_coord(floatround(h[1]));
			write_coord(floatround(h[2] + 20.0));
			write_short(spr);
			write_byte((i < 5 ? 17 : 12) + (i % 3));   // scale, tenths of the sprite's own size
			write_byte(170);                           // brightness
			message_end();
		}
	}
	// the chunks it throws up, ahead of the barrel (rock for bare ground and sand, a spray of the weather's own flakes in snow)
	new dbg = (kind == 2 && g_spr_snow) ? 0 : g_spr_dust;
	if (dbg && kind != 3)
	{
		new Float:c[3];
		c[0] = base[0] + dir[0] * 200.0;
		c[1] = base[1] + dir[1] * 200.0;
		c[2] = base[2] + 6.0;
		sprite_bits(c, dbg, 0.0, 7, 2, 12, 6);
	}
}
/* ---- the hull's recoil ---------------------------------------------------------------------------------------------------------- */

/// A shell was fired by vehicle veh along dir (a unit vector): the hull pitches nose up for a gun fired ahead and rolls away from the
/// barrel for one fired abeam, as the gun's direction relative to the hull's yaw says, and settles back as a damped spring.
recoil_start(veh, const Float:dir[3], bool:arty)
{
	if (!get_pcvar_num(g_cv_recoil) || veh < 1 || !pev_valid(veh))
	{
		return;
	}
	new Float:ang[3];
	pev(veh, pev_angles, ang);
	// the tank's kick shrinks as the barrel is raised; the artillery's goes by the barrel's heading alone, or a high arc would not move it
	new Float:horiz = arty ? 1.0 : floatsqroot(dir[0] * dir[0] + dir[1] * dir[1]);
	new Float:rel = floatatan2(dir[1], dir[0], degrees) - ang[1];
	new slot = -1;
	for (new i = 0; i < VX_RC_MAX; i++)
	{
		if (g_rc_ent[i] == veh)
		{
			slot = i;
			break;
		}
		if (slot < 0 && !g_rc_ent[i])
		{
			slot = i;
		}
	}
	if (slot < 0)
	{
		return;
	}
	g_rc_ent[slot] = veh;
	g_rc_t0[slot] = get_gametime();
	// a studio model's pitch is positive nose down: nose up is minus; a positive roll is the hull's right side down
	g_rc_axle[slot] = arty ? VX_RC_AXLE : 0.0;
	g_rc_pitch[slot] = -get_pcvar_float(arty ? g_cv_rc_apitch : g_cv_rc_pitch) * floatcos(rel, degrees) * horiz;
	g_rc_roll[slot] = get_pcvar_float(arty ? g_cv_rc_aroll : g_cv_rc_roll) * floatsin(rel, degrees) * horiz;
	if (!g_rc_fw)
	{
		g_rc_fw = register_forward(FM_AddToFullPack, "fw_atfp_post", 1);
		set_task(0.1, "recoil_tick", 7501, _, _, "b");
	}
}

public recoil_tick()
{
	new Float:now = get_gametime(), live = 0;
	for (new i = 0; i < VX_RC_MAX; i++)
	{
		if (g_rc_ent[i] && (now - g_rc_t0[i] > VX_RC_LIFE || !pev_valid(g_rc_ent[i])))
		{
			g_rc_ent[i] = 0;
		}
		live += g_rc_ent[i] ? 1 : 0;
	}
	if (!live && g_rc_fw)
	{
		unregister_forward(FM_AddToFullPack, g_rc_fw, 1);
		g_rc_fw = 0;
		remove_task(7501);
	}
}

/// What each client is sent of a kicked tank: its angles plus the spring's offset now. Nothing of the entity itself changes.
public fw_atfp_post(es, e, ent, host, hostflags, player, pSet)
{
	if (player || ent < 1)
	{
		return FMRES_IGNORED;
	}
	for (new i = 0; i < VX_RC_MAX; i++)
	{
		if (g_rc_ent[i] == ent)
		{
			new Float:t = get_gametime() - g_rc_t0[i];
			if (t < 0.0 || t > VX_RC_LIFE)
			{
				return FMRES_IGNORED;
			}
			new Float:x = VX_RC_NORM * floatpower(2.718282, -VX_RC_DECAY * t) * floatsin(VX_RC_OMEGA * t, radian);
			new Float:a[3];
			get_es(es, ES_Angles, a);
			a[0] += g_rc_pitch[i] * x;
			a[2] += g_rc_roll[i] * x;
			set_es(es, ES_Angles, a);
			if (g_rc_axle[i] > 0.0)
			{
				new Float:o[3];
				get_es(es, ES_Origin, o);
				o[2] += g_rc_axle[i] * floatabs(floatsin(g_rc_pitch[i] * x, degrees));
				set_es(es, ES_Origin, o);
			}
			break;
		}
	}
	return FMRES_IGNORED;
}
