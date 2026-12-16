/*
 * H9_RpMode -- which Apollo RP a server runs: HAVOC 9's roleplay, or Legacy Roleplay (docs\LEGACY_ROLEPLAY.txt).
 *
 * h9_rp_legacy 0   HAVOC 9's roleplay, exactly as before: the ARP_*.amxx plugins configs\plugins.ini lists.
 * h9_rp_legacy 1   Legacy Roleplay: stock Apollo RP, the plugins of plugins\legacy\ (built by tools\build-legacy-arp.mjs from the
 *                  ApolloRP submodule), with none of HAVOC 9's roleplay pieces. Works on any map.
 *
 * How: AMX Mod X loads configs\plugins.ini, then every configs\plugins-*.ini. This plugin keeps one of them, plugins-arp.ini:
 *   h9_rp_legacy 0: no plugins-arp.ini at all, so nothing changes for HAVOC 9;
 *   h9_rp_legacy 1: plugins-arp.ini says "<name> disabled" for every ARP_*.amxx in configs\plugins.ini, for tsrp_roambots.amxx
 *                   and for h9_p2p.amxx (HAVOC 9's own peer-to-peer hosting, which Legacy does not use)
 *                   (a line "<name> disabled" in any of the files keeps that plugin from loading), then lists the lines of
 *                   configs\arp-legacy\plugins.ini, the legacy plugins, and then those of configs\arp-legacy\plugins-custom.ini, the
 *                   server owner's own.
 * Plugins load only when a map starts, so when the cvar asks for the other set than the one that is loaded, the file is written
 * and the map is loaded again, once, with a line in the console and the log. The cvar is read once the map's configs have run
 * (server.cfg, amxx.cfg and the per-map configs, SETTLE seconds into the map), and again whenever it changes after that.
 *
 * No loop: before it reloads the map, the plugin notes in localinfo (h9_rpmode_try) which set it asked for. If the next map
 * still has the other set loaded, it says so and does not load the map again; a change of the cvar by hand tries once more.
 *
 * The server owner's own files in configs\arp-legacy, which no update ships and so none overwrites (docs\LEGACY_ROLEPLAY.txt,
 * section 7): custom.cfg (cvars, executed after arp.cfg), custom.ini (read after arp.ini) and plugins-custom.ini (plugins added
 * to Legacy, or "<name> disabled" to keep one of the stock set from loading). With h9_rp_legacy 1 each is made, holding only
 * comments and, in custom.ini, the database lines of arp.ini, when it is not there.
 *
 * arp_legacy_vgui 0|1 is registered here too, so a server.cfg can set it whichever set is loaded; only the legacy plugins read it
 * (H9's panels for the stock menus: H9ApolloRP\legacy\legacy-vgui.patch).
 *
 * The browsers' "Legacy Roleplay": ts_matchmode reads h9_rp_legacy for the game description and tsm_pres_mode, and
 * h9_presence for its reports (docs\LEGACY_ROLEPLAY.txt, section 6).
 */

#include <amxmodx>
#include <amxmisc>

#define PLUGIN  "H9 RP Mode"
#define VERSION "1.0"
#define AUTHOR  "HAVOC 9"

#define SETTLE      8.0                 // seconds into the map: after the per-map configs (6.1 s)
#define TASK_CHECK  7310
#define GUARD_KEY   "h9_rpmode_try"     // localinfo: the set the last reload asked for, "" when none
#define LEGACY_CORE "legacy/ARP_Core.amxx"

new g_cv_legacy;
new bool:g_settled;
new g_text[8192];
new g_have[8192];

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_legacy = register_cvar("h9_rp_legacy", "0", FCVAR_SERVER);
	register_cvar("arp_legacy_vgui", "0");
	hook_cvar_change(g_cv_legacy, "on_legacy_change");
}

public plugin_cfg()
{
	set_task(SETTLE, "task_settled", TASK_CHECK);
}

public task_settled()
{
	g_settled = true;
	check(false);
}

public on_legacy_change(pcvar, const old[], const now[])
{
	if (!g_settled || equal(old, now))
	{
		return;
	}
	remove_task(TASK_CHECK);
	set_task(0.5, "task_by_hand", TASK_CHECK);
}

public task_by_hand()
{
	check(true);
}

