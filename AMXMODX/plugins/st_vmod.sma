/*
 * st_vmod.sma -- STRATEGY: the vehicles' models by cvar (docs\strategy\STRATEGY_VEHICLE_MODELS.txt, STRATEGY.txt 8.10.12).
 *
 * A host swaps a vehicle's model without code: per type, optionally per side, and the wreck's too, in configs\ts_strategy.cfg or a map's
 * ts\mapconfigs\<map>.cfg. The types are the vehicle framework's own (tank apc truck buggy arty heli):
 *
 *   st_veh_model_<type>      the hull's model for both sides            st_veh_wreck_<type>      the wreck's, for both sides
 *   st_veh_model_<type>1     side 1 alone (over the line above)         st_veh_wreck_<type>1     the same for the wreck, side 1
 *   st_veh_model_<type>2     side 2 alone                               st_veh_wreck_<type>2     side 2
 *   (3 and 4 likewise, for sides 3 and 4; read only when those sides fight)
 *
 * a path under the game folder, "models/.../x.mdl". Blank is the stock model. (The Mech walker has its own cvars in st_mech.)
 *
 * HOW. The vehicles are reTS's (mp.dll, h9_vehicle.cpp): it sets the stock model in the vehicle's spawn, before its side is known to
 * anyone else, and the wreck's when it is destroyed. This plugin sets the swapped one right after (st_vehicle_spawned; st_vehicle_destroyed)
 * with the vehicle's own box kept, so mp.dll is unchanged: the hull's skin, body, bone controllers and sequence numbers are mp.dll's and
 * the swapped model must carry them (the guide says how).
 *
 * WHEN. A model must be precached while the map loads, and a map's own config is read after that: so the two config files are READ HERE,
 * at plugin_precache (configs\ts_strategy.cfg, then ts\mapconfigs\<map>.cfg, the last line of a cvar wins), and a model named there is
 * checked and precached. A cvar set later (rcon, a vote) to a model that was not named in those files is refused with a line in the log:
 * it needs a map change.
 *
 * VALIDATION (at precache; a model that fails is logged and the stock one stays, nothing crashes). The file is read as a studio model: it must be
 * a version 10 "IDST" model with the bone controllers the vehicle moves (the turret's yaw and the gun's pitch: 0 and 1; a wheeled one's
 * steering 2 and 3), the sequences mp.dll plays (the type's table: idle, drive, fire, ...), and a size within a half to double of the stock
 * model's length. Fewer skin families than the stock model's, no attachments or none of the stock names are warnings: it is used.
 * The muzzle, seat and effect points are NOT read from the model: they are the type table's, in the model's space (reTS
 * export-weapons/strategy/vehicles/<type>/source/rig.json), so a model that puts them elsewhere shows the effects off its guns.
 *
 * LOOKS. Models the vehicle designer offers beside the type's own (LOOK, STRATEGY.txt 8.9): a line a type,
 *
 *   st_veh_looks_<type>      "Name=models/.../a.mdl; Other name=models/.../b.mdl"      (VM_LOOKS in all, a name of 23 characters)
 *
 * read, checked and precached as above: one that does not fit is refused with a line in the log and is not offered. st_factory asks for the
 * list and puts a design's look on its vehicle (st_vmodel_look, st_vmodel_put).
 *
 * ONLY IN STRATEGY: nothing is read, precached or hooked off an h9_st_ map.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <st_api>
#include <h9_uinfo>
#include <st_vprofile>
#include <st_side>

#define PLUGIN  "ST Vehicle Models"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define VM_TYPES    6       // st_vehicles' types 1..6: tank apc truck buggy arty heli
#define VM_MAX      24      // models named at the map's start
#define VM_PATH     96
#define VM_LOOKS    16      // looks offered in all
#define VM_TASK     74210
#define VM_LINE     480     // a looks line

new const g_suffix[ST_SIDES_MAX + 1][] = { "", "1", "2", "3", "4" };
new const g_type_key[VM_TYPES + 1][] = { "", "tank", "apc", "truck", "buggy", "arty", "heli" };
new const g_stock_model[VM_TYPES + 1][] = { "", "models/h9/strategy/st_tank.mdl", "models/h9/strategy/st_apc.mdl", "models/h9/strategy/st_truck.mdl",
	"models/h9/strategy/st_buggy.mdl", "models/h9/strategy/st_arty.mdl", "models/h9/strategy/st_heli.mdl" };
new const g_stock_wreck[VM_TYPES + 1][] = { "", "models/h9/strategy/st_tank_wreck.mdl", "models/h9/strategy/st_apc_wreck.mdl", "models/h9/strategy/st_truck_wreck.mdl",
	"models/h9/strategy/st_buggy_wreck.mdl", "models/h9/strategy/st_arty_wreck.mdl", "models/h9/strategy/st_heli_wreck.mdl" };
new const g_need_skin[VM_TYPES + 1] = { 0, 30, 10, 10, 10, 10, 10 };   // skin families of the stock models (team colour, damage, tread phase: SkinOf)

new g_on;
// the config files' model lines (globals: too big for the plugin's stack, which overran and took the server down)
new g_line_names[64][48], g_line_values[64][VM_PATH];
new g_look_line[VM_TYPES + 1][VM_LINE];   // st_veh_looks_<type> as the config files have it
new g_look_n;
new g_look_type[VM_LOOKS], g_look_name[VM_LOOKS][24], g_look_path[VM_LOOKS][VM_PATH];
new g_ok_n;
new g_ok_path[VM_MAX][VM_PATH];       // the models that passed and were precached
new g_ok_type[VM_MAX];                 // the type of a hull, 0 a wreck
new g_cv_model[VM_TYPES + 1][ST_SIDES_MAX + 1];  // st_veh_model_<type>, ...1 .. ...4
new g_cv_wreck[VM_TYPES + 1][ST_SIDES_MAX + 1];

public plugin_precache()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	g_on = 1;
	new key[48], value[VM_PATH];
	// every config line that names a vehicle model, the last one of a cvar winning
	new n = 0;
	new dir[64], path[128];
	get_configsdir(dir, charsmax(dir));
	formatex(path, charsmax(path), "%s/ts_strategy.cfg", dir);
	n = scan_file(path, false, g_line_names, g_line_values, n);
	formatex(path, charsmax(path), "mapconfigs/%s.cfg", map);
	n = scan_file(path, true, g_line_names, g_line_values, n);
	for (new i = 0; i < n; i++)
	{
		copy(key, charsmax(key), g_line_names[i]);
		copy(value, charsmax(value), g_line_values[i]);
		if (!value[0])
		{
			continue;
		}
		new type = key_type(key);
		new bool:wreck = key[7] == 'w';
		if (!type)
		{
			server_print("[ST VMOD] %s: no such vehicle type (tank apc truck buggy arty heli); ignored", key);
			continue;
		}
		// (only the sides in play are precached: a line for a side that does not fight is left alone)
		if (key_side(key) > max(St_Sides(), sides_asked(map)))
		{
			continue;
		}
		check_and_precache(key, value, type, wreck);
	}
	for (new t = 1; t <= VM_TYPES; t++)
	{
		read_looks(t);
	}
}

/// The looks of a type's line, each checked and precached; one that does not fit is not offered.
read_looks(type)
{
	new key[48], one[128], left[VM_LINE], rest[VM_LINE], name[24], path[VM_PATH];
	formatex(key, charsmax(key), "st_veh_looks_%s", g_type_key[type]);
	copy(rest, charsmax(rest), g_look_line[type]);
	while (rest[0])
	{
		copy(left, charsmax(left), rest);
		strtok(left, one, charsmax(one), rest, charsmax(rest), ';', 1);
		trim(one);
		if (!one[0])
		{
			continue;
		}
		name[0] = 0;
		path[0] = 0;
		strtok(one, name, charsmax(name), path, charsmax(path), '=', 1);
		trim(name);
		trim(path);
		if (!name[0] || !path[0])
		{
			server_print("[ST VMOD] %s: ^"%s^" is not Name=models/.../x.mdl; ignored", key, one);
			continue;
		}
		if (g_look_n >= VM_LOOKS)
		{
			server_print("[ST VMOD] %s: %d looks at most; %s ignored", key, VM_LOOKS, name);
			return;
		}
		check_and_precache(key, path, type, false);
		if (!listed(path))
		{
			continue;
		}
		g_look_type[g_look_n] = type;
		copy(g_look_name[g_look_n], charsmax(g_look_name[]), name);
		copy(g_look_path[g_look_n], charsmax(g_look_path[]), path);
		g_look_n++;
	}
}

/// Whether a model passed the checks and was precached.
bool:listed(const path[])
{
	for (new i = 0; i < g_ok_n; i++)
	{
		if (equali(g_ok_path[i], path))
		{
			return true;
		}
	}
	return false;
}

/// The side a model cvar's name ends in ("st_veh_model_tank2" -> 2), 0 for both sides' line.
/// The st_sides the map's configs ask for (its mapconfig's line, else ts_strategy.cfg's). This plugin precaches before
/// ts_strategy sets st_sides_play for the map, so it reads them itself; a model too many does no harm, a missing one does.
sides_asked(const map[])
{
	new dir[64], path[128];
	get_configsdir(dir, charsmax(dir));
	formatex(path, charsmax(path), "mapconfigs/%s.cfg", map);
	new asked = sides_line(path, true);
	if (asked < 0)
	{
		formatex(path, charsmax(path), "%s/ts_strategy.cfg", dir);
		asked = sides_line(path, false);
	}
	return St_SidesAsked(asked);
}

sides_line(const path[], bool:valve)
{
	new f = fopen(path, "rt", valve ? true : false);
	if (!f)
	{
		return -1;
	}
	new line[160], key[48], value[32], found = -1;
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		value[0] = 0;
		parse(line, key, charsmax(key), value, charsmax(value));
		if (equali(key, "st_sides") && value[0])
		{
			found = str_to_num(value);
		}
	}
	fclose(f);
	return found;
}

key_side(const key[])
{
	new c = key[strlen(key) - 1];
	return isdigit(c) ? c - '0' : 0;
}

/// The type a cvar's name carries ("st_veh_model_tank2" -> 1), 0 for none.
key_type(const key[])
{
	for (new t = 1; t <= VM_TYPES; t++)
	{
		new prefix[32];
		if (key[7] == 'w')
		{
			formatex(prefix, charsmax(prefix), "st_veh_wreck_%s", g_type_key[t]);
		}
		else
		{
			formatex(prefix, charsmax(prefix), "st_veh_model_%s", g_type_key[t]);
		}
		new len = strlen(prefix);
		if (equal(key, prefix, len) && (key[len] == 0 || (key[len] >= '1' && key[len] <= '0' + ST_SIDES_MAX && key[len + 1] == 0)))
		{
			return t;
		}
	}
	return 0;
}

/// Appends the model and wreck lines of one config file to names / values (a later line of a cvar replaces an earlier one). The new count.
scan_file(const path[], bool:valve, names[][], values[][], n)
{
	new f = fopen(path, "rt", valve ? true : false);
	if (!f)
	{
		return n;
	}
	static line[VM_LINE + 64], value[VM_LINE];   // too big for the stack
	new key[48];
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || (line[0] == '/' && line[1] == '/'))
		{
			continue;
		}
		key[0] = 0;
		value[0] = 0;
		parse(line, key, charsmax(key), value, charsmax(value));
		if (equali(key, "st_veh_looks_", 13))
		{
			for (new t = 1; t <= VM_TYPES; t++)
			{
				if (equali(key[13], g_type_key[t]))
				{
					copy(g_look_line[t], charsmax(g_look_line[]), value);
				}
			}
			continue;
		}
		if (!equali(key, "st_veh_model_", 13) && !equali(key, "st_veh_wreck_", 13))
		{
			continue;
		}
		new at = -1;
		for (new i = 0; i < n; i++)
		{
			if (equali(names[i], key))
			{
				at = i;
				break;
			}
		}
		if (at < 0)
		{
			if (n >= 64)
			{
				continue;
			}
			at = n++;
			copy(names[at], 47, key);
		}
		copy(values[at], VM_PATH - 1, value);
	}
	fclose(f);
	return n;
}

/// Reads a model's studio header (the version 10 layout every GoldSrc model has); false when it is no model.
bool:read_header(const path[], &ctl, &seq, &skin, &att, &bodies, Float:bbmin[3], Float:bbmax[3])
{
	new f = fopen(path, "rb", true);
	if (!f)
	{
		return false;
	}
	new id, ver;
	fread(f, id, BLOCK_INT);
	fread(f, ver, BLOCK_INT);
	if (id != 0x54534449 || ver != 10)   // "IDST"
	{
		fclose(f);
		return false;
	}
	new v;
	fseek(f, 112, SEEK_SET);   // bbmin, bbmax
	for (new k = 0; k < 3; k++)
	{
		fread(f, v, BLOCK_INT);
		bbmin[k] = Float:v;
	}
	for (new k = 0; k < 3; k++)
	{
		fread(f, v, BLOCK_INT);
		bbmax[k] = Float:v;
	}
	fseek(f, 148, SEEK_SET);   // numbonecontrollers
	fread(f, ctl, BLOCK_INT);
	fseek(f, 164, SEEK_SET);   // numseq
	fread(f, seq, BLOCK_INT);
	fseek(f, 196, SEEK_SET);   // numskinfamilies
	fread(f, skin, BLOCK_INT);
	fseek(f, 204, SEEK_SET);   // numbodyparts
	fread(f, bodies, BLOCK_INT);
	fseek(f, 212, SEEK_SET);   // numattachments
	fread(f, att, BLOCK_INT);
	fclose(f);
	return true;
}

/**
 * THE PROFILE CHECK: whether a model fits a vehicle type, held against st_vprofile.inc (the type table mp.dll runs on). The one function
 * for the map's start, and for anything that offers a model later (the designer's looks): the native st_vmodel_check calls it.
 * Returns true when the model may be used; why holds the first misfit (false) or the first warning (true), "" when there is none.
 */
