// H9 weather, the sandstorm's numbers: how many grains, sheets and drifts, how large and how thick. No engine in it (h9_weather_sand.inl draws;
// tests/weather_sand_test.cpp runs this, and measures how much of a player they hide against a blizzard's flakes).
#pragma once

#include "h9_weather_calc.h"

namespace wxsand
{

using namespace wx;

const int MAX_GRAINS = 420;
const int MAX_SHEETS = 110;
const int MAX_DRIFTS = 80;
const int MAX_DUST = 32;
const int DUST_BIRTHS = 2;          // a frame, one trace each
const float FASTER = 2.4f;          // sand goes so much faster than the air the snow is in: the message's wind ends at 320 units a second
const float MATCH_SAND = 0.45f;     // in a match there is less of it, and it is thinner
const float MATCH_THIN = 0.6f;

// None of them falls far: the wind carries them.
const Fall GRAINS = {380, 180, 220, 45, 0.8f, 5};
const Fall SHEETS = {950, 220, 420, 20, 0.5f, 0};
const Fall DRIFTS = {620, 32, 32, 0, 0, 0}; // their height is the ground's

const float SHEET_WIDE = 110, SHEET_HIGH = 46, SHEET_NEAR = 220, SHEET_ALPHA = 0.40f; // half the sides
const float DRIFT_WIDE = 64, DRIFT_HIGH = 11, DRIFT_ALPHA = 0.42f;
const float GRAIN_ALPHA = 0.55f;

// How hard it blows now, 0.7 to 1: slow gusts, the same for everybody at the same time of the game.
inline float Gust(double t) { return 0.85f + 0.15f * (float)(sin(t * 0.83) * sin(t * 0.31 + 1.0)); }

inline float Most(bool match) { return match ? MATCH_SAND : 1.0f; }
inline float Thin(bool match) { return match ? MATCH_THIN : 1.0f; }

// The sand in front of the sky, 0 to 1, at a height over the horizon in degrees: the sun is a pale place in it.
inline float Veil(float sand, float elevation) { return Smooth(0.0f, 0.8f, sand) * Lerp(0.96f, 0.84f, Smooth(0, 60, elevation)); }

// The colour of what flies, 0 to 1, under a sky of this light (0 to 255).
inline void Color(float light, float gain, float c[3])
{
	const float day = Clamp(light / 130.0f, 0.2f, 1.0f);
	for (int i = 0; i < 3; i++)
		c[i] = Clamp(TINT[TINT_SAND][i] * day * gain / 255.0f, 0.0f, 1.0f);
}

} // namespace wxsand