/// The set the cvar asks for against the set that is loaded; plugins-arp.ini made to match the cvar, and the map loaded again when
/// the sets differ. byHand: the cvar was changed during the map, which may try again after a reload that did not take.
check(bool:byHand)
{
	new bool:want = get_pcvar_num(g_cv_legacy) != 0;
	new bool:loaded = find_plugin_byfile(LEGACY_CORE) >= 0;
	new dir[128], file[160];
	get_configsdir(dir, charsmax(dir));
	formatex(file, charsmax(file), "%s/plugins-arp.ini", dir);

	if (want)
	{
		new core[160];
		get_localinfo("amxx_pluginsdir", core, charsmax(core));
		if (!core[0])
		{
			copy(core, charsmax(core), "addons/amxmodx/plugins");
		}
		add(core, charsmax(core), "/");
		add(core, charsmax(core), LEGACY_CORE);
		if (!file_exists(core))
		{
			say("h9_rp_legacy 1, but %s is not there: HAVOC 9's roleplay stays. Run tools\build-legacy-arp.mjs, or set h9_rp_legacy 0.", core);
			return;
		}
		owner_files(dir);
		if (!build_list(dir))
		{
			say("h9_rp_legacy 1, but %s/arp-legacy/plugins.ini lists no plugin: HAVOC 9's roleplay stays.", dir);
			return;
		}
		if (!same_as_file(file) && !write_list(file))
		{
			say("h9_rp_legacy 1, but %s could not be written: HAVOC 9's roleplay stays.", file);
			return;
		}
	}
	else if (file_exists(file) && !delete_file(file))
	{
		say("h9_rp_legacy 0, but %s could not be deleted: remove it by hand.", file);
		return;
	}

	new guard[4];
	get_localinfo(GUARD_KEY, guard, charsmax(guard));
	if (want == loaded)
	{
		if (guard[0])
		{
			set_localinfo(GUARD_KEY, "");
		}
		return;
	}

	new map[64];
	get_mapname(map, charsmax(map));
	if (!byHand && guard[0] && str_to_num(guard) == _:want)
	{
		say("h9_rp_legacy %d, but the map was loaded again and %s still runs: not loading it again. See docs\LEGACY_ROLEPLAY.txt.",
			want ? 1 : 0, loaded ? "Legacy Roleplay" : "HAVOC 9's roleplay");
		return;
	}
	set_localinfo(GUARD_KEY, want ? "1" : "0");
	say("h9_rp_legacy %d: loading %s again for %s.", want ? 1 : 0, map, want ? "Legacy Roleplay" : "HAVOC 9's roleplay");
	server_cmd("changelevel %s", map);
}

say(const fmt[], any:...)
{
	new text[256];
	vformat(text, charsmax(text), fmt, 2);
	server_print("[H9 RP Mode] %s", text);
	log_amx("%s", text);
}

/// The first word of a line: the plugin's file name, or "" for a comment or an empty line.
first_word(const line[], out[], len)
{
	out[0] = 0;
	new i = 0;
	while (line[i] == ' ' || line[i] == '^t')
	{
		i++;
	}
	if (line[i] == ';' || (line[i] == '/' && line[i + 1] == '/'))
	{
		return;
	}
	new n = 0;
	while (line[i] && line[i] != ' ' && line[i] != '^t' && line[i] != ';' && line[i] != '^r' && line[i] != '^n' && n < len)
	{
		out[n++] = line[i++];
	}
	out[n] = 0;
}

bool:amxx_name(const name[])
{
	new n = strlen(name);
	return n > 5 && equali(name[n - 5], ".amxx");
}

