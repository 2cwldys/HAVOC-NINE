// H9 gore: the blood a client shows, without the engine: drops in the air, splashes and sprays on walls and floors, streams that run down a
// wall, pools that grow under a body and dry, and lumps. The client (h9_gore_draw.cpp) gives it a trace, a sound and a triangle;
// cl_dll/tests/gore_pic.cpp makes pictures of it with no game. Every list has a fixed length: the oldest goes for a new one.
#pragma once

#include "h9_gore_mesh.h"

namespace h9gore
{
enum BloodTex
{
	BT_SPLAT = 0, // 4
	BT_SPRAY = 4, // 2
	BT_STREAM = 6, // 3
	BT_POOL = 9, // 2
	BT_DROP = 11,
	BT_MIST,
	BT_HOLE,
	BT_SLASH,
	BT_N,
	BT_SHINE = BT_N, // the wet light on each of the first eleven, over it
	BT_ALL = BT_SHINE + BT_DROP
};

enum Snd
{
	SND_CUT = 0,
	SND_BURST,
	SND_FALL,
	SND_SPLAT,
	SND_DRIP,
	SND_SQUIRT,
	SND_TEAR,
	SND_CLANG,
	SND_N
};

struct Host
{
	virtual bool Trace(V3 from, V3 to, V3& at, V3& normal) = 0; // the world and what is solid in it, no creatures
	virtual void Sound(int snd, V3 at, float volume, int pitch) = 0;
	virtual void Sparks(V3 at) = 0;
	virtual V3 Light(V3 at) = 0; // 0..1 and over
	virtual V3 Where(int ent) = 0; // where a door or a lift is: blood on it goes when it moves
	int hitEnt = 0; // what the last trace that struck something struck; 0 the world
};

// A triangle of blood: its colour is tinted and lit, alpha 0..1 (the client has it in steps)
struct BloodCorner
{
	V3 at;
	float u, v;
};

const int MAX_BIG = 64, MAX_MARKS = MAX_BIG + 128, // small drops have their own part of the list: they never push a splash out
	MAX_STREAMS = 48, MAX_POOLS = 24, MAX_DROPS = 256, MAX_LUMPS = 48;
const float MARK_LIFE = 45.0f, POOL_LIFE = 45.0f, LUMP_LIFE = 30.0f, FADE = 6.0f;

inline V3 BloodColour(int blood, float age, bool thin)
{
	const float dry = age < 8.0f ? 0.0f : (age > 60.0f ? 1.0f : (age - 8.0f) / 52.0f);
	V3 fresh, old;
	switch (blood)
	{
	case BLOOD_GREEN: fresh = Vec(0.07f, 0.42f, 0.06f), old = Vec(0.05f, 0.20f, 0.045f); break;
	case BLOOD_YELLOW: fresh = Vec(0.78f, 0.56f, 0.05f), old = Vec(0.40f, 0.28f, 0.05f); break;
	case BLOOD_OIL: fresh = Vec(0.10f, 0.088f, 0.075f), old = Vec(0.07f, 0.065f, 0.06f); break;
	case BLOOD_NONE: fresh = old = Vec(0.42f, 0.37f, 0.30f); break;
	default: fresh = Vec(0.34f, 0.030f, 0.024f), old = Vec(0.15f, 0.034f, 0.024f); break;
	}
	const V3 c = Add(Mul(fresh, 1.0f - dry), Mul(old, dry));
	return thin ? Mul(c, 1.15f) : c;
}

// what the grey picture of a hole or a cut is tinted with: cloth soaked dark, with little of the blood's colour left in it
inline V3 HoleColour(int blood)
{
	switch (blood)
	{
	case BLOOD_GREEN: return Vec(0.045f, 0.13f, 0.03f);
	case BLOOD_YELLOW: return Vec(0.19f, 0.14f, 0.025f);
	case BLOOD_OIL:
	case BLOOD_NONE: return Vec(0.07f, 0.065f, 0.06f);
	default: return Vec(0.10f, 0.014f, 0.011f);
	}
}

// the shine's: the light of the place while it is wet, gone into the blood's own colour when it is dry
inline V3 ShineColour(V3 blood, V3 light, float age)
{
	const float wet = age < 10.0f ? 1.0f : (age > 40.0f ? 0.0f : (40.0f - age) / 30.0f);
	return Add(Mul(blood, 1.0f - wet), Mul(Add(Mul(light, 0.42f), Mul(blood, 0.5f)), wet));
}

struct Mark
{
	V3 at, n, u; // u: the picture's right; its up is n x u
	float half, halfUp;
	float born, spread;
	V3 light;
	unsigned char tex, blood;
	short ent;
	V3 was;
};
struct Stream
{
	V3 top, n, down, side;
	float width, length, born, speed;
	V3 light;
	unsigned char tex, blood;
	short ent;
	V3 was;
};
struct Pool
{
	int key; // whose body it is under
	V3 at, n, u;
	float size, reach[LID_POINTS];
	float born, kept; // the last time its body was seen
	V3 light;
	unsigned char tex, blood;
	short ent;
	V3 was;
};
struct Drop
{
	V3 pos, vel;
	float size, born, life;
	V3 light;
	unsigned char blood;
	bool mist, marks;
};
struct Lump
{
	Flight f;
	unsigned int seed;
	float size, born, nextDrop;
	V3 light;
	unsigned char tex, blood;
};

class BloodShow
{
public:
	float life = 1.0f; // what share of MARK_LIFE, POOL_LIFE and LUMP_LIFE the blood lasts (h9_gore.cpp: less on a deathmatch map)
	Host* host = nullptr;
	float now = 0;

