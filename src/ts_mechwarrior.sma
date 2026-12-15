/*
 * ts_mechwarrior.sma -- MECH WARRIOR, a mode for ts_matchmode.
 *
 * The match with the classes cut down: each side gets one Officer, on two lives, as many Mechs
 * as it likes, on three lives each, and the Combat Engineer, who keeps the Mechs in ammunition
 * and stands up turrets and transporter pads. Every other class is gone from the class menu,
 * and every bot plays a Mech. The rest is the match as ts_matchmode plays it:
 * elimination rounds, the fallen back with their side's respawn wave while their lives last,
 * sudden death, the score and the match's end.
 *
 * WHICH MAPS. Any map whose name starts h9_mw_, while tsm_mechwarrior_mode is 1. A map with
 * siege objectives stays a siege map (ts_matchmode refuses the claim), and the first mode to
 * claim a map keeps it.
 *
 * THE CLASSES. Found by their perks in ts_matchmode.cfg -- the Officer's, the Mech's and the
 * Combat Engineer's -- not by their numbers, so reordering the tsm_classN lines does not break
 * the mode. tsm_mw_officers, tsm_mw_officer_lives, tsm_mw_mechs and tsm_mw_mech_lives set the
 * counts. tsm_mw_engineer lets the Combat Engineer in, at his class's own limit a side
 * (tsm_class_limits) and on its own lives (tsm_class_lives). They are read at the claim and
 * again as each round starts, so a mapconfig or a console change takes effect from the next
 * round. The lives need tsm_respawns 1.
 *
 * THE MODE API. Everything comes through include\tsm_api.inc. With ts_matchmode missing, or
 * too old to take class rules, the native filter lets this plugin load, and it does nothing.
 *
 * THE MECH'S EFFECTS. A Mech stunting or super-jumping gets a thruster at its back and a thrust
 * sound (a super-jump from its take-off until it stops rising, MW_LEAP_UP, as ARP's mechs), and a Mech
 * landing from a fall gets a cloud of dust under it, so that a jump reads as a jump. The stunt is
 * the mod's own state, pev_iuser4 & 0x10c10 -- the mask reTS itself tests to take a stunting
 * player's damage down and to score a STUNT kill -- so nothing has to be told when a stunt starts
 * or ends. Only players on the Mech class are touched, by tsm_class_of, in every mode that plays
 * the Mech and not this one alone: the sprites and the sound are precached on every map, and the
 * effects are drawn wherever the match mode is on.
 *
 * The mod already shakes the screen when a super-jump lands (reTS dlls/player.cpp, the
 * TSSTUNT_WHEEL_DONE block) and already plays the fall sound, and it draws no particles of its
 * own for either, so none of this doubles what the game does. tsm_mw_thruster and
 * tsm_mw_landdust turn the two halves off; tsm_mw_thruster_max caps how many thrusters are drawn
 * in one pass, because every bot plays a Mech and a round of them all stunting at once would
 * otherwise be a temp entity each.
 *
 * THE DAMAGED MECH. A Mech that is hurt looks it, in the same pass and on the same players: under
 * tsm_mech_wear percent of his class's health he wears the model's damaged skin (1: scraped,
 * dented, scorched), under half of that its wrecked one (2: burnt, torn open on its wiring), and at
 * or over it he is whole (0), which a new life always is. The skins are the mech models' own
 * families (modelling\make-mech-damage.mjs); a model without them draws whole. Under
 * tsm_mech_smoke percent he sparks and smokes as the Apollo RP mech does under arp_h9_mech_smoke
 * (ARP_H9Mech.sma, wreck_tick: the same sparks, sprites and short-circuit crackle), the more often
 * and the thicker the less he has. A player this plugin put a skin on who is no longer a Mech gets
 * skin 0 back; no one else's skin is touched, so the Apollo RP mech keeps its own.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsm_api>

#define PLUGIN  "TS Mech Warrior"
#define VERSION "1.0"
#define AUTHOR  "tsm"

#define MW_BUILD "1.0-modes2"

#define MW_TASK_CLAIM  71301
#define MW_TASK_FX     71302
#define MW_PREFIX      "h9_mw_"
#define MAXPL          (MAX_PLAYERS + 1)

// The mod's own "is stunting" mask: reTS tests pev->iuser4 & 0x10c10 in dlls/player.cpp (incoming
// damage x0.7 while stunting) and in dlls/multiplay_gamerules.cpp (a STUNT kill). Reading the same
// bits means the effects start and stop exactly when the game says a stunt does.
#define MW_STUNT_MASK  0x10c10
// How often the Mechs are looked at. A stunt lasts about a second, so a tenth of a second catches
// its start, its end and a landing without a per-frame forward.
#define MW_FX_TICK     0.1
// How fast a Mech has to be coming down for the landing to raise dust, in units a second. A step
// off a kerb is nowhere near it; a super-jump (velocity.z 400 up) comes down well past it.
#define MW_LAND_Z      -300.0
// How fast a Mech has to leave the ground for its jump to be a super-jump, in units a second upward: a super-jump
// takes off at 400, a plain jump at 237. TS does not count a super-jump as a stunt (no pev_iuser4 bit), so it is
// told by this, as ARP_H9Mech.sma tells it (MX_LEAP_UP), and the thruster burns from the take-off until it stops rising.
#define MW_LEAP_UP     250.0
// The fall speed the biggest cloud is drawn at: between the two the cloud grows with the drop.
#define MW_LAND_Z_FULL -900.0
// The thrust: the rocket launch sample, played low, which is a thruster rather than a shot. A
// single shot of 0.43 s, not a loop, so it cannot outlive the stunt that started it -- a loop
// would have to be stopped on death, on a disconnect and at the round's end to be safe.
#define MW_SND_THRUST  "weapons/rocketfire1.wav"
#define MW_SND_FILE    "sound/weapons/rocketfire1.wav"
// The damaged Mech's crackle of a short circuit: the welding sparks ARP_H9Mech.sma's wreck_tick plays.
new const g_wreck_snd[][] = { "buttons/spark1.wav", "buttons/spark3.wav", "buttons/spark4.wav", "buttons/spark5.wav", "buttons/spark6.wav" };

new g_cv_mode, g_cv_desc, g_cv_officers, g_cv_officer_lives, g_cv_mechs, g_cv_mech_lives;
new g_cv_engineer;
new g_cv_thruster, g_cv_landdust, g_cv_thruster_max;
new g_cv_wear, g_cv_smoke;

// The sprites, 0 when the file is not installed: an effect whose sprite is missing is skipped
// rather than precached blind, which would take the server down on a map change.
new g_spr_flash, g_spr_smoke, g_spr_dust, g_spr_bigdust, g_spr_billow;
new bool:g_snd_thrust = false;
new g_wreck_ok[sizeof g_wreck_snd]; // the crackles that are installed, and so precached
new g_wreck_n;                      // how many of them

new bool:g_was_stunt[MAXPL];   // was this player stunting last pass, for the two edges
new bool:g_was_air[MAXPL];     // was it off the ground last pass, for the landing edge
new bool:g_stunt_air[MAXPL];   // a stunt carried it off the ground, so its touchdown is a stunt landing
new Float:g_fall_z[MAXPL];     // the speed it was last coming down at, kept while it is airborne
new bool:g_thrust_flip[MAXPL]; // every other pass draws the thruster, so one sprite per 0.2 s
new bool:g_leap[MAXPL];        // on its way up in a super-jump: the thruster burns as in a stunt
new bool:g_skinned[MAXPL];     // this plugin put a damaged skin on this player, so it takes it off again
new Float:g_smoke_at[MAXPL];   // when a badly damaged Mech next sparks and smokes

new bool:g_have_core = true;   // cleared by the native filter when ts_matchmode is not loaded
new bool:g_active = false;     // this map is claimed for Mech Warrior
new g_mapname[32];
new g_officer;                 // the Officer's class, 1 and up; 0 when ts_matchmode.cfg has none
new g_mech;                    // the Mech's class, 1 and up
new g_engineer;                // the Combat Engineer's class, 1 and up; 0 when ts_matchmode.cfg has none
new g_eng_on = -1;             // whether the Engineer was last played, for the log
new g_rules[4] = { -1, ... };  // the counts last applied, for the log: officers, their lives, mechs, theirs

public plugin_natives()
{
	set_native_filter("native_filter");
}

/// A missing tsm_* native is allowed: the call returns 0, and this plugin stays out of the way.
public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "tsm_", 4))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

/*
 * The Mech's sprites and sound, on every map: the Mech is a class of the match mode, played in every
 * mode that has it, as ts_matchmode precaches the Mech's gun effects on every map. Each one is
 * checked on disk first and left at 0 when it is absent, because precaching a model that is not
 * there ends the map.
 */
