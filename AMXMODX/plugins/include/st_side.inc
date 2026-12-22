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
//         blue and red, fixed). Nothing shows them while ST_SIDES is 2; no model of theirs is read or precached then.
// A mapconfig (ts\mapconfigs\<map>.cfg) may set every one of them for its map. docs\strategy\STRATEGY_ADMIN.txt has an example.
#if defined _st_side_included
	#endinput
#endif
#define _st_side_included

#define ST_SIDES 2   // how many sides fight (four are planned: write loops and arrays with this, not with 2 or "3 - side")
#define ST_SIDES_MAX 4   // the sides a host can name and dress: their cvars are there whether or not they fight

/// Whether other is a side that fights side. Nobody's (0) and the neutral defenders' (99) are no enemies here.
stock bool:St_IsEnemy(side, other)
{
	return other >= 1 && other <= ST_SIDES && other != side;
}

/// Whether n is one of the sides that fight (not 0, nobody, nor 99, the neutral defenders).
stock bool:St_IsSide(n)
{
	return n >= 1 && n <= ST_SIDES;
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
	for (new n = after + 1; n <= ST_SIDES; n++)
	{
		if (St_IsFoe(side, n))
		{
			return n;
		}
	}
	return 0;
}

/// A side's (1 or 2) name in out.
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
	if (out[0])
	{
		return;
	}
	new name[48];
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

/// The model folder st_sideN_model names for a side's soldiers, "" when none (msscript's list then).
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