	void Clear()
	{
		memset(m_marks, 0, sizeof(m_marks));
		memset(m_streams, 0, sizeof(m_streams));
		memset(m_pools, 0, sizeof(m_pools));
		memset(m_drops, 0, sizeof(m_drops));
		memset(m_lumps, 0, sizeof(m_lumps));
		m_mark = m_big = m_small = m_stream = m_drop = m_lump = 0;
		m_lastDrip = 0;
	}

	// ---- what happens

	// A picture on whatever is at that point with that normal. along: the way it was thrown (a spray lies along it). False when there is no
	// room for it: a corner of it would hang over an edge
	bool Splash(V3 at, V3 n, V3 along, float half, int blood, unsigned int seed, bool spray)
	{
		if (blood == BLOOD_NONE)
			return false;
		Dice dice(seed);
		V3 up = Sub(along, Mul(n, Dot(along, n)));
		if (!spray || Len(up) < 0.2f)
		{
			const float a = dice.Range(0, 6.2831853f);
			const V3 x = AnyAcross(n), y = Cross(n, x);
			up = Add(Mul(x, cosf(a)), Mul(y, sinf(a)));
			spray = false;
		}
		up = Unit(up);
		const V3 u = Cross(up, n);
		const float halfUp = spray ? half * 2.0f : half;
		const V3 c = spray ? Add(at, Mul(up, halfUp * 0.85f)) : at;
		for (int tries = 0; tries < 3; tries++)
		{
			const float k = tries == 0 ? 0.8f : (tries == 1 ? 0.45f : 0.2f);
			bool all = true;
			for (int i = 0; i < 4 && all; i++)
			{
				const V3 p = Add(c, Add(Mul(u, (i & 1 ? k : -k) * half), Mul(up, (i & 2 ? k : -k) * halfUp)));
				V3 hit, hn;
				all = host->Trace(Add(p, Mul(n, 2.0f)), Add(p, Mul(n, -1.5f)), hit, hn) && Dot(hn, n) > 0.9f;
			}
			if (all)
			{
				m_mark++;
				Mark& m = half >= 4.0f ? m_marks[m_big++ % MAX_BIG] : m_marks[MAX_BIG + m_small++ % (MAX_MARKS - MAX_BIG)];
				m.at = Add(c, Mul(n, 0.12f + 0.01f * (m_mark % 16)));
				m.n = n;
				m.u = u;
				const float size = tries == 0 ? 1.0f : (tries == 1 ? 0.55f : 0.25f);
				m.half = half * size;
				m.halfUp = halfUp * size;
				m.born = now;
				m.spread = 0.12f;
				m.blood = (unsigned char)blood;
				m.tex = (unsigned char)(spray ? BT_SPRAY + (seed & 1) : BT_SPLAT + (seed & 3));
				On(m);
				m.light = host->Light(Add(at, Mul(n, 2.0f)));
				return true;
			}
		}
		return false;
	}

