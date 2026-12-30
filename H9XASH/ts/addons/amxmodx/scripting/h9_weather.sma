/*
 * h9_weather.sma -- weather under the open sky, by the season and the place of the server
 *
 * The weather is the server's: everybody in a game sees the same. What it is comes from the date and the place alone
 * (include/h9_weather_calc.inc), so it goes on over a map change and a restart. This plugin works out the place, looks at
 * the map once, and tells each game in a few bytes when something changes; the game (cl_dll/h9_weather.cpp) does the rest:
 * what falls, the sounds, the clouds, the fog, the breath, and whether the map has any sky a player can stand under.
 *
 * THE PLACE, the first of these that is there:
 *   1. h9_weather_region: a country ("DE"), or a climate ("desert", "cold south"; the names are in h9_weather_regions.ini);
 *   2. h9_weather_country: the country havoc9.org gives this server with the answer to its report (h9_presence.sma sets it);
 *   3. the country most of the players come from, by AMX Mod X's own GeoIP data, kept in data/h9_weather_place.txt;
 *   4. northern temperate.
 * Only a country's two letters are kept, never an address, and nothing here asks anybody outside.
 *
 * THE MAP. No weather on a map in space: "space" as a word of its name (h9_tsrp_space, not a spaceport), a sky named for
 * space or stars, an Apollo RP vacuum map (its name begins with arp_h9_vacuum_prefix, stock adv_space_, or it is in
 * configs/arp/space_maps.ini: a derelict, an asteroid, an underwater map), or "off" in one of the two lists below. A map with rain or snow of its own (a ts_particle or a sprite named
 * for it) is held to that sort. What the game draws then is h9_weather_mapfalls: 0 no second set of drops anywhere on that map; 1 its
 * own drops as well; 2 (the default) no second set only near the map's own ts_emitter rain, its own drops elsewhere (a big map's
 * emitters may be few or far from where a player stands). The map's word in the two places below goes before the cvar: mapfalls
 * (0), ownfalls (1), nearfalls (2).
 *
 * WHAT A MAP CAN HAVE: configs/h9_weather_maps.ini, a line "<map> <words>" for a map, or the same words in the worldspawn key
 * h9_weather; the file goes before the key. The words: rain, storm, snow, blizzard, fog, sandstorm, all (the first five), clear
 * (none of them) and off (no weather at all). Without either a map can have all. What the season or the map itself would bring
 * and the map cannot have becomes the milder sort it can have, else clouds. The host's own h9_weather_set and h9_weather_force
 * are not held to it.
 *
 * Sandstorms come by themselves only where the list says so. With no rain and no snow beside them the sky is clear or hazy with
 * sand the rest of the time. A sandstorm is a look and a sound: it hurts nobody and slows nobody.
 *
 * ACID RAIN: with h9_weather_acid above 0, so many percent of the rain the season brings is acid rain instead, a whole stretch of
 * four hours at a time (the same for the same hours, like the rest). Green drops and a green fog; a living player standing under the
 * open sky (a line from his eyes straight up ends at the sky, no roof and no brush in between, not in water up to the waist) takes
 * h9_weather_acid_damage from the world about every h9_weather_acid_interval seconds, a third more or less, the first a second or two
 * after he steps out, with a hiss. Kevlar does not stop it. It goes where rain may go, and is asked for by the name acidrain like the
 * other kinds.
 *
 * A MAP CAN ALSO ASK for its weather. The names of these entities and keys are those of Master Sword Classic's maps:
 *   worldspawn "weather" "clear;rain;snow"   the weather is one of these, another about every 20 minutes
 *   mstrig_weather, keys targetname, weather, options   triggered, it sets that weather: for about 20 minutes, with the
 *                                            option "lock" until the map asks for another; "auto" gives it free again
 *   ms_npc with the scriptfile weather/make_<name>, always_rain, always_snow, no_rain, no_snow, no_weather
 *   targetname weatherchange_<name>          is used when the weather becomes clear, rain, storm, snow, sandstorm, fog or
 *                                            fog_<colour>
 * Scripts and other plugins ask with the server command h9_weather_map <name|auto> [lock].
 * What the host sets (h9_weather_set, h9_weather_force) goes before all of it.
 *
 * STRATEGY'S STORMS (an h9_st_ map in a match): a sandstorm is a real one (FL_STORMY: the client's fog thick, the sand in full) and,
 * whoever asks for it (ts_strategy's st_sandstorm_* timer, h9_weather_set), comes and goes over h9_weather_stormramp seconds (25).
 *
 * WHAT THE AI MAY SEE. Once a second this plugin also works out how far a player can make out a man right now, out under the open sky,
 * from the map's haze (its ts_fog), the weather's fog as the games draw it at this moment and the view distance, and publishes it as
 * the cvar h9_ai_sight (units, 0 no limit; h9_ai_fog 0 keeps it at 0). Bots, soldiers, towers and vehicles' gunners aim at nothing
 * farther away (include/h9_ai_sight.inc). It does so on every map, with h9_weather 0 too: a map's own haze hides from the AI as well.
 *
 * FOR TRYING IT OUT, the server's console alone (the host's own console in a game of his own, or rcon):
 *   h9_weather_set, h9_weather_info, and the cvars h9_weather_debug*: 1 logs every change; the others put one value in
 *   the place of the one worked out, and are empty when they do nothing.
 *
 * H9Weather (14 bytes), only to a game whose userinfo has _h9wx 1:
 *   kind, strength, clouds, fog, temperature + 64, wind, wind's direction, seconds to blend over, flags (the first eight), seed,
 *   snow lying, water lying, the fog's colour, the flags past the eighth (FL_STORMY). A game that reads 13 reads the rest as before.
 * Acid rain goes as rain with the flag FL_ACID and the fog's colour WX_TINT_ACID: a game that does not know it shows rain.
 */
#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <geoip>
#include <hamsandwich>

// what h9_weather_calc.inc asks of Pawn (its test gives it the same in C++)
stock Wx_Shr(v, n)
{
	return v >>> n;
}
stock Float:Wx_Exp(Float:v)
{
	return floatpower(2.7182818, v);
}
stock Float:Wx_Cos(Float:v)
{
	return floatcos(v, radian);
}
#include <h9_weather_calc>
#include <h9_ai_sight>
// Apollo RP's one test of an airless map (configs/arp/space_maps.ini), so weather and the choking agree on which maps those are
#include <ApolloRP_H9Vacuum>
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)

#define PLUGIN  "H9 Weather"
#define VERSION "1.0"
#define AUTHOR  "H9"

#define MAXPL 129

#define FL_MATCH    1
#define FL_MAPFALLS 2
#define FL_MAPSOUND 4
#define FL_THUNDER  8
#define FL_OFF      16
#define FL_BREATH   32
#define FL_ACID     64
#define FL_MAPNEAR  128 // with FL_MAPFALLS: the game yields to the map's rain only near the map's own emitters
#define FL_STORMY   256  // a Strategy map (h9_st_): with FL_MATCH, a sandstorm is a real one (thick fog, the sand in full; reTS h9_weather_calc.h F_STORMY);
                         // the flags past the eighth go in the message's 14th byte (flags >> 8)

#define TICK          5.0
#define BLEND_SELF    80      // seconds a change takes that comes by itself
#define BLEND_HAND    12      // ... that an admin made
#define BLEND_MAP     30      // ... that the map or a script asked for
#define BLEND_SAND    60      // ... the same, into a sandstorm or out of one
#define MAP_HOLDS     1200    // seconds a map's wish lasts, and one weather of its list, at h9_weather_rate 1
#define SEND_GAP      60      // seconds between two messages about small changes
#define LYING_STEP    0.04    // the snow or the water that lies has changed by this much: the games are told
#define TASK_TICK     88100
#define TASK_SEND     88200   // + slot
#define TASK_TRIGGERS 88101
#define TASK_ACID     88102
#define TASK_SIGHT    88103
#define SIGHT_FADED   0.65    // out of sight: so much of a man is the haze's colour (Rustwater in a storm: 1,790 units; at 1,600 he is faint, at 2,000 a ghost)
#define SIGHT_PLACES  256     // places looked at to tell an indoor map from an open one ...
#define SIGHT_LOOKS   30      // ... so many tries a second
#define SIGHT_TRIES   600     // ... and so many in all
#define ACID_HISS     "h9/weather/acid_hiss.wav"
#define ACID_DMG      (DMG_ACID | (1 << 27)) // 1 << 27: DMG_IGNOREARMOR (reTS cdll_dll.h), else kevlar cuts 1 to nothing
#define ACID_HOURS    240     // minutes at h9_weather_rate 1: a stretch of rain is acid or not as a whole

#define COUNTRIES 24
#define MAXTRIG   32
#define MAXLIST   16
#define COUNT_REST 1000.0     // what a trigger's counter stands at until it is used

