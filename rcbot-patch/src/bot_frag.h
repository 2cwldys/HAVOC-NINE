// THE FRAG GRENADE (rcbot-patch CHANGE 39): when a bot on a Strategy map throws the M61 of its kit, and how high it aims. No engine in here:
// test\test_bot_frag.cpp. The throw is the game's own quick throw (reTS h9_quickthrow.cpp, "ms_ability grenade", a player's key J), so the arc is
// the one of ts_gun.cpp's TSGrenadeThrowAim: the look's pitch is raised by 10 degrees and stretched, the force grows as the look goes up, to 750,
// and the thrower's own speed comes on top. The grenade falls at three quarters of sv_gravity, hops on from where it lands and goes off 3 seconds
// after it left the hand, so the bot works out the whole way (flight) and takes the throw that goes off nearest to the place (best).
//
// Its blast is wide: 110 damage out to 300 units and less from there to nothing at 1024, wherever a line from it reaches, the thrower too. So the
// bot throws only where a wall stands between it and the place, or from BARE_LEAST on, and then runs from the place while the fuse burns.
#pragma once

#include <algorithm>
#include <cmath>

namespace frag
{
	constexpr int WPN = 24;               // TS's M61
	constexpr float FORCE_MOST = 750.0f;
	constexpr float FALL = 0.75f;         // the grenade's share of sv_gravity
	constexpr float FUSE = 3.0f;
	constexpr float NEAR_MOST = 300.0f;   // from the bot across the floor
	constexpr float FAR_MOST = 900.0f;
	constexpr float BARE_LEAST = 550.0f;  // the least with nothing between the bot and the blast
	constexpr float FRIENDS = 350.0f;     // nobody of its side nearer to the place than this
	constexpr float FRIENDS_FF = 800.0f;  // nor than this where the game lets the blast hurt them
	constexpr float GROUP_IN = 250.0f;    // who stands this near to the target counts as a group with him
	constexpr float MISS_MOST = 120.0f;   // a throw that goes off further from the place than this is not thrown
	constexpr float MOVES_MOST = 150.0f;  // units a second: who runs is elsewhere when it goes off, 3 seconds later
	constexpr float LONG_AGO = -1.0e9f;

	constexpr float RAD = 3.14159265f / 180.0f;

	// The elevation (degrees, up positive) a grenade leaves at when the look's pitch is this (a player's v_angle: up is negative).
	inline float elevation(const float fPitch)
	{
		return -(fPitch * (fPitch < 0.0f ? 10.0f / 9.0f : 8.0f / 9.0f) - 10.0f);
	}

	inline float force(const float fPitch)
	{
		return std::min((90.0f + elevation(fPitch)) * 7.0f, FORCE_MOST);
	}

	struct Vec
	{
		float x = 0.0f, y = 0.0f, z = 0.0f;

		Vec operator+(const Vec& o) const { return { x + o.x, y + o.y, z + o.z }; }
		Vec operator-(const Vec& o) const { return { x - o.x, y - o.y, z - o.z }; }
		Vec operator*(const float f) const { return { x * f, y * f, z * f }; }
		float dot(const Vec& o) const { return x * o.x + y * o.y + z * o.z; }
		float length() const { return std::sqrt(dot(*this)); }
	};

	// What a line through the world meets: how much of it is free, where it ends, and which way the thing it meets faces.
	struct Hit
	{
		float free = 1.0f;
		bool solid = false;   // it begins inside something
		Vec end;
		Vec normal;
	};

	// The speed it leaves the hand with: the look's throw, and the thrower's own speed on top (h9_quickthrow.cpp, Launch).
	inline Vec leaves(const float fPitch, const float fYaw, const Vec& vRun)
	{
		const float e = elevation(fPitch) * RAD, y = fYaw * RAD, v = force(fPitch);

		return Vec{ std::cos(e) * std::cos(y) * v, std::cos(e) * std::sin(y) * v, std::sin(e) * v } + vRun;
	}