	// Runs down a wall from at, as far as the wall goes
	void RunDown(V3 at, V3 n, float width, float length, int blood, unsigned int seed)
	{
		if (blood == BLOOD_NONE || fabsf(n.z) > 0.35f)
			return;
		const V3 down = Unit(Sub(Vec(0, 0, -1), Mul(n, -n.z)));
		float free = 0;
		V3 hit, hn;
		// the floor, then the wall's lower edge
		if (host->Trace(Add(at, Mul(n, 1.0f)), Add(Add(at, Mul(n, 1.0f)), Mul(down, length)), hit, hn))
			length = Len(Sub(hit, Add(at, Mul(n, 1.0f)))) - 0.5f;
		for (float d = 6; d < length; d += 6)
		{
			const V3 p = Add(at, Mul(down, d));
			if (!host->Trace(Add(p, Mul(n, 1.5f)), Add(p, Mul(n, -1.5f)), hit, hn))
				break;
			free = d;
		}
		length = length < 8 ? length : free;
		if (length < 4)
			return;
		Dice dice(seed);
		Stream& s = m_streams[m_stream++ % MAX_STREAMS];
		s.top = Add(at, Mul(n, 0.2f + 0.01f * (m_stream % 8)));
		s.n = n;
		s.down = down;
		s.side = Cross(down, n);
		s.width = width;
		s.length = length;
		s.born = now + dice.Range(0.1f, 0.7f);
		s.speed = dice.Range(4.0f, 12.0f);
		s.blood = (unsigned char)blood;
		s.tex = (unsigned char)(BT_STREAM + seed % 3);
		On(s);
		s.light = host->Light(Add(at, Mul(n, 2.0f)));
	}

	void AddDrop(V3 at, V3 vel, float size, int blood, bool marks)
	{
		if (blood == BLOOD_NONE)
			return;
		Drop& d = m_drops[m_drop++ % MAX_DROPS];
		d.pos = at;
		d.vel = vel;
		d.size = size;
		d.born = now;
		d.life = 2.5f;
		d.blood = (unsigned char)blood;
		d.mist = false;
		d.marks = marks;
		d.light = host->Light(at);
	}

	void AddMist(V3 at, V3 vel, float size, int blood)
	{
		if (blood == BLOOD_NONE || blood == BLOOD_OIL)
			return;
		AddDrop(at, vel, size, blood, false);
		Drop& d = m_drops[(m_drop - 1) % MAX_DROPS];
		d.mist = true;
		d.life = 0.45f;
	}

	void AddLump(V3 at, V3 dir, float force, float size, int tex, int blood, unsigned int seed)
	{
		Lump& l = m_lumps[m_lump++ % MAX_LUMPS];
		Dice dice(seed);
		Launch(l.f, dice, at, dir, force, 0, Vec(0, 0, 0), size * 0.3f);
		l.f.vel = Add(l.f.vel, Vec(dice.Range(-90, 90), dice.Range(-90, 90), dice.Range(-20, 90)));
		l.seed = seed;
		l.size = size;
		l.born = now;
		l.nextDrop = now + 0.05f;
		l.tex = (unsigned char)tex;
		l.blood = (unsigned char)blood;
		l.light = host->Light(at);
	}