new const g_kinds[WX_KINDS][] = { "clear", "overcast", "fog", "drizzle", "rain", "storm", "lightsnow", "snow", "blizzard", "sandstorm", "acidrain" };
// what can be asked for: a kind, or after the kinds a fog of some colour. The colours are in the order of the client's table
#define LOOK_FOG   WX_KINDS
#define LOOK_THICK (WX_KINDS + 6)
#define LOOKS      (WX_KINDS + 7)
#define CAN_RAIN     1
#define CAN_STORM    2
#define CAN_SNOW     4
#define CAN_BLIZZARD 8
#define CAN_FOG      16
#define CAN_SAND     32
#define CAN_ALL      31
#define CAN_FALL     15
new const g_can_words[][] = { "rain", "storm", "snow", "blizzard", "fog", "sandstorm" }; // in the order of the bits
new const g_fogs[LOOKS - WX_KINDS][] = { "fog_black", "fog_white", "fog_blue", "fog_green", "fog_red", "fog_brown", "fog_thick" };
new const g_zones[WXZ_COUNT][] = { "polar", "cold", "temperate", "oceanic", "continental", "mediterranean", "desert", "steppe",
	"subtropical", "monsoon", "tropical" };

new g_cv_on, g_cv_rate, g_cv_fade, g_cv_region, g_cv_force, g_cv_fog, g_cv_matchfog, g_cv_breath, g_cv_country;
new g_cv_debug, g_cv_dtemp, g_cv_dwind, g_cv_dsnow, g_cv_dwater, g_cv_dhours;
new g_cv_acid, g_cv_acid_every, g_cv_acid_damage, g_cv_mapfalls;
new g_cv_aifog, g_cv_aisight;  // h9_ai_fog, h9_ai_sight (what the AI may see)
new Float:g_haze_near, Float:g_haze_far;               // the map's ts_fog; both 0: it has none
new Float:g_place_at[SIGHT_PLACES][3], g_places, g_open_places, g_place_tries; // the walk that finds how much of the map is under the sky
new Float:g_sight_set = -1.0;  // h9_ai_sight as last written
new g_cv_stormramp;            // Strategy's storms: how many seconds one takes to come and to go
new g_falls_map = -1;         // what the map says to h9_weather_mapfalls (mapfalls 0, ownfalls 1, nearfalls 2); -1: nothing
new g_spr_acid; // the steam of an acid burn (sprites/steam1.spr), 0 when the game has none
new Float:g_acid_next[MAXPL];  // when the acid rain burns him next; 0: he is not out in it
new g_debugged[64];            // the debug values the games were last told with
new g_msg;
new g_map[64];

new g_off_why[48];            // why this map has none; empty: it has
new g_can;                    // what the map can have, CAN_*
new g_can_why[48];            // who said so; empty: nobody, it can have all
new g_hold = WX_HOLD_NONE;
new bool:g_mapsound;
new bool:g_match;
new bool:g_mapread;

new bool:g_knows[MAXPL];      // his game has the message
new bool:g_on;                // the weather is running
new g_zone = WXZ_TEMPERATE, g_south, g_seed = 1, Float:g_lon;
new g_place[40];              // as h9_weather_info says it
new g_place_key[40];          // what it was made from

new g_from[WXO_SIZE], g_to[WXO_SIZE];
new g_changed_at, g_blend, g_sent_at;
new Float:g_snow, Float:g_wet;
new Float:g_snow_sent, Float:g_wet_sent; // as the games were last told
new g_hand = -1, g_hand_until; // a look set by command, and until when (0: until told otherwise)
new g_wish = -1, g_wish_until; // ... the map or a script asked for
new g_list[MAXLIST], g_list_num; // the looks of the worldspawn's list
new g_always = WX_HOLD_NONE;  // the map wants it always to rain, or to snow
new bool:g_no_rain, bool:g_no_snow, bool:g_no_weather;
new g_trig_ent[MAXTRIG], g_trig_look[MAXTRIG], bool:g_trig_lock[MAXTRIG], g_trig_num; // look -1: by itself again
new g_fired[16];              // the weatherchange_ name used last

new g_geo_code[COUNTRIES][3], g_geo_count[COUNTRIES], g_geo_num;
new bool:g_geo_ok = true;
new g_kept[3];                // the country of the place file

new g_buf[1024];              // the map's text, a piece at a time
new g_tok[160];

public plugin_natives()
{
	set_module_filter("filter_module");
	set_native_filter("filter_native");
}

