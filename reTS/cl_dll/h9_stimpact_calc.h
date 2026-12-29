// H9 Strategy: the sound of a round that strikes a surface (docs\STRATEGY.txt 10.2g), its rules without the engine; tested by
// tests/stimpact_test.cpp. TS plays one of five ricochets on everything; here the earth takes the round, metal rings, and only what is hard sends
// it on, sometimes. The files are h9/imp/*.wav (tools/strategy/impact_sounds.py).
#pragma once

#include <stdio.h>
#include <string.h>

namespace h9imp
{
enum Kind { EARTH = 0, STONE, METAL, WOOD, KINDS };

inline Kind Of(char material)
{
	switch (material)
	{
	case 'D': case 'N': case 'S': return EARTH;
	case 'M': case 'G': case 'V': case 'P': return METAL;
	case 'W': return WOOD;
	default: return STONE;
	}
}

struct Sound { const char* name; int files; float volume; int ricochet; }; // ricochet: in a hundred rounds
inline const Sound& SoundOf(Kind k)
{
	static const Sound s[KINDS] = {{"earth", 4, 0.6f, 0}, {"stone", 4, 0.8f, 22}, {"metal", 4, 0.8f, 30}, {"wood", 3, 0.8f, 0}};
	return s[k];
}
// `roll` 0 to 99. The strike's file; whether a ricochet follows it.
inline bool Pick(char material, int roll, char* file, int size, float& volume)
{
	const Sound& s = SoundOf(Of(material));
	snprintf(file, size, "h9/imp/%s%d.wav", s.name, 1 + roll % s.files);
	volume = s.volume;
	return roll < s.ricochet;
}

// What a model is made of, by its file; 0: it is no thing of Strategy's (a man, who bleeds). `rings`: the server already sounds a round on it.
inline char ModelOf(const char* file, bool& rings)
{
	rings = false;
	if (!file)
		return 0;
	if (strstr(file, "tsm_turret"))
		return 'M';
	const char* n = strstr(file, "h9/strategy/st_");
	if (!n)
		return 0;
	n += 15;
	static const char* const kVehicles[] = {"apc", "arty", "buggy", "gunship", "heli.", "heli_w", "supply.", "supply_w", "tank", "truck", "vtol"};
	for (const char* v : kVehicles)
		if (!strncmp(n, v, strlen(v)))
			rings = true;
	if (!strncmp(n, "sandbags", 8))
		return 'D';
	return !strncmp(n, "barrier", 7) || !strncmp(n, "slab", 4) || !strncmp(n, "stackcrown", 10) ? 'C' : 'M';
}

// A round that goes by from far off snaps: how loud, 0 when it is not heard so. `miss` how near it came, `from` how far off it was fired.
// (From nearer the shot itself is what one hears: h9_watersounds.cpp's crack.)
const float SNAP_FROM = 700.0f, SNAP_MISS = 180.0f;
inline float Snap(float miss, float from)
{
	if (from < SNAP_FROM || miss >= SNAP_MISS || miss < 0)
		return 0;
	const float u = 1 - miss / SNAP_MISS;
	return 0.15f + 0.6f * u;
}
}
