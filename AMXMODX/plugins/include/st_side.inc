// st_side.inc -- what Strategy calls its two sides and dresses them in, read from the cvars (nothing is written into the code).
//
// NAMES   tsm_team1_name_h9 / tsm_team2_name_h9 (the match mode's), else tsm_team1_name / tsm_team2_name, else "Side 1" / "Side 2".
// TAGS    tsm_team1_tag_h9 / tsm_team2_tag_h9, a short form for tight places; blank: the name's capitals ("Middle Sea Republic" -> MSR), or
//         the name's first four letters in capitals when it is one word.
// MODELS  st_side1_model / st_side2_model: the player model (a folder of models/player) of the soldiers the mode makes for a side (the
//         squads and the barracks guards); blank: msscript's list of the side (arp_h9_models_msr / _ins). msscript wears a model only when
//         it precached it as the map loaded, so a model named here belongs in that side's arp_h9_models_* list too.
//         The Mech walker (st_mech_model1 / 2) and its dead pilot (st_mech_pilot1 / 2, blank: the side's first model of the Assault class, tsm_class1) are st_mech's.
// SIDES 3 AND 4 have the same cvars with 3 and 4 in the name, placeholders as defaults (tsm_team3_name_h9 "Helion Syndicate", tag HEL;
//         tsm_team4_name_h9 "Verdant Front", tag VRD), and a colour, "red green blue": st_side3_color / st_side4_color (sides 1 and 2 are
//         blue and red, fixed). Nothing shows them while two sides play; no model of theirs is read or precached then.
//         A side of 3 or 4 may also name a FACTION FILE, st_faction3 / st_faction4 ("hel": configs/strategy/factions/hel.ini; "" none, and
//         nothing is read). What a host's cvar says goes before the file, the file before the placeholder. A side that does not fight reads none.
// A mapconfig (ts\mapconfigs\<map>.cfg) may set every one of them for its map. docs\strategy\STRATEGY_ADMIN.txt has an example.
#if defined _st_side_included
	#endinput
#endif
#define _st_side_included

#define ST_SIDES 4   // the most that can fight: per-side arrays are [ST_SIDES + 1]. Loops and checks ask St_Sides(), never 2 or "3 - side".
#define ST_SIDES_MAX 4   // the sides a host can name and dress: their cvars are there whether or not they fight

// the placeholders of sides 3 and 4: a cvar still saying one gives way to the side's faction file
#define ST_SIDE3_NAME   "Helion Syndicate"
#define ST_SIDE3_TAG    "HEL"
#define ST_SIDE3_COLOR  "240 216 36"
#define ST_SIDE4_NAME   "Verdant Front"
#define ST_SIDE4_TAG    "VRD"
#define ST_SIDE4_COLOR  "112 200 58"
#define ST_MODEL_NAME   22   // the longest model folder name a faction file may give

/// How many sides this map's match is for (st_sides_play, which ts_strategy sets as the map loads): 2 where nothing says otherwise.
stock St_Sides()
{
	static cv;
	if (!cv)
	{
		cv = get_cvar_pointer("st_sides_play");
	}
	return cv ? clamp(get_pcvar_num(cv), 2, ST_SIDES_MAX) : 2;
}

/// Whether other is a side that fights side. Nobody's (0) and the neutral defenders' (99) are no enemies here.
stock bool:St_IsEnemy(side, other)
{
	return other >= 1 && other <= St_Sides() && other != side;
}

/// Whether n is one of the sides that fight (not 0, nobody, nor 99, the neutral defenders).
stock bool:St_IsSide(n)
{
	return n >= 1 && n <= St_Sides();
}

/// st_sides as it is set, brought into 2 to ST_SIDES_MAX.
stock St_SidesAsked(v)
{
	if (v < 2)
	{
		return 2;
	}
	return v > ST_SIDES_MAX ? ST_SIDES_MAX : v;
}

/// How many sides in order (1, 2, 3, 4) have a base: have has bit n set where the map has side n's.
stock St_BasesInOrder(have)
{
	new n = 0;
	while (n < ST_SIDES_MAX && (have & (1 << (n + 1))) != 0)
	{
		n++;
	}
	return n;
}