/// The GeoIP module is wanted, not needed.
public filter_module(const library[], LibType:type)
{
	if (equali(library, "geoip"))
	{
		g_geo_ok = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public filter_native(const name[], index, trap)
{
	if (equal(name, "geoip_", 6))
	{
		g_geo_ok = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	// registered whatever the cvars say, so that every game learns the message at connect
	g_msg = engfunc(EngFunc_RegUserMsg, "H9Weather", 14);
	precache_sound(ACID_HISS);
	if (file_exists("sprites/steam1.spr", true))
	{
		g_spr_acid = precache_model("sprites/steam1.spr");
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_cv_on       = register_cvar("h9_weather", "0");
	g_cv_rate     = register_cvar("h9_weather_rate", "1.0");
	g_cv_fade     = register_cvar("h9_weather_fade", "3.0");
	g_cv_region   = register_cvar("h9_weather_region", "");
	g_cv_force    = register_cvar("h9_weather_force", "");
	g_cv_fog      = register_cvar("h9_weather_fog", "1.0");
	g_cv_matchfog = register_cvar("h9_weather_matchfog", "1.0");
	g_cv_breath   = register_cvar("h9_weather_breath", "1");
	g_cv_country  = register_cvar("h9_weather_country", "");
	g_cv_mapfalls   = register_cvar("h9_weather_mapfalls", "2");
	g_cv_acid       = register_cvar("h9_weather_acid", "0");
	g_cv_acid_every = register_cvar("h9_weather_acid_interval", "5");
	g_cv_acid_damage = register_cvar("h9_weather_acid_damage", "1");
	g_cv_stormramp  = register_cvar("h9_weather_stormramp", "25");

	g_cv_aifog      = register_cvar("h9_ai_fog", "1");
	g_cv_aisight    = register_cvar("h9_ai_sight", "0"); // read only: written every second (task_sight)

	g_cv_debug    = register_cvar("h9_weather_debug", "0");
	g_cv_dtemp    = register_cvar("h9_weather_debug_temp", "");
	g_cv_dwind    = register_cvar("h9_weather_debug_wind", "");
	g_cv_dsnow    = register_cvar("h9_weather_debug_snow", "");
	g_cv_dwater   = register_cvar("h9_weather_debug_water", "");
	g_cv_dhours   = register_cvar("h9_weather_debug_hours", "0");

	register_srvcmd("h9_weather_set", "cmd_set", -1, "<clear|overcast|fog|drizzle|rain|storm|lightsnow|snow|blizzard|sandstorm|acidrain|auto> [minutes] - sets the weather by hand");
	register_srvcmd("h9_weather_map", "cmd_map", -1, "<name|auto> [lock] - the weather a map's script asks for");
	register_srvcmd("h9_weather_info", "cmd_info", -1, "- the place, the season and the weather now");

	get_mapname(g_map, charsmax(g_map));
	g_match = !roleplay_map(g_map) && !equali(g_map, "adv_", 4);
	read_kept();
	set_task(TICK, "task_tick", TASK_TICK, _, _, "b");
	set_task(1.0, "task_acid", TASK_ACID, _, _, "b");
	read_haze();
	set_task(1.0, "task_sight", TASK_SIGHT, _, _, "b");
}

/// The map is read before its triggers go off; where the config turns the weather on later, at the first tick after it.
public plugin_cfg()
{
	// configs/h9_weather.cfg: the server's own settings
	new file[160];
	get_configsdir(file, charsmax(file));
	add(file, charsmax(file), "/h9_weather.cfg");
	if (file_exists(file))
	{
		server_cmd("exec %s", file);
		server_exec();
	}
	if (get_pcvar_num(g_cv_on) != 0)
	{
		learn_map();
	}
}

public plugin_end()
{
	keep_country();
}

/// A roleplay map by its name, as ts_matchmode has it.
bool:roleplay_map(const name[])
{
	return equali(name, "rp_", 3) || equali(name, "tsrp_", 5) || containi(name, "_rp_") != -1 || containi(name, "_tsrp_") != -1;
}

/* ---- the players --------------------------------------------------------- */

public client_putinserver(id)
{
	g_knows[id] = false;
	g_acid_next[id] = 0.0;
	if (is_user_bot(id) || is_user_hltv(id))
	{
		return;
	}
	note_country(id);
	g_knows[id] = knows(id);
	remove_task(TASK_SEND + id);
	set_task(1.0, "task_send", TASK_SEND + id);
}

public client_disconnected(id, bool:drop, message[], maxlen)
{
	g_knows[id] = false;
	remove_task(TASK_SEND + id);
}

public client_infochanged(id)
{
	if (!is_user_connected(id) || is_user_bot(id))
	{
		return;
	}
	new bool:now = knows(id);
	if (now && !g_knows[id])
	{
		remove_task(TASK_SEND + id);
		set_task(0.5, "task_send", TASK_SEND + id);
	}
	g_knows[id] = now;
}

bool:knows(id)
{
	new v[4];
	h9_uinfo_get(id, "_h9wx", v, charsmax(v));
	return str_to_num(v) >= 1;
}

/// A game that has just come: the weather as it is this moment, then what it is turning into.
public task_send(task)
{
	new id = task - TASK_SEND;
	if (!g_on || id < 1 || id >= MAXPL || !g_knows[id] || !is_user_connected(id))
	{
		return;
	}
	new gone = get_systime() - g_changed_at;
	if (gone < g_blend)
	{
		new now[WXO_SIZE];
		between(now, gone);
		send_state(id, now, 0);
		send_state(id, g_to, g_blend - gone);
	}
	else
	{
		send_state(id, g_to, 0);
	}
}

/// The weather `gone` seconds into the change.
between(out[WXO_SIZE], gone)
{
	new Float:t = g_blend > 0 ? Wx_Clamp(float(gone) / float(g_blend), 0.0, 1.0) : 1.0;
	for (new i = 0; i < WXO_SIZE; i++)
	{
		out[i] = floatround(float(g_from[i]) + float(g_to[i] - g_from[i]) * t);
	}
	// a kind is one or the other, and a strength belongs to its kind
	new family_from = family(g_from[WXO_KIND]), family_to = family(g_to[WXO_KIND]);
	if (family_from && family_from == family_to)
	{
		out[WXO_KIND] = g_to[WXO_KIND];
	}
	else if (t < 0.5)
	{
		out[WXO_KIND] = g_from[WXO_KIND];
		out[WXO_STRENGTH] = floatround(float(g_from[WXO_STRENGTH]) * (1.0 - t));
	}
	else
	{
		out[WXO_KIND] = g_to[WXO_KIND];
		out[WXO_STRENGTH] = floatround(float(g_to[WXO_STRENGTH]) * t);
	}
	out[WXO_WINDDIR] = g_to[WXO_WINDDIR];
	out[WXO_THUNDER] = g_to[WXO_THUNDER];
	out[WXO_TINT] = t < 0.5 ? g_from[WXO_TINT] : g_to[WXO_TINT];
}

/// 1 rain, 2 snow, 3 sand, 0 nothing
family(kind)
{
	return kind == WX_ACIDRAIN ? 1 : kind == WX_SANDSTORM ? 3 : kind >= WX_SNOWLIGHT ? 2 : kind >= WX_DRIZZLE ? 1 : 0;
}

/// How the game treats the map's own rain: 0 it draws none of its own drops, 1 it draws its own too, 2 it yields only near the
/// map's emitters. The map's word (mapfalls, ownfalls, nearfalls) goes before the cvar h9_weather_mapfalls.
falls_mode()
{
	return g_falls_map >= 0 ? g_falls_map : clamp(get_pcvar_num(g_cv_mapfalls), 0, 2);
}

send_state(id, const w[WXO_SIZE], seconds)
{
	new flags = 0;
	if (g_match)                           { flags |= FL_MATCH; }
	if (g_hold != WX_HOLD_NONE)
	{
		new mode = falls_mode();
		flags |= mode == 1 ? 0 : mode == 2 ? (FL_MAPFALLS | FL_MAPNEAR) : FL_MAPFALLS;
	}
	if (g_mapsound)                        { flags |= FL_MAPSOUND; }
	if (w[WXO_THUNDER])                    { flags |= FL_THUNDER; }
	if (get_pcvar_num(g_cv_breath) != 0 && w[WXO_KIND] != WX_SANDSTORM) { flags |= FL_BREATH; }
	if (w[WXO_KIND] == WX_ACIDRAIN)        { flags |= FL_ACID; }
	if (stormy())                          { flags |= FL_STORMY; }
	new Float:fog = float(w[WXO_FOG]) * Wx_Clamp(get_pcvar_float(g_match ? g_cv_matchfog : g_cv_fog), 0.0, 2.0);

	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(w[WXO_KIND] == WX_ACIDRAIN ? WX_RAIN : w[WXO_KIND]);
	write_byte(clamp(w[WXO_STRENGTH], 0, 255));
	write_byte(clamp(w[WXO_COVER], 0, 255));
	write_byte(clamp(floatround(fog), 0, 255));
	write_byte(clamp(w[WXO_TEMP] + 64, 0, 255));
	write_byte(clamp(w[WXO_WIND], 0, 255));
	write_byte(w[WXO_WINDDIR] & 255);
	write_byte(clamp(seconds, 0, 255));
	write_byte(flags & 255);
	write_byte(g_seed & 255);
	write_byte(Wx_Byte(g_snow));
	write_byte(Wx_Byte(g_wet));
	write_byte(w[WXO_TINT]);
	write_byte(flags >> 8);
	message_end();
}

send_off(id)
{
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	for (new i = 0; i < 14; i++)
	{
		write_byte(i == 8 ? FL_OFF : 0);
	}
	message_end();
}

/// To every game that knows the message: the weather it turns into, or that there is none.
send_all(seconds)
{
	for (new id = 1; id <= MaxClients && id < MAXPL; id++)
	{
		if (!g_knows[id] || !is_user_connected(id) || task_exists(TASK_SEND + id))
		{
			continue;
		}
		if (g_on)
		{
			send_state(id, g_to, seconds);
		}
		else
		{
			send_off(id);
		}
	}
	g_sent_at = get_systime();
	g_snow_sent = g_snow;
	g_wet_sent = g_wet;
}

/* ---- the weather --------------------------------------------------------- */

learn_map()
{
	if (g_mapread)
	{
		return;
	}
	g_mapread = true;
	read_map();
	if (g_off_why[0])
	{
		log_amx("[WEATHER] No weather on %s: %s.", g_map, g_off_why);
	}
	else if (g_trig_num > 0)
	{
		set_task(0.5, "task_triggers", TASK_TRIGGERS, _, _, "b");
	}
}

public task_tick()
{
	new bool:want = get_pcvar_num(g_cv_on) != 0;
	if (want)
	{
		learn_map();
	}
	if (g_off_why[0])
	{
		want = false;
	}
	if (!want)
	{
		if (g_on)
		{
			g_on = false;
			send_all(0);
		}
		return;
	}

	new now = get_systime() + get_pcvar_num(g_cv_dhours) * 3600;
	new bool:moved = find_place();
	new said[64];
	debug_values(said, charsmax(said));
	if (!equal(said, g_debugged))
	{
		// another time of the year, or a value taken back: the ground begins anew
		copy(g_debugged, charsmax(g_debugged), said);
		moved = true;
	}
	new next[WXO_SIZE];
	new blend = weather_at(now, next);
	new bool:hand = blend != BLEND_SELF;
	if (blend == BLEND_MAP && (next[WXO_KIND] == WX_SANDSTORM || g_to[WXO_KIND] == WX_SANDSTORM))
	{
		blend = BLEND_SAND;
	}
	if (stormy() && (next[WXO_KIND] == WX_SANDSTORM) != (g_to[WXO_KIND] == WX_SANDSTORM))
	{
		// Strategy's sandstorm is an event of the match: it rolls in and out over h9_weather_stormramp seconds, whoever asked
		blend = clamp(get_pcvar_num(g_cv_stormramp), 1, 255);
		hand = true;
	}
	if (!g_on || moved)
	{
		// the ground starts from what the last hours were
		g_on = true;
		ground_before(now);
		debug_ground();
		g_from = next;
		g_to = next;
		g_changed_at = get_systime();
		g_blend = 0;
		send_all(BLEND_HAND);
		tell_map();
		debug_log();
		return;
	}
	Wx_Ground(next, TICK / 60.0, fade(), g_snow, g_wet);
	debug_ground();

	if (!differs(next, hand || get_systime() - g_sent_at >= SEND_GAP))
	{
		// the weather stays, what lies on the ground does not
		if (floatabs(g_snow - g_snow_sent) >= LYING_STEP || floatabs(g_wet - g_wet_sent) >= LYING_STEP)
		{
			new sent_at = g_sent_at;
			send_all(max(g_blend - (get_systime() - g_changed_at), 0));
			g_sent_at = sent_at;
		}
		return;
	}
	new current[WXO_SIZE];
	between(current, get_systime() - g_changed_at);
	g_from = current;
	g_to = next;
	g_changed_at = get_systime();
	g_blend = blend;
	send_all(g_blend);
	tell_map();
	debug_log();
}

/// The host's debug values as one text: "-" for each that is empty.
debug_values(out[], len)
{
	new v[4][8];
	get_pcvar_string(g_cv_dtemp, v[0], charsmax(v[]));
	get_pcvar_string(g_cv_dwind, v[1], charsmax(v[]));
	get_pcvar_string(g_cv_dsnow, v[2], charsmax(v[]));
	get_pcvar_string(g_cv_dwater, v[3], charsmax(v[]));
	for (new i = 0; i < 4; i++)
	{
		if (!v[i][0])
		{
			copy(v[i], charsmax(v[]), "-");
		}
	}
	formatex(out, len, "%s/%s/%s/%s/%d", v[0], v[1], v[2], v[3], get_pcvar_num(g_cv_dhours));
}

/// What lies on the ground, by the debug cvars (percent).
debug_ground()
{
	new v[8];
	get_pcvar_string(g_cv_dsnow, v, charsmax(v));
	if (v[0])
	{
		g_snow = Wx_Clamp(str_to_float(v) / 100.0, 0.0, 1.0);
	}
	get_pcvar_string(g_cv_dwater, v, charsmax(v));
	if (v[0])
	{
		g_wet = Wx_Clamp(str_to_float(v) / 100.0, 0.0, 1.0);
	}
}

debug_log()
{
	if (get_pcvar_num(g_cv_debug) != 0)
	{
		log_amx("[WEATHER] %s: kind=%s strength=%d clouds=%d fog=%d temp=%d wind=%d thunder=%d snow=%d%% water=%d%% in %d s", g_map, g_kinds[g_to[WXO_KIND]], g_to[WXO_STRENGTH],
			g_to[WXO_COVER], g_to[WXO_FOG], g_to[WXO_TEMP], g_to[WXO_WIND], g_to[WXO_THUNDER], floatround(g_snow * 100.0), floatround(g_wet * 100.0), g_blend);
	}
}

/// The weather of a moment on this map. Returns the seconds a change to it takes: by who wanted it.
weather_at(when, out[WXO_SIZE])
{
	new rate = clamp(floatround(get_pcvar_float(g_cv_rate) * 10.0), 1, 100);
	Wx_At(g_zone, g_south, g_lon, when, rate, g_seed, out);

	if (g_hand >= 0 && g_hand_until && get_systime() >= g_hand_until)
	{
		g_hand = -1;
	}
	if (g_wish >= 0 && g_wish_until && get_systime() >= g_wish_until)
	{
		g_wish = -1;
	}
	new look = g_hand, blend = BLEND_HAND, bool:host = true;
	if (look < 0)
	{
		new name[16];
		get_pcvar_string(g_cv_force, name, charsmax(name));
		look = look_named(name);
	}
	if (look < 0)
	{
		host = false;
		look = g_wish;
		blend = BLEND_MAP;
	}
	if (look < 0)
	{
		blend = BLEND_SELF;
		if (g_list_num > 0)
		{
			look = g_list[Wx_Shr(Wx_Hash(g_seed, 77, when / (MAP_HOLDS * 10 / rate)), 8) % g_list_num];
		}
	}
	if (look >= 0)
	{
		make_look(look, out);
	}
	else if (g_no_weather)
	{
		Wx_Make(WX_CLEAR, out);
	}
	else
	{
		if (g_can & CAN_SAND)
		{
			new season[WXO_SIZE];
			season = out;
			Wx_Sand(g_zone, g_south, when, rate, g_seed, out);
			if (out[WXO_KIND] != WX_SANDSTORM && ((g_can & CAN_FALL) || (season[WXO_KIND] == WX_FOG && (g_can & CAN_FOG))))
			{
				out = season;
			}
		}
		Wx_Hold(g_always, out);
		acid_turn(when, rate, out);
		new f = family(out[WXO_KIND]);
		if ((f == 1 && g_no_rain) || (f == 2 && g_no_snow))
		{
			Wx_Make(WX_OVERCAST, out);
		}
	}
	if (!host && g_can_why[0])
	{
		can_have(out);
	}
	Wx_Hold(g_hold, out);

	new v[8];
	get_pcvar_string(g_cv_dtemp, v, charsmax(v));
	if (v[0])
	{
		out[WXO_TEMP] = clamp(str_to_num(v), -60, 60);
	}
	get_pcvar_string(g_cv_dwind, v, charsmax(v));
	if (v[0])
	{
		out[WXO_WIND] = clamp(str_to_num(v), 0, 100) * 255 / 100;
	}
	return blend;
}

/// The weather made to be one this map can have.
can_have(out[WXO_SIZE])
{
	new kind = out[WXO_KIND];
	if (kind == WX_STORM && !(g_can & CAN_STORM))
	{
		kind = WX_RAIN;
	}
	if ((kind == WX_RAIN || kind == WX_DRIZZLE || kind == WX_ACIDRAIN) && !(g_can & CAN_RAIN))
	{
		kind = WX_OVERCAST;
	}
	if (kind == WX_BLIZZARD && !(g_can & CAN_BLIZZARD))
	{
		kind = WX_SNOW;
	}
	if ((kind == WX_SNOW || kind == WX_SNOWLIGHT) && !(g_can & CAN_SNOW))
	{
		kind = WX_OVERCAST;
	}
	if ((kind == WX_FOG && !(g_can & CAN_FOG)) || (kind == WX_SANDSTORM && !(g_can & CAN_SAND)))
	{
		kind = WX_OVERCAST;
	}
	if (kind != out[WXO_KIND])
	{
		Wx_Make(kind, out);
	}
}

/// So many percent of the rain the season brings is acid rain (h9_weather_acid): a stretch of ACID_HOURS minutes is or is not, as a whole.
acid_turn(when, rate, out[WXO_SIZE])
{
	new chance = clamp(get_pcvar_num(g_cv_acid), 0, 100);
	new kind = out[WXO_KIND];
	if (chance <= 0 || kind < WX_DRIZZLE || kind > WX_STORM)
	{
		return;
	}
	new minute = ((when - 1577836800) / 60) * rate / 10;
	if (Wx_Rand(g_seed, 61, minute / ACID_HOURS) * 100.0 >= float(chance))
	{
		return;
	}
	out[WXO_KIND] = WX_ACIDRAIN;
	out[WXO_FOG] = Wx_Byte(Wx_FogOf(WX_ACIDRAIN, float(out[WXO_STRENGTH]) / 255.0, float(out[WXO_COVER]) / 255.0, out[WXO_TEMP]));
	out[WXO_THUNDER] = 0;
	out[WXO_TINT] = WX_TINT_ACID;
}

make_look(look, out[WXO_SIZE])
{
	if (look < WX_KINDS)
	{
		Wx_Make(look, out);
		return;
	}
	Wx_Make(WX_FOG, out);
	if (look == LOOK_THICK)
	{
		out[WXO_FOG] = 255;
	}
	else
	{
		out[WXO_TINT] = 1 + look - LOOK_FOG;
	}
}

/// Whether the games are to hear of it: at once when the kind is another, else when something has moved far enough.
bool:differs(const next[WXO_SIZE], bool:small)
{
	if (next[WXO_KIND] != g_to[WXO_KIND] || next[WXO_THUNDER] != g_to[WXO_THUNDER] || next[WXO_TINT] != g_to[WXO_TINT])
	{
		return true;
	}
	return small && (abs(next[WXO_STRENGTH] - g_to[WXO_STRENGTH]) >= 20 || abs(next[WXO_COVER] - g_to[WXO_COVER]) >= 24
		|| abs(next[WXO_FOG] - g_to[WXO_FOG]) >= 16 || abs(next[WXO_TEMP] - g_to[WXO_TEMP]) >= 2 || abs(next[WXO_WIND] - g_to[WXO_WIND]) >= 32);
}

/// How many times as fast as in the world the snow melts and the water dries.
Float:fade()
{
	return Wx_Clamp(get_pcvar_float(g_cv_fade), 0.0, 60.0);
}

/// The snow and the water that lie now, from the weather of the eight hours before.
ground_before(now)
{
	g_snow = 0.0;
	g_wet = 0.0;
	new w[WXO_SIZE];
	for (new t = now - 28800; t < now; t += 600)
	{
		weather_at(t, w);
		Wx_Ground(w, 10.0, fade(), g_snow, g_wet);
	}
}

look_named(const name[])
{
	for (new i = 0; i < LOOKS; i++)
	{
		if (i < WX_KINDS ? equali(name, g_kinds[i]) : equali(name, g_fogs[i - WX_KINDS]))
		{
			return i;
		}
	}
	return -1;
}

/* ---- the map's wishes ---------------------------------------------------- */

/// The map or a script wants this look, or (-1) the weather by itself again.
wish(look, bool:lock)
{
	g_wish = look;
	new rate = clamp(floatround(get_pcvar_float(g_cv_rate) * 10.0), 1, 100);
	g_wish_until = look < 0 || lock ? 0 : get_systime() + MAP_HOLDS * 10 / rate;
}

/// Whether a trigger has been used. Each is a game_counter: whatever uses it moves its count.
public task_triggers()
{
	new bool:used = false;
	for (new i = 0; i < g_trig_num; i++)
	{
		new Float:count;
		if (!pev_valid(g_trig_ent[i]))
		{
			continue;
		}
		pev(g_trig_ent[i], pev_frags, count);
		if (count != COUNT_REST)
		{
			set_pev(g_trig_ent[i], pev_frags, COUNT_REST);
			wish(g_trig_look[i], g_trig_lock[i]);
			used = true;
		}
	}
	if (used && get_pcvar_num(g_cv_on) != 0)
	{
		task_tick();
	}
}

/// A Strategy map in a match: its sandstorm is a real one (FL_STORMY), and comes and goes over h9_weather_stormramp seconds.
bool:stormy()
{
	return g_match && equali(g_map, "h9_st_", 6);
}

/* ---- acid rain ----------------------------------------------------------- */

/// Once a second: whoever stands out in acid rain is burnt now and then.
public task_acid()
{
	new Float:every = get_pcvar_float(g_cv_acid_every);
	new now[WXO_SIZE];
	if (g_on)
	{
		between(now, get_systime() - g_changed_at);
	}
	if (!g_on || every <= 0.0 || now[WXO_KIND] != WX_ACIDRAIN || now[WXO_STRENGTH] < 16)
	{
		arrayset(g_acid_next, 0.0, sizeof g_acid_next);
		return;
	}
	new Float:t = get_gametime();
	for (new id = 1; id <= MaxClients && id < MAXPL; id++)
	{
		if (!is_user_alive(id) || !acid_exposed(id))
		{
			g_acid_next[id] = 0.0;
			continue;
		}
		if (g_acid_next[id] <= 0.0)
		{
			g_acid_next[id] = t + random_float(1.0, 2.5); // he has just stepped out: soon
			continue;
		}
		if (t < g_acid_next[id])
		{
			continue;
		}
		g_acid_next[id] = t + every * random_float(0.67, 1.33);
		new Float:damage = Wx_Clamp(get_pcvar_float(g_cv_acid_damage), 0.0, 100.0);
		if (damage <= 0.0)
		{
			continue;
		}
		new before = get_user_health(id);
		emit_sound(id, CHAN_BODY, ACID_HISS, 0.7, ATTN_NORM, 0, PITCH_NORM + random_num(-8, 8));
		acid_burn_fx(id);
		ExecuteHamB(Ham_TakeDamage, id, 0, 0, damage, ACID_DMG); // the world's: nobody is credited
		if (get_pcvar_num(g_cv_debug) != 0)
		{
			new name[32];
			get_user_name(id, name, charsmax(name));
			log_amx("[WEATHER] acid rain burns %s: health %d -> %d", name, before, is_user_connected(id) ? get_user_health(id) : 0);
		}
	}
}

/// What a burn shows on his body, to everybody who can see him (himself too, in third person): steam rising off him, a short
/// spray of yellow-green droplets fizzing off the skin, and a faint green light on him for a moment.
acid_burn_fx(id)
{
	new Float:o[3];
	pev(id, pev_origin, o);
	new at[3];
	at[0] = floatround(o[0]);
	at[1] = floatround(o[1]);
	at[2] = floatround(o[2]);
	if (g_spr_acid)
	{
		for (new i = 0; i < 2; i++)
		{
			message_begin(MSG_PVS, SVC_TEMPENTITY, at);
			write_byte(TE_SMOKE);
			write_coord(at[0] + random_num(-10, 10));
			write_coord(at[1] + random_num(-10, 10));
			write_coord(at[2] + random_num(-18, 22));
			write_short(g_spr_acid);
			write_byte(random_num(3, 5)); // scale, in tenths
			write_byte(18); // frame rate
			message_end();
		}
	}
	message_begin(MSG_PVS, SVC_TEMPENTITY, at);
	write_byte(TE_BLOODSTREAM);
	write_coord(at[0]);
	write_coord(at[1]);
	write_coord(at[2] + random_num(0, 24));
	write_coord(random_num(-10, 10)); // the way it sprays: mostly up
	write_coord(random_num(-10, 10));
	write_coord(18);
	write_byte(195); // the palette's yellow-green (an alien's blood)
	write_byte(random_num(35, 60));
	message_end();
	message_begin(MSG_PVS, SVC_TEMPENTITY, at);
	write_byte(TE_DLIGHT);
	write_coord(at[0]);
	write_coord(at[1]);
	write_coord(at[2] + 16);
	write_byte(7); // radius, in tens of units
	write_byte(90);
	write_byte(230);
	write_byte(70);
	write_byte(3); // life, in tenths of a second
	write_byte(40); // decay
	message_end();
}

/// Out under the open sky: the line from his eyes straight up ends at the sky, with no roof, door or ship of a brush on the way, and he is not
/// in water up to the waist.
bool:acid_exposed(id)
{
	new Float:taking;
	pev(id, pev_takedamage, taking);
	if (taking <= 0.0 || pev(id, pev_waterlevel) >= 2) // DAMAGE_NO: god mode, a frozen round
	{
		return false;
	}
	new Float:from[3], Float:ofs[3];
	pev(id, pev_origin, from);
	pev(id, pev_view_ofs, ofs);
	from[2] += ofs[2];
	return sky_above(from, id);
}

/// Whether the line from a point straight up ends at the sky, with nothing of the map or of a brush on the way.
bool:sky_above(const Float:from[3], skip)
{
	new Float:to[3], Float:fraction;
	to[0] = from[0];
	to[1] = from[1];
	to[2] = from[2] + 65536.0; // as the client reaches (Field::REACH): Rustwater's sky is over 10,000 up, and 8192 found no sky there, so acid never burned
	engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, skip, 0);
	get_tr2(0, TR_flFraction, fraction);
	if (get_tr2(0, TR_StartSolid) || get_tr2(0, TR_pHit) > 0 || fraction >= 1.0)
	{
		return false;
	}
	get_tr2(0, TR_vecEndPos, to);
	to[2] += 8.0;
	new tex[32];
	engfunc(EngFunc_TraceTexture, 0, from, to, tex, charsmax(tex));
	return equali(tex, "sky", 3) != 0;
}

/* ---- what the AI may see (include/h9_ai_sight.inc) ----------------------- */

public task_sight()
{
	walk_places();
	new Float:sight = get_pcvar_num(g_cv_aifog) != 0 ? sight_now() : 0.0;
	if (floatabs(sight - g_sight_set) >= 1.0 || floatabs(get_pcvar_float(g_cv_aisight) - g_sight_set) >= 1.0)
	{
		g_sight_set = float(floatround(sight));
		set_pcvar_float(g_cv_aisight, g_sight_set);
	}
}

/// How far a man can be made out right now, out under the sky; 0: as far as the map goes.
Float:sight_now()
{
	new Float:start = g_haze_near, Float:end = g_haze_far, Float:wstart, Float:wend;
	new bool:strategy = equali(g_map, "h9_st_", 6) != 0;
	if (g_on)
	{
		// as the games have it: every value on a straight line from what it was to what it becomes
		new Float:t = g_blend > 0 ? Wx_Clamp(float(get_systime() - g_changed_at) / float(g_blend), 0.0, 1.0) : 1.0;
		new Float:fog = (float(g_from[WXO_FOG]) + float(g_to[WXO_FOG] - g_from[WXO_FOG]) * t) * Wx_Clamp(get_pcvar_float(g_match ? g_cv_matchfog : g_cv_fog), 0.0, 2.0);
		new Float:sand_from = g_from[WXO_KIND] == WX_SANDSTORM ? float(g_from[WXO_STRENGTH]) : 0.0;
		new Float:sand_to = g_to[WXO_KIND] == WX_SANDSTORM ? float(g_to[WXO_STRENGTH]) : 0.0;
		new Float:amount = Wx_Clamp(fog / 255.0, 0.0, 1.0) * AiSight_Share(open_share());
		if (AiSight_Weather(amount, g_match, Wx_Clamp((sand_from + (sand_to - sand_from) * t) / 255.0, 0.0, 1.0), stormy(), wstart, wend))
		{
			AiSight_Both(start, end, wstart, wend);
		}
	}
	new Float:limit = get_cvar_float("sv_zmax") * H9VD_CLIP;
	AiSight_ViewDist(limit, strategy, start, end);
	new Float:sight = AiSight_Man(start, end, SIGHT_FADED);
	// past the far clip nothing is drawn at all
	return limit > 0.0 && (sight <= 0.0 || sight > limit) ? limit : sight;
}

/// The map's own haze: the near and far of its last ts_fog, out of the map's text (the entity takes itself away as the map begins).
read_haze()
{
	new path[96], header[3];
	formatex(path, charsmax(path), "maps/%s.bsp", g_map);
	new f = fopen(path, "rb");
	if (!f)
	{
		return;
	}
	entity_text(f, header);
	new left = header[2], bool:quoted = false, bool:value = false, n = 0, bool:fog = false, Float:near = 0.0, Float:far = 0.0;
	static key[32];
	while (left > 0)
	{
		new got = fread_blocks(f, g_buf, min(left, sizeof g_buf), BLOCK_CHAR);
		if (got <= 0)
		{
			break;
		}
		left -= got;
		for (new i = 0; i < got; i++)
		{
			new c = g_buf[i] & 255;
			if (quoted && c != '"')
			{
				if (n < charsmax(g_tok))
				{
					g_tok[n++] = c;
				}
			}
			else if (quoted)
			{
				quoted = false;
				g_tok[n] = 0;
				if (!value)
				{
					copy(key, charsmax(key), g_tok);
				}
				else if (equal(key, "classname"))
				{
					fog = equali(g_tok, "ts_fog") != 0;
				}
				else if (equal(key, "near"))
				{
					near = str_to_float(g_tok);
				}
				else if (equal(key, "far"))
				{
					far = str_to_float(g_tok);
				}
				value = !value;
			}
			else if (c == '"')
			{
				quoted = true;
				n = 0;
			}
			else if (c == '}')
			{
				if (fog && far > near)
				{
					g_haze_near = near;
					g_haze_far = far;
				}
				fog = false;
				value = false;
				near = 0.0;
				far = 0.0;
			}
		}
	}
	fclose(f);
}

/// How much of the map lies under the open sky, 0 to 1. The games walk the whole map for it (cl_dll h9_weather.cpp StepWalk); here some
/// hundred places reached from the spawn points do, in the first seconds of the map. Until there are a few of them: all of it.
Float:open_share()
{
	return g_places >= 16 ? float(g_open_places) / float(g_places) : 1.0;
}

walk_places()
{
	if (g_place_tries >= SIGHT_TRIES)
	{
		return;
	}
	if (g_place_tries == 0)
	{
		new const starts[][] = { "info_player_deathmatch", "info_player_start", "info_player_team1", "info_player_team2" };
		for (new c = 0; c < sizeof starts; c++)
		{
			new ent = -1;
			while (g_places < SIGHT_PLACES / 4 && (ent = engfunc(EngFunc_FindEntityByString, ent, "classname", starts[c])) > 0)
			{
				new Float:at[3];
				pev(ent, pev_origin, at);
				add_place(at);
			}
		}
	}
	for (new i = 0; i < SIGHT_LOOKS && g_place_tries < SIGHT_TRIES; i++)
	{
		g_place_tries++;
		if (g_places < 1 || g_places >= SIGHT_PLACES)
		{
			g_place_tries = SIGHT_TRIES;
			return;
		}
		// from a place it knows straight ahead somewhere, a step short of the wall, and down to the floor
		new Float:from[3], Float:to[3], Float:fraction;
		new k = random(g_places);
		from[0] = g_place_at[k][0];
		from[1] = g_place_at[k][1];
		from[2] = g_place_at[k][2];
		new Float:yaw = random_float(0.0, 360.0), Float:far = random_float(160.0, 1200.0);
		new Float:ahead[2];
		ahead[0] = floatcos(yaw, degrees);
		ahead[1] = floatsin(yaw, degrees);
		to[0] = from[0] + ahead[0] * far;
		to[1] = from[1] + ahead[1] * far;
		to[2] = from[2];
		engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
		get_tr2(0, TR_flFraction, fraction);
		far = far * fraction - 40.0;
		if (get_tr2(0, TR_AllSolid) || far < 96.0)
		{
			continue;
		}
		from[0] += ahead[0] * far;
		from[1] += ahead[1] * far;
		to[0] = from[0];
		to[1] = from[1];
		to[2] = from[2] - 4096.0;
		engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
		get_tr2(0, TR_flFraction, fraction);
		if (get_tr2(0, TR_AllSolid) || fraction >= 1.0)
		{
			continue;
		}
		get_tr2(0, TR_vecEndPos, to);
		to[2] += 40.0;
		add_place(to);
	}
}

add_place(const Float:at[3])
{
	g_place_at[g_places][0] = at[0];
	g_place_at[g_places][1] = at[1];
	g_place_at[g_places][2] = at[2];
	g_places++;
	if (sky_above(at, 0))
	{
		g_open_places++;
	}
}

/// The engine has thrown the map's mstrig_weather away, as it knows no such class; a counter of the same name takes its place.
add_trigger(const name[], look, bool:lock)
{
	if (g_trig_num >= MAXTRIG)
	{
		return;
	}
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "game_counter"));
	if (!pev_valid(ent))
	{
		return;
	}
	set_pev(ent, pev_targetname, engfunc(EngFunc_AllocString, name));
	set_pev(ent, pev_frags, COUNT_REST);
	dllfunc(DLLFunc_Spawn, ent);
	g_trig_ent[g_trig_num] = ent;
	g_trig_look[g_trig_num] = look;
	g_trig_lock[g_trig_num++] = lock;
}

/// Uses the map's entities named weatherchange_<name> when the weather has become another by that name.
tell_map()
{
	new name[16], kind = g_to[WXO_KIND];
	if (kind == WX_FOG)
	{
		new tint = g_to[WXO_TINT];
		copy(name, charsmax(name), tint > 0 && tint < WX_TINT_SAND ? g_fogs[tint - 1] : g_to[WXO_FOG] == 255 ? g_fogs[LOOK_THICK - LOOK_FOG] : g_kinds[WX_FOG]);
	}
	else
	{
		copy(name, charsmax(name), kind == WX_SANDSTORM ? "sandstorm" : kind == WX_STORM ? "storm" : family(kind) == 1 ? "rain" : family(kind) == 2 ? "snow" : "clear");
	}
	if (equal(name, g_fired))
	{
		return;
	}
	copy(g_fired, charsmax(g_fired), name);
	new target[32], ent = 0;
	formatex(target, charsmax(target), "weatherchange_%s", name);
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "targetname", target)) > 0)
	{
		dllfunc(DLLFunc_Use, ent, 0);
	}
}

