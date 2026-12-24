// h9_uinfo.h -- msscript's copy of reTS\dlls\h9_uinfo.h: H9's one-flag userinfo keys packed into one key, _h9f
// (docs\H9_USERINFO_FLAGS.txt). The list below must stay the same as there (tools\h9_uinfo.test.mjs checks it): it is APPEND-ONLY.
// msscript reads _msabil, _mschar, _msimp, _msboss, _msshield, _mslog, _msobj, _msslots and _h9gore through H9UInfo_Get, which takes
// the field from _h9f when the player's game sends it and the key itself otherwise (an older game, or a server that never said
// "h9_uinfo 1"). _msinv and _h9vgui are not packed and are read as before.
#pragma once

#include <string.h>

#define H9UINFO_KEY "_h9f"	 // the packed key
#define H9UINFO_PROTOCOL 1	 // "h9_uinfo 1": this server reads _h9f
#define H9UINFO_MAXVALUE 15	 // the longest value a packed field carries ("1s" is the longest there is)

static const char* const H9UINFO_KEYS[] = {
	"_h9corpse",	 //  0 mp.dll ts_deadcorpse.cpp
	"_h9gore",		 //  1 mp.dll h9_gore.cpp, msscript gore.cpp
	"_h9qt",		 //  2 mp.dll h9_quickthrow.cpp
	"_h9race",		 //  3 mp.dll race.cpp
	"_h9hive",		 //  4 ARP_H9Gate
	"_h9wx",		 //  5 h9_weather
	"_h9st",		 //  6 st_radar, st_units
	"_h9stn",		 //  7 ts_strategy
	"_h9sttab",		 //  8 st_menu
	"_h9rage",		 //  9 ARP_H9Mining
	"_h9tts",		 // 10 h9_tts
	"_h9arphud",	 // 11 ARP_Core, ARP_H9Menu
	"_h9chatbubble", // 12 ts_floatchat
	"_h9bank",		 // 13 ARP_NPCs
	"_h9rank",		 // 14 ARP_H9Ranks
	"_msabil",		 // 15 msscript abilities.cpp
	"_mschar",		 // 16 msscript charwindow.cpp
	"_msimp",		 // 17 msscript implants.cpp
	"_msboss",		 // 18 msscript strike.cpp
	"_msshield",	 // 19 msscript shield.cpp
	"_mslog",		 // 20 msscript eventlog.cpp
	"_msobj",		 // 21 msscript strike.cpp
	"_msslots",		 // 22 msscript equip.cpp, sheen.cpp
	"_h9shop",		 // 23 ARP_NPCs
	"_h9look",		 // 24 msscript h9vgui.h MSNote_Quiet, h9_uinfo.inc h9_look_on
};
#define H9UINFO_COUNT ((int)(sizeof(H9UINFO_KEYS) / sizeof(H9UINFO_KEYS[0])))

// The key's place in the list, -1 for a key that is not packed.
inline int H9UInfo_Index(const char* key)
{
	if (!key)
		return -1;
	for (int i = 0; i < H9UINFO_COUNT; i++)
		if (0 == strcmp(H9UINFO_KEYS[i], key))
			return i;
	return -1;
}

// Field idx of a packed value into out (at most size - 1 characters, never a comma); "" when the value has fewer fields.
inline void H9UInfo_Field(const char* packed, int idx, char* out, size_t size)
{
	out[0] = '\0';
	if (!packed || idx < 0 || size == 0)
		return;
	const char* p = packed;
	for (int i = 0; i < idx; i++)
	{
		p = strchr(p, ',');
		if (!p)
			return;
		p++;
	}
	size_t n = 0;
	while (p[n] && p[n] != ',' && n + 1 < size)
	{
		out[n] = p[n];
		n++;
	}
	out[n] = '\0';
}

// A player's one-flag key as before: from _h9f when his game sends it, else the key itself. The pointer is good until the
// fourth call after this one (as the engine's own pfnInfoKeyValue, whose buffers it may hand back).
inline const char* H9UInfo_Get(char* infobuffer, const char* key)
{
	static char s_value[4][H9UINFO_MAXVALUE + 1];
	static int s_next;
	if (!infobuffer)
		return "";
	const int idx = H9UInfo_Index(key);
	if (idx >= 0)
	{
		const char* packed = g_engfuncs.pfnInfoKeyValue(infobuffer, (char*)H9UINFO_KEY);
		if (packed && packed[0])
		{
			char* out = s_value[s_next++ & 3];
			H9UInfo_Field(packed, idx, out, sizeof(s_value[0]));
			return out;
		}
	}
	return g_engfuncs.pfnInfoKeyValue(infobuffer, (char*)key);
}
