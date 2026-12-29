// H9 Strategy: how large the muzzle flash of an army gun is for the man who fires it (client.dll ev_ts.cpp; docs/STRATEGY.txt 10.2e). Plain
// functions, tested by cl_dll/tests/gunflash_test.cpp.
//
// The guns' muzzles are at different distances from the eye, so one scale for all gave flashes from a third to four fifths of the screen's
// height, over the crosshair and the man fired at. The size is asked for on the SCREEN instead, and the sprite's scale worked out from it.
#pragma once

#include <math.h>

namespace h9flash
{
const float kRifle = 0.20f, kBig = 0.28f; // the flash's width as a share of the screen's height: the rifles and the pistol, the big guns
const float kAimed = 0.8f;                // aimed: a little narrower (much more and the gun hides it: the muzzle is behind it)
const float kAimedLight = 0.5f;           // and half as bright
const float kGap = 0.012f;                // what is left free between the flash and the crosshair's middle
const float kLeast = 0.09f;               // and never narrower than this
const float kVary = 0.12f;                // each shot's flash this much wider or narrower
const float kSprite = 64.0f, kLit = 0.62f; // gun_muzzle2.spr: its side in units at scale 1, and how much of it is bright enough to see

// The tangent of half the view's height, from the field of view the game speaks of (its width on a 4:3 screen; a wider one only sees more).
inline float TanHalf(float fov) { return tanf(fov * 0.00872664626f) * 0.75f; }

// The width asked for. `off`: how far the muzzle is from the crosshair, as a share of the screen's height. `aimed` 0..1, `vary` -1..1.
inline float Width(bool big, float off, float aimed, float vary)
{
	const float full = (big ? kBig : kRifle) * (1 + kVary * vary) * (1 + (kAimed - 1) * aimed);
	return fmaxf(fminf(full, 2 * (off - kGap)), kLeast);
}

// The sprite's scale for a width at `ahead` units before the eye.
inline float Scale(float width, float ahead, float tanHalf) { return width * 2 * ahead * tanHalf / (kSprite * kLit); }

inline float Light(float aimed) { return 1 + (kAimedLight - 1) * aimed; }
}
