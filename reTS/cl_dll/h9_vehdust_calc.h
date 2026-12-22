// ---- H9 Strategy: the dust behind a driving vehicle, the arithmetic (no engine; tests/vehdust_test.cpp) ------------------------------------
// What the ground is (its texture's name and the game's own material letter, and what the weather has laid on it), what colour its dust has
// (the texture's own mean colour), how much of it a vehicle lifts by its speed, its weight and its pivoting, and how one puff grows, drifts
// and goes. docs\STRATEGY.txt 8.12.
#pragma once

#include <cctype>
#include <cmath>
#include <cstring>

namespace h9dust
{
struct Rgb
{
	float r = 0, g = 0, b = 0; // 0 to 255
};

inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

enum
{
	HARD = 0, // concrete, metal, brick: nothing
	DIRT,     // earth, gravel, ash: some
	SAND,
	SNOW,
	WET,    // wet ground: a low spray, no dust
	PUDDLE, // the same with a splash
};

// A texture's name and its letter in sound\materials.txt (PM_FindTextureType: 'D' dirt, 'C' concrete and what is not listed).
inline int GroundOf(const char* texture, char material)
{
	char n[32];
	int k = 0;
	for (const char* p = texture ? texture : ""; *p && k < 31; p++)
		n[k++] = (char)tolower((unsigned char)*p);
	n[k] = 0;
	const auto has = [&](const char* w) { return strstr(n, w) != nullptr; };
	if (has("snow") || has("_ice"))
		return SNOW;
	if (has("water") || (has("oil") && !has("dust")) || has("toxic") || has("slud") || n[0] == '!')
		return HARD;
	if (has("sand") || has("dust") || has("desert") || has("dune"))
		return SAND;
	static const char* const soft[] = {"dirt", "grav", "ash", "cinder", "silt", "tailing", "grass", "mud", "soil", "earth", "bed", "ballast", "scorch", "rock"};
	for (const char* w : soft)
		if (has(w))
			return DIRT;
	return material == 'D' ? DIRT : HARD;
}

// What lies on it counts before what it is: snow, blown sand, a puddle, rain.
inline int GroundWith(int ground, bool snowLies, bool sandLies, bool puddle, bool wet)
{
	if (snowLies)
		return SNOW;
	if (puddle)
		return PUDDLE;
	if (sandLies)
		return SAND;
	return wet && ground != SNOW ? WET : ground;
}

// The colour of a texture's dust: its own mean colour, lighter and a little greyer, since what flies is the fine part of it.
inline Rgb DustColour(int ground, const Rgb* mean)
{
	if (ground == SNOW)
		return {238, 242, 250};
	Rgb c = ground == SAND ? Rgb{206, 180, 138} : Rgb{168, 154, 134};
	if (mean)
	{
		const float l = 0.3f * mean->r + 0.59f * mean->g + 0.11f * mean->b;
		if (l > 4)
		{
			const float up = (ground == SAND ? 176.0f : 152.0f) / l;
			c.r = Clamp(mean->r * up * 0.8f + (l * up) * 0.2f, 0, 235);
			c.g = Clamp(mean->g * up * 0.8f + (l * up) * 0.2f, 0, 235);
			c.b = Clamp(mean->b * up * 0.8f + (l * up) * 0.2f, 0, 235);
		}
	}
	return c;
}

// How the light where it stands dims a puff: a sprite drawn blended is not lit by the engine. light: LightAtPoint's, 0 to 255.
inline float Lit(float light) { return Clamp(0.24f + light / 140.0f, 0.24f, 1.0f); }

const float SPEED_FROM = 60.0f, SPEED_FULL = 620.0f; // units a second
const float PIVOT_FROM = 18.0f;                      // degrees a second, a tracked vehicle turning on its place

// 0 (nothing) to 1.
inline float Lift(float speed, float turn, bool tracked)
{
	speed = fabsf(speed);
	turn = fabsf(turn);
	float k = 0;
	if (speed > SPEED_FROM)
		k = 0.25f + 0.75f * Clamp((speed - SPEED_FROM) / (SPEED_FULL - SPEED_FROM), 0, 1);
	if (tracked && turn > PIVOT_FROM)
	{
		const float p = 0.18f + 0.16f * Clamp(turn / 60.0f, 0, 1);
		k = k > p ? k : p;
	}
	return k;
}

struct Puff
{
	float gap = 0; // seconds to the next at this wheel
	float scale = 0, alpha = 0, life = 0, rise = 0; // alpha: how much of the ground its middle hides at most
};
const float SPRITE_FULL = 0.5f; // st_smoke.spr's own opacity in its middle: 132 of 255

// One puff at one rear wheel. mass: tons (a buggy 3, a tank 40). level: cl_h9_veh_dust. dist: units from the eye. own: the vehicle he sits in.
inline bool PuffOf(int ground, float lift, float mass, int level, float dist, bool own, Puff& p)
{
	if (level <= 0 || lift <= 0 || ground == HARD || ground == WET || ground == PUDDLE || dist > 4200.0f)
		return false;
	const float w = sqrtf(Clamp(mass / 40.0f, 0.05f, 1.2f));
	const float kind = ground == SNOW ? 1.1f : (ground == SAND ? 1.0f : 0.75f);
	const float farness = Clamp((dist - 1200.0f) / 3000.0f, 0, 1);
	p.scale = (0.55f + 1.25f * w) * (0.65f + 0.35f * lift);
	p.alpha = (0.24f + 0.18f * w) * (0.45f + 0.55f * lift) * kind * (own ? 0.6f : 1.0f);
	p.life = (0.9f + 1.0f * w) * (0.7f + 0.3f * lift) * (ground == SNOW ? 1.25f : 1.0f) * (1.0f - 0.5f * farness);
	p.rise = (ground == SNOW ? 16.0f : 24.0f) * (0.6f + 0.6f * lift);
	p.gap = (0.17f - 0.08f * lift) * (1.0f + 2.0f * farness);
	if (level == 1)
		p.alpha *= 0.7f, p.gap *= 2.0f;
	return true;
}

const int LIVE_MAX = 220; // puffs of all vehicles together

// Fewer as the room for them goes: the gap's factor, 0 none at all.
inline float Room(int live) { return live >= LIVE_MAX ? 0.0f : (live < LIVE_MAX / 2 ? 1.0f : 1.0f + 3.0f * (live - LIVE_MAX / 2) / (LIVE_MAX / 2.0f)); }

// A puff at u of its life (0 to 1): its size and its opacity, as shares.
inline float Grown(float u) { return 0.4f + 0.9f * sqrtf(Clamp(u, 0, 1)); }
inline float Seen(float u)
{
	u = Clamp(u, 0, 1);
	return u < 0.12f ? u / 0.12f : (1.0f - u) / 0.88f;
}
// Near the eye it goes, so that none ever fills the screen.
inline float NearEye(float dist, float size) { return Clamp((dist - size - 40.0f) / 120.0f, 0, 1); }

// The mean colour of every texture a map (a version 30 bsp, or the same with bsp2's lumps) carries itself, by name: f(name, colour). A name
// without its picture (it is in a wad) is left out.
template <class F>
void MeanColours(const unsigned char* d, size_t len, F f)
{
	const auto u32 = [&](size_t at) -> unsigned { return at + 4 <= len ? d[at] | d[at + 1] << 8 | d[at + 2] << 16 | (unsigned)d[at + 3] << 24 : 0u; };
	const size_t LUMP = 4 + 2 * 8;
	const size_t base = u32(LUMP), size = u32(LUMP + 4);
	if (len < 124 || base + 4 > len || size > len - base)
		return;
	const unsigned n = u32(base);
	if (n > 4096)
		return;
	for (unsigned i = 0; i < n; i++)
	{
		const unsigned off = u32(base + 4 + i * 4);
		if (off == 0xffffffffu || (size_t)off + 40 > size)
			continue;
		const size_t t = base + off;
		char name[17];
		memcpy(name, d + t, 16);
		name[16] = 0;
		const unsigned w = u32(t + 16), h = u32(t + 20), m3 = u32(t + 36), m0 = u32(t + 24);
		if (!m0 || !m3 || w < 8 || h < 8 || w > 4096 || h > 4096)
			continue;
		const size_t pix = t + m3, count = (size_t)(w / 8) * (h / 8), pal = pix + count + 2;
		if (pal + 768 > len)
			continue;
		double r = 0, g = 0, b = 0;
		for (size_t k = 0; k < count; k++)
		{
			const unsigned char* c = d + pal + d[pix + k] * 3;
			r += c[0], g += c[1], b += c[2];
		}
		const Rgb mean = {(float)(r / count), (float)(g / count), (float)(b / count)};
		f(name, mean);
	}
}
} // namespace h9dust
// ---- end H9 Strategy: the dust behind a driving vehicle -------------------------------------------------------------------------------------