	// Which way to look so that it flies along fYaw although the thrower runs. False: he runs across faster than the throw can make up for.
	inline bool lead(const float fPitch, const float fYaw, const Vec& vRun, float& fLook)
	{
		const float y = fYaw * RAD, fAcross = vRun.y * std::cos(y) - vRun.x * std::sin(y);
		const float fFlat = force(fPitch) * std::cos(elevation(fPitch) * RAD);

		if (std::fabs(fAcross) > fFlat * 0.9f)
			return false;

		fLook = fYaw - std::asin(fAcross / fFlat) / RAD;
		return true;
	}

	// The whole way to where it goes off, as the engine moves it (sv_phys.c, SV_Physics_Toss) and TS brakes it (ts_grenades.cpp, BounceTouch):
	// a floor or wall takes 1.2 times the speed against it and none of the speed along it, so it hops on; once it lies, each frame takes a
	// fifth. trace(from, to) says what a line meets; fFrame is one frame of the server. fRest: when it came to rest, FUSE if never.
	template<typename Trace>
	Vec flight(const Vec& vFrom, const Vec& vSpeed, const float fGravity, const float fFrame, float& fRest, Trace trace, const float fFuse = FUSE)
	{
		constexpr float STEP = 0.06f;
		const float g = fGravity * FALL;
		Vec at = vFrom, v = vSpeed;
		bool bLies = false;
		int nHits = 0;

		fRest = fFuse;

		for (float t = 0.0f; t < fFuse;)
		{
			const float dt = std::min(bLies ? fFrame : STEP, fFuse - t);
			Vec move = v * dt;

			if (!bLies)
				move.z -= 0.5f * g * dt * dt;
			else
				move.z -= 2.0f;   // is the floor still there?

			const Hit hit = trace(at, at + move);

			if (hit.solid)
			{
				fRest = t;
				return at;
			}

			at = hit.end;

			if (hit.free >= 1.0f)
			{
				if (!bLies)
					v.z -= g * dt;

				bLies = false;
				t += dt;
				continue;
			}

			at = at + hit.normal * 0.1f;

			if (bLies)
			{
				t += dt;

				if (hit.normal.z > 0.7f)
				{
					// along the floor for the rest of the frame
					v = v * 0.8f;
					v.z = 0.0f;

					const Hit on = trace(at, at + v * dt);

					at = on.end;

					if (on.free < 1.0f)
					{
						at = at + on.normal * 0.1f;
						v = v - on.normal * (v.dot(on.normal) * 1.2f);
					}
				}
				else
					v = v - hit.normal * (v.dot(hit.normal) * 1.2f);

				if (v.length() < 32.0f)
				{
					fRest = t;
					return at;
				}

				continue;
			}

			t += dt * std::max(hit.free, 0.05f);
			v.z -= g * dt * hit.free;
			v = v - hit.normal * (v.dot(hit.normal) * 1.2f);

			if (hit.normal.z > 0.7f && v.z < fGravity * fFrame)
			{
				v.z = 0.0f;
				bLies = true;
			}

			if (++nHits > 40)
				break;
		}

		return at;
	}

	struct Throw
	{
		float pitch = 0.0f, yaw = 0.0f;
		float rest = 0.0f;   // when it comes to rest
		float off = 1.0e9f;  // how far from the place it goes off
		Vec burst;
	};

	// The throw that goes off nearest to the place: every fourth degree of the look first, then degree by degree about the best. good(burst) says
	// whether it may go off there. False: none within MISS_MOST of it.
	template<typename Trace, typename Good>
	bool best(const Vec& vFrom, const Vec& vPlace, const Vec& vRun, const float fGravity, const float fFrame, Throw& out, Trace trace, Good good)
	{
		constexpr float LOW = 50.0f, TOP = -62.0f;   // up to 79 degrees of elevation
		const float fYaw = std::atan2(vPlace.y - vFrom.y, vPlace.x - vFrom.x) / RAD;

		const auto look = [&](const float fPitch)
		{
			Throw t;

			t.pitch = fPitch;

			if (!lead(fPitch, fYaw, vRun, t.yaw))
				return;

			t.burst = flight(vFrom, leaves(fPitch, t.yaw, vRun), fGravity, fFrame, t.rest, trace);
			t.off = (t.burst - vPlace).length();

			if (t.off < out.off && t.off <= MISS_MOST && good(t.burst))
				out = t;
		};

		out = Throw();

		for (float p = LOW; p >= TOP; p -= 4.0f)
			look(p);

		if (out.off > MISS_MOST)
			return false;

		const float fAbout = out.pitch;

		for (float p = fAbout - 3.0f; p <= fAbout + 3.0f; p += 1.0f)
		{
			if (p != fAbout && p <= LOW && p >= TOP)
				look(p);
		}

		return true;
	}

