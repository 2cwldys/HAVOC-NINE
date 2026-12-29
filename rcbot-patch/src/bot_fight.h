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
		float cone = 0.0f, grow = 0.0f;   // (CHANGE 63) an army gun's spread and how much of flRecoil a shot adds to it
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
		{ 54, 0.47f, 0.085f, 0.0035f, 0.0053f },   // HR-7 Halcyon
		{ 55, 0.72f, 0.100f, 0.0045f, 0.0064f },   // KV-7 Ripsaw
		{ 56, 0.34f, 0.066f, 0.0115f, 0.0041f },   // HR-3 Kestrel
		{ 57, 0.51f, 0.090f, 0.0135f, 0.0057f },   // KV-3 Jackal
		{ 58, 0.42f, 0.092f, 0.0100f, 0.0053f },   // HR-9 Monsoon
		{ 59, 0.64f, 0.120f, 0.0115f, 0.0071f },   // KV-12 Mauler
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

	// SPREAD (CHANGE 63). The army guns open up in a burst (mp.dll, CTSGun::ScaleSpread): a shot adds twice the gun's growth, a tenth a second goes.
	constexpr float SPREAD_FALLS = 0.1f, SPREAD_MOST = 0.1f;
	constexpr float SPREAD_ROOM = 16.0f;     // units: a man's width; a burst ends when its rounds go wider than that
	constexpr float SPREAD_TIMES = 1.6f;     // or, where its first round goes about as wide already, than so many times that one
	constexpr float SPREAD_REST = 0.25f;     // and its pause is that long at least

	inline float opened(const Gun& g, const int shots)
	{
		float a = 0.0f;

		for (int i = 0; i < shots; i++)
			a = std::min(std::max(a - SPREAD_FALLS * g.rate, 0.0f) + (1.0f - g.rate) * g.grow * 2.0f, SPREAD_MOST);

		return a;
	}

	// How many rounds a burst has at a distance.
	inline int rounds(const Gun& g, const float dist)
	{
		const int most = rounds(g);

		if (g.grow <= 0.0f)
			return most;

		const float room = std::max(SPREAD_ROOM, g.cone * dist * SPREAD_TIMES);
		int n = BURST_LEAST;

		while (n < most && (g.cone + opened(g, n)) * dist <= room)
			n++;

		return n;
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

			if (shots < rounds(*g, dist))
				return true;

			rest = now + pause(*g, shots);
			if (g->grow > 0.0f)
				rest = std::max(rest, now + std::max(opened(*g, shots) / SPREAD_FALLS, SPREAD_REST));
			from = clip;
			return false;
		}
	};

	// ---- walls and hulls ----
	// Bullets do a tenth to a building and to most vehicles. A bot with nobody in sight took the nearest one it could see, however far off, for its
	// enemy: it stood where it was and emptied its gun at a wall 3500 units away (three rounds in four of the infantry's, h9_st_rustwater). With a
	// gun it shoots at one only from here; a loaded rocket launcher reaches as far as it sees.
	constexpr float HULL_REACH = 1200.0f;

	inline bool worthRounds(const float dist, const bool rocket)
	{
		return rocket || dist <= HULL_REACH;
	}

	// ---- the aim (rcbot_st_aim) ----
	// A bot pulled the trigger as soon as it had an enemy, its view still on the way to him. Measured in matches on h9_st_rustwater: half of the rounds
	// left 1.5 to 11 degrees beside a man who takes up one, and beside a running player always behind him (8 degrees in the middle), because the view
	// went a share of the way every frame, a twelfth, however long the frame was.
	constexpr float SETTLE_SPARE = 3.0f;     // units beside him that still count as on him (CHANGE 63: 10 let every second round go past him)
	constexpr float SETTLE_LEAST = 0.4f, SETTLE_WIDEST = 14.0f;   // degrees
	constexpr float FRAME_WAS = 0.01f;       // the frame the share a frame was made for
	constexpr float LEAD_MOST = 0.2f;

	// How far beside its aim point, in degrees, the view may be for a shot at something this wide (half of it) this far off.
	inline float settleWithin(const float half, const float dist)
	{
		const float a = std::atan2(half + SETTLE_SPARE, std::max(dist, 1.0f)) * 57.29578f;

		return std::min(std::max(a, SETTLE_LEAST), SETTLE_WIDEST);
	}

	// The divisor the view turns by in a frame this long, for one that turns by `divisor` in a frame of a hundredth of a second.
	inline float turnDivisor(const float divisor, const float frame)
	{
		if (divisor <= 1.0f)
			return 1.0f;

		const float n = std::min(std::max(frame, FRAME_WAS), 0.25f) / FRAME_WAS;

		return 1.0f / (1.0f - std::pow(1.0f - 1.0f / divisor, n));
	}

	// How long the view is behind what it follows, which is how far ahead of a moving man it aims.
	inline float lead(const float divisor)
	{
		return std::min(std::max(divisor - 1.0f, 0.0f) * FRAME_WAS, LEAD_MOST);
	}

	// ---- deliberate fire (CHANGE 63) ----
	// Three rounds in four at soldiers behind sandbags went into the sandbags: seen by his head alone he was aimed at in the middle. And bots fired at
	// 1000 units and more while they ran, their view always behind their own steps.
	constexpr float HEAD_HALF = 5.0f;        // half as wide as what shows of a man over his cover
	constexpr float CHEST = 0.11f;           // of his height over his middle: where he is widest
	constexpr float HALT_FROM = 450.0f;      // from here on it stands to fire
	constexpr float HALT_FOR = 2.4f, HALT_REST = 1.3f, HALT_HIT = 0.6f;
	constexpr float REACH_MORE = 1.15f;      // it lets go of a man this much farther off than its gun fights
	constexpr float BUILDING_NEAR = 500.0f;  // a building it was not sent for is worth a gun's rounds only from here
	constexpr float SHORT_OF = 18.0f;        // rounds that end so much before him do not meet him

	// How much of its aiming error is left after so long with him in sight.
	inline float steadies(const float seenFor)
	{
		return std::min(std::max(1.15f - 0.4f * seenFor, 0.45f), 1.15f);
	}

	// Stands to fire, goes on for a moment, stands again; hit while it stands it goes on sooner.
	struct Halt
	{
		float from = 0.0f, until = 0.0f, rest = 0.0f;

		bool step(const bool want, const bool hit, const float now)
		{
			if (until > now + HALT_FOR + 1.0f || rest > now + HALT_FOR + HALT_REST + 1.0f)
				*this = Halt();              // a new map's clock

			if (now < until)
			{
				if (hit && until > now + HALT_HIT)
				{
					until = now + HALT_HIT;
					rest = until + HALT_REST;
				}
				if (!want)
					until = now;
				return want;
			}

			if (!want || now < rest)
				return false;

			from = now;
			until = now + HALT_FOR;
			rest = until + HALT_REST;
			return true;
		}
	};

	// ---- room between the men of a squad (rcbot_st_apart, CHANGE 65) ----
	// In a fight every one of them went for the same man and stood where he saw him first: one grenade had them all.
	constexpr float APART = 120.0f;          // nearer to one of his squad than this he steps away, his gun on his enemy
	constexpr float APART_TO = 160.0f;       // until there is so much between them
	constexpr float APART_STEP = 48.0f;      // free ground he needs that way

	struct Apart
	{
		float next = 0.0f, yaw = 0.0f;
		bool goes = false;

		// The way straight from the nearest of them (mates: x and y of each); false when there is room enough.
		bool step(const float (*mates)[2], const int n, const float x, const float y, const int slot)
		{
			float best = goes ? APART_TO : APART;
			bool found = false;

			for (int i = 0; i < n; i++)
			{
				const float dx = x - mates[i][0], dy = y - mates[i][1], d = std::sqrt(dx * dx + dy * dy);

				if (d >= best)
					continue;

				best = d;
				found = true;
				yaw = d < 1.0f ? static_cast<float>(slot * 47 % 360) : std::atan2(dy, dx) * 57.29578f;
			}

			goes = found;
			return found;
		}
	};

	// ---- how far a gun fights ----
	// On Strategy's wide maps a bot saw a man 4000 units off, stopped and fired at him with whatever it held. From farther than this it goes on with its
	// order and takes him for a target when it is nearer; a sniper's rifle reaches as far as the bot sees.
	constexpr float REACH_SHOTGUN = 1100.0f, REACH_SMALL = 1700.0f, REACH_RIFLE = 2600.0f, REACH_SNIPER = 8192.0f;

	inline float reachOf(const int type)
	{
		switch (type)   // the game's ids (reTS, ts_weapon_info.h)
		{
		case 18: case 60: case 61:                                   // Barrett, Meridian, Vulture
			return REACH_SNIPER;
		case 4: case 11: case 20: case 26: case 33: case 63:         // the shotguns, the Breaker
			return REACH_SHOTGUN;
		case 5: case 13: case 15: case 27: case 32: case 40: case 42:   // rifles and machine guns
		case 54: case 55: case 58: case 59:                          // Halcyon, Ripsaw, Monsoon, Mauler
			return REACH_RIFLE;
		default:                                                     // sidearms, submachine guns, anything else in the hand
			return REACH_SMALL;
		}
	}

	// Whether a man it already fights is too far off for the gun in its hand: a little past the reach, so that it does not take him and let go in turn.
	// The reach is asked where a bot looks for an enemy; one it saw kill somebody became its enemy at any distance (CHANGE 65).
	inline bool beyondReach(const int type, const float dist)
	{
		return dist > reachOf(type) * 1.15f;
	}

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
		Halt halt;                            // CHANGE 63
		float halted = 0.0f;                  // its health when it last looked whether to stand
		Apart apart;
	};
}
#endif
