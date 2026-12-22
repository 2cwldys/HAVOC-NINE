// The guns of Strategy's ground vehicles for the bots in their seats (CHANGE 46): the tank's cannon and coaxial gun, its commander's gun, the
// guns of the APC, the truck and the buggy. No game and no HL SDK in here: rcbot-patch/test/test_bot_ground.cpp checks it against the game
// library's own tables and sums (reTS dlls/h9_vehicle_calc.h). The frames, the track of what moves and the trigger's tolerance are air::
// (bot_air.h). A gun's yaw is + to the left of ahead (the commander's: of the turret), its pitch + up.
#ifndef BOT_GROUND_H
#define BOT_GROUND_H

#include "bot_air.h"

namespace ground
{
	using air::Aim;
	using air::Hull;
	using air::Vec;

	struct Gun
	{
		int type;
		bool commander;                // the tank's commander: a gun of his own on a ring, on the turret
		bool cannon;                   // attack fires shells (and attack2 the coaxial gun)
		Vec turret, ring, pin;         // the hull's frame at rest: what the turret turns about, what this gun turns about, what it tips about
		Vec muzzle, eye;
		bool eyeTips;                  // the eye tips with the gun, not only turns with it
		float low, high;               // how far it goes down and up, which are also its byte's ends
		float cabFrom, cabArc, cabMin; // so many degrees off ahead it goes no lower than cabMin (cabArc 0: no such place)
		int yawByte;                   // controller[n] its yaw all round, [n + 1] its pitch
	};

	inline const Gun* gunOf(const int type, const bool commander)
	{
		static const Gun s_guns[] = {
			{ 1, false, true, { -20, 0, 62 }, { -20, 0, 62 }, { 28, 0, 81 }, { 225, 0, 81 }, { -3, -24, 98.5f }, false, -10, 20, 0, 0, 0, 0 },
			{ 1, true, false, { -20, 0, 62 }, { -54, 25, 100 }, { -37.5f, 25, 113 }, { 0, 25, 113.4f }, { -58.5f, 25, 123.05f }, true, -25, 60, 0, 0, 0, 2 },
			{ 2, false, false, { 12, 0, 82 }, { 12, 0, 82 }, { 18, 0, 107 }, { 70.5f, 0, 107.5f }, { -1.5f, 0, 117.5f }, true, -26, 45, 0, 0, 0, 0 },
			{ 3, false, false, { 70, 0, 118 }, { 70, 0, 118 }, { 74, 0, 134 }, { 120.5f, 0, 134.4f }, { 57, 0, 144.5f }, true, -30, 50, 55, 181, -20, 0 },
			{ 4, false, false, { -35, 0, 64 }, { -35, 0, 64 }, { -25, 0, 85 }, { 8, 0, 85.4f }, { -46.5f, 0, 95.7f }, true, -24, 50, 32, 48, -16, 0 },
		};

		for (const Gun& g : s_guns)
		{
			if (g.type == type && g.commander == commander)
				return &g;
		}

		return nullptr;
	}

	constexpr float COAX_TURN = 2.4f;          // so long after a shell the gunner lays for the coaxial gun, then for the next shell
	constexpr float SHELL_TURN = 3.2f;         // and holds attack until this: the cannon, one shell in 3 s, has fired by then
	constexpr float SHELL_STEADY = 0.16f;      // the turret has pointed there so long, not only swept past, before a shell goes
	constexpr float SHELL_SPEED = 4500.0f;     // the tank's own cannon (reTS MakeTank), on top of the tank's movement
	constexpr float SHELL_FALL = 200.0f;       // 0.25 of 800
	constexpr float SHELL_BLAST = 200.0f;      // it bursts over so much

	inline Aim aimNow(const Gun& g, const int yawByte, const int pitchByte)
	{
		return { -180.0f + yawByte * 360.0f / 255.0f, g.low + pitchByte / 255.0f * (g.high - g.low) };
	}

