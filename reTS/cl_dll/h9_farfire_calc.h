// ---- H9 Strategy: gunfire from far away, its arithmetic ------------------------------------------------------------------------------------
// No engine, tested by tests/farfire_test.cpp. The engine lets a sound go in a straight line to nothing at 1000 / attenuation units: a gun
// is silent past 1250. Here a second, dull layer comes in as the near sound goes out, carries much further and arrives late, as sound does.
// Four layers are shared by all guns: h9/far/*.wav (tools/strategy/far_sounds.py).
#pragma once

#include <math.h>

namespace h9far
{
enum { RIFLE = 0, HEAVY, CANNON, BLAST, CLASSES };

struct Layer
{
	const char* file;
	float range;  // units: silent from here on
	float peak;   // the volume it would have at no distance
	float length; // seconds
};
inline const Layer& LayerOf(int c)
{
	static const Layer l[CLASSES] = {
		{"h9/far/rifle.wav", 6000, 0.50f, 1.3f},
		{"h9/far/heavy.wav", 8000, 0.55f, 1.7f},
		{"h9/far/cannon.wav", 12000, 0.75f, 2.8f},
		{"h9/far/blast.wav", 14000, 0.80f, 3.4f},
	};
	return l[c >= 0 && c < CLASSES ? c : RIFLE];
}

const int OP_FARFIRE = 18;           // H9StNote's: a sentry's or a tower's fire (st_farfire.inc ST_FF_OP)
const float STATIC_LOUD = 0.7f;      // they fire for as long as they see somebody: not as loud as a man's gun
const float NEAR_GUN = 1250.0f;      // where a hand gun's own sound ends (ATTN_NORM 0.8)
const float BLAST_ATTN = 0.35f;      // an explosion's own sound while the layer is on (TS's 0.2 is as crisp at 4000 units as at 400)
const float SOUND_SPEED = 13500.0f;  // units a second (an inch a unit)
const float MIN_VOLUME = 0.012f;     // nothing quieter is played

inline float Smooth(float a, float b, float x)
{
	float t = (x - a) / (b - a);
	t = t < 0 ? 0 : (t > 1 ? 1 : t);
	return t * t * (3 - 2 * t);
}
// The layer's volume at a distance: nothing up close, all of it where the near sound (which ends at `nearRange`) is gone.
inline float Volume(int c, float nearRange, float dist)
{
	const Layer& l = LayerOf(c);
	if (dist >= l.range || dist < 0)
		return 0;
	const float left = 1 - dist / l.range;
	const float v = l.peak * Smooth(nearRange * 0.4f, nearRange, dist) * left * sqrtf(left);
	return v < MIN_VOLUME ? 0 : v;
}
inline float Delay(float dist) { return dist > 0 ? dist / SOUND_SPEED : 0; }
// Further is lower: 100 near to 86 at the layer's end; `slow` is the game's slow motion (1 none).
inline int Pitch(int c, float dist, float slow, int jitter)
{
	float u = dist / LayerOf(c).range;
	u = u < 0 ? 0 : (u > 1 ? 1 : u);
	const float p = (100 - 14 * u + jitter) * (0.25f + 0.75f * (slow < 0 ? 0 : (slow > 1 ? 1 : slow)));
	return p < 20 ? 20 : (int)p;
}

// The kinds of a vehicle gun's shot (H9VehFire, h9_vehflash_calc.h: MG, light, rocket, cannon, howitzer): its layer and where its own
// sound ends (dlls/h9_vehicle.cpp's attenuations).
inline bool OfVehicle(int kind, int& c, float& nearRange)
{
	static const struct { int c; float range; } k[5] = {{HEAVY, 1250}, {CANNON, 2080}, {HEAVY, 2500}, {CANNON, 3570}, {CANNON, 6250}};
	if (kind < 0 || kind >= 5)
		return false;
	c = k[kind].c, nearRange = k[kind].range;
	return true;
}

// Which voices play: at most VOICES at once, two for one shooter (his shots take turns, so that each keeps some of its roll); a new one
// takes the place of the quietest when all are busy and that one is quieter still. A shooter's own voices are his first choice.
const int VOICES = 14;
struct Voice
{
	int ent = 0, turn = 0;
	float volume = 0, until = -1;
};
struct Voices
{
	Voice v[VOICES];
	void Clear()
	{
		for (Voice& a : v)
			a = Voice();
	}
	// The slot's turn (0 or 1: the shooter's channel), -1 when there is no room for so quiet a sound. ent 0 (a blast) never shares.
	int Take(int ent, float volume, float now, float length)
	{
		int mine[2] = {-1, -1}, idle = -1, low = -1;
		for (int i = 0; i < VOICES; i++)
		{
			Voice& a = v[i];
			if (a.until > now + 60) // a clock that began again
				a = Voice();
			if (a.until <= now)
			{
				if (idle < 0)
					idle = i;
				continue;
			}
			if (ent > 0 && a.ent == ent)
				mine[a.turn] = i;
			else if (low < 0 || a.volume < v[low].volume)
				low = i;
		}
		int at, turn = 0;
		if (mine[0] >= 0 && mine[1] >= 0)
			turn = v[mine[0]].until <= v[mine[1]].until ? 0 : 1, at = mine[turn];
		else
		{
			turn = mine[0] >= 0 ? 1 : 0;
			at = idle;
			if (at < 0 && mine[0] + mine[1] > -2)
				turn = mine[0] >= 0 ? 0 : 1, at = mine[turn];
			if (at < 0 && low >= 0 && v[low].volume < volume)
				at = low;
		}
		if (at < 0)
			return -1;
		v[at].ent = ent, v[at].turn = turn, v[at].volume = volume, v[at].until = now + length;
		return turn;
	}
};
} // namespace h9far