public plugin_precache()
{
	// afire is an eight-frame flame, 128x256, and a temp-entity sprite plays a sprite through, so
	// it burns rather than sits. h9_rocket_flash is a radial starburst: it reads as a shot going
	// off, not as a jet running, which is why the thruster does not use it.
	if (file_exists("sprites/afire.spr", true))
	{
		g_spr_flash = precache_model("sprites/afire.spr");
	}
	else if (file_exists("sprites/h9_rocket_flash.spr", true))
	{
		g_spr_flash = precache_model("sprites/h9_rocket_flash.spr");
	}
	if (file_exists("sprites/h9_rocket_smoke.spr", true))
	{
		g_spr_smoke = precache_model("sprites/h9_rocket_smoke.spr");
	}
	if (file_exists("sprites/dust.spr", true))
	{
		g_spr_dust = precache_model("sprites/dust.spr");
	}
	if (file_exists("sprites/taxi_dust.spr", true))
	{
		g_spr_bigdust = precache_model("sprites/taxi_dust.spr");
	}
	// seven frames, and additive despite the name, so it rolls and it is bright enough to see
	if (file_exists("sprites/black_smoke1.spr", true))
	{
		g_spr_billow = precache_model("sprites/black_smoke1.spr");
	}
	if (file_exists(MW_SND_FILE, true))
	{
		precache_sound(MW_SND_THRUST);
		g_snd_thrust = true;
	}
	for (new i = 0; i < sizeof g_wreck_snd; i++)
	{
		new path[64];
		formatex(path, charsmax(path), "sound/%s", g_wreck_snd[i]);
		if (file_exists(path, true))
		{
			precache_sound(g_wreck_snd[i]);
			g_wreck_ok[g_wreck_n++] = i;
		}
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_cv_mode          = register_cvar("tsm_mechwarrior_mode",     "1");
	g_cv_desc          = register_cvar("tsm_gamedesc_mechwarrior", "Mech Warrior");
	g_cv_officers      = register_cvar("tsm_mw_officers",          "1");
	g_cv_officer_lives = register_cvar("tsm_mw_officer_lives",     "2");
	g_cv_mechs         = register_cvar("tsm_mw_mechs",             "0");
	g_cv_mech_lives    = register_cvar("tsm_mw_mech_lives",        "3");
	g_cv_engineer      = register_cvar("tsm_mw_engineer",          "1");

	// The Mech's effects. Both on: they are this mode's own and no other mode or class sees them.
	g_cv_thruster      = register_cvar("tsm_mw_thruster",          "1");
	g_cv_landdust      = register_cvar("tsm_mw_landdust",          "1");
	// 0 is no cap. Every bot plays a Mech, so a round of them stunting together is this many
	// sprites a pass and no more.
	g_cv_thruster_max  = register_cvar("tsm_mw_thruster_max",      "6");

	// The damaged Mech, in percent of his class's health: the damaged skin under tsm_mech_wear (the
	// wrecked one under half of it), the sparks and smoke under tsm_mech_smoke. 0 turns either off.
	g_cv_wear          = register_cvar("tsm_mech_wear",            "66");
	g_cv_smoke         = register_cvar("tsm_mech_smoke",           "33");

	register_concmd("amx_tsm_mw", "cmd_mw_dump", ADMIN_CFG, " - the Mech Warrior mode's whole state");
}

public plugin_cfg()
{
	get_mapname(g_mapname, charsmax(g_mapname));

	new dir[64], file[160];
	get_configsdir(dir, charsmax(dir));
	formatex(file, charsmax(file), "%s/ts_mechwarrior.cfg", dir);
	if (file_exists(file))
	{
		server_cmd("exec %s", file);
		server_exec();
	}

	// After the map's entities and h9_autoconfig's ts/mapconfigs/<map>.cfg, like the other modes.
	set_task(2.0, "task_claim", MW_TASK_CLAIM);
}

/* ---- the claim -------------------------------------------------------------------------- */

public task_claim()
{
	// The Mech's effects, in whatever mode plays the Mech: its class, found by its perk, and the pass
	// that draws them, which runs on every map and draws only while the match mode is on (task_fx).
	if (g_have_core && !g_mech)
	{
		g_mech = tsm_class_of_perk(TSM_PERK_MECH);
	}
	if (g_have_core && g_mech && !task_exists(MW_TASK_FX))
	{
		set_task(MW_FX_TICK, "task_fx", MW_TASK_FX, "", 0, "b");
	}

	// tsm_enabled 0: the map plays as the game ships (ts_matchmode's per-map rule, or the map's mapconfig).
	if (!g_have_core || !get_pcvar_num(g_cv_mode) || !equali(g_mapname, MW_PREFIX, strlen(MW_PREFIX)) || !get_cvar_num("tsm_enabled"))
	{
		return;
	}

	// The two classes the mode is played with, by their perks. tsm_class_count() is also the
	// test for a ts_matchmode new enough to take class rules: an older one leaves it unbound.
	new classes = tsm_class_count();
	g_officer = tsm_class_of_perk(TSM_PERK_OFFICER);
	g_mech = tsm_class_of_perk(TSM_PERK_MECH);
	g_engineer = tsm_class_of_perk(TSM_PERK_ENGINEER);
	if (!g_have_core || !classes)
	{
		log_amx("[MECHWARRIOR] %s wanted Mech Warrior but ts_matchmode is missing or too old for class rules.", g_mapname);
		return;
	}
	if (!g_mech)
	{
		log_amx("[MECHWARRIOR] %s wanted Mech Warrior but ts_matchmode.cfg has no Mech class (perk 7).", g_mapname);
		return;
	}

	new desc[64];
	get_pcvar_string(g_cv_desc, desc, charsmax(desc));
	if (!desc[0])
	{
		copy(desc, charsmax(desc), "Mech Warrior");
	}
	if (!tsm_mode_claim("mechwarrior", desc, 0))
	{
		log_amx("[MECHWARRIOR] %s wanted Mech Warrior but the claim was refused (siege objectives or another mode).",
			g_mapname);
		return;
	}

	g_active = true;
	apply_rules();
	log_amx("[MECHWARRIOR] %s is a Mech Warrior map: class %d is the Officer, class %d the Mech.",
		g_mapname, g_officer, g_mech);
}

/// The Combat Engineer's limit a side as ts_matchmode.cfg has it: his class's number in tsm_class_limits (the first is class 1),
/// 0 for no limit when that list is blank or stops short of him.
engineer_limit()
{
	new spec[128], field[16], rest[128], carry[128];
	get_cvar_string("tsm_class_limits", spec, charsmax(spec));
	copy(rest, charsmax(rest), spec);
	for (new cls = 1; rest[0]; cls++)
	{
		strtok(rest, field, charsmax(field), carry, charsmax(carry), ',', 1);
		if (cls == g_engineer)
		{
			return max(str_to_num(field), 0);
		}
		copy(rest, charsmax(rest), carry);
	}
	return 0;
}

/*
 * The class rules, from the cvars: the Officer limited to tsm_mw_officers a side on
 * tsm_mw_officer_lives lives (0 officers is no Officer at all), the Mech to tsm_mw_mechs a
 * side (0 no limit) on tsm_mw_mech_lives, the Combat Engineer played with tsm_mw_engineer 1
 * (his class's own limit and lives), every other class not played, and every bot a Mech.
 * Logged when the counts change.
 */
apply_rules()
{
	new rules[4];
	rules[0] = max(get_pcvar_num(g_cv_officers), 0);
	rules[1] = max(get_pcvar_num(g_cv_officer_lives), 1);
	rules[2] = max(get_pcvar_num(g_cv_mechs), 0);
	rules[3] = max(get_pcvar_num(g_cv_mech_lives), 1);

	new count = tsm_class_count();
	for (new cls = 1; cls <= count; cls++)
	{
		if (cls == g_officer)
		{
			tsm_class_rule(cls, rules[0] ? rules[0] : -1, rules[1]);
		}
		else if (cls == g_mech)
		{
			tsm_class_rule(cls, rules[2], rules[3]);
		}
		else if (cls == g_engineer && get_pcvar_num(g_cv_engineer))
		{
			tsm_class_rule(cls, engineer_limit(), 0);
		}
		else
		{
			tsm_class_rule(cls, -1, 0);
		}
	}
	tsm_mode_bot_class(g_mech);

	new eng_on = (g_engineer && get_pcvar_num(g_cv_engineer)) ? 1 : 0;
	if (eng_on != g_eng_on)
	{
		g_eng_on = eng_on;
		if (eng_on)
		{
			log_amx("[MECHWARRIOR] The Combat Engineer (class %d) is played: %d a side (0 no limit), on the lives tsm_class_lives gives him.",
				g_engineer, engineer_limit());
		}
		else
		{
			log_amx("[MECHWARRIOR] The Combat Engineer is not played.");
		}
	}

	if (rules[0] == g_rules[0] && rules[1] == g_rules[1] && rules[2] == g_rules[2] && rules[3] == g_rules[3])
	{
		return;
	}
	for (new i = 0; i < 4; i++)
	{
		g_rules[i] = rules[i];
	}
	new mechs[16];
	if (rules[2])
	{
		num_to_str(rules[2], mechs, charsmax(mechs));
	}
	else
	{
		copy(mechs, charsmax(mechs), "any number of");
	}
	log_amx("[MECHWARRIOR] Each side: %d Officer(s) on %d lives, %s Mechs on %d lives each.",
		g_officer ? rules[0] : 0, rules[1], mechs, rules[3]);
}

/* ---- the rounds (include\tsm_api.inc) ---------------------------------------------------- */

public tsm_round_start(round)
{
	#pragma unused round
	if (g_active)
	{
		apply_rules();
	}
}

/* ---- the Mech's effects ----------------------------------------------------------------- */

/*
 * Every tenth of a second, each living Mech: the thruster while it is stunting, and a cloud of
 * dust the moment it touches down from a fall. The stunt is the mod's own pev_iuser4 bits, so
 * there is nothing to keep in step; the landing is the ground flag's edge, with the speed the
 * player was last falling at, which is why the fall speed is kept each pass while it is airborne.
 *
 * A player who is not alive, or not on the Mech class, has its state cleared, so a Mech that dies
 * mid-stunt or changes class leaves nothing half-finished behind.
 */
public task_fx()
{
	// tsm_enabled 0: the map plays as the game ships, with no classes and so no Mech
	if (!g_have_core || !g_mech || !get_cvar_num("tsm_enabled"))
	{
		return;
	}
	new bool:thrust_on = get_pcvar_num(g_cv_thruster) != 0;
	new bool:dust_on = get_pcvar_num(g_cv_landdust) != 0;
	new cap = get_pcvar_num(g_cv_thruster_max);
	if (cap < 0)
	{
		cap = 0;
	}
	new drawn = 0;
	new maxpl = get_maxplayers();
	if (maxpl > MAX_PLAYERS)
	{
		maxpl = MAX_PLAYERS;
	}
	new Float:now = get_gametime();
	for (new id = 1; id <= maxpl; id++)
	{
		if (!is_user_alive(id) || tsm_class_of(id) != g_mech)
		{
			// a dead Mech keeps his look until he is back; one alive in another class is whole
			if (g_skinned[id] && is_user_alive(id))
			{
				set_pev(id, pev_skin, 0);
				g_skinned[id] = false;
			}
			g_smoke_at[id] = 0.0;
			g_was_stunt[id] = false;
			g_was_air[id] = false;
			g_stunt_air[id] = false;
			g_thrust_flip[id] = false;
			g_leap[id] = false;
			g_fall_z[id] = 0.0;
			continue;
		}

		new Float:origin[3], Float:vel[3];
		pev(id, pev_origin, origin);
		pev(id, pev_velocity, vel);

		mw_wear(id);
		mw_wreck(id, origin, now);
		new bool:onground = (pev(id, pev_flags) & FL_ONGROUND) != 0;
		new bool:stunting = (pev(id, pev_iuser4) & MW_STUNT_MASK) != 0;

		// a super-jump: from the take-off (the pass it left the ground fast enough) until it stops rising
		new bool:took_off = false;
		if (onground || stunting || vel[2] <= 0.0)
		{
			g_leap[id] = false;
		}
		else if (!g_was_air[id] && vel[2] >= MW_LEAP_UP)
		{
			g_leap[id] = took_off = true;
		}

		if (thrust_on && (stunting || g_leap[id]))
		{
			// the sound once, as the stunt or the super-jump starts, not every pass
			if ((took_off || (stunting && !g_was_stunt[id])) && g_snd_thrust)
			{
				emit_sound(id, CHAN_STATIC, MW_SND_THRUST, 0.7, ATTN_NORM, 0, 70);
				mw_puff(origin);
			}
			if (!g_thrust_flip[id] && (!cap || drawn < cap))
			{
				mw_thruster(id, origin);
				drawn++;
			}
			g_thrust_flip[id] = !g_thrust_flip[id];
		}
		else
		{
			g_thrust_flip[id] = false;
		}
		g_was_stunt[id] = stunting;

		// The landing. A stunt that took the Mech off the ground always raises dust when it comes
		// back down, whatever it was doing on the way: that is the effect's whole job, and gating
		// it on a fall speed meant a stunt that did not fall far enough raised nothing. A plain
		// fall still raises it once it is coming down hard enough that a step off a kerb does not
		// count. Either way the cloud's size follows the speed it landed at.
		if (dust_on && onground && g_was_air[id] && (g_stunt_air[id] || g_fall_z[id] <= MW_LAND_Z))
		{
			mw_landdust(origin, g_fall_z[id]);
		}
		if (!onground)
		{
			g_fall_z[id] = vel[2];
			if (stunting)
			{
				g_stunt_air[id] = true;
			}
		}
		else
		{
			g_stunt_air[id] = false;
		}
		g_was_air[id] = !onground;
	}
}

/// A Mech's share of his class's health, in percent.
Float:mw_health_pct(id)
{
	new Float:hp;
	pev(id, pev_health, hp);
	new full = tsm_class_hp(id);
	return hp * 100.0 / float(full > 0 ? full : 100);
}

/// The skin his health asks for (tsm_mech_wear), put on him when it is not the one he wears.
mw_wear(id)
{
	new Float:share = get_pcvar_float(g_cv_wear);
	new skin = 0;
	if (share > 0.0)
	{
		new Float:pct = mw_health_pct(id);
		skin = pct < share * 0.5 ? 2 : (pct < share ? 1 : 0);
	}
	if (pev(id, pev_skin) != skin)
	{
		set_pev(id, pev_skin, skin);
	}
	g_skinned[id] = skin != 0;
}

/// Under tsm_mech_smoke percent: sparks at a point of his body, now and then a puff of smoke there,
/// black smoke rising off his back and now and then the crackle of a short circuit, from once in
/// 0.9 seconds just under it to once in 0.3 near nothing (ARP_H9Mech.sma, wreck_tick).
mw_wreck(id, Float:origin[3], Float:now)
{
	new Float:under = get_pcvar_float(g_cv_smoke);
	if (under <= 0.0 || now < g_smoke_at[id])
	{
		return;
	}
	new Float:pct = mw_health_pct(id);
	if (pct >= under || pct <= 0.0)
	{
		return;
	}
	new Float:hurt = 1.0 - pct / under;
	g_smoke_at[id] = now + 0.9 - 0.6 * hurt + random_float(0.0, 0.2);

	new Float:p[3];
	p[0] = origin[0] + random_float(-16.0, 16.0);
	p[1] = origin[1] + random_float(-16.0, 16.0);
	p[2] = origin[2] + random_float(-10.0, 40.0);
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, p);
	write_byte(TE_SPARKS);
	write_coord(floatround(p[0]));
	write_coord(floatround(p[1]));
	write_coord(floatround(p[2]));
	message_end();
	if (!random(3))
	{
		mw_sprite(p, g_spr_smoke, 3, 90);
	}

	new Float:up[3];
	up[0] = origin[0] + random_float(-8.0, 8.0);
	up[1] = origin[1] + random_float(-8.0, 8.0);
	up[2] = origin[2] + 48.0;
	mw_sprite(up, g_spr_billow, 6 + floatround(hurt * 6.0), 120);

	if (g_wreck_n && !random(3))
	{
		emit_sound(id, CHAN_AUTO, g_wreck_snd[g_wreck_ok[random(g_wreck_n)]], 0.6, ATTN_NORM, 0, random_num(90, 110));
	}
}

