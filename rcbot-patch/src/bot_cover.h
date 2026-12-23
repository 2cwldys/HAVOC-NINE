// H9 (CHANGE 51): fire that keeps an enemy's head down, and the use of low cover, on Strategy's maps. The rules alone, no engine in here:
// test\test_bot_cover.cpp.
//
// SUPPRESSING: the enemy a bot fought goes out of its sight. For some seconds it fires short bursts at the place where it LAST SAW him, while
// people of its side are about who can move up. It never knows more than that place.
// COVER: something low (sandbags, a wreck, a wall to the chest) stands between a bot and the enemy it sees. It stays there a little: up to fire, down
// to load, when it is hit, and in between; then it goes on with its order.
#ifndef BOT_COVER_H
#define BOT_COVER_H

#include <cmath>

namespace cover
{
	constexpr float LOOK_EVERY = 0.2f;
	constexpr float LONG_AGO = -1000.0f;

	// ---- suppressing ----
	constexpr float LOST_LEAST = 0.3f, LOST_MOST = 4.0f;    // so long after he was last seen
	constexpr float FIRE_LEAST = 300.0f, FIRE_MOST = 2000.0f;
	constexpr float FIRE_FOR = 2.6f, FIRE_REST = 5.0f;      // one bot, and the pause before it does it again
	constexpr float BURST = 0.55f, PAUSE = 0.35f;
	constexpr float NEAR_PLACE = 120.0f;                    // a wall that stops the rounds this near to the place is what he hides behind
	constexpr float MATES_IN = 1200.0f;
	constexpr int CLIP_LEAST = 8, ROUNDS_LEAST = 40;        // it keeps enough to fight with
	constexpr int AT_ONE = 2;                               // so many of a side fire at one place

	struct Fire
	{
		float dist = 0.0f;
		float lostFor = 0.0f;
		float sinceMine = 1000.0f;   // since it last did this
		int clip = 0, reserve = 0;
		bool reloading = false;
		int mates = 0;               // of its side, alive, on foot, near the bot or the place
		int others = 0;              // of its side who fire at that place already
		bool clear = false;          // the way of the rounds ends at the place, with nobody of its side in it
	};

	inline bool mayStart(const Fire& f)
	{
		return f.lostFor >= LOST_LEAST && f.lostFor <= LOST_MOST && f.dist >= FIRE_LEAST && f.dist <= FIRE_MOST && f.sinceMine >= FIRE_REST &&
			!f.reloading && f.clip >= CLIP_LEAST && f.clip + f.reserve >= ROUNDS_LEAST && f.others < AT_ONE;
	}

	inline bool start(const Fire& f)
	{
		return mayStart(f) && f.mates > 0 && f.clear;
	}

	inline bool goOn(const Fire& f)
	{
		return f.clear && !f.reloading && f.clip > 0 && f.lostFor <= LOST_MOST + FIRE_FOR;
	}

	// whether the trigger is held so long after the start: bursts
	inline bool burst(const float t)
	{
		return t >= 0.0f && std::fmod(t, BURST + PAUSE) < BURST;
	}

	// ---- low cover ----
	constexpr float COVER_NEAR = 110.0f;                    // what is low and this near to the bot
	constexpr float ENEMY_LEAST = 350.0f;                   // nearer he walks round it
	constexpr float UP_FOR = 2.0f, DOWN_FOR = 1.1f, DOWN_LOAD = 2.0f;
	constexpr float HOLD_FOR = 7.0f, HOLD_REST = 9.0f;      // then its order has the say again
	constexpr float UP_BLIND = 1.4f;                        // up, and nobody to be seen for so long: it is over

	enum Stance { NONE, UP, DOWN };

	struct Sees
	{
		bool low = false;            // low cover between it and the enemy
		bool enemy = false;          // in sight
		float dist = 0.0f;
		bool loading = false;
		bool hit = false;            // hurt since the last look
		bool runs = false;           // from a grenade, a blast to come
	};

	struct Hold
	{
		Stance stance = NONE;
		float since = 0.0f, until = 0.0f, ends = 0.0f, rest = 0.0f, seen = 0.0f;

		void end(const float now)
		{
			stance = NONE;
			rest = now + HOLD_REST;
		}

		Stance step(const Sees& s, const float now)
		{
			if (rest > now + HOLD_REST + 1.0f || since > now + 1.0f)
				*this = Hold();      // a new map's clock
			if (s.enemy)
				seen = now;
			if (stance == NONE)
			{
				if (!s.low || !s.enemy || s.runs || s.dist < ENEMY_LEAST || now < rest)
					return NONE;
				ends = now + HOLD_FOR;
				go(s.loading ? DOWN : UP, now, s.loading ? DOWN_LOAD : UP_FOR);
				return stance;
			}
			if (now >= ends || s.runs || (s.enemy && (s.dist < ENEMY_LEAST || (!s.low && stance == UP))))
			{
				end(now);
				return NONE;
			}
			if (stance == UP)
			{
				if (now - since >= UP_BLIND && now - seen >= UP_BLIND)
					end(now);
				else if (s.loading || s.hit)
					go(DOWN, now, s.loading ? DOWN_LOAD : DOWN_FOR);
				else if (now >= until)
					go(DOWN, now, DOWN_FOR);
			}
			else if (now >= until)
				go(UP, now, UP_FOR);
			return stance;
		}

	private:
		void go(const Stance to, const float now, const float lasts)
		{
			stance = to;
			since = now;
			until = now + lasts;
		}
	};

	// ---- the view turned for a moment, the way kept ----
	inline float turn(const float from, const float to, const float most)
	{
		float d = std::fmod(to - from, 360.0f);

		if (d > 180.0f)
			d -= 360.0f;
		if (d < -180.0f)
			d += 360.0f;
		if (d > most)
			d = most;
		if (d < -most)
			d = -most;

		return from + d;
	}

	// forward and side speeds for the view oldYaw made into those for newYaw: the bot walks the same way
	inline void keepWay(const float oldYaw, const float newYaw, float& forward, float& side)
	{
		const float d = (oldYaw - newYaw) * 3.14159265f / 180.0f, f = forward, s = side;

		forward = f * std::cos(d) + s * std::sin(d);
		side = s * std::cos(d) - f * std::sin(d);
	}

	struct State
	{
		float nextLook = 0.0f;
		int target = 0, serial = 0;
		float at[3] = {};            // where it last saw him: his middle
		float seenAt = LONG_AGO;
		float health = 0.0f;
		Hold hold;
		float fireFrom = 0.0f, fireTo = 0.0f, lastFire = LONG_AGO;
		bool heavy = false;          // a machine gun: he kneels and stays for it
		float aim[3] = {};           // this burst's point
		float pitch = 0.0f, yaw = 0.0f, viewAt = 0.0f;
		bool ownView = false;
	};
}

#endif
