// THROUGH HAZE (CHANGE 35): what a player cannot make out a bot does not see either. The number is h9_weather.sma's cvar h9_ai_sight (units, 0
// no limit); the sums are those of src\include\h9_ai_sight.inc and msscript's guards_calc.h. No engine in here: test\test_bot_haze.cpp.
#pragma once

namespace haze
{
	constexpr float NEAR_SHARE = 0.6f;  // from this share of the sight on a bot is slower and wilder, up to twice at the limit
	constexpr float PAUSE_MOST = 0.6f;  // seconds more before the first shot at one it has just taken, at the limit

	inline bool hides(const float fSight, const float fDist)
	{
		return fSight > 0.0f && fDist > fSight;
	}

	inline float blur(const float fSight, const float fDist)
	{
		if (fSight <= 0.0f)
			return 1.0f;

		const float k = (fDist - fSight * NEAR_SHARE) / (fSight * (1.0f - NEAR_SHARE));

		return k < 0.0f ? 1.0f : k > 1.0f ? 2.0f : 1.0f + k;
	}

	inline float pause(const float fSight, const float fDist)
	{
		return (blur(fSight, fDist) - 1.0f) * PAUSE_MOST;
	}
}