bool:profile_check(const path[], type, bool:wreck, why[], len)
{
	why[0] = 0;
	if (type < 1 || type > VM_TYPES)
	{
		formatex(why, len, "no such vehicle type %d", type);
		return false;
	}
	if (!equal(path, "models/", 7) || !equali(path[strlen(path) - 4], ".mdl"))
	{
		formatex(why, len, "not a path of the form models/.../x.mdl");
		return false;
	}
	if (!file_exists(path, true))
	{
		formatex(why, len, "no such file in the game folder");
		return false;
	}
	new ctl, seq, skin, att, bodies, Float:mn[3], Float:mx[3];
	if (!read_header(path, ctl, seq, skin, att, bodies, mn, mx))
	{
		formatex(why, len, "not a GoldSrc studio model (version 10, IDST)");
		return false;
	}
	new Float:size[3];
	for (new k = 0; k < 3; k++)
	{
		size[k] = mx[k] - mn[k];
	}
	if (wreck)
	{
		if (seq < 1)
		{
			formatex(why, len, "the wreck has no sequence");
			return false;
		}
		if (size[0] < g_vp_len[type] * 0.4 || size[0] > g_vp_len[type] * 2.5)
		{
			formatex(why, len, "the wreck is %.0f units long, the %s is %.0f", size[0], g_type_key[type], g_vp_len[type]);
			return false;
		}
		return true;
	}
	// the bone controllers mp.dll turns: 0 the turret's yaw, 1 the gun's pitch (a tracked or wheeled vehicle), 2 and 3 the wheels' steering
	if (ctl < g_vp_ctl[type])
	{
		new names[4][] = { "the turret's yaw", "the gun's pitch", "the left wheels' steering", "the right wheels' steering" };
		formatex(why, len, "lacks bone controller %d (%s): it has %d, the %s needs %d", ctl, names[ctl], ctl, g_type_key[type], g_vp_ctl[type]);
		return false;
	}
	if (seq < g_vp_seq[type])
	{
		formatex(why, len, "has %d sequences, the %s plays up to sequence %d (idle, drive, fire ... in the stock model's order)", seq, g_type_key[type], g_vp_seq[type] - 1);
		return false;
	}
	if (g_vp_crew[type] && bodies < 3)
	{
		formatex(why, len, "has %d body parts, the %s shows its crew as parts 1 (the driver) and 2 (the gunner) beside the body", bodies, g_type_key[type]);
		return false;
	}
	if (size[0] < g_vp_len[type] * 0.6 || size[1] < g_vp_wid[type] * 0.6 || size[2] < g_vp_hgt[type] * 0.6)
	{
		formatex(why, len, "is %.0f x %.0f x %.0f, smaller than the %.0f x %.0f x %.0f box the %s is fitted with", size[0], size[1], size[2], g_vp_len[type], g_vp_wid[type],
			g_vp_hgt[type], g_type_key[type]);
		return false;
	}
	// a helicopter's (6) box is its body: the rotor disc is far wider than it
	if (size[0] > g_vp_len[type] * 2.5 || size[1] > g_vp_wid[type] * (type == 6 ? 6.0 : 3.0))
	{
		formatex(why, len, "is %.0f x %.0f, far larger than the %.0f x %.0f box the %s is fitted with", size[0], size[1], g_vp_len[type], g_vp_wid[type], g_type_key[type]);
		return false;
	}
	if (mn[2] < -40.0 || mn[2] > 30.0)
	{
		formatex(why, len, "stands %.0f units off the ground line: its origin must be on the ground (the box's floor between -40 and 30)", mn[2]);
		return false;
	}
	// the points the code places in the model's space: a muzzle, an eye, a seat or a pivot outside the model's box means the model is not the
	// stock one's size and facing (x ahead): the guns would fire from, and the crew sit in, thin air
	for (new i = 0; i < VP_POINTS; i++)
	{
		if (g_vp_type[i] != type || g_vp_kind[i] == VP_EXIT)
		{
			continue;
		}
		for (new k = 0; k < 3; k++)
		{
			if (g_vp_at[i][k] < mn[k] - 30.0 || g_vp_at[i][k] > mx[k] + 30.0)
			{
				new axis[2];
				axis[0] = 'x' + k;
				formatex(why, len, "the %s (%.0f, %.0f, %.0f) lies outside the model's box on %s (%.0f to %.0f): it must face +x with the stock layout", g_vp_name[i], g_vp_at[i][0],
					g_vp_at[i][1], g_vp_at[i][2], axis, mn[k], mx[k]);
				return false;
			}
		}
	}
	// warnings: the model is used
	if (skin < g_need_skin[type])
	{
		formatex(why, len, "warning: %d skin families, the stock %s has %d (team colour + 3 x damage, + 10 x tread phase): some skins will show another one", skin, g_type_key[type],
			g_need_skin[type]);
	}
	else if (att < 1)
	{
		formatex(why, len, "note: no attachments (the effects use the type table's points, not the model's)");
	}
	return true;
}