bool:says_lock(const options[])
{
	return has_word(options, "lock") || has_word(options, "locked") || str_to_num(options) > 0;
}

/// The worldspawn's list, names between semicolons.
read_list(const list[])
{
	new name[24], n = 0;
	for (new i = 0; ; i++)
	{
		if (list[i] && list[i] != ';')
		{
			if (n < charsmax(name))
			{
				name[n++] = list[i];
			}
			continue;
		}
		name[n] = 0;
		n = 0;
		trim(name);
		new look = look_named(name);
		if (look >= 0 && g_list_num < MAXLIST)
		{
			g_list[g_list_num++] = look;
		}
		else if (name[0])
		{
			log_amx("[WEATHER] %s asks for ^"%s^", which is no weather here.", g_map, name);
		}
		if (!list[i])
		{
			break;
		}
	}
}

/// An ms_npc that is there for the weather alone, by its script's name after "weather/".
read_helper(const script[])
{
	if (equali(script, "always_rain"))      { g_always = WX_HOLD_RAIN; }
	else if (equali(script, "always_snow")) { g_always = WX_HOLD_SNOW; }
	else if (equali(script, "no_rain"))     { g_no_rain = true; }
	else if (equali(script, "no_snow"))     { g_no_snow = true; }
	else if (equali(script, "no_weather"))  { g_no_weather = true; }
	else if (equali(script, "make_", 5) && look_named(script[5]) >= 0)
	{
		wish(look_named(script[5]), false);
	}
}

