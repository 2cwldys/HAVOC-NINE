// h9_uinfo.inc -- H9's one-flag userinfo keys, one by one or packed in _h9f (docs\H9_USERINFO_FLAGS.txt).
//
// H9's client says which H9 messages it reads with about two dozen userinfo keys of one or two characters ("_h9wx" "1",
// "_h9st" "1", ...). Once a server says it reads the packed form (mp.dll, at the first HUD init of a map), the client sends them
// as ONE key, _h9f, the values in the order of H9_UINFO_KEYS below with a comma between them ("1,1,,1,1s,..."). An older client,
// or any client on a server that never asked, sends the keys one by one as before.
//
// Read such a key with h9_uinfo_get / h9_uinfo_num in place of get_user_info: the field from _h9f when the player has it, the key
// itself otherwise. A key that is not in the list (_h9vgui, _h9arpvgui, _msinv, the engine's keys) reads as get_user_info reads it.
// The list is APPEND-ONLY and the same as reTS\dlls\h9_uinfo.h and msscript\src\plugin\h9_uinfo.h (tools\h9_uinfo.test.mjs).
#if defined _h9_uinfo_included
	#endinput
#endif
#define _h9_uinfo_included

stock const H9_UINFO_KEY[] = "_h9f";

stock const H9_UINFO_KEYS[][] = {
	"_h9corpse",
	"_h9gore",
	"_h9qt",
	"_h9race",
	"_h9hive",
	"_h9wx",
	"_h9st",
	"_h9stn",
	"_h9sttab",
	"_h9rage",
	"_h9tts",
	"_h9arphud",
	"_h9chatbubble",
	"_h9bank",
	"_h9rank",
	"_msabil",
	"_mschar",
	"_msimp",
	"_msboss",
	"_msshield",
	"_mslog",
	"_msobj",
	"_msslots",
	"_h9shop",
	"_h9look"
};

// The key's place in H9_UINFO_KEYS, -1 when it is not packed.
stock h9_uinfo_index(const key[])
{
	for (new i = 0; i < sizeof H9_UINFO_KEYS; i++)
	{
		if (equal(H9_UINFO_KEYS[i], key))
		{
			return i;
		}
	}
	return -1;
}

// get_user_info for a one-flag key: the field of _h9f when the player's game sends it, else the key. Returns the length.
// A number that is no player of this server (a loop to MAX_PLAYERS on one with fewer slots) has none: get_user_info would end the caller.
stock h9_uinfo_get(id, const key[], out[], len)
{
	if (id < 1 || id > get_maxplayers())
	{
		out[0] = 0;
		return 0;
	}
	new idx = h9_uinfo_index(key);
	if (idx >= 0)
	{
		new packed[128];
		get_user_info(id, H9_UINFO_KEY, packed, charsmax(packed));
		if (packed[0])
		{
			new j = 0, f = 0, n = 0;
			while (packed[j] && f < idx)
			{
				if (packed[j] == ',')
				{
					f++;
				}
				j++;
			}
			if (f == idx)
			{
				while (packed[j] && packed[j] != ',' && n < len)
				{
					out[n++] = packed[j++];
				}
			}
			out[n] = 0;
			return n;
		}
	}
	return get_user_info(id, key, out, len);
}

// The key's value as a number (0 when it is not set).
stock h9_uinfo_num(id, const key[])
{
	new v[16];
	h9_uinfo_get(id, key, v, charsmax(v));
	return str_to_num(v);
}

// The player's own game has h9_customvgui on (1 or 2). Then a line that a panel of ours shows as well stays out of his chat; with 0, or an
// older game that does not say, he keeps the line.
stock bool:h9_look_on(id)
{
	return h9_uinfo_num(id, "_h9look") == 1;
}
