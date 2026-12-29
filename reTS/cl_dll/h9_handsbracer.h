// H9: the forearm guard of a side, painted over the generated hands (h9_hands.cpp), without the engine.
//
// The generated hands take the sleeve of the player model he wears, and nearly every uniform of both sides is black: in first person the
// arms do not say which side he fights for. On a map of Strategy each side wears a guard on both forearms over that sleeve, in the
// colours of the side's own weapons: the Middle Sea Republic's a clean gunmetal plate with navy edges and a small blue light, the Insurgents' a
// green plate cut from scrap, rusted, riveted and strapped on, with an orange mark.
//
// WHERE. Every view model shares the layout of arms256.bmp (256 x 256, and v_melee's 512 x 512): both arms side by side, the hand
// above and the forearm below, the wrist near row 88. All measures are in texels of the 256 layout. The hand and the elbow keep the
// player model's own texels.
//
// Nothing is random: a texel's colour depends on its place alone.
#pragma once

#include <math.h>

namespace h9hg
{
enum Side
{
	kNoSide = 0,
	kMsr = 1,
	kInsurgent = 2
};

namespace bracer
{
struct Rgb
{
	float r, g, b;
};
inline float Clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float Smooth(float a, float b, float v)
{
	const float t = Clamp((v - a) / (b - a), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}
inline Rgb Mix(const Rgb& a, const Rgb& b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline Rgb Scale(const Rgb& a, float k) { return {a.r * k, a.g * k, a.b * k}; }
// 0..1 for a cell
inline float Hash(int x, int y, int seed)
{
	unsigned int h = (unsigned int)x * 374761393u + (unsigned int)y * 668265263u + (unsigned int)seed * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return (float)((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}
// smooth noise 0..1, one lump about every `cell` texels
inline float Noise(float x, float y, float cell, int seed)
{
	const float fx = x / cell, fy = y / cell;
	const int ix = (int)floorf(fx), iy = (int)floorf(fy);
	const float tx = Smooth(0.0f, 1.0f, fx - ix), ty = Smooth(0.0f, 1.0f, fy - iy);
	const float a = Hash(ix, iy, seed) + (Hash(ix + 1, iy, seed) - Hash(ix, iy, seed)) * tx;
	const float b = Hash(ix, iy + 1, seed) + (Hash(ix + 1, iy + 1, seed) - Hash(ix, iy + 1, seed)) * tx;
	return a + (b - a) * ty;
}

// One texel of a guard: w texels below the wrist, u across from the arm's middle, hw the arm's half width there. False: the sleeve shows.
inline bool Msr(float w, float u, float hw, float x, float y, Rgb& out)
{
	const float a = fabsf(u), m = a / hw;
	if (w < 10.0f || w > 88.0f)
		return false;
	const Rgb plate = {66, 71, 80}, navy = {22, 31, 56}, dark = {13, 15, 20}, light = {50, 116, 188}; // near the soldiers' black: a pale plate looked like another uniform's
	const float grain = 0.95f + 0.10f * Hash((int)x, (int)y, 3);
	// two straps of the sleeve's own dark show between three plates
	const bool gap = (w > 32.0f && w < 34.5f) || (w > 66.0f && w < 68.5f);
	Rgb c = Scale(plate, 1.06f - 0.30f * m * m);
	if (w < 13.0f || w > 85.0f)
		c = navy;
	else if (gap)
		c = dark;
	else if ((w > 34.5f && w < 36.0f) || (w > 68.5f && w < 70.0f) || w < 14.2f)
		c = Scale(plate, 1.28f); // the lit edge under a gap
	else if (m > 0.62f && m < 0.68f)
		c = Scale(plate, 0.42f); // the panel line along the arm
	else if (m >= 0.68f && w > 36.0f && w < 66.0f)
		c = Scale(navy, 1.25f); // the navy side panels
	if (a < 5.0f && fabsf(w - 50.5f) < 9.0f) // the light, in its slot
		c = a < 1.7f ? light : a < 3.0f ? Scale(light, 0.40f) : dark;
	out = Scale(c, grain);
	return true;
}

inline bool Insurgent(float w, float u, float hw, float x, float y, Rgb& out)
{
	const float a = fabsf(u), m = a / hw;
	const Rgb green = {96, 110, 66}, rust = {142, 74, 38}, bare = {126, 120, 108}, strap = {74, 60, 42}, dark = {24, 21, 18}, mark = {238, 136, 44};
	const float grain = 0.90f + 0.20f * Hash((int)x, (int)y, 5);
	// the straps go all the way round, above the plate
	const bool strapped = (w > 20.0f && w < 27.0f) || (w > 64.0f && w < 71.0f);
	const float ragged = 3.0f * (Noise(x, 7.0f, 6.0f, 21) - 0.5f);
	const float top = 9.0f + ragged, bottom = 82.0f - ragged * 1.6f;
	if (strapped)
	{
		const float in = w < 40.0f ? w - 20.0f : w - 64.0f;
		Rgb c = in < 1.0f || in > 6.0f ? dark : Scale(strap, 0.85f + 0.3f * ((int)(x * 0.5f) & 1));
		if (a < 5.0f) // the buckle
			c = a < 3.0f && in > 2.0f && in < 5.0f ? dark : bare;
		out = Scale(c, grain);
		return true;
	}
	if (w < top || w > bottom || m > 0.80f)
		return false;
	Rgb c = Scale(green, 1.08f - 0.30f * m * m);
	const float r = Noise(x, y, 11.0f, 31) * 0.65f + Noise(x, y, 4.0f, 32) * 0.35f;
	c = Mix(c, Scale(rust, 0.75f + 0.6f * Noise(x, y, 3.0f, 33)), Smooth(0.52f, 0.62f, r));
	if (Noise(x, y, 3.0f, 34) > 0.86f)
		c = bare; // chipped to the metal
	if (w > 35.0f && w < 57.0f) // three painted strokes
	{
		const float s = u + (w - 46.0f) * 0.45f;
		if ((fabsf(s) < 2.2f || fabsf(s - 9.0f) < 2.2f || fabsf(s + 9.0f) < 2.2f) && Noise(x, y, 3.5f, 35) > 0.22f)
			c = mark;
	}
	if (w < top + 2.0f || w > bottom - 2.0f || m > 0.75f)
		c = Scale(rust, 0.45f); // the cut edge
	for (int i = 0; i < 2; i++) // rivets
	{
		const float dy = w - (i == 0 ? 32.0f : 59.0f), dx = a - 0.58f * hw, d = dx * dx + dy * dy;
		if (d < 4.8f)
			c = d < 1.6f ? Scale(bare, 1.4f) : dark;
	}
	out = Scale(c, grain);
	return true;
}
} // namespace bracer

// Paints a side's guard into an arms picture (RGBA, the layout every view model shares). A picture of another shape is left alone.
inline void PaintBracer(unsigned char* rgba, int width, int height, int side)
{
	if ((side != kMsr && side != kInsurgent) || width != height || width < 128)
		return;
	const float s = 256.0f / width;
	for (int py = (int)(90 / s); py < height; py++)
		for (int px = 0; px < width; px++)
		{
			const float x = (px + 0.5f) * s, y = (py + 0.5f) * s;
			// the two arms' outer edges at this row, and the line between them
			const float t = bracer::Clamp((y - 96.0f) / 96.0f, 0.0f, 1.0f);
			const float mid = 135.0f, xa = 41.0f - 25.0f * t, xb = 230.0f + 23.0f * t;
			if (x < xa - 4.0f || x > xb + 4.0f)
				continue; // the thumb's piece and the margin
			const bool left = x < mid;
			const float centre = left ? (xa + mid) * 0.5f : (mid + xb) * 0.5f;
			const float half = left ? (mid - xa) * 0.5f : (xb - mid) * 0.5f;
			bracer::Rgb c;
			const bool on = side == kMsr ? bracer::Msr(y - 88.0f, x - centre, half, x, y, c) : bracer::Insurgent(y - 88.0f, x - centre, half, x, y, c);
			if (!on)
				continue;
			unsigned char* o = rgba + ((size_t)py * width + px) * 4;
			o[0] = (unsigned char)bracer::Clamp(c.r, 0.0f, 255.0f);
			o[1] = (unsigned char)bracer::Clamp(c.g, 0.0f, 255.0f);
			o[2] = (unsigned char)bracer::Clamp(c.b, 0.0f, 255.0f);
		}
}
} // namespace h9hg