/// The native for what else offers a model: 1 when it fits type (st_vehicles' 1..6), else 0; the buffer gets the reason or the warning.
public nat_vmodel_check(plugin, params)
{
	new path[VM_PATH], why[160];
	get_string(1, path, charsmax(path));
	new bool:ok = profile_check(path, get_param(2), get_param(3) != 0, why, charsmax(why));
	set_string(4, why, get_param(5));
	return ok ? 1 : 0;
}

public plugin_natives()
{
	register_library("st_vmod");
	register_native("st_vmodel_check", "nat_vmodel_check");
	register_native("st_vmodel_look", "nat_vmodel_look");
	register_native("st_vmodel_put", "nat_vmodel_put");
}

/// st_vmodel_look(n, &type, name[], nlen, path[], plen): the n-th look offered (from 1); 0 when there is none.
public nat_vmodel_look(plugin, params)
{
	new n = get_param(1) - 1;
	if (n < 0 || n >= g_look_n)
	{
		return 0;
	}
	set_param_byref(2, g_look_type[n]);
	set_string(3, g_look_name[n], get_param(4));
	set_string(5, g_look_path[n], get_param(6));
	return 1;
}

/// st_vmodel_put(ent, n): the n-th look on a vehicle of its type, its box kept. 1 when it wears it.
public nat_vmodel_put(plugin, params)
{
	new ent = get_param(1), n = get_param(2) - 1;
	if (!g_on || n < 0 || n >= g_look_n || ent < 1 || !pev_valid(ent) || pev(ent, pev_iuser3))
	{
		return 0;
	}
	new cls[24], mine[24];
	pev(ent, pev_classname, cls, charsmax(cls));
	formatex(mine, charsmax(mine), "h9_veh_%s", g_type_key[g_look_type[n]]);
	if (!equal(cls, mine))
	{
		return 0;
	}
	set_model_keep_box(ent, g_look_path[n]);
	return 1;
}