/// The st_sides of a map's start: its mapconfig's line, else ts_strategy.cfg's, else the cvar as it stands. -1: no line.
stock St_SidesSet(mapcfg, maincfg, standing)
{
	if (mapcfg >= 0)
	{
		return mapcfg;
	}
	return maincfg >= 0 ? maincfg : standing;
}

/// The sides a match is for: the smaller of what st_sides asks and the bases the map has in order, never under 2.
stock St_SidesPlay(asked, have)
{
	new a = St_SidesAsked(asked), n = St_BasesInOrder(have);
	if (n < a)
	{
		a = n;
	}
	return a < 2 ? 2 : a;
}

/// A map's zone or node of a side that does not play is out of the match altogether. side[1..n]: each one's side (a zone's base, a
/// node's home; 0 nobody's). keep[1..return]: the old numbers of those that stay, in order.
stock St_KeepInPlay(n, const side[], play, keep[])
{
	new k = 0;
	for (new i = 1; i <= n; i++)
	{
		if (side[i] <= play)
		{
			k++;
			keep[k] = i;
		}
	}
	return k;
}

/// Whether side is a side and other one that fights it: for two sides, what "other == 3 - side" asked. St_IsEnemy also answers yes
/// for a side that is nobody's (0): use that one only where side is known to be a side.
stock bool:St_IsFoe(side, other)
{
	return St_IsSide(side) && St_IsEnemy(side, other);
}

/// The next side after "after" (0: the first) that fights side, 0 when there is no more. For two sides: 3 - side, once.
stock St_NextFoe(side, after)
{
	for (new n = after + 1; n <= St_Sides(); n++)
	{
		if (St_IsFoe(side, n))
		{
			return n;
		}
	}
	return 0;
}

/// The faction file st_factionN names for side 3 or 4 into path; false when the side has none (or the name is not a plain word).
stock bool:st_faction_path(side, path[], len)
{
	if (side < 3 || side > ST_SIDES_MAX)
	{
		return false;
	}
	new key[16], code[32];
	formatex(key, charsmax(key), "st_faction%d", side);
	new cv = get_cvar_pointer(key);
	if (!cv)
	{
		return false;
	}
	get_pcvar_string(cv, code, charsmax(code));
	trim(code);
	if (!code[0])
	{
		return false;
	}
	for (new i = 0; code[i]; i++)
	{
		if (!isalnum(code[i]) && code[i] != '_' && code[i] != '-')
		{
			return false;
		}
	}
	new dir[96];
	get_localinfo("amxx_configsdir", dir, charsmax(dir));
	formatex(path, len, "%s/strategy/factions/%s.ini", dir, code);
	return true;
}

/// A key of side 3's or 4's faction file into out; false when there is no file, or it does not say.
stock bool:st_faction_get(side, const key[], out[], len)
{
	out[0] = EOS;
	new path[160];
	if (!st_faction_path(side, path, charsmax(path)))
	{
		return false;
	}
	new f = fopen(path, "rt");
	if (!f)
	{
		return false;
	}
	static line[512];
	new word[16], value[128];
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (line[0] == '/' && line[1] == '/')
		{
			continue;
		}
		word[0] = EOS;
		value[0] = EOS;
		parse(line, word, charsmax(word), value, charsmax(value));
		if (equali(word, key))
		{
			copy(out, len, value);
		}
	}
	fclose(f);
	trim(out);
	return out[0] != EOS;
}

/// Whether a text is side 3's or 4's placeholder for what (0 name, 1 tag, 2 colour).
stock bool:st_side_placeholder(side, what, const text[])
{
	switch (what)
	{
		case 0: return equal(text, side == 3 ? ST_SIDE3_NAME : ST_SIDE4_NAME) != 0;
		case 1: return equal(text, side == 3 ? ST_SIDE3_TAG : ST_SIDE4_TAG) != 0;
		default: return equal(text, side == 3 ? ST_SIDE3_COLOR : ST_SIDE4_COLOR) != 0;
	}
	return false;
}