	// Blood thrown through somebody: onto the wall behind him, and to the floor. force: the damage; big: something came off
	void Through(V3 at, V3 dir, float force, int blood, unsigned int seed, bool big)
	{
		Dice dice(seed);
		if (blood == BLOOD_OIL)
			host->Sparks(at);
		const float strong = force > 120 ? 1.0f : force / 120.0f;
		const int rays = big ? 5 : (force > 45 ? 2 : 1);
		for (int i = 0; i < rays; i++)
		{
			const float wide = big ? 0.32f : 0.14f;
			const V3 way = Unit(Add(dir, Vec(dice.Range(-wide, wide), dice.Range(-wide, wide), dice.Range(-wide, wide) - 0.03f)));
			V3 hit, n;
			const unsigned int s = dice.Next();
			const float reach = big ? 190.0f : 70.0f + 70.0f * strong;
			if (!host->Trace(at, Add(at, Mul(way, reach)), hit, n))
				continue;
			const float far01 = Len(Sub(hit, at)) / reach;
			const float half = (big ? dice.Range(9, 19) : dice.Range(4, 7) + 5 * strong) * (1.1f - 0.5f * far01);
			if (Splash(hit, n, way, half, blood, s, fabsf(Dot(way, n)) < 0.75f || i == 1) && fabsf(n.z) < 0.35f)
			{
				const int runs = big ? 2 : (half > 8 ? 1 : 0);
				for (int k = 0; k < runs; k++)
					RunDown(Add(hit, Mul(Cross(n, Vec(0, 0, 1)), dice.Range(-0.35f, 0.35f) * half)), n, dice.Range(0.8f, 1.7f), dice.Range(14, big ? 60.0f : 30.0f), blood, dice.Next());
			}
		}
		const int drops = big ? 22 : 3 + (int)(strong * 6);
		for (int i = 0; i < drops; i++)
		{
			const V3 v = Add(Mul(dir, dice.Range(30, big ? 230.0f : 150.0f)), Vec(dice.Range(-70, 70), dice.Range(-70, 70), dice.Range(-10, big ? 190.0f : 90.0f)));
			AddDrop(at, v, dice.Range(0.35f, big ? 1.3f : 0.8f), blood, i % 3 == 0);
		}
		for (int i = 0; i < (big ? 4 : 1); i++)
			AddMist(Add(at, Mul(dir, 3.0f * i)), Mul(dir, dice.Range(25, 70)), dice.Range(5, big ? 13.0f : 7.0f), blood);
	}

	// Pieces of flesh and bone, or of metal
	void Pieces(V3 at, V3 dir, float force, int blood, unsigned int seed, int count, float scale)
	{
		Dice dice(seed ^ 0x3377u);
		for (int i = 0; i < count; i++)
		{
			const bool hard = i % 3 == 2;
			const int tex = blood == BLOOD_OIL ? TEX_MEAT_METAL : (hard || blood == BLOOD_NONE ? TEX_BONE : TEX_MEAT_RED + blood);
			AddLump(at, dir, force * 0.6f, dice.Range(1.1f, 3.0f) * (hard ? 0.7f : 1.0f) * scale, tex, blood, dice.Next());
		}
	}

	// The pool under a body: made when it first lies, bigger when more is gone, and kept while the body is seen
	void PoolUnder(int key, V3 middle, int blood, float size, bool old)
	{
		Pool* use = nullptr;
		for (Pool& p : m_pools)
			if (p.size > 0 && p.key == key)
			{
				if (Len(Sub(Vec(p.at.x, p.at.y, 0), Vec(middle.x, middle.y, 0))) < 48)
				{
					p.kept = now;
					if (size > p.size)
						p.size = size; // it lost more: the pool goes on growing
					return;
				}
				p.key = 0; // the same one's next body, elsewhere
			}
		V3 at, n;
		if (blood == BLOOD_NONE || !host->Trace(Add(middle, Vec(0, 0, 6)), Add(middle, Vec(0, 0, -40)), at, n) || n.z < 0.75f)
			return;
		for (Pool& p : m_pools)
			if (p.size <= 0)
			{
				use = &p;
				break;
			}
			else if (use == nullptr || p.kept < use->kept)
				use = &p;
		Pool& p = *use;
		memset(&p, 0, sizeof(p));
		p.key = key;
		p.at = Add(at, Mul(n, 0.1f));
		p.n = n;
		Dice dice((unsigned int)key * 977u + (unsigned int)(int)at.x);
		const float turn = dice.Range(0, 6.28f);
		const V3 x = AnyAcross(n), y = Cross(n, x);
		p.u = Add(Mul(x, cosf(turn)), Mul(y, sinf(turn)));
		p.size = size;
		p.born = old ? now - 30.0f : now;
		p.kept = now;
		p.blood = (unsigned char)blood;
		p.tex = (unsigned char)(BT_POOL + (dice.Next() & 1));
		On(p);
		p.light = host->Light(Add(at, Vec(0, 0, 2)));
		// how far the floor goes on each way: not through a wall, not over an edge
		const V3 v = Cross(n, p.u);
		for (int i = 0; i < LID_POINTS; i++)
		{
			const float a = 6.2831853f * i / LID_POINTS;
			const V3 way = Add(Mul(p.u, cosf(a)), Mul(v, sinf(a)));
			p.reach[i] = 0;
			V3 hit, hn;
			float most = 56;
			if (host->Trace(Add(p.at, Mul(n, 1.0f)), Add(Add(p.at, Mul(n, 1.0f)), Mul(way, most)), hit, hn))
				most = Len(Sub(hit, Add(p.at, Mul(n, 1.0f))));
			for (float d = 7; d <= 56; d += 7)
			{
				const float dd = d < most ? d : most;
				const V3 q = Add(p.at, Mul(way, dd));
				if (!host->Trace(Add(q, Mul(n, 1.5f)), Add(q, Mul(n, -1.5f)), hit, hn) && d < most)
					break;
				p.reach[i] = dd;
				if (d >= most)
					break;
			}
		}
	}

