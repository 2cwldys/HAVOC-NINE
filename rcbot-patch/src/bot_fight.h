// H9 (CHANGE 56): two rules after RCBot v1.51b14 by [APG]RoboCop (https://github.com/APGRoboCop/rcbotold), written anew for H9's guns and for up
// to 128 players. The rules alone, no engine in here: test\test_bot_fight.cpp.
//
// BURSTS: far off an automatic is fired in short bursts and let settle in between. A bot's gun kicks its view up (ts_gun.cpp, VKickback) and the
// next rounds go over the target.
// GRENADES: a bot near the place where a live frag will go off gets away from there, behind something if it can.
#ifndef BOT_FIGHT_H
#define BOT_FIGHT_H

#include <algorithm>
#include <cmath>

namespace fight
{
	// ---- bursts ----
	constexpr float BURST_FROM = 768.0f;     // nearer the trigger is held as ever
	constexpr float BURST_KICK = 6.0f;       // degrees a burst may add up to
	constexpr float SETTLE_TO = 2.0f;        // and what is left of them when the next begins
	constexpr float PAUSE_LEAST = 0.15f;
	constexpr int BURST_LEAST = 2, BURST_MOST = 12;

	struct Gun
	{
		int type;
		float kick;   // degrees a shot throws the view up: 0.85 of flViewKick, both barrels of an akimbo
		float rate;   // seconds between two shots
	};

	// The automatics that kick enough for it, by the game's ids (reTS, ts_weapon_info.cpp: Sparta(), flFireRate). Not here: the Skorpion and the smart
	// SMG, which hit more with the trigger held; the M16, which has no full automatic; the USAS-12, a shotgun.
	constexpr Gun GUNS[] = {
		{ 3, 1.49f, 0.06f },     // Mini-Uzi
		{ 5, 3.19f, 0.07f },     // M4A1
		{ 6, 1.06f, 0.074f },    // MP5SD
		{ 7, 1.91f, 0.066f },    // MP5K
		{ 13, 4.68f, 0.08f },    // AK47
		{ 15, 1.70f, 0.092f },   // Steyr AUG
		{ 16, 2.98f, 0.06f },    // Akimbo Mini-Uzi
		{ 19, 0.85f, 0.063f },   // MP7-PDW
		{ 23, 2.55f, 0.092f },   // UMP
		{ 32, 1.28f, 0.109f },   // M60E3
		{ 37, 0.85f, 0.07f },    // Akimbo Skorpions
		{ 39, 1.70f, 0.067f },   // PPSh-41
		{ 40, 1.91f, 0.075f },   // laser rifle
		{ 42, 1.28f, 0.109f },   // MG42
	};

	inline const Gun* gunOf(const int type)
	{
		for (const Gun& g : GUNS)
		{
			if (g.type == type)
				return &g;
		}

		return nullptr;
	}

	inline int rounds(const Gun& g)
	{
		return std::min(std::max(static_cast<int>(BURST_KICK / g.kick), BURST_LEAST), BURST_MOST);
	}

	// How long the kick of so many rounds takes to settle: it falls by 10 degrees a second and half of itself (pm_shared, PM_DropPunchAngle).
	inline float pause(const Gun& g, const int shots)
	{
		float up = 0.0f;

		for (int i = 0; i < shots; i++)
			up = std::max(up - (10.0f + up * 0.5f) * g.rate, 0.0f) + g.kick;

		return up <= SETTLE_TO ? PAUSE_LEAST : std::max(2.0f * std::log((10.0f + up * 0.5f) / (10.0f + SETTLE_TO * 0.5f)), PAUSE_LEAST);
	}

	struct Burst
	{
		int type = 0;
		int from = 0;          // rounds in the clip when it began
		float last = -1000.0f; // when it was last asked
		float rest = 0.0f;     // the trigger is let go until then

		// Whether the trigger may be held now. clip: the rounds the game says are in the gun.
		bool hold(const int gun, const int clip, const float dist, const float now)
		{
			const Gun* g = dist > BURST_FROM ? gunOf(gun) : nullptr;

			if (g == nullptr)
			{
				type = 0;
				return true;
			}

			// another gun, a new clip, a while without a shot, or a new map's clock: a burst begins
			if (gun != type || clip > from || now - last > 0.5f || now < last)
			{
				type = gun;
				from = clip;
				rest = 0.0f;
			}

			last = now;

			if (now < rest)
				return false;

			const int shots = from - clip;

			if (shots < rounds(*g))
				return true;

			rest = now + pause(*g, shots);
			from = clip;
			return false;
		}
	};

	// ---- grenades ----
	constexpr float LOOK_EVERY = 0.2f;        // one bot's look, and the one list all bots share
	constexpr int GRENADES_MOST = 16;
	constexpr float DANGER = 500.0f;          // 110 damage out to 300 and less from there: about 80 at this distance (ts_grenades.cpp, TSExplosion)
	constexpr float LATE = 0.25f;             // too late to get anywhere
	constexpr float RUN = 260.0f;             // so far ahead a way is looked at
	constexpr float WAYS[] = { 0.0f, 40.0f, -40.0f, 80.0f, -80.0f };   // degrees from straight away

	struct Grenade
	{
		int index = 0, serial = 0;
		float born = 0.0f;                    // first seen by the list
		float at[3] = {};                     // where it will go off
		int side = 0;                         // of whoever threw it, 0 none
		int owner = 0;
	};

	// Whether a bot at dist from the place gets away. open: nothing stands between it and the blast.
	inline bool flee(const float dist, const float left, const bool open)
	{
		return open && dist < DANGER && left > LATE;
	}

	// How good one way is: a free one of some length, with ground under its end; behind something is worth more than far.
	inline float worth(const float freeFor, const float distAfter, const bool ground, const bool hidden)
	{
		if (!ground || freeFor < 48.0f)
			return -1.0f;

		return distAfter + (hidden ? 1000.0f : 0.0f);
	}

	// ---- turning to a shot ----
	constexpr float TURN_FOR = 0.5f;

	struct State
	{
		Burst burst;
		float nextLook = 0.0f;
		float runTo = 0.0f;                   // it runs until then
		float yaw = 0.0f;                     // that way
		float turnTo = 0.0f;                  // it looks where it was hit from until then
		float from[3] = {};
		float health = 0.0f;
	};
}
#endif
