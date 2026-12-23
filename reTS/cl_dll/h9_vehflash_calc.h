// ---- H9 Strategy: the flash at a vehicle gun's muzzle, its arithmetic -------------------------------------------------------------------
// No engine, tested by tests/vehflash_test.cpp. A flash is a ball of fire, a glow round it, a tongue of flame along the barrel and one out of
// each side of the muzzle brake, all gone in a few hundredths of a second, then the smoke it drives out ahead. How large by the gun.
#pragma once

#include <math.h>

namespace h9flash
{
enum { MG = 0, LIGHT, ROCKET, CANNON, HOWITZER, KINDS }; // H9VehFire's kind (dlls/h9_vehicle.cpp FlashOf)
enum { FRAME_BALL = 0, BALLS = 3, FRAME_TONGUE = 3, TONGUES = 4, FRAME_GLOW = 7 }; // st_muzzle.spr (tools/strategy/muzzle_sprite.py)

struct Size
{
	float ball, glow;      // half sizes, units
	float jet, jetWide;    // the tongue ahead: how long, how wide to each side
	float side, sideWide;  // the brake's two (0 none)
	float life;            // seconds the fire lasts
	float light;           // the radius it lights (0 none)
	int puffs;             // of smoke
	float puff;            // how large the smoke grows (a sprite's scale)
};

inline const Size& SizeOf(int kind)
{
	static const Size s[KINDS] = {
		{9, 26, 34, 8, 0, 0, 0.05f, 0, 0, 0},                  // MG
		{26, 90, 95, 24, 42, 15, 0.10f, 240, 4, 0.9f},         // light cannon, grenade launcher
		{24, 85, 45, 18, 0, 0, 0.12f, 220, 3, 1.0f},           // rockets, the missile
		{46, 170, 190, 46, 105, 32, 0.14f, 420, 9, 1.7f},      // the tank's cannon
		{62, 230, 260, 62, 135, 40, 0.17f, 560, 13, 2.3f},     // the howitzer
	};
	return s[kind >= 0 && kind < KINDS ? kind : MG];
}

inline float Clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
// How bright and how far grown the fire is at u (0 the shot, 1 its end): at once at its brightest, out fast; the tongue shoots out in the
// first fifth.
inline float Bright(float u) { return u < 0 || u >= 1 ? 0 : (u < 0.35f ? 1.0f : 1.0f - (u - 0.35f) / 0.65f); }
inline float Grown(float u) { return 0.55f + 0.45f * sqrtf(Clamp01(u / 0.2f)); }
// The side tongues' way: out of the brake and a little back. `right` level, of length 1.
inline void SideWay(const float dir[3], const float right[3], float side, float out[3])
{
	float n = 0;
	for (int i = 0; i < 3; i++)
	{
		out[i] = right[i] * side - dir[i] * 0.32f;
		n += out[i] * out[i];
	}
	n = sqrtf(n);
	for (int i = 0; i < 3; i++)
		out[i] /= n;
}
// The level way to the right of a barrel (any level way when it points straight up).
inline void RightOf(const float dir[3], float out[3])
{
	const float n = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
	out[0] = n > 0.001f ? dir[1] / n : 1;
	out[1] = n > 0.001f ? -dir[0] / n : 0;
	out[2] = 0;
}
// A tongue's half width as a vector: across both it and the line to the eye, so that it always shows its broad side. False seen end on.
inline bool Across(const float way[3], const float toEye[3], float half, float out[3])
{
	const float c[3] = {way[1] * toEye[2] - way[2] * toEye[1], way[2] * toEye[0] - way[0] * toEye[2], way[0] * toEye[1] - way[1] * toEye[0]};
	const float n = sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]), e = sqrtf(toEye[0] * toEye[0] + toEye[1] * toEye[1] + toEye[2] * toEye[2]);
	if (e < 0.01f || n < 0.03f * e)
		return false;
	for (int i = 0; i < 3; i++)
		out[i] = c[i] / n * half;
	return true;
}
} // namespace h9flash
// ---- end H9 Strategy: the flash at a vehicle gun's muzzle, its arithmetic -----------------------------------------------------------------
