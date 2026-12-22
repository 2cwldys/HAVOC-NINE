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

	constexpr float CLOUD = 210.0f;     // the radius of a ground vehicle's smoke (reTS h9_vehicle.cpp, "h9_veh_act decoy")

	// Whether the line from one point to another passes through a cloud, or begins or ends in it.
	inline bool throughCloud(const float* pFrom, const float* pTo, const float* pCloud)
	{
		float d[3], c[3], dd = 0.0f, cd = 0.0f, off = 0.0f;

		for (int k = 0; k < 3; k++)
		{
			d[k] = pTo[k] - pFrom[k];
			c[k] = pCloud[k] - pFrom[k];
			dd += d[k] * d[k];
			cd += c[k] * d[k];
		}

		float t = dd > 0.0f ? cd / dd : 0.0f;
		t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;

		for (int k = 0; k < 3; k++)
			off += (c[k] - d[k] * t) * (c[k] - d[k] * t);

		return off <= CLOUD * CLOUD;
	}

	inline float pause(const float fSight, const float fDist)
	{
		return (blur(fSight, fDist) - 1.0f) * PAUSE_MOST;
	}
}