/* ---- the place ----------------------------------------------------------- */

/// Works out where the server is; true when that has changed.
bool:find_place()
{
	new key[40], how[24];
	get_pcvar_string(g_cv_region, key, charsmax(key));
	trim(key);
	copy(how, charsmax(how), "h9_weather_region");
	if (!key[0])
	{
		get_pcvar_string(g_cv_country, key, charsmax(key));
		trim(key);
		copy(how, charsmax(how), "havoc9.org");
	}
	if (!key[0])
	{
		copy(how, charsmax(how), "the players");
		if (!g_kept[0] && g_geo_num > 0)
		{
			keep_country();
		}
		copy(key, charsmax(key), g_kept);
	}
	if (!key[0])
	{
		copy(key, charsmax(key), "temperate");
		copy(how, charsmax(how), "nothing known");
	}
	if (equal(key, g_place_key))
	{
		return false;
	}
	copy(g_place_key, charsmax(g_place_key), key);

	g_zone = WXZ_TEMPERATE;
	g_south = 0;
	g_lon = 0.0;
	if (strlen(key) == 2)
	{
		strtoupper(key);
		if (!read_country(key))
		{
			log_amx("[WEATHER] h9_weather_regions.ini does not know ^"%s^": northern temperate.", key);
		}
	}
	else
	{
		new zone[20], rest[20];
		parse(key, zone, charsmax(zone), rest, charsmax(rest));
		new found = -1;
		for (new i = 0; i < WXZ_COUNT; i++)
		{
			if (equali(zone, g_zones[i]))
			{
				found = i;
			}
		}
		if (found < 0)
		{
			log_amx("[WEATHER] h9_weather_region ^"%s^" is no country's two letters and no climate: northern temperate.", key);
			found = WXZ_TEMPERATE;
		}
		g_zone = found;
		g_south = equali(rest, "south") ? 1 : 0;
	}
	g_seed = 1 + (Wx_Shr(Wx_Hash(key[0], key[1], strlen(key)), 8) % 100000);
	formatex(g_place, charsmax(g_place), "%s (%s)", key, how);
	log_amx("[WEATHER] The place is %s: %s, %s.", g_place, g_zones[g_zone], g_south ? "south" : "north");
	return true;
}