/// The thruster flame, behind the player and a little above its middle: the yaw alone, so a Mech
/// looking up or down still wears it on its back.
mw_thruster(id, Float:origin[3])
{
	if (!g_spr_flash)
	{
		return;
	}
	new Float:ang[3];
	pev(id, pev_angles, ang);
	// Two plumes, one off each shoulder, rather than one in the middle of its back: a single sprite
	// behind a Mech reads as the Mech being on fire, two set apart read as thrusters. They sit low,
	// because the flame is drawn upright and growing UP out of the exhaust is what makes it look
	// like the jet is pushing the Mech rather than burning on it.
	new Float:back = 16.0, Float:apart = 13.0;
	new Float:fx = floatcos(ang[1], degrees), Float:fy = floatsin(ang[1], degrees);
	for (new s = -1; s <= 1; s += 2)
	{
		new Float:pos[3];
		pos[0] = origin[0] - fx * back - fy * apart * float(s);
		pos[1] = origin[1] - fy * back + fx * apart * float(s);
		pos[2] = origin[2] - 10.0;
		mw_sprite(pos, g_spr_flash, 4, 210);
	}
}

/// One plume where the stunt began, so the thruster reads as having lit rather than appeared.
mw_puff(Float:origin[3])
{
	if (!g_spr_smoke)
	{
		return;
	}
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, origin);
	write_byte(TE_SPRITE);
	write_coord(floatround(origin[0]));
	write_coord(floatround(origin[1]));
	write_coord(floatround(origin[2]));
	write_short(g_spr_smoke);
	write_byte(5);
	write_byte(120);
	message_end();
}