	bool HasPool(int key, V3 middle) const
	{
		for (const Pool& p : m_pools)
			if (p.size > 0 && p.key == key && Len(Sub(Vec(p.at.x, p.at.y, 0), Vec(middle.x, middle.y, 0))) < 48)
				return true;
		return false;
	}

	// no mist at all: for the eyes it would hang in front of
	void NoMist()
	{
		for (Drop& d : m_drops)
			if (d.mist)
				d.size = 0;
	}

	// A drop that falls from somebody
	void DripFrom(V3 at, int blood, unsigned int seed)
	{
		Dice dice(seed);
		AddDrop(at, Vec(dice.Range(-6, 6), dice.Range(-6, 6), 0), dice.Range(0.5f, 0.9f), blood, true);
	}

	// A jet from a stump
	void Jet(V3 at, V3 out, float strength, int blood, unsigned int seed)
	{
		Dice dice(seed);
		for (int i = 0; i < 2; i++)
			AddDrop(at, Add(Mul(out, dice.Range(50, 120) * strength), Vec(dice.Range(-14, 14), dice.Range(-14, 14), dice.Range(0, 30))), dice.Range(0.35f, 0.95f), blood, i == 0);
	}

	// ---- as time goes

	void Step(float seconds)
	{
		for (Drop& d : m_drops)
		{
			if (d.size <= 0)
				continue;
			if (now - d.born > d.life)
			{
				d.size = 0;
				continue;
			}
			if (d.mist)
			{
				d.pos = Add(d.pos, Mul(d.vel, seconds));
				d.vel = Mul(d.vel, 1.0f - 2.5f * (seconds < 0.1f ? seconds : 0.1f));
				continue;
			}
			d.vel.z -= FLY_GRAVITY * seconds;
			const V3 to = Add(d.pos, Mul(d.vel, seconds));
			V3 at, n;
			if (d.marks)
			{
				if (host->Trace(d.pos, to, at, n))
				{
					const unsigned int seed = (unsigned int)(int)(at.x * 7 + at.y * 13) + (unsigned int)(now * 64.0f);
					if (!InPool(at))
						Splash(at, n, Unit(d.vel), d.size * 3.4f, d.blood, seed, false);
					if (now - m_lastDrip > 0.07f)
					{
						m_lastDrip = now;
						host->Sound(Len(d.vel) < 260 ? SND_DRIP : SND_SPLAT, at, 0.3f, 95 + seed % 15);
					}
					d.size = 0;
					continue;
				}
			}
			d.pos = to;
		}
		for (Lump& l : m_lumps)
		{
			if (l.size <= 0)
				continue;
			if (now - l.born > LUMP_LIFE * life)
			{
				l.size = 0;
				continue;
			}
			if (l.f.lying)
				continue;
			bool first = false;
			Fly(
				l.f, seconds, [&](V3 a, V3 b, V3& at, V3& n) { return host->Trace(a, b, at, n); },
				[&](V3 at, V3 n, float speed) {
					if (first || speed < 90)
						return;
					first = true;
					Splash(at, n, Unit(l.f.vel), l.size * 2.1f, l.blood, l.seed + (unsigned int)(speed), false);
					if (l.size > 1.6f)
						host->Sound(l.blood == BLOOD_OIL ? SND_CLANG : (l.tex == TEX_BONE ? SND_DRIP : SND_SPLAT), at, 0.35f, 100 + l.seed % 20);
				});
			if (now > l.nextDrop && l.tex != TEX_BONE)
			{
				l.nextDrop = now + 0.07f;
				AddDrop(l.f.pos, Mul(l.f.vel, 0.3f), 0.45f, l.blood, false);
			}
		}
		for (Mark& m : m_marks)
			if (m.half > 0 && (now - m.born > MARK_LIFE * life || Moved(m)))
				m.half = 0;
		for (Stream& s : m_streams)
			if (s.length > 0 && (now - s.born > MARK_LIFE * life || Moved(s)))
				s.length = 0;
		for (Pool& p : m_pools)
			if (p.size > 0 && (now - p.kept > POOL_LIFE * life || Moved(p)))
				p.size = 0;
	}