check_and_precache(const key[], const path[], type, bool:wreck)
{
	for (new i = 0; i < g_ok_n; i++)
	{
		if (equali(g_ok_path[i], path))
		{
			return;   // named already: checked, precached
		}
	}
	new why[160];
	if (!profile_check(path, type, wreck, why, charsmax(why)))
	{
		server_print("[ST VMOD] %s ^"%s^": %s; the stock model stays", key, path, why);
		return;
	}
	if (g_ok_n >= VM_MAX)
	{
		server_print("[ST VMOD] %s ^"%s^": too many models named (%d at most); ignored", key, path, VM_MAX);
		return;
	}
	precache_model(path);
	g_ok_type[g_ok_n] = wreck ? 0 : type;
	copy(g_ok_path[g_ok_n], VM_PATH - 1, path);
	g_ok_n++;
	server_print("[ST VMOD] %s ^"%s^": fits the %s%s, precached%s%s", key, path, g_type_key[type], wreck ? "'s wreck" : "", why[0] ? "; " : "", why);
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	for (new t = 1; t <= VM_TYPES; t++)
	{
		new name[48];
		for (new s = 0; s < ST_SIDES_MAX + 1; s++)
		{
			formatex(name, charsmax(name), "st_veh_model_%s%s", g_type_key[t], g_suffix[s]);
			g_cv_model[t][s] = register_cvar(name, "");
			formatex(name, charsmax(name), "st_veh_wreck_%s%s", g_type_key[t], g_suffix[s]);
			g_cv_wreck[t][s] = register_cvar(name, "");
		}
		formatex(name, charsmax(name), "st_veh_looks_%s", g_type_key[t]);
		register_cvar(name, "");   // read from the files while the map loads (read_looks): the cvar is there so the config's line is known
	}
}