/// One sprite, at a place, at a size in tenths of its own pixels.
mw_sprite(Float:p[3], sprite, scale, bright)
{
	if (!sprite)
	{
		return;
	}
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, p);
	write_byte(TE_SPRITE);
	write_coord(floatround(p[0]));
	write_coord(floatround(p[1]));
	write_coord(floatround(p[2]));
	write_short(sprite);
	write_byte(scale);
	write_byte(bright);
	message_end();
}

/*
 * The landing cloud: something the weight of a Mech coming down.
 *
 * A single sprite on top of the feet reads as a puff, whatever its size, because the thing a heavy
 * landing actually does is push the dust OUT. So this is a column at the feet and a RING of clouds
 * thrown out around them, wider and taller the harder the Mech came down, with an animated billow
 * on every other point of the ring -- a temp-entity sprite plays the whole sprite through, so a
 * seven-frame smoke rolls rather than sits.
 *
 * Only additive sprites are used. debris_concrete3 is indexalpha and a temp-entity sprite is drawn
 * additively, so its chunks would glow instead of fall, and dust.spr measures 7 percent visible,
 * which adds almost nothing to the scene; taxi_dust (45 percent) and black_smoke1 (56 percent) are
 * what carry this.
 *
 * One landing is about sixteen messages, sent MSG_PVS so only players who can see it get them.
 * Landings are an event, not a per-frame thing, but a round of bot Mechs coming down together is
 * worth watching with h9_msgstats.
 */