	// tri(tex, colour, alpha, corner[3]); eye, right, up: the view's. flat: 0 what lies on walls and floors, 1 what is in the air
	template <typename Tri>
	void Draw(V3 eye, V3 right, V3 up, int flat, Tri tri) const
	{
		const auto quad = [&](int tex, V3 c, float alpha, V3 at, V3 u, V3 v) {
			const BloodCorner a = {Sub(Add(at, v), u), 0, 0}, b = {Add(Add(at, v), u), 1, 0}, e = {Add(Sub(at, v), u), 1, 1}, f = {Sub(Sub(at, v), u), 0, 1};
			const BloodCorner t0[3] = {a, b, e}, t1[3] = {a, e, f};
			tri(tex, c, alpha, t0);
			tri(tex, c, alpha, t1);
		};
		const auto lit = [](V3 c, V3 l) { return Vec(c.x * l.x, c.y * l.y, c.z * l.z); };
		if (flat == 0)
		{
			for (const Mark& m : m_marks)
			{
				if (m.half <= 0)
					continue;
				const float age = now - m.born, left = MARK_LIFE * life - age, k = age < m.spread ? 0.5f + 0.5f * age / m.spread : 1.0f;
				const V3 c = lit(BloodColour(m.blood, age, false), m.light);
				quad(m.tex, c, left < FADE ? left / FADE : 1.0f, m.at, Mul(m.u, m.half * k), Mul(Cross(m.n, m.u), m.halfUp * k));
				if (age < 40.0f * life && m.half >= 4.0f && left > FADE)
					quad(BT_SHINE + m.tex, ShineColour(c, m.light, age), 1.0f, m.at, Mul(m.u, m.half * k), Mul(Cross(m.n, m.u), m.halfUp * k));
			}
			// after the splashes: a pool that grows covers them
			for (const Pool& p : m_pools)
			{
				if (p.size <= 0)
					continue;
				const float age = now - p.born, left = POOL_LIFE * life - (now - p.kept), r = PoolSize(p, now) / 0.74f;
				const float alpha = left < FADE ? left / FADE : 1.0f;
				const V3 c = lit(BloodColour(p.blood, age * 0.6f, false), p.light), v = Cross(p.n, p.u);
				for (int i = 0; i < LID_POINTS; i++)
				{
					const int k = (i + 1) % LID_POINTS;
					BloodCorner t[3] = {{p.at, 0.5f, 0.5f}};
					for (int q = 0; q < 2; q++)
					{
						const int j = q == 0 ? i : k;
						const float a = 6.2831853f * j / LID_POINTS, d = r < p.reach[j] ? r : p.reach[j];
						t[1 + q].at = Add(p.at, Mul(Add(Mul(p.u, cosf(a)), Mul(v, sinf(a))), d));
						t[1 + q].u = 0.5f + 0.5f * cosf(a) * d / r;
						t[1 + q].v = 0.5f + 0.5f * sinf(a) * d / r;
					}
					tri(p.tex, c, alpha, t);
					if (alpha >= 1.0f && age < 66.0f)
						tri(BT_SHINE + p.tex, ShineColour(c, p.light, age * 0.6f), 1.0f, t);
				}
			}
			for (const Stream& s : m_streams)
			{
				const float age = now - s.born;
				if (s.length <= 0 || age <= 0)
					continue;
				// quick at first, then slower and slower
				const float run = s.length * (1.0f - expf(-age * s.speed / s.length)), left = MARK_LIFE * life - age;
				// the picture's lower end stays the heavy drop's: what is not there yet is cut off at the top
				const float tall = s.length * 1.02f, v0 = 1.0f - run / tall, w = s.width * 2.2f;
				const V3 c = lit(BloodColour(s.blood, age, false), s.light), bottom = Add(s.top, Mul(s.down, run));
				const BloodCorner a = {Sub(s.top, Mul(s.side, w)), 0, v0}, b = {Add(s.top, Mul(s.side, w)), 1, v0}, e = {Add(bottom, Mul(s.side, w)), 1, 1}, f = {Sub(bottom, Mul(s.side, w)), 0, 1};
				const BloodCorner t0[3] = {a, b, e}, t1[3] = {a, e, f};
				const float alpha = left < FADE ? left / FADE : 1.0f;
				tri(s.tex, c, alpha, t0);
				tri(s.tex, c, alpha, t1);
				if (alpha >= 1.0f && age < 40.0f)
				{
					tri(BT_SHINE + s.tex, ShineColour(c, s.light, age), 1.0f, t0);
					tri(BT_SHINE + s.tex, ShineColour(c, s.light, age), 1.0f, t1);
				}
			}
			return;
		}
		for (const Drop& d : m_drops)
		{
			if (d.size <= 0)
				continue;
			const V3 to = Sub(d.pos, eye);
			if (Dot(to, to) < 30.0f * 30.0f) // never over the whole screen
				continue;
			if (d.mist)
			{
				const float t = (now - d.born) / d.life, size = d.size * (0.5f + 0.9f * t);
				quad(BT_MIST, lit(BloodColour(d.blood, 0, true), d.light), (1.0f - t) * 0.8f, d.pos, Mul(right, size), Mul(up, size));
				continue;
			}
			// drawn out along its flight
			const V3 way = Sub(d.vel, Mul(Unit(to), Dot(d.vel, Unit(to))));
			const float speed = Len(way), size = d.size * 0.5f;
			const V3 v = speed > 5 ? Mul(way, 1.0f / speed) : up, u = Unit(Cross(v, Unit(to)));
			const float longer = 1.0f + (speed > 400 ? 400.0f : speed) * 0.007f;
			quad(BT_DROP, lit(BloodColour(d.blood, 0, true), d.light), 1.0f, d.pos, Mul(u, size), Mul(v, size * longer));
		}
	}