/// Side 3's or 4's colour, red green blue: st_sideN_color when a host changed it, else the faction file's, else the placeholder.
stock st_side_colour(side, rgb[3])
{
	new key[24], text[32], file[32], word[3][8];
	formatex(key, charsmax(key), "st_side%d_color", side);
	new cv = get_cvar_pointer(key);
	if (cv)
	{
		get_pcvar_string(cv, text, charsmax(text));
	}
	if ((!text[0] || st_side_placeholder(side, 2, text)) && st_faction_get(side, "color", file, charsmax(file)))
	{
		copy(text, charsmax(text), file);
	}
	if (!text[0])
	{
		copy(text, charsmax(text), side == 3 ? ST_SIDE3_COLOR : ST_SIDE4_COLOR);
	}
	parse(text, word[0], 7, word[1], 7, word[2], 7);
	for (new i = 0; i < 3; i++)
	{
		rgb[i] = clamp(str_to_num(word[i]), 0, 255);
	}
}

/// The base points of a side from the map's spawn file (configs\tsm_spawns_<map>.cfg, "tsm_spawn side x y z pitch yaw tier", tier 0),
/// for a map that has no info_player_team entity for side 3 or 4. Returns how many, at most "most".
stock st_side_spawns(side, Float:at[][3], Float:yaw[], most)
{
	new dir[64], map[64], path[160];
	get_localinfo("amxx_configsdir", dir, charsmax(dir));
	get_mapname(map, charsmax(map));
	formatex(path, charsmax(path), "%s/tsm_spawns_%s.cfg", dir, map);
	new f = fopen(path, "rt");
	if (!f)
	{
		return 0;
	}
	new line[160], word[8][16], n = 0;
	while (!feof(f) && n < most)
	{
		fgets(f, line, charsmax(line));
		trim(line);
		word[0][0] = word[7][0] = EOS;
		parse(line, word[0], 15, word[1], 15, word[2], 15, word[3], 15, word[4], 15, word[5], 15, word[6], 15, word[7], 15);
		if (!equali(word[0], "tsm_spawn") || str_to_num(word[1]) != side || str_to_num(word[7]) != 0)
		{
			continue;
		}
		for (new k = 0; k < 3; k++)
		{
			at[n][k] = str_to_float(word[2 + k]);
		}
		yaw[n] = str_to_float(word[6]);
		n++;
	}
	fclose(f);
	return n;
}

/// A side's name in out.
stock st_side_name(side, out[], len)
{
	out[0] = EOS;
	new key[28];
	formatex(key, charsmax(key), "tsm_team%d_name_h9", side);
	new cv = get_cvar_pointer(key);
	if (cv)
	{
		get_pcvar_string(cv, out, len);
	}
	if (!out[0])
	{
		formatex(key, charsmax(key), "tsm_team%d_name", side);
		cv = get_cvar_pointer(key);
		if (cv)
		{
			get_pcvar_string(cv, out, len);
		}
	}
	if (!out[0])
	{
		formatex(out, len, "Side %d", side);
	}
	if (side > 2 && st_side_placeholder(side, 0, out))
	{
		// the placeholder stands only when the host gave no other name and the faction file has none
		new other[48];
		formatex(key, charsmax(key), "tsm_team%d_name", side);
		cv = get_cvar_pointer(key);
		if (cv)
		{
			get_pcvar_string(cv, other, charsmax(other));
		}
		if (other[0] || st_faction_get(side, "name", other, charsmax(other)))
		{
			copy(out, len, other);
		}
	}
}

