// The guns of Strategy's flying machines for the bots in their seats (CHANGE 43): the Helicopter's two door guns, the Gunship's chin gun, door
// guns and rocket pods, and the VTOL gunship's rocket pods and nose cannon (CHANGE 67). No game and no HL SDK in here: rcbot-patch/test/test_bot_air.cpp checks it against the game library's own tables and sums
// (reTS dlls/h9_vehicle_calc.h: TypeOf, Swivel, SwivelWant, AimPoint), so a seat or an arc changed there shows up in the test.
//
// Angles are the vehicle's own (pev angles: pitch nose up, yaw, roll); a gun's yaw is + to the left of the way it faces at rest, its pitch + up.
#ifndef BOT_AIR_H
#define BOT_AIR_H

#include <algorithm>
#include <cmath>

namespace air
{
	constexpr float RAD = 3.14159265358979f / 180.0f;

	struct Vec
	{
		float x = 0.0f, y = 0.0f, z = 0.0f;
	};

	inline Vec operator+(const Vec& a, const Vec& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
	inline Vec operator-(const Vec& a, const Vec& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
	inline Vec operator*(const Vec& a, const float f) { return { a.x * f, a.y * f, a.z * f }; }
	inline float dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	inline float len(const Vec& a) { return std::sqrt(dot(a, a)); }
	inline Vec unit(const Vec& a) { const float l = len(a); return l > 1.0e-4f ? a * (1.0f / l) : Vec{ 1.0f, 0.0f, 0.0f }; }

	inline float wrap(float a)
	{
		a = std::fmod(a + 180.0f, 360.0f);
		return a < 0.0f ? a + 180.0f : a - 180.0f;
	}

	// The hull in the world: where it is and how it is turned, as the engine draws it.
	struct Hull
	{
		Vec at;
		float pitch = 0.0f, yaw = 0.0f, roll = 0.0f;
	};

	inline void axes(const Hull& h, Vec& ahead, Vec& left, Vec& up)
	{
		const float sy = std::sin(h.yaw * RAD), cy = std::cos(h.yaw * RAD);
		const float sp = std::sin(-h.pitch * RAD), cp = std::cos(-h.pitch * RAD);
		const float sr = std::sin(h.roll * RAD), cr = std::cos(h.roll * RAD);

		ahead = { cp * cy, cp * sy, -sp };
		left = { sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, sr * cp };
		up = { cr * sp * cy + sr * sy, cr * sp * sy - sr * cy, cr * cp };
	}

	inline Vec dirWorld(const Hull& h, const Vec& v)
	{
		Vec a, l, u;

		axes(h, a, l, u);
		return a * v.x + l * v.y + u * v.z;
	}

	inline Vec dirHull(const Hull& h, const Vec& v)
	{
		Vec a, l, u;

		axes(h, a, l, u);
		return { dot(a, v), dot(l, v), dot(u, v) };
	}

	inline Vec toWorld(const Hull& h, const Vec& v) { return h.at + dirWorld(h, v); }

	// ---- the seats' guns ----

	enum : int { TYPE_HELI = 6, TYPE_GUNSHIP = 8, TYPE_VTOL = 10 };
	enum : int { GUN_DOOR = 1, GUN_CHIN = 2, GUN_PODS = 3, GUN_NOSE = 4 };   // nose: a cannon, its shells burst

	inline bool flies(const int type) { return type == TYPE_HELI || type == TYPE_GUNSHIP || type == TYPE_VTOL; }

	struct Gun
	{
		int type, seat;          // the seat from 1, as the plugins count
		int kind;
		int weapon;              // its ammunition: pev vuser1 x, y, z, vuser2 x
		int load;                // a full load
		float face;              // the way it points at rest, degrees to the left of ahead
		Vec eye, pivot, muzzle;  // the hull's frame, at rest
		bool eyeTurns;           // the man turns with his gun
		float yawMost, low, high;   // how far it goes to each side, down and up
		int yawByte;             // where the vehicle shows its aim: controller[n] and [n + 1]; -1 blending[0] and [1]; -2 nowhere (it goes with the view)
		float yawEnd, pitchLo, pitchHi;   // what those bytes' ends stand for
	};

	inline const Gun* gunOf(const int type, const int seat)
	{
		static const Gun s_guns[] = {
			{ TYPE_HELI, 3, GUN_DOOR, 0, 300, 90.0f, { 20, 9.5f, 68.6f }, { 20, 26.5f, 54 }, { 20, 68, 57.4f }, true, 52, -45, 20, 0, 65, -50, 30 },
			{ TYPE_HELI, 4, GUN_DOOR, 1, 300, -90.0f, { 20, -9.5f, 68.6f }, { 20, -26.5f, 54 }, { 20, -68, 57.4f }, true, 52, -45, 20, 2, 65, -50, 30 },
			{ TYPE_GUNSHIP, 1, GUN_PODS, 0, 24, 0.0f, { 75, 17, 72 }, { 40, 0, 58 }, { 40, 0, 58 }, false, 10, -25, 12, -2, 0, 0, 0 },
			{ TYPE_GUNSHIP, 2, GUN_CHIN, 1, 300, 0.0f, { 120, 0, 10 }, { 120, 0, 20.5f }, { 160, 0, 20.5f }, false, 90, -50, 5, -1, 90, -50, 5 },
			{ TYPE_GUNSHIP, 3, GUN_DOOR, 2, 300, 90.0f, { 16, 9.5f, 68.3f }, { 16, 26.5f, 54 }, { 16, 71.7f, 57.4f }, true, 60, -45, 20, 0, 65, -50, 30 },
			{ TYPE_GUNSHIP, 4, GUN_DOOR, 3, 300, -90.0f, { 16, -9.5f, 68.3f }, { 16, -26.5f, 54 }, { 16, -71.7f, 57.4f }, true, 60, -45, 20, 2, 65, -50, 30 },
			{ TYPE_VTOL, 1, GUN_PODS, 0, 24, 0.0f, { 49, 0, 87 }, { 75, 0, 42 }, { 75, 0, 42 }, false, 10, -25, 12, -2, 0, 0, 0 },
			{ TYPE_VTOL, 2, GUN_NOSE, 1, 150, 0.0f, { 126, 0, 10 }, { 126, 0, 20.5f }, { 166, 0, 20.5f }, false, 90, -50, 5, -1, 90, -50, 5 },
		};

		for (const Gun& g : s_guns)
		{
			if (g.type == type && g.seat == seat)
				return &g;
		}

		return nullptr;
	}

	struct Aim
	{
		float yaw = 0.0f, pitch = 0.0f;
	};

	inline Vec turn(const Vec& p, const Vec& about, const float yaw)
	{
		const float s = std::sin(yaw * RAD), c = std::cos(yaw * RAD), dx = p.x - about.x, dy = p.y - about.y;

		return { about.x + dx * c - dy * s, about.y + dx * s + dy * c, p.z };
	}

	// A point of the gun, or of the man who turns with it, given at rest: the hull's frame.
	inline Vec onGun(const Gun& g, const Vec& at, const Aim& a)
	{
		Vec p = turn(at, g.pivot, -g.face);   // the barrel along x, tipped about the trunnion
		const float s = std::sin(a.pitch * RAD), c = std::cos(a.pitch * RAD), dx = p.x - g.pivot.x, dz = p.z - g.pivot.z;

		p = { g.pivot.x + dx * c - dz * s, p.y, g.pivot.z + dx * s + dz * c };
		return turn(p, g.pivot, g.face + a.yaw);
	}

	inline Vec gunWay(const Gun& g, const Aim& a)
	{
		const float y = (g.face + a.yaw) * RAD, p = a.pitch * RAD;

		return { std::cos(p) * std::cos(y), std::cos(p) * std::sin(y), std::sin(p) };
	}

	// The aim that points the gun along a way of the hull's frame, without its limits.
	inline Aim aimAlong(const Gun& g, const Vec& way)
	{
		return { wrap(std::atan2(way.y, way.x) / RAD - g.face), std::atan2(way.z, std::sqrt(way.x * way.x + way.y * way.y)) / RAD };
	}

	inline Aim aimAt(const Gun& g, const Hull& h, const Vec& target)
	{
		return aimAlong(g, dirHull(h, target - toWorld(h, g.pivot)));
	}

	// Whether the gun can point so: inside its arc by `spare` degrees. Outside it the game would hold the gun at the arc's end and fire past.
	inline bool inArc(const Gun& g, const Aim& a, const float spare)
	{
		return std::fabs(a.yaw) <= g.yawMost - spare && a.pitch >= g.low + spare && a.pitch <= g.high - spare;
	}

	// Where the gun points now, from the bytes the vehicle publishes.
	inline Aim aimNow(const Gun& g, const int yawByte, const int pitchByte)
	{
		return { -g.yawEnd + yawByte / 255.0f * 2.0f * g.yawEnd, g.pitchLo + pitchByte / 255.0f * (g.pitchHi - g.pitchLo) };
	}

	// Whether it is laid well enough: its line passes within `half` (half the target's width) and a little of the target.
	inline bool laid(const Aim& now, const Aim& want, const float distance, const float half)
	{
		const float give = std::atan2(half, std::max(distance, 1.0f)) / RAD + 1.0f;
		const float dy = wrap(now.yaw - want.yaw) * std::cos(want.pitch * RAD), dp = now.pitch - want.pitch;

		return dy * dy + dp * dp <= give * give;
	}

	// ---- the lead ----

	constexpr float ROCKET_SPEED = 2400.0f;     // the pods' (reTS MakeGunship), on top of the machine's own movement
	constexpr float ROCKET_FALL = 64.0f;        // 0.08 of 800
	constexpr float NOSE_SPEED = 4500.0f;       // the VTOL's nose cannon (reTS MakeVtol)
	constexpr float NOSE_FALL = 80.0f;          // 0.1 of 800

	// A round is there at once, but the gun is laid a frame after the bot looked, and by then both have moved.
	inline Vec leadShot(const Vec& target, const Vec& moves, const Vec& own, const float late)
	{
		return target + (moves - own) * late;
	}

	// A rocket keeps the machine's movement: seen from the machine the target moves at the difference of the two. Where to point the pods.
	inline Vec leadRocket(const Vec& from, const Vec& target, const Vec& moves, const Vec& own, const float late, float& flight)
	{
		const Vec rel = moves - own, off = target + rel * late - from;
		float t = len(off) / ROCKET_SPEED;

		for (int i = 0; i < 6; i++)
		{
			const Vec at = off + rel * t + Vec{ 0.0f, 0.0f, 0.5f * ROCKET_FALL * t * t };

			t = std::min(len(at) / ROCKET_SPEED, 4.0f);
		}

		flight = t;
		return from + off + rel * t + Vec{ 0.0f, 0.0f, 0.5f * ROCKET_FALL * t * t };
	}

	// A shell of the nose cannon goes along the barrel in the world however the machine flies (reTS AlongSight), the quicker the faster the machine
	// goes that way: only the target's movement is led.
	inline Vec leadNose(const Vec& from, const Vec& target, const Vec& moves, const Vec& own, const float late, float& flight)
	{
		const Vec off = target + (moves - own) * late - from;
		Vec at = off;

		flight = 0.0f;

		for (int i = 0; i < 6; i++)
		{
			const Vec way = unit(at), across = own - way * dot(own, way);
			const float speed = std::sqrt(std::max(NOSE_SPEED * NOSE_SPEED - dot(across, across), 0.0f)) + dot(own, way);

			flight = std::min(len(at) / std::max(speed, 1000.0f), 4.0f);
			at = off + moves * flight + Vec{ 0.0f, 0.0f, 0.5f * NOSE_FALL * flight * flight };
		}

		return from + at;
	}

	// ---- the view ----
	// The game lays a gun on the point its gunner looks at: from his eye along his view to the first thing there, `nearest` at the least, and turns
	// the gun to that from its own pivot. `trace(from, to)` gives the first thing met. The way to look so that the gun's line passes through `aim`:
	// at it, when the look ends there; else (a lead point in the open air) at where the gun's line through it ends.
	constexpr float NEAREST = 160.0f;
	constexpr float REACH = 8192.0f;

	template <class Trace>
	Vec lookFor(const Vec& eye, const Vec& pivot, const Vec& aim, Trace trace, const float nearest = NEAREST)
	{
		const Vec way = unit(aim - pivot);
		const float need = len(aim - eye);
		Vec look = unit(aim - eye);

		for (int i = 0; i < 3; i++)
		{
			const float seen = std::max(len(trace(eye, eye + look * REACH) - eye), nearest);

			if (i == 0 && std::fabs(seen - need) <= 48.0f)
				return look;

			look = unit(pivot + way * seen - eye);
		}

		return look;
	}

	// The player's view angles for a way to look (his pitch is + down).
	inline void viewAngles(const Vec& look, float& pitch, float& yaw)
	{
		pitch = -std::atan2(look.z, std::sqrt(look.x * look.x + look.y * look.y)) / RAD;
		yaw = std::atan2(look.y, look.x) / RAD;
	}

	// ---- how fast something moves ----
	// A vehicle publishes no velocity, so it is worked out from where it was; over a tenth of a second at least, because it moves in its own thinks.
	struct Track
	{
		int id = 0;
		float since = 0.0f;
		Vec was, moves;
	};

	inline const Vec& track(Track& t, const int id, const Vec& at, const float now)
	{
		const float dt = now - t.since;

		if (t.id != id || dt < 0.0f || dt > 1.0f)
		{
			t.id = id;
			t.since = now;
			t.was = at;
			t.moves = Vec{};
		}
		else if (dt >= 0.1f)
		{
			const Vec v = (at - t.was) * (1.0f / dt);

			t.moves = len(v) > 4000.0f ? Vec{} : v;   // put somewhere else, not moved
			t.since = now;
			t.was = at;
		}

		return t.moves;
	}

	// ---- what to fire at ----

	enum : int { T_MAN = 0, T_LIGHT = 1, T_ARMOUR = 2, T_BUILDING = 3 };   // light: bullets do half or more to it

	// The vehicles by what bullets do to them (reTS bulletScale): the buggy and the Helicopter are light, a tenth gets through to the rest.
	inline int vehicleClass(const int type)
	{
		return type == 4 || type == TYPE_HELI ? T_LIGHT : T_ARMOUR;
	}

	constexpr float DOOR_RANGE = 2500.0f;
	constexpr float CHIN_RANGE = 3500.0f;
	constexpr float NOSE_RANGE = 3500.0f;
	constexpr float NOSE_NEAREST = 350.0f;      // nearer, its shells burst (90 round) by the machine itself
	constexpr float NOSE_CLEAR = 170.0f;        // nobody of its own side this near where a shell lands
	constexpr float PODS_RANGE = 3200.0f;
	constexpr float PODS_NEAREST = 700.0f;      // nearer, the machine flies through its own blasts
	constexpr float PODS_CLEAR = 340.0f;        // nobody of its own side this near where they land (they burst over 200, a salvo is a string of them)
	constexpr int PODS_MEN = 3;                 // so many men together are worth a salvo

	inline float rangeOf(const int kind)
	{
		return kind == GUN_PODS ? PODS_RANGE : (kind == GUN_NOSE ? NOSE_RANGE : (kind == GUN_CHIN ? CHIN_RANGE : DOOR_RANGE));
	}

	// Whether it is worth the gun's ammunition: 300 rounds last half a minute and are filled up on the Helipad alone. A door gun does nothing to
	// armour or a building; the heavier chin gun fires at them while it has more than half its load. The pods are for vehicles and buildings.
	// The nose cannon's shells do to all.
	inline bool worth(const int kind, const int target, const int ammo, const int load, const int menTogether)
	{
		if (ammo <= 0)
			return false;
		if (kind == GUN_NOSE)
			return true;
		if (kind == GUN_PODS)
			return target != T_MAN || menTogether >= PODS_MEN;
		if (target == T_MAN || target == T_LIGHT)
			return true;
		return kind == GUN_CHIN && ammo * 2 > load;
	}

	// Lower first.
	inline float score(const int kind, const int target, const float distance)
	{
		if (kind == GUN_PODS)
			return distance * (target == T_ARMOUR ? 0.5f : (target == T_MAN ? 0.9f : 0.7f));
		return distance * (target == T_MAN ? 0.6f : (target == T_LIGHT || (target == T_ARMOUR && kind == GUN_NOSE) ? 0.8f : 1.5f));
	}

	constexpr float SETTLE = 0.3f;              // he sees somebody this long before he fires

	inline bool mayFire(const float now, const float since)
	{
		return since > 0.0f && now - since >= SETTLE;
	}
}

#endif