/// g_text: what plugins-arp.ini says for Legacy Roleplay. false when arp-legacy\plugins.ini lists no plugin.
bool:build_list(const dir[])
{
	new path[160], line[256], name[128];
	g_text[0] = 0;
	add(g_text, charsmax(g_text), "; Written by H9_RpMode.amxx because h9_rp_legacy is 1 (docs\LEGACY_ROLEPLAY.txt). Do not edit:^n");
	add(g_text, charsmax(g_text), "; it is written again at every map, and deleted with h9_rp_legacy 0. Add plugins to arp-legacy\plugins.ini.^n^n");
	add(g_text, charsmax(g_text), "; HAVOC 9's roleplay, kept from loading^n");

	formatex(path, charsmax(path), "%s/plugins.ini", dir);
	new f = fopen(path, "rt");
	if (f)
	{
		while (!feof(f))
		{
			line[0] = 0;
			fgets(f, line, charsmax(line));
			first_word(line, name, charsmax(name));
			if (!amxx_name(name) || contain(name, "/") >= 0 || contain(name, "\") >= 0)
			{
				continue;
			}
			if (equali(name, "ARP_", 4) || equali(name, "tsrp_roambots.amxx") || equali(name, "h9_p2p.amxx"))
			{
				add(g_text, charsmax(g_text), name);
				add(g_text, charsmax(g_text), " disabled^n");
			}
		}
		fclose(f);
	}

	add(g_text, charsmax(g_text), "^n; Legacy Roleplay: the lines of arp-legacy\plugins.ini^n");
	new count = 0;
	formatex(path, charsmax(path), "%s/arp-legacy/plugins.ini", dir);
	f = fopen(path, "rt");
	if (!f)
	{
		return false;
	}
	while (!feof(f))
	{
		line[0] = 0;
		fgets(f, line, charsmax(line));
		first_word(line, name, charsmax(name));
		if (!amxx_name(name))
		{
			continue;
		}
		trim(line);
		add(g_text, charsmax(g_text), line);
		add(g_text, charsmax(g_text), "^n");
		count++;
	}
	fclose(f);

	// the server owner's own plugins, or "<name> disabled" lines for stock ones he does not want
	add(g_text, charsmax(g_text), "^n; the server owner's own: the lines of arp-legacy\plugins-custom.ini^n");
	formatex(path, charsmax(path), "%s/arp-legacy/plugins-custom.ini", dir);
	f = fopen(path, "rt");
	if (f)
	{
		while (!feof(f))
		{
			line[0] = 0;
			fgets(f, line, charsmax(line));
			first_word(line, name, charsmax(name));
			if (!amxx_name(name))
			{
				continue;
			}
			trim(line);
			add(g_text, charsmax(g_text), line);
			add(g_text, charsmax(g_text), "^n");
		}
		fclose(f);
	}
	return count > 0;
}

/// custom.cfg, custom.ini and plugins-custom.ini in configs\arp-legacy, each made when it is not there. Never written again.
owner_files(const dir[])
{
	new path[160];
	formatex(path, charsmax(path), "%s/arp-legacy/custom.cfg", dir);
	if (!file_exists(path))
	{
		new f = fopen(path, "wt");
		if (f)
		{
			fputs(f, "// custom.cfg -- your own Legacy Roleplay cvars. Executed after arp.cfg beside it, so a line here wins.^n");
			fputs(f, "// An update never ships or replaces this file; arp.cfg may be replaced by one. docs\LEGACY_ROLEPLAY.txt, section 7.^n");
			fputs(f, "// For example:^n// arp_startmoney ^"1000^"^n// arp_legacy_vgui 1 belongs in server.cfg, with h9_rp_legacy 1.^n");
			fclose(f);
			say("made %s for the server owner's own cvars.", path);
		}
	}

	formatex(path, charsmax(path), "%s/arp-legacy/custom.ini", dir);
	if (!file_exists(path))
	{
		new f = fopen(path, "wt");
		if (f)
		{
			fputs(f, "; custom.ini -- your own Legacy Roleplay settings: read after arp.ini beside it, so a line here wins. The database^n");
			fputs(f, "; menu of arp_config changes the lines below. An update never ships or replaces this file. docs\LEGACY_ROLEPLAY.txt.^n");
			new src[160], line[160];
			formatex(src, charsmax(src), "%s/arp-legacy/arp.ini", dir);
			new g = fopen(src, "rt");
			if (g)
			{
				while (!feof(g))
				{
					line[0] = 0;
					fgets(g, line, charsmax(line));
					trim(line);
					if (equali(line, "arp_sql_", 8))
					{
						fputs(f, line);
						fputs(f, "^n");
					}
				}
				fclose(g);
			}
			fclose(f);
			say("made %s for the server owner's own settings.", path);
		}
	}

	formatex(path, charsmax(path), "%s/arp-legacy/plugins-custom.ini", dir);
	if (!file_exists(path))
	{
		new f = fopen(path, "wt");
		if (f)
		{
			fputs(f, "; plugins-custom.ini -- your own plugins for Legacy Roleplay, one a line, as in plugins.ini: their .amxx in^n");
			fputs(f, "; addons\amxmodx\plugins\ (legacy/<name>.amxx for one in plugins\legacy\). A line ^"<name> disabled^" keeps a plugin of the^n");
			fputs(f, "; stock set from loading, e.g. legacy/ARP_RobMod.amxx disabled. Read at the next map. An update never ships or replaces^n");
			fputs(f, "; this file. docs\LEGACY_ROLEPLAY.txt, section 7.^n");
			fclose(f);
			say("made %s for the server owner's own plugins.", path);
		}
	}
}

bool:same_as_file(const file[])
{
	new f = fopen(file, "rt");
	if (!f)
	{
		return false;
	}
	new line[256];
	g_have[0] = 0;
	while (!feof(f))
	{
		line[0] = 0;
		fgets(f, line, charsmax(line));
		add(g_have, charsmax(g_have), line);
	}
	fclose(f);
	return equal(g_have, g_text) != 0;
}

bool:write_list(const file[])
{
	new f = fopen(file, "wt");
	if (!f)
	{
		return false;
	}
	fputs(f, g_text);
	fclose(f);
	return true;
}