/// A side's short tag in out (at most len - 1 characters).
stock st_side_tag(side, out[], len)
{
	out[0] = EOS;
	new key[28];
	formatex(key, charsmax(key), "tsm_team%d_tag_h9", side);
	new cv = get_cvar_pointer(key);
	if (cv)
	{
		get_pcvar_string(cv, out, len);
	}
	new name[48];
	if (side > 2 && (!out[0] || st_side_placeholder(side, 1, out)))
	{
		// the file's tag; the placeholder's only beside the placeholder's name (another name gives its own letters)
		new file[8];
		if (st_faction_get(side, "tag", file, charsmax(file)))
		{
			copy(out, len, file);
			return;
		}
		st_side_name(side, name, charsmax(name));
		if (!st_side_placeholder(side, 0, name))
		{
			out[0] = EOS;
		}
	}
	if (out[0])
	{
		return;
	}
	st_side_name(side, name, charsmax(name));
	new n = 0, bool:start = true;
	for (new i = 0; name[i] && n < len - 1; i++)
	{
		if (name[i] == ' ' || name[i] == '-' || name[i] == '_')
		{
			start = true;
		}
		else if (start)
		{
			out[n++] = toupper(name[i]);
			start = false;
		}
	}
	out[n] = EOS;
	if (n < 2)
	{
		// one word: its first four letters
		n = 0;
		for (new i = 0; name[i] && n < 4 && n < len - 1; i++)
		{
			if (name[i] != ' ')
			{
				out[n++] = toupper(name[i]);
			}
		}
		out[n] = EOS;
	}
}

/// A model folder a faction file gives under key into out; "" when it gives none, the name is too long, or the model is not installed.
stock st_faction_model(side, const key[], out[], len)
{
	new word[64], path[160];
	out[0] = EOS;
	if (!st_faction_get(side, key, word, charsmax(word)) || strlen(word) > ST_MODEL_NAME)
	{
		return;
	}
	formatex(path, charsmax(path), "models/player/%s/%s.mdl", word, word);
	if (file_exists(path, true))
	{
		copy(out, len, word);
	}
}

/// The model folder st_sideN_model names for a side's soldiers (sides 3 and 4: else their faction file's "soldier"), "" when none (msscript's list then).
stock st_side_soldier_model(side, out[], len)
{
	out[0] = EOS;
	new key[24];
	formatex(key, charsmax(key), "st_side%d_model", side);
	new cv = get_cvar_pointer(key);
	if (cv)
	{
		get_pcvar_string(cv, out, len);
	}
	trim(out);
	if (!out[0] && side > 2)
	{
		st_faction_model(side, "soldier", out, len);
	}
}

/// A model folder name from a line "name;a;b;models;..." of tsm_classN: the side's first model (side 1 or 2; "a,b|c,d"), "" when blank.
stock st_class_side_model(cls, side, out[], len)
{
	out[0] = EOS;
	if (side > 2)
	{
		return;   // the line names two sides' models only
	}
	new key[16], line[512];
	formatex(key, charsmax(key), "tsm_class%d", cls);
	get_cvar_string(key, line, charsmax(line));
	new at = 0, field = 0;
	while (line[at] && field < 3)
	{
		if (line[at++] == ';')
		{
			field++;
		}
	}
	if (field < 3)
	{
		return;
	}
	new bool:want = side != 2;   // side 1 until the "|", side 2 after it
	new n = 0;
	for (; line[at] && line[at] != ';'; at++)
	{
		new c = line[at];
		if (c == '|')
		{
			if (want && side == 1)
			{
				break;
			}
			want = true;
			continue;
		}
		if (c == ',')
		{
			if (want && n > 0)
			{
				break;   // the first of the list
			}
			continue;
		}
		if (want && n < len - 1)
		{
			out[n++] = c;
		}
	}
	out[n] = EOS;
	trim(out);
}

/// What goes after the count of a msscript_soldier command to dress the side's soldier in st_sideN_model: ` "models/player/x/x.mdl"`, or "" for
/// msscript's own list of the side.
stock st_side_soldier_arg(side, out[], len)
{
	new word[64];
	st_side_soldier_model(side, word, charsmax(word));
	out[0] = EOS;
	if (!word[0])
	{
		return;
	}
	if (containi(word, ".mdl") != -1)
	{
		formatex(out, len, " ^"%s^"", word);
	}
	else
	{
		formatex(out, len, " ^"models/player/%s/%s.mdl^"", word, word);
	}
}