	// The blast's damage at a distance (ts_grenades.cpp: 110, full to 300, nothing past 1024).
	inline float damage(const float fDist)
	{
		return fDist <= 300.0f ? 110.0f : std::max(0.0f, 110.0f - (fDist - 300.0f) * 110.0f / 724.0f);
	}

	struct Look
	{
		bool own = false;            // it carries one
		float dist = 0.0f;           // to the place across the floor
		bool seen = false;           // the enemy is in sight now
		float seenFor = 0.0f;        // for how long
		float lostFor = 0.0f;        // or since when he is not
		int group = 1;               // enemies within GROUP_IN of him that the bot sees, he included
		float speed = 0.0f;          // how fast he moves, while he is in sight
		bool friends = false;        // somebody of its side is too near to the place
		bool screened = false;       // a wall between the place and the bot
		float sinceMine = 1.0e9f;    // seconds since the bot's last throw
		float sinceSide = 1.0e9f;    // since anybody of its side threw at about this place
	};

	enum Why { NO_NONE = 0, NO_DIST, NO_FRIENDS, NO_BARE, NO_AGAIN, NO_ALONE, NO_LOST, NO_MOVES, YES_GROUP, YES_COVER };

	inline bool yes(const Why why)
	{
		return why >= YES_GROUP;
	}

	// Men in a group, or one who has just gone behind something: a single man in the open is the gun's work.
	inline Why decide(const Look& l)
	{
		if (!l.own)
			return NO_NONE;

		if (l.dist < NEAR_MOST || l.dist > FAR_MOST)
			return NO_DIST;

		if (l.friends)
			return NO_FRIENDS;

		if (!l.screened && l.dist < BARE_LEAST)
			return NO_BARE;

		if (l.sinceMine < 6.0f || l.sinceSide < 4.0f)
			return NO_AGAIN;

		if (l.seen)
			return l.group < 2 || l.seenFor < 0.5f ? NO_ALONE : l.speed > MOVES_MOST ? NO_MOVES : YES_GROUP;

		return l.lostFor >= 0.7f && l.lostFor <= 4.0f ? YES_COVER : NO_LOST;
	}

	inline const char* name(const Why why)
	{
		constexpr const char* NAMES[] = { "none", "distance", "friends near", "no cover", "again", "one man", "not seen long enough", "on the run", "a group", "behind cover" };

		return NAMES[why];
	}

	// What a bot remembers of whom it fought, for the throw (reset at each spawn).
	struct State
	{
		float nextLook = 0.0f;
		float lastThrow = LONG_AGO;
		float seenSince = LONG_AGO;   // the target in sight since, LONG_AGO not in sight
		float seenAt = LONG_AGO;      // and last seen
		float at[3] = { 0, 0, 0 };    // where: his middle
		float speed = 0.0f;           // how fast he went over the last looks
		int target = 0;               // his edict index
		int serial = 0;
		float watchTo = 0.0f;         // the grenade in flight is followed for the log until then
		int grenade = 0;
		float aimedAt[3] = { 0, 0, 0 };
		float last[3] = { 0, 0, 0 };  // where it was at the last look

		void fixClocks(const float now)
		{
			if (nextLook > now + 1.0f || lastThrow > now || seenAt > now || seenSince > now || watchTo > now + FUSE + 2.0f)
				*this = State();
		}
	};
}
