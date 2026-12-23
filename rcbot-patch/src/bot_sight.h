// WHAT A STANDING BOT SAW A MOMENT AGO (CHANGE 52): looking at a thing costs the engine one or two traces against everything between. A bot that
// has not moved sees a building that has not moved as it saw it before: the answer is kept for a few seconds. Men who may be enemies are never
// asked here. No engine in here: test\test_bot_sight.cpp.
#pragma once

#include <cstdint>

namespace sight
{
	constexpr float STILL = 8.0f;            // who has moved farther than this has moved
	constexpr unsigned KEEP = 60, SPREAD = 32; // how long an answer is good, in 1/20 s: 3 s, up to 1.6 s more so that not all are asked anew at once

	// Where a bot's eye, or a thing, is: the number changes when it moves or another takes its place. 0 is nobody's.
	struct Place
	{
		float at[3] = {};
		int serial = 0;
		std::uint16_t number = 0;

		std::uint16_t is(const float* pNow, const int iSerial)
		{
			const float x = pNow[0] - at[0], y = pNow[1] - at[1], z = pNow[2] - at[2];

			if (number == 0 || iSerial != serial || x * x + y * y + z * z > STILL * STILL)
			{
				at[0] = pNow[0];
				at[1] = pNow[1];
				at[2] = pNow[2];
				serial = iSerial;

				if (++number == 0)
					number = 1;
			}

			return number;
		}
	};

	struct Seen
	{
		std::uint16_t eye = 0, thing = 0;
		std::uint16_t when = 0;
		bool yes = false;

		bool knows(const std::uint16_t uEye, const std::uint16_t uThing, const unsigned uNow, const unsigned uWho) const
		{
			return eye != 0 && eye == uEye && thing == uThing &&
				static_cast<std::uint16_t>(uNow - when) < KEEP + uWho * 7 % SPREAD;
		}

		void keep(const std::uint16_t uEye, const std::uint16_t uThing, const unsigned uNow, const bool bYes)
		{
			eye = uEye;
			thing = uThing;
			when = static_cast<std::uint16_t>(uNow);
			yes = bYes;
		}
	};

	// Whether the straight way from one point to another comes near a box at all, by their upright boxes, as the engine sorts out before it looks.
	inline bool reaches(const float* pFrom, const float* pTo, const float* pMins, const float* pMaxs)
	{
		for (int k = 0; k < 3; k++)
		{
			const float lo = pFrom[k] < pTo[k] ? pFrom[k] : pTo[k], hi = pFrom[k] < pTo[k] ? pTo[k] : pFrom[k];

			if (lo - 2.0f > pMaxs[k] || hi + 2.0f < pMins[k])
				return false;
		}

		return true;
	}
}