/// A joining player's game is told whose models these are (its tracks, exhaust and dust go by the type; h9_vehdes.h LookType).
public client_putinserver(id)
{
	if (g_on && g_ok_n && !is_user_bot(id))
	{
		remove_task(id + VM_TASK);
		set_task(5.0, "tell_types", id + VM_TASK);
	}
}

public tell_types(taskid)
{
	new id = taskid - VM_TASK, info[4];
	if (!is_user_connected(id))
	{
		return;
	}
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	if (info[0] < '2' || info[0] > '9')
	{
		return;
	}
	new msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	for (new i = 0; i < g_ok_n; i++)
	{
		if (g_ok_type[i])
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, msg, Float:{0.0, 0.0, 0.0}, id);
			write_byte(10);    // a part (st_factory.sma DZ_PART), group look, 255: its type alone
			write_byte(5);
			write_byte(255);
			write_byte(0);
			write_byte(g_ok_type[i]);
			write_string("");
			write_string(g_ok_path[i]);
			message_end();
		}
	}
}

/// The model a type and side are set to now, "" for the stock: the side's cvar over the both-sides one.
want(type, side, bool:wreck, out[], len)
{
	out[0] = 0;
	if (St_IsSide(side))
	{
		get_pcvar_string(wreck ? g_cv_wreck[type][side] : g_cv_model[type][side], out, len);
		trim(out);
	}
	if (!out[0])
	{
		get_pcvar_string(wreck ? g_cv_wreck[type][0] : g_cv_model[type][0], out, len);
		trim(out);
	}
}