	// A point given at rest, where the gun has it: tipped about the pin, turned about the ring, and the commander's with the turret. The hull's frame.
	inline Vec onGun(const Gun& g, const Vec& at, const Aim& a, const float turretYaw, const bool tips = true)
	{
		Vec p = at;

		if (tips)
		{
			const float s = std::sin(a.pitch * air::RAD), c = std::cos(a.pitch * air::RAD), dx = p.x - g.pin.x, dz = p.z - g.pin.z;

			p = { g.pin.x + dx * c - dz * s, p.y, g.pin.z + dx * s + dz * c };
		}

		p = air::turn(p, g.ring, a.yaw);
		return g.commander ? air::turn(p, g.turret, turretYaw) : p;
	}

	inline Vec eyeOf(const Gun& g, const Aim& a, const float turretYaw) { return onGun(g, g.eye, a, turretYaw, g.eyeTips); }
	inline Vec pivotOf(const Gun& g, const Aim& a, const float turretYaw) { return onGun(g, g.pin, a, turretYaw); }

	inline Vec gunWay(const Gun& g, const Aim& a, const float turretYaw)
	{
		const float y = (a.yaw + (g.commander ? turretYaw : 0.0f)) * air::RAD, p = a.pitch * air::RAD;

		return { std::cos(p) * std::cos(y), std::cos(p) * std::sin(y), std::sin(p) };
	}

	// The aim that points the gun, as it stands now, at a place.
	inline Aim aimAt(const Gun& g, const Hull& h, const Vec& target, const Aim& now, const float turretYaw)
	{
		const Vec way = air::dirHull(h, target - air::toWorld(h, pivotOf(g, now, turretYaw)));

		return { air::wrap(std::atan2(way.y, way.x) / air::RAD - (g.commander ? turretYaw : 0.0f)),
			std::atan2(way.z, std::sqrt(way.x * way.x + way.y * way.y)) / air::RAD };
	}

	// Whether the gun goes so high and so low there. Outside it the game holds it at the end and the shot goes past.
	inline bool reaches(const Gun& g, const Aim& a, const float spare)
	{
		const float off = std::fabs(air::wrap(a.yaw));
		const float low = g.cabArc > 0.0f && off >= g.cabFrom && off < g.cabArc ? g.cabMin : g.low;

		return a.pitch >= low + spare && a.pitch <= g.high - spare;
	}

	// Where to point the cannon. A shell keeps the tank's movement: seen from the tank the target moves at the difference of the two.
	inline Vec leadShell(const Vec& from, const Vec& target, const Vec& moves, const Vec& own, const float late, float& flight)
	{
		const Vec rel = moves - own, off = target + rel * late - from;
		float t = air::len(off) / SHELL_SPEED;

		for (int i = 0; i < 6; i++)
			t = std::min(air::len(off + rel * t + Vec{ 0.0f, 0.0f, 0.5f * SHELL_FALL * t * t }) / SHELL_SPEED, 2.0f);

		flight = t;
		return from + off + rel * t + Vec{ 0.0f, 0.0f, 0.5f * SHELL_FALL * t * t };
	}

	// The middle of the shell's way from `from` to `to`, over the straight line between them.
	inline Vec arcTop(const Vec& from, const Vec& to, const float flight)
	{
		return (from + to) * 0.5f + Vec{ 0.0f, 0.0f, SHELL_FALL * flight * flight / 8.0f };
	}

	// Whether the cannon is laid for now: at men the coaxial gun has its turn while the cannon loads.
	inline bool shellNext(const Gun& g, const bool atMen, const float now, const float lastShell)
	{
		return g.cannon && (!atMen || lastShell <= 0.0f || now < lastShell || now - lastShell >= COAX_TURN);
	}

	// Whether a press for a shell counts as the shot from which the next is reckoned.
	inline bool shellShot(const float now, const float lastShell)
	{
		return lastShell <= 0.0f || now < lastShell || now - lastShell >= SHELL_TURN;
	}
}

#endif