/// A country's line of configs/h9_weather_regions.ini: latitude, longitude, climate.
bool:read_country(const code[])
{
	new path[128], line[96], cc[4], lat[8], lon[8], zone[20];
	get_configsdir(path, charsmax(path));
	add(path, charsmax(path), "/h9_weather_regions.ini");
	new f = fopen(path, "rt");
	if (!f)
	{
		return false;
	}
	new bool:found = false;
	while (!found && fgets(f, line, charsmax(line)))
	{
		trim(line);
		if (!equali(line, code, 2) || line[2] != ' ')
		{
			continue;
		}
		parse(line, cc, charsmax(cc), lat, charsmax(lat), lon, charsmax(lon), zone, charsmax(zone));
		for (new i = 0; i < WXZ_COUNT; i++)
		{
			if (equali(zone, g_zones[i]))
			{
				g_zone = i;
				found = true;
			}
		}
		g_south = str_to_num(lat) < 0 ? 1 : 0;
		g_lon = float(str_to_num(lon));
	}
	fclose(f);
	return found;
}

/// Counts the country of a player who has come. The address is looked up here and not kept.
note_country(id)
{
	if (!g_geo_ok)
	{
		return;
	}
	new ip[32], code[3];
	get_user_ip(id, ip, charsmax(ip), 1);
	if (!geoip_code2_ex(ip, code) || !code[0])
	{
		return; // at home, on a LAN, or not in the data
	}
	for (new i = 0; i < g_geo_num; i++)
	{
		if (equal(g_geo_code[i], code))
		{
			g_geo_count[i]++;
			return;
		}
	}
	if (g_geo_num < COUNTRIES)
	{
		copy(g_geo_code[g_geo_num], charsmax(g_geo_code[]), code);
		g_geo_count[g_geo_num++] = 1;
	}
}

place_file(out[], len)
{
	get_datadir(out, len);
	add(out, len, "/h9_weather_place.txt");
}