mw_landdust(Float:origin[3], Float:fall)
{
	new Float:pos[3];
	pos[0] = origin[0];
	pos[1] = origin[1];
	pos[2] = origin[2] - 30.0;

	// 0.0 at the speed the dust starts, 1.0 at the speed it is fullest
	new Float:hard = (fall - MW_LAND_Z) / (MW_LAND_Z_FULL - MW_LAND_Z);
	if (hard < 0.0)
	{
		hard = 0.0;
	}
	if (hard > 1.0)
	{
		hard = 1.0;
	}

	// the column where it struck
	mw_sprite(pos, g_spr_bigdust, 14 + floatround(hard * 12.0), 175);
	if (g_spr_billow)
	{
		new Float:up[3];
		up[0] = pos[0];
		up[1] = pos[1];
		up[2] = pos[2] + 18.0;
		mw_sprite(up, g_spr_billow, 10 + floatround(hard * 8.0), 150);
	}

	// the skirt thrown out around the feet
	new ring = 6 + floatround(hard * 4.0);
	new Float:radius = 42.0 + hard * 54.0;
	for (new k = 0; k < ring; k++)
	{
		new Float:a = 360.0 * float(k) / float(ring) + float(random_num(-14, 14));
		new Float:p[3];
		p[0] = pos[0] + floatcos(a, degrees) * radius;
		p[1] = pos[1] + floatsin(a, degrees) * radius;
		p[2] = pos[2] + float(random_num(0, 14));
		mw_sprite(p, g_spr_bigdust, 9 + random_num(0, 5), 155);
		if ((k % 2) == 0)
		{
			mw_sprite(p, g_spr_billow, 7 + random_num(0, 4), 135);
		}
	}
}