	// the lumps, as DrawLump's triangles: fn(lump)
	template <typename Fn>
	void EachLump(Fn fn) const
	{
		for (const Lump& l : m_lumps)
			if (l.size > 0)
				fn(l);
	}

	int Count(int what) const
	{
		int n = 0;
		if (what == 0)
			for (const Mark& m : m_marks)
				n += m.half > 0;
		else if (what == 1)
			for (const Stream& m : m_streams)
				n += m.length > 0;
		else if (what == 2)
			for (const Pool& m : m_pools)
				n += m.size > 0;
		else if (what == 3)
			for (const Drop& m : m_drops)
				n += m.size > 0;
		else
			for (const Lump& m : m_lumps)
				n += m.size > 0;
		return n;
	}

private:
	template <typename T>
	void On(T& t)
	{
		t.ent = (short)host->hitEnt;
		t.was = t.ent != 0 ? host->Where(t.ent) : Vec(0, 0, 0);
	}
	template <typename T>
	bool Moved(const T& t) const
	{
		return t.ent != 0 && Len(Sub(host->Where(t.ent), t.was)) > 0.5f;
	}

	static float PoolSize(const Pool& p, float now) { return p.size * (1.0f - 0.85f * expf(-(now - p.born) / 7.0f)); }

	// a drop that falls into a pool leaves no mark of its own
	bool InPool(V3 at) const
	{
		for (const Pool& p : m_pools)
			if (p.size > 0 && fabsf(Dot(Sub(at, p.at), p.n)) < 2.0f && Len(Sub(at, p.at)) < PoolSize(p, now) * 0.95f)
				return true;
		return false;
	}

	Mark m_marks[MAX_MARKS];
	Stream m_streams[MAX_STREAMS];
	Pool m_pools[MAX_POOLS];
	Drop m_drops[MAX_DROPS];
	Lump m_lumps[MAX_LUMPS];
	unsigned int m_mark, m_big, m_small, m_stream, m_drop, m_lump;
	float m_lastDrip;
};
} // namespace h9gore