read_kept()
{
	new path[128];
	place_file(path, charsmax(path));
	g_kept[0] = 0;
	new f = fopen(path, "rt");
	if (f)
	{
		fgets(f, g_kept, charsmax(g_kept));
		trim(g_kept);
		fclose(f);
	}
	if (strlen(g_kept) != 2)
	{
		g_kept[0] = 0;
	}
}

/// The country most players of this map came from, kept for the next ones. Another one takes the place of the one kept only
/// with three players or more and more than half of all, so the climate does not turn with one guest.
keep_country()
{
	new best = -1, all = 0;
	for (new i = 0; i < g_geo_num; i++)
	{
		all += g_geo_count[i];
		if (best < 0 || g_geo_count[i] > g_geo_count[best])
		{
			best = i;
		}
	}
	if (best < 0 || equal(g_kept, g_geo_code[best]) || (g_kept[0] && (g_geo_count[best] < 3 || g_geo_count[best] * 2 <= all)))
	{
		return;
	}
	copy(g_kept, charsmax(g_kept), g_geo_code[best]);
	new path[128];
	place_file(path, charsmax(path));
	new f = fopen(path, "wt");
	if (f)
	{
		fprintf(f, "%s^n", g_kept);
		fclose(f);
	}
}

/* ---- the map ------------------------------------------------------------- */

/// What this map says about weather: by its name, the list of maps, and its entities' text.
read_map()
{
	g_off_why[0] = 0;
	g_can = CAN_ALL;
	g_can_why[0] = 0;
	g_hold = WX_HOLD_NONE;
	g_falls_map = -1;
	g_mapsound = false;
	if (has_word(g_map, "space"))
	{
		copy(g_off_why, charsmax(g_off_why), "its name says space");
		return;
	}
	if (vacuum_map())
	{
		copy(g_off_why, charsmax(g_off_why), "a vacuum map (arp/space_maps.ini)");
		return;
	}
	read_maps();
	if (!g_off_why[0])
	{
		read_entities();
	}
}

/// Whether Apollo RP takes this map for an airless one: its name begins with arp_h9_vacuum_prefix (adv_space_ when Apollo RP
/// is not loaded and the cvar does not exist) or configs/arp/space_maps.ini has it. Unlike the choking, this does not wait for
/// arp_h9_spacesuit: a map with no air has no rain, whether or not suits are in use.
bool:vacuum_map()
{
	new prefix[64];
	if (cvar_exists("arp_h9_vacuum_prefix"))
	{
		get_cvar_string("arp_h9_vacuum_prefix", prefix, charsmax(prefix));
		trim(prefix);
	}
	else
	{
		copy(prefix, charsmax(prefix), "adv_space_");
	}
	if (prefix[0] && equali(g_map, prefix, strlen(prefix)))
	{
		return true;
	}
	return h9_vacuum_listed(g_map);
}

/// The first line of h9_weather_maps.ini that this map's name fits.
read_maps()
{
	new path[128], line[192], name[64];
	get_configsdir(path, charsmax(path));
	add(path, charsmax(path), "/h9_weather_maps.ini");
	new f = fopen(path, "rt");
	if (!f)
	{
		return;
	}
	while (fgets(f, line, charsmax(line)))
	{
		new cut = contain(line, ";");
		if (cut != -1)
		{
			line[cut] = 0;
		}
		trim(line);
		replace_string(line, charsmax(line), "^t", " ");
		strtok2(line, name, charsmax(name), line, charsmax(line), ' ', TRIM_FULL);
		if (name[0] && fits(name, g_map))
		{
			read_can(line, "h9_weather_maps.ini");
			break;
		}
	}
	fclose(f);
}

/// Whether a name fits a pattern, in which * stands for any letters or none.
bool:fits(const pattern[], const name[])
{
	new p = 0, n = 0, star = -1, from = 0;
	while (name[n])
	{
		if (pattern[p] == '*')
		{
			star = p++;
			from = n;
		}
		else if (pattern[p] && tolower(pattern[p]) == tolower(name[n]))
		{
			p++;
			n++;
		}
		else if (star != -1)
		{
			p = star + 1;
			n = ++from;
		}
		else
		{
			return false;
		}
	}
	while (pattern[p] == '*')
	{
		p++;
	}
	return !pattern[p];
}

/// What the map can have, in words: of its line in the list, or of its worldspawn. The first that says something counts.
read_can(const words[], const who[])
{
	new bool:said = g_can_why[0] != 0; // the first to say what the map can have counts; the falls word is read from either
	new word[16], n = 0, can = 0, bool:any = false;
	for (new i = 0; ; i++)
	{
		if (words[i] > ' ' && words[i] != ',')
		{
			if (n < charsmax(word))
			{
				word[n++] = words[i];
			}
			continue;
		}
		word[n] = 0;
		if (n > 0)
		{
			n = 0;
			new mode = falls_named(word);
			if (mode >= 0)
			{
				if (g_falls_map < 0)
				{
					g_falls_map = mode;
				}
				if (!words[i])
				{
					break;
				}
				continue;
			}
			if (said)
			{
				if (!words[i])
				{
					break;
				}
				continue;
			}
			new bit = can_named(word);
			if (bit < 0)
			{
				formatex(g_off_why, charsmax(g_off_why), "%s says off", who);
				return;
			}
			if (bit == 0 && !equali(word, "clear"))
			{
				log_amx("[WEATHER] %s, %s: ^"%s^" is no word for what a map can have.", who, g_map, word);
			}
			else
			{
				any = true;
				can |= bit;
			}
		}
		if (!words[i])
		{
			break;
		}
	}
	if (any && !said)
	{
		g_can = can;
		copy(g_can_why, charsmax(g_can_why), who);
	}
}

/// The mode a word asks for (see falls_mode); -1: it is no such word
falls_named(const word[])
{
	return equali(word, "mapfalls") ? 0 : equali(word, "ownfalls") ? 1 : equali(word, "nearfalls") ? 2 : -1;
}

/// The bits of a word; -1: no weather at all; 0: it has none
can_named(const word[])
{
	if (equali(word, "off") || equal(word, "0"))
	{
		return -1;
	}
	if (equali(word, "all") || equal(word, "1"))
	{
		return CAN_ALL;
	}
	for (new i = 0; i < sizeof g_can_words; i++)
	{
		if (equali(word, g_can_words[i]))
		{
			return 1 << i;
		}
	}
	return 0;
}

/// Whether `word` stands in a name as a word of its own: between anything that is no letter, so "rain" is in "h9_drain_rain"
/// but not in "train" or "drainage".
bool:has_word(const name[], const word[])
{
	new n = strlen(word);
	for (new i = 0; name[i]; i++)
	{
		if ((i == 0 || !isalpha(name[i - 1])) && equali(name[i], word, n) && !isalpha(name[i + n]))
		{
			return true;
		}
	}
	return false;
}

/// 1: the name is one of rain, 2: of snow, 0: of neither
falls(const name[])
{
	static const rain[][] = { "rain", "rains", "rainy", "raindrop", "raindrops", "rainfall", "raining", "drizzle" };
	static const snow[][] = { "snow", "snows", "snowy", "snowflake", "snowflakes", "snowfall", "snowing", "blizzard" };
	for (new i = 0; i < sizeof rain; i++)
	{
		if (has_word(name, rain[i]))
		{
			return 1;
		}
	}
	for (new i = 0; i < sizeof snow; i++)
	{
		if (has_word(name, snow[i]))
		{
			return 2;
		}
	}
	return 0;
}

bool:space_sky(const sky[])
{
	static const words[][] = { "space", "star", "nebula", "galaxy", "cosmos", "orbit" };
	for (new i = 0; i < sizeof words; i++)
	{
		if (containi(sky, words[i]) != -1)
		{
			return true;
		}
	}
	// "neb1" and the like
	return equali(sky, "neb", 3) && !isalpha(sky[3]);
}

/// Goes to the text of a map's entities, in any format the engine loads: 29, 30, BSP2 and the extended 30 have it first, Blue Shift's 30
/// second, where the others have the planes. header: the version, where the text begins, how long it is.
entity_text(f, header[3])
{
	new second[2];
	fread_blocks(f, header, 3, BLOCK_INT);
	fread_blocks(f, second, 2, BLOCK_INT);
	fseek(f, header[1], SEEK_SET);
	if (header[0] == 30 && fgetc(f) != '{')
	{
		fseek(f, second[0], SEEK_SET);
		if (fgetc(f) == '{')
		{
			header[1] = second[0];
			header[2] = second[1];
		}
	}
	fseek(f, header[1], SEEK_SET);
}

