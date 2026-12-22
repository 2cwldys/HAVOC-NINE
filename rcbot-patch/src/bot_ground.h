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
		bool cannon;                   // attack fires shells (and attack2 the coaxial gun), unless its design has others (Fit)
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

	constexpr float LOAD_EARLY = 0.6f;         // so long before the next shell is loaded the gunner lays for it again
	constexpr float LOAD_LATE = 0.2f;          // and holds the button until this much after: it has fired by then
	constexpr float LOAD_SHORT = 2.0f;         // a gun that loads faster is not left for the other in between
	constexpr float SHELL_STEADY = 0.16f;      // the turret has pointed there so long, not only swept past, before a shell goes
	constexpr float SHELL_SPEED = 4500.0f;     // the tank's own cannon (reTS MakeTank), on top of the tank's movement
	constexpr float SHELL_FALL = 200.0f;       // 0.25 of 800
	constexpr float SHELL_BLAST = 200.0f;      // it bursts over so much
	constexpr float SHELL_LIFE = 6.0f;         // no shell is aimed to land later (the game's burst by themselves after 8)

	// ---- what a vehicle has in its slots (CHANGE 47) ----
	// A design puts other guns where the type's own were, and each flies its own way (reTS DesignWeapon). The vehicle publishes them in pev weapons,
	// 4 bits a slot (reTS MountsPacked): 0 all, the type's own guns; else 1 an empty slot, WP_* + 1, 15 the type's own gun in this slot.
	enum : int { WP_NONE = 0, WP_MG = 1, WP_HMG, WP_GL, WP_LCANNON, WP_CANNON, WP_MISSILE, WP_ROCKETS, WP_ARTY };

	struct Shot
	{
		int wp = WP_NONE;
		float speed = 0.0f;            // of what it fires, on top of the vehicle's movement; 0: a round, there at once
		float fall = 0.0f;             // units a second squared
		float blast = 0.0f;
		float every = 0.1f;            // seconds between two
		bool guided = false;           // flies to where the turret's gun points until it lands
		int index = 0;                 // its ammunition: pev vuser1 x, y, z, vuser2 x
		Vec muzzle;

		bool shell() const { return speed > 0.0f; }
	};

	// tankLoads: h9_veh_tank_reload, the seconds a tank's big gun takes for the next shell
	inline Shot shotOf(const int wp, const float tankLoads)
	{
		Shot s;

		s.wp = wp;
		switch (wp)
		{
		case WP_GL: s.speed = 1600.0f; s.fall = 720.0f; s.blast = 250.0f; s.every = 1.0f; break;
		case WP_LCANNON: s.speed = SHELL_SPEED; s.fall = SHELL_FALL; s.blast = 120.0f; s.every = 2.0f; break;
		case WP_CANNON: s.speed = SHELL_SPEED; s.fall = SHELL_FALL; s.blast = SHELL_BLAST; s.every = tankLoads; break;
		case WP_MISSILE: s.speed = 1700.0f; s.blast = 160.0f; s.every = 5.0f; s.guided = true; break;
		case WP_ROCKETS: s.speed = 2400.0f * 1.135f; s.fall = 64.0f; s.blast = 200.0f; s.every = 6.0f; break;   // four, each 9 percent faster: their middle
		default: break;
		}

		return s;
	}

	struct Fit
	{
		Shot gun[2];                   // what attack and attack2 fire
		int n = 0;
	};

	inline Fit fitOf(const Gun& g, const int packed, const float tankLoads)
	{
		Fit f;
		int index = 0;

		for (int slot = 0; slot < 3 && f.n < 2; slot++)
		{
			const int own = g.type == 1 ? (slot == 0 ? WP_CANNON : WP_MG) : (slot == 0 ? WP_MG : WP_NONE);
			const int bits = (packed >> (4 * slot)) & 15;
			const int wp = packed == 0 || bits == 15 ? own : (bits > 1 && bits <= WP_ROCKETS + 1 ? bits - 1 : WP_NONE);

			if (wp == WP_NONE)
				continue;

			if (g.commander ? slot == 2 : slot < (g.type <= 2 ? 2 : 1))
			{
				Shot& s = f.gun[f.n++];

				s = shotOf(wp, tankLoads);
				s.index = index;
				s.muzzle = slot == 1 ? (g.type == 1 ? Vec{ 110, -16, 78 } : Vec{ 62, 12, 108 }) : g.muzzle;
			}

			index++;
		}

		return f;
	}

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

	// Where to point a gun whose shell flies. It keeps the vehicle's movement: seen from the vehicle the target moves at the difference of the two.
	// The flight is the first moment the shell, however it is laid, can be where the target is then (the flat arc); -1: it does not reach so far.
	inline Vec leadShell(const Vec& from, const Vec& target, const Vec& moves, const Vec& own, const float late, float& flight,
		const float speed = SHELL_SPEED, const float fall = SHELL_FALL)
	{
		const Vec rel = moves - own, off = target + rel * late - from;
		const auto at = [&](const float t) { return off + rel * t + Vec{ 0.0f, 0.0f, 0.5f * fall * t * t }; };
		float before = 0.0f, t = 0.0f;

		flight = -1.0f;

		while (t < SHELL_LIFE)
		{
			t += 0.05f;

			if (air::len(at(t)) <= speed * t)
			{
				for (int i = 0; i < 12; i++)
				{
					const float half = 0.5f * (before + t);

					(air::len(at(half)) <= speed * half ? t : before) = half;
				}

				flight = t;
				return from + at(t);
			}

			before = t;
		}

		return target;
	}

	// The shell's way from `from` to `to`, over the straight line between them: so far along (0 to 1).
	inline Vec arcAt(const Vec& from, const Vec& to, const float flight, const float share, const float fall = SHELL_FALL)
	{
		return from + (to - from) * share + Vec{ 0.0f, 0.0f, 0.5f * fall * flight * flight * share * (1.0f - share) };
	}

	// Whether a missile of this gun is in the air. last: when it was last pressed for; fly: how long that one flies.
	inline bool leads(const Shot& s, const float now, const float last, const float fly)
	{
		return s.guided && last > 0.0f && now >= last && now - last < fly;
	}

	// Which of its two guns the gunner lays for now, -1 neither. use: it has ammunition, or a missile of it is in the air. Two guns of rounds fire
	// together. At men the one of rounds has its turn while the shells load; a missile is led until it has landed; of two that fire shells the one
	// that loads longer goes before.
	inline int next(const Fit& f, const bool use[2], const bool atMen, const float now, const float last[2], const float fly[2])
	{
		const bool have[2] = { f.n > 0 && use[0], f.n > 1 && use[1] };

		if (!have[0] || !have[1])
			return have[0] ? 0 : (have[1] ? 1 : -1);

		bool loads[2];

		for (int i = 0; i < 2; i++)
		{
			if (leads(f.gun[i], now, last[i], fly[i]))
				return i;

			loads[i] = f.gun[i].shell() && f.gun[i].every >= LOAD_SHORT && last[i] > 0.0f && now >= last[i] && now - last[i] < f.gun[i].every - LOAD_EARLY;
		}

		if (f.gun[0].shell() && f.gun[1].shell())
		{
			const int slow = f.gun[1].every > f.gun[0].every ? 1 : 0;

			return loads[slow] ? 1 - slow : slow;
		}

		const int shell = f.gun[1].shell() ? 1 : 0;

		if (!f.gun[shell].shell())
			return 0;

		return atMen && loads[shell] ? 1 - shell : shell;
	}

	// Whether a press for a shell counts as the shot from which the next is reckoned.
	inline bool shellShot(const float now, const float last, const float every)
	{
		return last <= 0.0f || now < last || now - last >= every + LOAD_LATE;
	}

	// How far the seat's guns are for, and whether they are for vehicles and buildings first (else for men).
	inline float rangeOf(const Fit& f, const bool use[2])
	{
		float r = 0.0f;

		for (int i = 0; i < f.n; i++)
		{
			const int wp = use[i] ? f.gun[i].wp : WP_NONE;

			r = std::max(r, wp == WP_NONE ? 0.0f : (wp == WP_CANNON || wp == WP_LCANNON ? 6000.0f : (wp == WP_MISSILE ? 5000.0f :
				(wp == WP_ROCKETS ? 3200.0f : 3500.0f))));
		}

		return r;
	}

	inline bool forArmour(const Fit& f, const bool use[2])
	{
		return (f.n > 0 && use[0] && f.gun[0].shell()) || (f.n > 1 && use[1] && f.gun[1].shell());
	}

	// Whether this gun, as it stands now, can be laid on a place: a grenade as high as its arc needs it, and no farther than it flies.
	inline bool shotReaches(const Gun& g, const Shot& s, const Hull& h, const Vec& at, const Aim& now, const float turretYaw, const float spare)
	{
		float flight = 0.0f;
		Vec aim = at;

		if (s.wp == WP_GL)
			aim = leadShell(air::toWorld(h, onGun(g, s.muzzle, now, turretYaw)), at, {}, {}, 0.0f, flight, s.speed, s.fall);

		return flight >= 0.0f && reaches(g, aimAt(g, h, aim, now, turretYaw), spare);
	}
}

#endif