/* ---- the admin's view ------------------------------------------------------------------- */

public cmd_mw_dump(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	console_print(id, "[MECHWARRIOR] build %s  active=%d core=%d mode=%d  map=%s", MW_BUILD,
		g_active ? 1 : 0, g_have_core ? 1 : 0, get_pcvar_num(g_cv_mode), g_mapname);
	console_print(id, "[MECHWARRIOR] Officer class %d: %d a side on %d lives.  Mech class %d: %d a side (0 no limit) on %d lives.",
		g_officer, g_rules[0], g_rules[1], g_mech, g_rules[2], g_rules[3]);
	console_print(id, "[MECHWARRIOR] Combat Engineer class %d: %s, %d a side (0 no limit), on the lives tsm_class_lives gives him.",
		g_engineer, (g_engineer && get_pcvar_num(g_cv_engineer)) ? "played" : "not played", g_engineer ? engineer_limit() : 0);
	console_print(id, "[MECHWARRIOR] Every class but those is not played, and every bot plays the Mech.  Side 1 in the round %d, side 2 %d.",
		tsm_side_alive(1), tsm_side_alive(2));
	console_print(id, "[MECHWARRIOR] Damaged Mech: damaged skin under %d%% of his class's health (wrecked under half of it), sparks and smoke under %d%%, crackles %d.",
		get_pcvar_num(g_cv_wear), get_pcvar_num(g_cv_smoke), g_wreck_n);
	console_print(id, "[MECHWARRIOR] Effects: thruster %d (max %d a pass), landing dust %d.  Sprites flash=%d smoke=%d dust=%d bigdust=%d billow=%d, thrust sound %d.",
		get_pcvar_num(g_cv_thruster), get_pcvar_num(g_cv_thruster_max), get_pcvar_num(g_cv_landdust),
		g_spr_flash, g_spr_smoke, g_spr_dust, g_spr_bigdust, g_spr_billow, g_snd_thrust ? 1 : 0);
	return PLUGIN_HANDLED;
}