/// Reads the entity text of the map's file: the sky's name, the worldspawn key h9_weather, and rain or snow of its own.
read_entities()
{
	new path[96], header[3];
	formatex(path, charsmax(path), "maps/%s.bsp", g_map);
	new f = fopen(path, "rb");
	if (!f)
	{
		return;
	}
	entity_text(f, header);

	new left = header[2], bool:quoted = false, bool:value = false, n = 0, bool:world = true;
	static key[32], cls[32], picture[64], sound[64], name[32], asks[32], options[32], script[48], bool:later;
	later = false;
	name[0] = 0;
	asks[0] = 0;
	options[0] = 0;
	script[0] = 0;
	cls[0] = 0;
	picture[0] = 0;
	sound[0] = 0;
	new rains = 0, snows = 0, sounds = 0;
	while (left > 0 && !g_off_why[0])
	{
		new got = fread_blocks(f, g_buf, min(left, sizeof g_buf), BLOCK_CHAR);
		if (got <= 0)
		{
			break;
		}
		left -= got;
		for (new i = 0; i < got; i++)
		{
			new c = g_buf[i] & 255;
			if (quoted)
			{
				if (c != '"')
				{
					if (n < charsmax(g_tok))
					{
						g_tok[n++] = c;
					}
					continue;
				}
				quoted = false;
				g_tok[n] = 0;
				if (!value)
				{
					copy(key, charsmax(key), g_tok);
				}
				else if (equal(key, "classname"))
				{
					copy(cls, charsmax(cls), g_tok);
				}
				else if (equal(key, "sprite_name") || equal(key, "model"))
				{
					copy(picture, charsmax(picture), g_tok);
				}
				else if (equal(key, "message"))
				{
					copy(sound, charsmax(sound), g_tok);
				}
				else if (world && equal(key, "weather"))
				{
					read_list(g_tok);
				}
				else if (equal(key, "weather"))
				{
					copy(asks, charsmax(asks), g_tok);
				}
				else if (equal(key, "options"))
				{
					copy(options, charsmax(options), g_tok);
				}
				else if (equal(key, "targetname"))
				{
					copy(name, charsmax(name), g_tok);
				}
				else if (equal(key, "scriptfile") || (equal(key, "defscriptfile") && !script[0]))
				{
					copy(script, charsmax(script), g_tok);
				}
				else if (equal(key, "spawnarea"))
				{
					later = g_tok[0] != 0; // it comes when its area is triggered, not with the map
				}
				else if (world && equal(key, "skyname") && space_sky(g_tok))
				{
					formatex(g_off_why, charsmax(g_off_why), "its sky is ^"%s^"", g_tok);
				}
				else if (world && equal(key, "h9_weather"))
				{
					read_can(g_tok, "its worldspawn");
				}
				value = !value;
			}
			else if (c == '"')
			{
				quoted = true;
				n = 0;
			}
			else if (c == '}')
			{
				if (picture[0] && (equal(cls, "ts_particle") || equal(cls, "env_sprite") || equal(cls, "cycler_sprite") || equal(cls, "env_glow")))
				{
					new what = falls(picture);
					rains += what == 1 ? 1 : 0;
					snows += what == 2 ? 1 : 0;
				}
				else if (equal(cls, "ambient_generic") && falls(sound))
				{
					sounds++;
				}
				else if (equal(cls, "mstrig_weather") && name[0])
				{
					new look = look_named(asks);
					if (look >= 0 || equali(asks, "auto"))
					{
						add_trigger(name, look, says_lock(options));
					}
					else
					{
						log_amx("[WEATHER] %s asks for ^"%s^", which is no weather here.", g_map, asks);
					}
				}
				else if (equal(cls, "ms_npc") && !later && equali(script, "weather/", 8))
				{
					read_helper(script[8]);
				}
				name[0] = 0;
				asks[0] = 0;
				options[0] = 0;
				script[0] = 0;
				later = false;
				world = false;
				value = false;
				cls[0] = 0;
				picture[0] = 0;
				sound[0] = 0;
			}
			else if (c == 0)
			{
				left = 0;
				break;
			}
		}
	}
	fclose(f);
	if (g_off_why[0])
	{
		return;
	}
	if (rains || snows)
	{
		g_hold = snows > rains ? WX_HOLD_SNOW : WX_HOLD_RAIN;
		g_mapsound = sounds > 0;
		new mode = falls_mode();
		log_amx("[WEATHER] %s has %s of its own%s: the weather is held to it, and the game %s%s.", g_map, snows > rains ? "snow" : "rain", g_mapsound ? ", with its sound" : "",
			mode == 1 ? "draws its own drops too" : mode == 2 ? "yields near the map's emitters only" : "draws none", g_falls_map >= 0 ? " (the map says so)" : "");
	}
}

/* ---- commands ------------------------------------------------------------ */

public cmd_set()
{
	new id = 0;
	new name[16], minutes[8];
	read_argv(1, name, charsmax(name));
	read_argv(2, minutes, charsmax(minutes));
	new kind = look_named(name);
	if (kind < 0 && !equali(name, "auto"))
	{
		console_print(id, "[WEATHER] clear, overcast, fog, drizzle, rain, storm, lightsnow, snow, blizzard, sandstorm, acidrain or auto;");
		console_print(id, "[WEATHER] or fog_black, fog_white, fog_blue, fog_green, fog_red, fog_brown, fog_thick.");
		return PLUGIN_HANDLED;
	}
	g_hand = kind;
	new m = max(str_to_num(minutes), 0);
	g_hand_until = kind >= 0 && m > 0 ? get_systime() + m * 60 : 0;
	if (!get_pcvar_num(g_cv_on))
	{
		console_print(id, "[WEATHER] Noted, but the weather is off (h9_weather 0).");
		return PLUGIN_HANDLED;
	}
	task_tick();
	if (g_off_why[0])
	{
		console_print(id, "[WEATHER] This map has no weather: %s.", g_off_why);
	}
	else if (kind < 0)
	{
		console_print(id, "[WEATHER] By itself again: %s.", g_kinds[g_to[WXO_KIND]]);
	}
	else if (m > 0)
	{
		console_print(id, "[WEATHER] %s for %d minutes.", g_kinds[g_to[WXO_KIND]], m);
	}
	else
	{
		console_print(id, "[WEATHER] %s until h9_weather_set auto or the end of the map.", g_kinds[g_to[WXO_KIND]]);
	}
	return PLUGIN_HANDLED;
}

/// A script's wish: from the server's console and what runs in it only.
public cmd_map()
{
	new name[24], options[32];
	read_argv(1, name, charsmax(name));
	read_argv(2, options, charsmax(options));
	new look = look_named(name);
	if (look < 0 && !equali(name, "auto"))
	{
		server_print("[WEATHER] h9_weather_map <name|auto> [lock]: ^"%s^" is no weather here.", name);
		return PLUGIN_HANDLED;
	}
	wish(look, says_lock(options));
	if (get_pcvar_num(g_cv_on) != 0)
	{
		task_tick();
	}
	return PLUGIN_HANDLED;
}

public cmd_info()
{
	new Float:sight = get_pcvar_float(g_cv_aisight);
	console_print(0, "[WEATHER] the AI sees a man at %.0f units at most%s (h9_ai_fog %d; the map's haze %.0f to %.0f; %d of %d places under the sky)", sight,
		sight > 0.0 ? "" : ": no limit", get_pcvar_num(g_cv_aifog), g_haze_near, g_haze_far, g_open_places, g_places);
	new id = 0;
	if (!g_on)
	{
		console_print(id, "[WEATHER] off: %s", g_off_why[0] ? g_off_why : "h9_weather 0");
		return PLUGIN_HANDLED;
	}
	new knowing = 0;
	for (new i = 1; i <= MaxClients && i < MAXPL; i++)
	{
		knowing += g_knows[i] ? 1 : 0;
	}
	console_print(id, "[WEATHER] place %s, climate %s, %s", g_place, g_zones[g_zone], g_south ? "south" : "north");
	console_print(id, "[WEATHER] kind=%s strength=%d clouds=%d fog=%d temp=%d wind=%d thunder=%d", g_kinds[g_to[WXO_KIND]], g_to[WXO_STRENGTH],
		g_to[WXO_COVER], g_to[WXO_FOG], g_to[WXO_TEMP], g_to[WXO_WIND], g_to[WXO_THUNDER]);
	console_print(id, "[WEATHER] map's own rain: mode %d (0 the map's alone, 1 with our drops, 2 the map's near its emitters)%s", falls_mode(), g_falls_map >= 0 ? ", the map's word" : ", h9_weather_mapfalls");
	console_print(id, "[WEATHER] hold=%d mapsound=%d match=%d by_hand=%d lying: snow %d%%, water %d%%; games that show it: %d", g_hold, g_mapsound ? 1 : 0,
		g_match ? 1 : 0, g_hand, floatround(g_snow * 100.0), floatround(g_wet * 100.0), knowing);
	console_print(id, "[WEATHER] tint=%d map: wish=%d seconds=%d list=%d triggers=%d always=%d no_rain=%d no_snow=%d no_weather=%d", g_to[WXO_TINT], g_wish,
		g_wish_until ? max(g_wish_until - get_systime(), 0) : 0, g_list_num, g_trig_num, g_always, g_no_rain ? 1 : 0, g_no_snow ? 1 : 0, g_no_weather ? 1 : 0);
	console_print(id, "[WEATHER] acid rain: %d%% of the rain, %.0f damage about every %.0f s", clamp(get_pcvar_num(g_cv_acid), 0, 100), get_pcvar_float(g_cv_acid_damage),
		get_pcvar_float(g_cv_acid_every));
	new can[64];
	for (new i = 0; i < sizeof g_can_words; i++)
	{
		if (g_can & (1 << i))
		{
			add(can, charsmax(can), " ");
			add(can, charsmax(can), g_can_words[i]);
		}
	}
	console_print(id, "[WEATHER] this map can have:%s (%s)", can[0] ? can : " clear", g_can_why[0] ? g_can_why : "not listed");
	new said[64];
	debug_values(said, charsmax(said));
	console_print(id, "[WEATHER] debug (temp/wind/snow/water/hours): %s", said);
	return PLUGIN_HANDLED;
}