/// Whether a model may be put on now; a line in the log when not.
bool:usable(const path[], const key[])
{
	if (listed(path))
	{
		return true;
	}
	server_print("[ST VMOD] %s ^"%s^" was not named, valid, in configs\ts_strategy.cfg or the map's mapconfig when the map loaded: it needs a map change; the stock model stays", key, path);
	return false;
}

public st_vehicle_spawned(ent, type, side)
{
	if (!g_on || type < 1 || type > VM_TYPES || ent < 1 || !pev_valid(ent))
	{
		return;
	}
	new path[VM_PATH], key[48];
	want(type, side, false, path, charsmax(path));
	if (!path[0])
	{
		return;
	}
	formatex(key, charsmax(key), "st_veh_model_%s%d", g_type_key[type], side);
	if (!usable(path, key))
	{
		return;
	}
	new cur[VM_PATH];
	pev(ent, pev_model, cur, charsmax(cur));
	if (!equali(cur, g_stock_model[type]))
	{
		return;   // not the stock hull (another plugin's): left alone
	}
	set_model_keep_box(ent, path);
}

public st_vehicle_destroyed(ent, type, side, killer)
{
	if (!g_on || type < 1 || type > VM_TYPES || ent < 1 || !pev_valid(ent))
	{
		return;
	}
	new path[VM_PATH], key[48];
	want(type, side, true, path, charsmax(path));
	if (!path[0])
	{
		return;
	}
	formatex(key, charsmax(key), "st_veh_wreck_%s%d", g_type_key[type], side);
	if (!usable(path, key))
	{
		return;
	}
	new args[2];
	args[0] = ent;
	set_task(0.1, "wreck_later", ent, args, 1);   // after mp.dll has put its own wreck on
}

public wreck_later(const args[], taskid)
{
	new ent = args[0];
	if (!pev_valid(ent))
	{
		return;
	}
	new cls[24];
	pev(ent, pev_classname, cls, charsmax(cls));
	new type = 0, side = pev(ent, pev_team);
	for (new t = 1; t <= VM_TYPES; t++)
	{
		new want_cls[24];
		formatex(want_cls, charsmax(want_cls), "h9_veh_%s", g_type_key[t]);
		if (equal(cls, want_cls))
		{
			type = t;
		}
	}
	if (!type)
	{
		return;
	}
	new path[VM_PATH], cur[VM_PATH];
	want(type, side, true, path, charsmax(path));
	pev(ent, pev_model, cur, charsmax(cur));
	if (path[0] && equali(cur, g_stock_wreck[type]))
	{
		set_model_keep_box(ent, path);
	}
}

/// engfunc SetModel, then the box the vehicle had (SetModel would take the new model's).
set_model_keep_box(ent, const path[])
{
	new Float:mn[3], Float:mx[3];
	pev(ent, pev_mins, mn);
	pev(ent, pev_maxs, mx);
	engfunc(EngFunc_SetModel, ent, path);
	engfunc(EngFunc_SetSize, ent, mn, mx);
}
