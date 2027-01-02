// H9 gore: the blood a client shows, without the engine: drops in the air, splashes and sprays on walls and floors, streams that run down a
// wall, pools that grow under a body and dry, and lumps; feet that step in a pool and the prints they leave, and a red cloud in water
// (h9_gore_wade.h). The client (h9_gore.cpp) gives it a trace, a sound and a triangle; cl_dll/tests/gore_pic.cpp makes pictures of it
// with no game. Every list has a fixed length: the oldest goes for a new one.
#pragma once

#include "h9_gore_mesh.h"
#include "h9_gore_wade.h"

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
	BT_FOOT, // a boot's sole: a print of a bloody foot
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
	// the weather and water (h9_gore_wade.h); a host without them has none
	virtual bool Sky(V3 at) { (void)at; return false; }     // the sky is over this point
	virtual bool Puddle(V3 at) { (void)at; return false; }  // a rain puddle lies here
	virtual bool InWater(V3 at) { (void)at; return false; } // in water, slime or any liquid volume
	virtual void Ripple(V3 at, float radius, float height) { (void)at, (void)radius, (void)height; } // a ring in a liquid pool (the new renderer)
	int hitEnt = 0; // what the last trace that struck something struck; 0 the world
};

// A triangle of blood: its colour is tinted and lit, alpha 0..1 (the client has it in steps)
struct BloodCorner
{
	V3 at;
	float u, v;
};

const int MAX_BIG = 64, MAX_MARKS = MAX_BIG + 128, // small drops have their own part of the list: they never push a splash out
	MAX_STREAMS = 48, MAX_POOLS = 64, MAX_DROPS = 256, MAX_LUMPS = 48;
const float MARK_LIFE = 45.0f, POOL_LIFE = 45.0f, LUMP_LIFE = 30.0f, FADE = 6.0f;
const float PRINT_LIFE = MARK_LIFE * 2.5f; // bloody prints stay longer than a splash: they dry darker, and the rain washes them out sooner
// A pool grows from a puddle the moment it is made (POOL_START of its size across) and spreads fast in the first seconds, then slowly:
// about half its size at 1 s, 87 percent at 5 s, all of it by 20 s
const float POOL_START = 0.3f, POOL_SPREAD = 3.0f;
inline float PoolGrowth(float age) { return POOL_START + (1.0f - POOL_START) * (1.0f - expf(-(age > 0 ? age : 0.0f) / POOL_SPREAD)); }
// The pool a body that died bleeding lies in, its radius when it has spread: a man shot dead about 46 (92 units across), more for each
// part gone (a burst head, a limb) and for more wounds; `scale` the body's size against a man's (a monster's height and width)
inline float DeathPoolSize(float scale, int lost, int wounds)
{
	const float k = scale < 0.5f ? 0.5f : (scale > 2.2f ? 2.2f : scale);
	const int more = wounds > 1 ? (wounds - 1 > 4 ? 4 : wounds - 1) : 0;
	return (46.0f + 14.0f * (lost > 4 ? 4 : lost) + 4.0f * more) * k;
}
// the keys of the pools that belong to no body: a burst head's small ones round it (BurstPools), a limb's (LimbPool)
const int SATELLITE_KEY = -1000000, LIMB_KEY = -2000000, DRAG_KEY = -3000000;
const float SPLAT_STEP = 6.0f; // a fresh splash on the floor this big (half its size) is a puddle that gives bloody feet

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
	int body; // and which of his, where he has two (h9_gore.cpp: the entity), 0 not said
	V3 at, n, u;
	float size, reach[LID_POINTS];
	float born, kept; // the last time its body was seen
	V3 light;
	unsigned char tex, blood;
	short ent;
	V3 was;
	// the liquid pool's own (BloodShow::liquid): the dry clock, the life the weather has taken, how far a rain puddle has diluted it,
	// how much snow has covered it, where the sky is over it, and when that was last looked at
	float dry, wash, dilute, cover, looked;
	bool open, puddle;
	bool water;      // the body is in water: no pool, a red cloud (nextCloud)
	float nextCloud;
	bool satellite;  // a burst head's small pool round the body, taken into the body's own when they meet (Step)
	float fed;       // what drops that fell into it have added to its size
};
struct Drop
{
	V3 pos, vel;
	float size, born, life;
	V3 light;
	unsigned char blood;
	bool mist, marks;
	bool cloud; // blood in water: a slow red cloud that spreads
	bool streak; // it lands drawn out along its way (a spray's picture): a drop from somebody who runs, a spurt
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
	// h9_gore_wade.h. wade: feet that cross a fresh pool are bloody (cl_h9_gore_wade); footprints: and leave prints (cl_h9_gore_footprints);
	// liquid: the new renderer draws the pools as liquid (H9_BloodPoolsBegin), and the weather works on them. Off, the pools are as before
	bool wade = true, footprints = true, liquid = false;
	bool spurts = true, trails = true; // cl_h9_gore_spurts, cl_h9_gore_trails
	bool splashes = true;              // cl_h9_splashes: a foot in a fresh pool throws drops of it each step (SplashStrength)
	bool poolsElsewhere = false; // this frame's pools are drawn by the renderer: Draw leaves them out
	Weather weather;             // the amounts that fall and lie now (open and puddle unused)

	void Clear()
	{
		memset(m_marks, 0, sizeof(m_marks));
		memset(m_streams, 0, sizeof(m_streams));
		memset(m_pools, 0, sizeof(m_pools));
		memset(m_drops, 0, sizeof(m_drops));
		memset(m_lumps, 0, sizeof(m_lumps));
		memset(m_pulses, 0, sizeof(m_pulses));
		for (Print& p : m_prints)
			p = Print();
		for (Feet& f : m_feet)
			f = Feet();
		m_mark = m_big = m_small = m_stream = m_drop = m_lump = m_print = m_pulse = 0;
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
		d.mist = d.cloud = d.streak = false;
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

	// blood in water: a slow red cloud that spreads and fades
	void AddCloud(V3 at, V3 vel, float size, int blood)
	{
		if (blood == BLOOD_NONE || blood == BLOOD_OIL)
			return;
		AddDrop(at, vel, size, blood, false);
		Drop& d = m_drops[(m_drop - 1) % MAX_DROPS];
		d.mist = d.cloud = true;
		d.life = 5.0f + 0.25f * size;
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
		if (blood != BLOOD_NONE && blood != BLOOD_OIL && host->InWater(at))
		{
			// in water: no splash and no drop, a cloud that spreads
			for (int i = 0; i < (big ? 5 : 2); i++)
				AddCloud(Add(at, Mul(dir, 4.0f * i)), Add(Mul(dir, dice.Range(10, 30)), Vec(dice.Range(-6, 6), dice.Range(-6, 6), dice.Range(2, 10))), dice.Range(6, big ? 14.0f : 9.0f), blood);
			return;
		}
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
				const int runs = big ? 2 : (half > 6.5f ? 1 : 0); // wet wall spatter runs a short way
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
	void PoolUnder(int key, V3 middle, int blood, float size, bool old, int body = 0)
	{
		Pool* use = nullptr;
		for (Pool& p : m_pools)
			if (p.size > 0 && p.key == key)
			{
				if (Len(Sub(Vec(p.at.x, p.at.y, 0), Vec(middle.x, middle.y, 0))) < 48)
				{
					p.kept = now;
					p.body = body; // (a player who fell, then the body he left there)
					if (size > p.size)
					{
						p.size = size; // it lost more: the pool goes on growing
						if (!p.water)
							Reach(p);
					}
					return;
				}
				if (p.body == body || now - p.kept > 1.0f)
					p.key = 0; // the same one's next body, elsewhere; one that still lies there keeps its own
			}
		V3 at, n;
		const bool water = blood != BLOOD_NONE && blood != BLOOD_OIL && host->InWater(middle);
		if (water)
			at = middle, n = Vec(0, 0, 1), host->hitEnt = 0;
		else if (blood == BLOOD_NONE || !host->Trace(Add(middle, Vec(0, 0, 6)), Add(middle, Vec(0, 0, -40)), at, n) || n.z < 0.75f)
			return;
		for (Pool& p : m_pools)
			if (p.size <= 0)
			{
				use = &p;
				break;
			}
			else if (p.kept < now - 1.0f && (use == nullptr || p.kept < use->kept))
				use = &p; // never one whose body is in sight: that would take the next one's, and so on in every frame
		if (use == nullptr)
			return;
		Pool& p = *use;
		memset(&p, 0, sizeof(p));
		p.key = key;
		p.body = body;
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
		p.dry = (now - p.born) * 0.6f;
		p.looked = -100;
		p.satellite = key <= SATELLITE_KEY;
		p.water = water;
		if (water)
			return; // in water a cloud rises from the body instead (Step)
		Reach(p);
	}

	// how far the floor goes on each way from a pool's middle, as far as it can grow: not through a wall, not over an edge
	void Reach(Pool& p)
	{
		const V3 n = p.n, v = Cross(n, p.u);
		const float far1 = fminf(p.size * 1.7f + 8.0f, 150.0f), step = fmaxf(7.0f, far1 / 12.0f);
		for (int i = 0; i < LID_POINTS; i++)
		{
			const float a = 6.2831853f * i / LID_POINTS;
			const V3 way = Add(Mul(p.u, cosf(a)), Mul(v, sinf(a)));
			p.reach[i] = 0;
			V3 hit, hn;
			float most = far1;
			if (host->Trace(Add(p.at, Mul(n, 1.0f)), Add(Add(p.at, Mul(n, 1.0f)), Mul(way, most)), hit, hn))
				most = Len(Sub(hit, Add(p.at, Mul(n, 1.0f))));
			for (float d = step; d <= far1 + 0.01f; d += step)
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

	// The pool under a body that died bleeding, from the frame it is first seen dead: on the floor under its trunk (`trunk` up to `drop`
	// units over it), a puddle at once that goes on spreading. While the pool is young and the body still falls or slides, the pool
	// follows it, so it ends under where the body lies. False while there is no floor under it yet (in the air)
	bool BodyPool(int key, V3 trunk, int blood, float size, bool old, float drop, int body = 0)
	{
		if (blood == BLOOD_NONE)
			return false;
		V3 at, n;
		if (!(blood != BLOOD_OIL && host->InWater(trunk)))
		{
			if (!host->Trace(trunk, Add(trunk, Vec(0, 0, -drop)), at, n) || n.z < 0.75f)
				return HasPool(key, trunk);
			for (Pool& p : m_pools)
				if (p.size > 0 && p.key == key && !p.water && now - p.born < 4.0f && (p.body == body || now - p.kept > 0.05f)) // not under another body of his
				{
					const V3 d = Sub(Vec(at.x, at.y, 0), Vec(p.at.x, p.at.y, 0));
					if (Len(d) > 6.0f && Len(d) < 160.0f)
					{
						p.at = Add(at, Mul(n, 0.1f));
						p.n = n;
						On(p);
						p.light = host->Light(Add(at, Vec(0, 0, 2)));
						if (size > p.size)
							p.size = size;
						Reach(p);
					}
					break;
				}
			trunk = Add(at, Vec(0, 0, 8));
		}
		PoolUnder(key, trunk, blood, size, old, body);
		return HasPool(key, trunk);
	}

	bool HasPool(int key, V3 middle) const
	{
		for (const Pool& p : m_pools)
			if (p.size > 0 && p.key == key && Len(Sub(Vec(p.at.x, p.at.y, 0), Vec(middle.x, middle.y, 0))) < 48)
				return true;
		return false;
	}

	// A hit's spurt from the entry wound at `at`: out of it along `out` (the wound's normal, toward the shooter) and a little back along the
	// shot. Small drops that fall and splat, a little mist; a heavy hit pulses 2 or 3 times over about a second (Step), each weaker
	void Spurt(V3 at, V3 out, V3 shot, float force, int blood, unsigned int seed)
	{
		if (!spurts || blood == BLOOD_NONE)
			return;
		const float k = SpurtStrength(force);
		EmitSpurt(at, out, shot, k, blood, seed);
		const int more = SpurtPulses(force) - 1;
		if (more <= 0)
			return;
		Pulse& p = m_pulses[m_pulse++ % MAX_PULSES];
		p.at = at;
		p.out = out;
		p.shot = shot;
		p.strength = k * 0.6f;
		p.next = now + PULSE_GAP;
		p.left = more;
		p.blood = (unsigned char)blood;
		p.seed = seed;
	}

	// A wounded body that moves: drops under it, more the worse it is hurt (0..1) and the faster it goes, drawn out the way it goes; badly
	// hurt and moving, a thin smeared trail on the floor too. key its entity, at its middle, feet under its soles, vel its speed
	void Trail(int key, V3 at, V3 feet, V3 vel, float hurt, int blood)
	{
		if (!trails || blood == BLOOD_NONE || hurt <= 0)
			return;
		Feet* f = FeetOf(key);
		const float speed = Len(Vec(vel.x, vel.y, 0)), gap = DripGap(hurt, speed);
		if (f->nextDrip > now + 2.0f)
			f->nextDrip = now;
		if (gap > 0 && now >= f->nextDrip)
		{
			Dice dice((unsigned int)(now * 1000.0f) + (unsigned int)key * 7u);
			f->nextDrip = now + gap * dice.Range(0.7f, 1.3f);
			AddDrop(Add(at, Vec(dice.Range(-7, 7), dice.Range(-7, 7), dice.Range(-10, 4))), Add(Mul(Vec(vel.x, vel.y, 0), 0.5f), Vec(dice.Range(-6, 6), dice.Range(-6, 6), 0)),
				dice.Range(0.35f, 0.6f), blood, true);
			m_drops[(m_drop - 1) % MAX_DROPS].streak = speed > 60.0f;
		}
		if (hurt >= TRAIL_HURT && speed > 40.0f)
		{
			if (Len(Sub(feet, f->trail)) > 60.0f)
				f->trail = feet;
			else if (Len(Sub(feet, f->trail)) > 22.0f)
			{
				LayStreak(f->trail, feet, blood, 0.3f, 0.6f);
				f->trail = feet;
			}
		}
		else
			f->trail = feet;
	}

	// A body on the floor that moves along it (a ragdoll or a body dragged or sliding): a streak along its way
	void Drag(int key, V3 under, int blood)
	{
		if (!trails || blood == BLOOD_NONE || blood == BLOOD_OIL)
			return;
		Feet* f = FeetOf(DRAG_KEY - key);
		f->seen = now;
		const float d = Len(Sub(under, f->trail));
		if (d > 48.0f || f->trail.x == 0)
			f->trail = under;
		else if (d > 8.0f)
		{
			LayStreak(f->trail, under, blood, 0.65f, 1.6f);
			f->trail = under;
		}
	}

	// A burst head: small pools round where it burst, which the body's own pool takes in as it grows (Step). key: the body's
	void BurstPools(int key, V3 at, int blood, unsigned int seed)
	{
		if (blood == BLOOD_NONE)
			return;
		Dice dice(seed ^ 0x51u);
		for (int i = 0; i < 3; i++)
		{
			const float a = dice.Range(0, 6.2831853f), d = dice.Range(14, 34);
			PoolUnder(SATELLITE_KEY - (int)((unsigned int)key % 1000u) * 4 - i, Add(at, Vec(cosf(a) * d, sinf(a) * d, 0)), blood, dice.Range(10, 15), false);
		}
	}

	// A limb that came to rest: a small pool where it lies (key: one for the limb), kept while it is called
	// (in a body's pool it needs none: that takes it in, and it was made anew in every frame)
	void LimbPool(int key, V3 at, int blood, float size)
	{
		for (const Pool& p : m_pools)
			if (Takes(p, at, blood, size))
				return;
		PoolUnder(LIMB_KEY - key, at, blood, size, false);
	}

	// a body's pool takes in a small one there that reaches this far
	bool Takes(const Pool& b, V3 at, int blood, float reach) const
	{
		return b.size > 0 && !b.satellite && !b.water && b.blood == blood && fabsf(Dot(Sub(at, b.at), b.n)) < 8.0f && Len(Sub(at, b.at)) < PoolSize(b, now) + reach;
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
		for (Pulse& p : m_pulses)
			if (p.left > 0 && now >= p.next)
			{
				EmitSpurt(p.at, p.out, p.shot, p.strength, p.blood, p.seed + (unsigned int)p.left * 31u);
				p.left--;
				p.next = now + PULSE_GAP;
				p.strength *= 0.65f;
			}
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
				d.vel = Mul(d.vel, 1.0f - (d.cloud ? 0.6f : 2.5f) * (seconds < 0.1f ? seconds : 0.1f));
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
					Pool* into = PoolAt(at);
					if (d.blood != BLOOD_OIL && host->InWater(at))
						AddCloud(at, Vec(0, 0, 4), d.size * 5.0f, d.blood);
					else if (into == nullptr)
						Splash(at, n, Unit(d.vel), d.size * 3.4f, d.blood, seed, d.streak && Len(d.vel) > 60.0f);
					else
					{
						// a stump's gush, or anything that drips into it, feeds the pool
						if (into->fed < into->size * 0.6f)
							into->fed += d.size * 0.35f;
						if (liquid)
							host->Ripple(at, 2.0f + d.size * 2.0f, 0.25f + d.size * 0.4f);
					}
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
		{
			if (p.size <= 0)
				continue;
			if (now - p.kept + p.wash > POOL_LIFE * life || Moved(p))
			{
				p.size = 0;
				continue;
			}
			if (p.water)
			{
				// a body in water: a cloud from it now and then, for a while
				if (now - p.kept < 1.5f && now - p.born < 25.0f && now >= p.nextCloud)
				{
					p.nextCloud = now + 0.7f;
					Dice dice((unsigned int)(now * 100.0f) + (unsigned int)p.key);
					AddCloud(Add(p.at, Vec(dice.Range(-8, 8), dice.Range(-8, 8), dice.Range(-4, 4))), Vec(dice.Range(-5, 5), dice.Range(-5, 5), dice.Range(1, 6)), dice.Range(9, 15), p.blood);
				}
				continue;
			}
			if (!liquid)
			{
				p.dry = (now - p.born) * 0.6f; // BloodColour's clock as it always was
				continue;
			}
			if (now - p.looked > 1.0f)
			{
				// where the sky is over it and whether a rain puddle touches it, once a second
				p.looked = now;
				p.open = host->Sky(Add(p.at, Mul(p.n, 4.0f)));
				p.puddle = false;
				if (p.open && weather.water > 0.25f)
				{
					float out[LID_POINTS];
					Outline(p, out);
					const V3 v = Cross(p.n, p.u);
					for (int i = 0; i < LID_POINTS && !p.puddle; i += 4)
					{
						const float a = 6.2831853f * i / LID_POINTS;
						p.puddle = host->Puddle(Add(p.at, Mul(Add(Mul(p.u, cosf(a)), Mul(v, sinf(a))), out[i] + 4.0f)));
					}
					p.puddle = p.puddle || host->Puddle(p.at);
				}
			}
			const Weather w = Here(p.open, p.puddle);
			p.dry += seconds * 0.6f * DrySpeed(w);
			p.wash += seconds * (WashSpeed(w) - 1.0f);
			if (p.puddle)
				p.dilute = Clamp01(p.dilute + seconds / 25.0f);
			if (p.open && GroundOf(w) == GROUND_SNOW)
				p.cover = Clamp01(p.cover + seconds * weather.snowing / 90.0f);
			// rain falling on it rings it, a few drops a second, more in a downpour
			const float rain = p.open && GroundOf(w) != GROUND_SNOW ? Clamp01(weather.rain) : 0.0f;
			if (rain > 0.05f)
			{
				Dice dice((unsigned int)(now * 1000.0f) + (unsigned int)p.key * 7919u);
				const float size = PoolSize(p, now);
				if (dice.Range(0, 1) < seconds * rain * (4.0f + size * 0.3f))
				{
					const float a = dice.Range(0, 6.2831853f), r = size * sqrtf(dice.Range(0, 1)) * 0.85f;
					host->Ripple(Add(p.at, Add(Mul(p.u, cosf(a) * r), Mul(Cross(p.n, p.u), sinf(a) * r))), 1.5f, 0.5f + 0.5f * rain);
				}
			}
		}
		// a burst head's small pools go into the body's pool where they meet it
		for (Pool& s : m_pools)
		{
			if (s.size <= 0 || !s.satellite || s.water)
				continue;
			for (const Pool& b : m_pools)
				if (Takes(b, s.at, s.blood, 0.5f * PoolSize(s, now)))
				{
					Pool& big = const_cast<Pool&>(b);
					big.fed += s.size * 0.5f;
					s.size = 0;
					break;
				}
		}
		for (Print& q : m_prints)
		{
			if (q.strength <= 0)
				continue;
			const Weather w = Here(q.open, false);
			q.wash += seconds * (WashSpeed(w) - 1.0f);
			if (now - q.born + q.wash > PRINT_LIFE * life)
				q.strength = 0;
		}
	}

	// ---- feet

	// A body's feet this frame (a living player, monster or NPC): key its entity, `feet` under its soles, size 1 a man (a big monster more:
	// bigger prints, further apart). A fresh pool or a big fresh splash on the floor under them: a squelch, a few drops kicked up, a smear
	// through it, rings, and bloody feet; then a print every STRIDE units while the steps last. A clean rain puddle rinses them. crawl: a
	// creature that drags itself or has no feet that matter leaves smears instead of prints. soles: false for a model without feet, a vehicle worn as
	// a player model (h9_feet_calc.h), which leaves no prints. Speed is from where it is, frame to frame.
	// His feet forget everything (bloody boots, the trail): he died, or came back.
	void Forget(int key)
	{
		for (Feet& f : m_feet)
			if (f.key == key)
				f = Feet();
	}

	void Walk(int key, V3 feet, float size, bool crouch, bool crawl = false, bool soles = true)
	{
		if (!wade)
			return;
		Feet* f = FeetOf(key);
		const float since = now - f->seen;
		const V3 was = f->last;
		Footfall fall;
		const bool stepped = f->Go(feet, now, size, fall);
		const float moved = Len(Sub(Vec(feet.x, feet.y, 0), Vec(was.x, was.y, 0)));
		const float speed = since > 0 && since < 0.5f && moved < 100.0f ? moved / since : 0.0f;

		const Pool* in = nullptr;
		float wet = 0;
		int give = 0;
		for (const Pool& p : m_pools)
		{
			if (p.size <= 0 || p.water)
				continue;
			float out[LID_POINTS];
			Outline(p, out);
			if (InOutline(feet, p.at, p.n, p.u, out, LID_POINTS, 1e9f, 12.0f))
			{
				in = &p;
				wet = Wetness(p.dry);
				give = StepsFrom(wet, f->steps);
				break;
			}
		}
		if (in == nullptr)
			for (const Mark& m : m_marks)
			{
				if (m.half < SPLAT_STEP || m.n.z < 0.7f || fabsf(Dot(Sub(feet, m.at), m.n)) > 12.0f)
					continue;
				const V3 d = Sub(feet, m.at);
				if (Len(Sub(d, Mul(m.n, Dot(d, m.n)))) < m.half * 0.7f && Fresh(Wetness(now - m.born)))
				{
					// big fresh spatter on the floor is a puddle too: fewer steps
					wet = Wetness(now - m.born);
					give = SplatSteps(f->steps);
					f->blood = m.blood;
					f->dry = now - m.born;
					break;
				}
			}
		const bool fresh = Fresh(wet);
		if (fresh && in != nullptr)
		{
			if (!f->inPool)
			{
				Dice dice((unsigned int)(now * 977.0f) + (unsigned int)key);
				host->Sound(SND_SPLAT, feet, 0.2f, 104 + dice.Next() % 12);
				for (int i = 0; i < (splashes ? 3 : 0); i++)
					AddDrop(Add(feet, Vec(0, 0, 1)), Vec(dice.Range(-40, 40), dice.Range(-40, 40), dice.Range(60, 110)), dice.Range(0.35f, 0.6f), in->blood, true);
				if (liquid)
					host->Ripple(feet, 8.0f * size + 2.0f, 1.2f * wet);
				f->sound = now;
			}
			else if (stepped)
			{
				// each step in it splashes: drops of its own blood, more and higher at a run, hardly any crouched, and a ring
				const float k = splashes ? SplashStrength(speed, crouch, false) : 0.0f;
				Dice dice((unsigned int)(now * 613.0f) + (unsigned int)key * 31u);
				const int drops = SplashDrops(k) * 3 / 4;
				for (int i = 0; i < drops; i++)
					AddDrop(Add(feet, Vec(0, 0, 1)), Vec(dice.Range(-30, 30) * (0.6f + k), dice.Range(-30, 30) * (0.6f + k), dice.Range(35, 60) + 90.0f * k),
						dice.Range(0.3f, 0.5f), in->blood, true);
				if (liquid && k > 0.05f)
					host->Ripple(feet, 6.0f * size + 3.0f, (0.6f + 0.8f * k) * wet);
				if (now - f->sound > 0.25f)
				{
					host->Sound(SND_DRIP, feet, 0.08f + 0.08f * k, 96 + (int)(now * 31.0f) % 14);
					f->sound = now;
				}
			}
			f->blood = in->blood;
			f->dry = in->dry;
			// a smear through it, the way he goes
			if (speed > 20.0f && Len(Sub(feet, f->smear)) > 10.0f)
			{
				if (Len(Sub(feet, f->smear)) < 40.0f)
					LaySmear(*in, f->smear, feet, size);
				f->smear = feet;
			}
			if (liquid)
			{
				const float ring = WakeRing(speed, now - f->ripple, Len(Sub(feet, f->rippleAt)));
				if (ring > 0)
				{
					host->Ripple(feet, 5.0f * size + 4.0f, ring * wet);
					f->ripple = now;
					f->rippleAt = feet;
				}
			}
		}
		else
			f->smear = feet;
		if (fresh)
			f->steps = give;
		f->inPool = fresh && in != nullptr;
		if (!stepped || f->inPool)
			return;
		if (weather.water > 0.25f && host->Puddle(fall.at))
			f->steps = Rinse(f->steps);
		if (f->steps <= 0)
			return;
		if (footprints && soles)
		{
			if (crawl)
				LayStreak(f->trail.x == 0 && f->trail.y == 0 ? fall.at : f->trail, fall.at, f->blood, PrintStrength(f->steps) * 0.8f, 2.0f * size);
			else
				LayPrint(*f, fall, crouch, size);
		}
		f->trail = fall.at;
		f->steps--;
	}

	const Print* PrintAt(int k) const { return k >= 0 && k < MAX_PRINTS ? &m_prints[k] : nullptr; }

	// the bloody steps a body has left, 0 none
	int StepsOf(int key) const
	{
		for (const Feet& f : m_feet)
			if (f.key == key && f.steps > 0)
				return f.steps;
		return 0;
	}
	const Feet* FeetFor(int key) const
	{
		for (const Feet& f : m_feet)
			if (f.key == key && f.steps > 0 && now - f.seen < 0.5f)
				return &f;
		return nullptr;
	}
	void GiveSteps(int key, int steps, int blood)
	{
		Feet* f = FeetOf(key);
		f->steps = steps;
		f->blood = (unsigned char)blood;
		f->dry = 0;
	}
	template <typename Fn>
	void EachFeet(Fn fn) const
	{
		for (const Feet& f : m_feet)
			if (f.key != 0 && f.steps > 0 && now - f.seen < 0.5f)
				fn(f);
	}

	// ---- the new renderer's (h9_gore.cpp hands them to ref_gl.dll)

	struct Liquid
	{
		int key;
		V3 at, n, u;
		float rad[LID_POINTS]; // its outline, each way round
		V3 colour;             // lit
		float alpha, wet, gloss, dilute, cover, acid;
		int ground, blood;
	};
	// each pool to draw as liquid: fn(const Liquid&)
	template <typename Fn>
	void EachLiquid(Fn fn) const
	{
		for (const Pool& p : m_pools)
		{
			if (p.size <= 0 || p.water)
				continue;
			Liquid q;
			q.key = p.key;
			q.at = p.at;
			q.n = p.n;
			q.u = p.u;
			Outline(p, q.rad);
			const float left = POOL_LIFE * life - (now - p.kept) - p.wash;
			const Weather w = Here(p.open, p.puddle);
			q.colour = Vec(BloodColour(p.blood, p.dry, false).x * p.light.x, BloodColour(p.blood, p.dry, false).y * p.light.y, BloodColour(p.blood, p.dry, false).z * p.light.z);
			q.alpha = left < FADE ? left / FADE : 1.0f;
			q.wet = p.blood == BLOOD_OIL ? fmaxf(Wetness(p.dry), 0.6f) : Wetness(p.dry);
			q.gloss = Gloss(w);
			q.dilute = p.dilute;
			q.cover = p.cover;
			q.acid = p.open ? Clamp01(weather.acid) * Clamp01(weather.rain + weather.water) : 0.0f;
			q.ground = GroundOf(w);
			q.blood = p.blood;
			fn(q);
		}
	}

	// what is wet and glossy and lies flat on the floor: fresh prints and smears, and fresh splashes on the floor. fn(tex, at, u, v, wet):
	// the picture's corners are at -u-v .. +u+v as Draw has them, u its right, v its up
	template <typename Fn>
	void EachWet(Fn fn) const
	{
		for (const Print& q : m_prints)
		{
			const float age = now - q.born;
			if (q.strength <= 0 || age > PRINT_WET)
				continue;
			V3 u, v;
			PrintAxes(q, u, v);
			fn(q.smear ? (int)BT_STREAM : (int)BT_FOOT, q.at, u, v, (1.0f - age / PRINT_WET) * q.strength * Gloss(Here(q.open, false)));
		}
		for (const Mark& m : m_marks)
		{
			if (m.half < 4.0f || m.n.z < 0.7f)
				continue;
			const float wet = Wetness(now - m.born);
			if (wet > 0.05f)
				fn(m.tex, m.at, Mul(m.u, m.half), Mul(Cross(m.n, m.u), m.halfUp), wet * Gloss(Here(false, false)));
		}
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
				if (p.size <= 0 || p.water || poolsElsewhere)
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
			// the prints of bloody feet, and the smears through the pools, over them
			for (const Print& q : m_prints)
			{
				if (q.strength <= 0)
					continue;
				const float age = now - q.born, left = PRINT_LIFE * life - age - q.wash;
				V3 c = lit(BloodColour(q.blood, q.dry + age, false), q.light);
				if (q.smear)
					c = Mul(c, 0.62f);
				V3 u, v;
				PrintAxes(q, u, v);
				quad(q.smear ? BT_STREAM : BT_FOOT, c, q.strength * (left < FADE ? left / FADE : 1.0f), q.at, u, v);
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
			if (d.cloud)
			{
				// it spreads and thins out in the water
				const float t = (now - d.born) / d.life, size = d.size * (0.6f + 1.8f * sqrtf(t));
				quad(BT_MIST, lit(BloodColour(d.blood, 0, false), d.light), (1.0f - t) * (t < 0.08f ? t / 0.08f : 1.0f) * 0.7f, d.pos, Mul(right, size), Mul(up, size));
				continue;
			}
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

	// the radius of a body's pool now (0: it has none), and its middle
	float PoolRadius(int key, V3* middle = nullptr) const
	{
		for (const Pool& p : m_pools)
			if (p.size > 0 && p.key == key)
			{
				if (middle != nullptr)
					*middle = p.at;
				return PoolSize(p, now);
			}
		return 0.0f;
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
		else if (what == 5)
			for (const Print& m : m_prints)
				n += m.strength > 0 && !m.smear;
		else if (what == 6)
			for (const Drop& m : m_drops)
				n += m.size > 0 && m.cloud;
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

	static float PoolSize(const Pool& p, float now)
	{
		const float most = p.size * 1.6f, s = p.size + p.fed;
		return (s < most ? s : most) * PoolGrowth(now - p.born);
	}

	// a drop that falls into a pool leaves no mark of its own
	bool InPool(V3 at) const { return const_cast<BloodShow*>(this)->PoolAt(at) != nullptr; }
	Pool* PoolAt(V3 at)
	{
		for (Pool& p : m_pools)
			if (p.size > 0 && !p.water && fabsf(Dot(Sub(at, p.at), p.n)) < 2.0f && Len(Sub(at, p.at)) < PoolSize(p, now) * 0.95f)
				return &p;
		return nullptr;
	}

	// The outline as the liquid pool has it: its size now, each way a little more or less (by its key), never past the floor's reach
	void Outline(const Pool& p, float* out) const
	{
		const float r = PoolSize(p, now) * (1.0f + 0.45f * p.dilute);
		Dice dice((unsigned int)p.key * 131u + 7u);
		// lobes where it ran further, and a little unevenness on them
		const float p2 = dice.Range(0, 6.2831853f), p3 = dice.Range(0, 6.2831853f), k2 = dice.Range(0.06f, 0.15f), k3 = dice.Range(0.04f, 0.09f);
		for (int i = 0; i < LID_POINTS; i++)
		{
			const float a = 6.2831853f * i / LID_POINTS;
			const float k = r * (1.0f + k2 * sinf(2 * a + p2) + k3 * sinf(3 * a + p3)) * dice.Range(0.93f, 1.04f);
			out[i] = k < p.reach[i] ? k : p.reach[i];
		}
	}

	Weather Here(bool open, bool puddle) const
	{
		Weather w = weather;
		w.open = open;
		w.puddle = puddle;
		return w;
	}

	Feet* FeetOf(int key)
	{
		Feet* use = &m_feet[0];
		for (Feet& f : m_feet)
		{
			if (f.key == key)
				return &f;
			if (f.key == 0 || now - f.seen > 2.0f || f.seen > now)
			{
				if (!(use->key == 0 || now - use->seen > 2.0f || use->seen > now))
					use = &f;
			}
			else if (use->key != 0 && now - use->seen <= 2.0f && f.seen < use->seen)
				use = &f;
		}
		*use = Feet();
		use->key = key;
		return use;
	}

	void PrintAxes(const Print& q, V3& u, V3& v) const
	{
		const float wide = (q.smear ? FOOT_WIDE * 1.3f : FOOT_WIDE) * q.size, longer = FOOT_LONG * q.length * q.size;
		u = Mul(Unit(Cross(q.fwd, q.n)), q.left ? -wide : wide); // the left foot is the right one's mirror
		v = Mul(q.fwd, longer);
	}

	void LayPrint(const Feet& f, const Footfall& fall, bool crouch, float size)
	{
		V3 at, n;
		if (!host->Trace(Add(fall.at, Vec(0, 0, 4)), Add(fall.at, Vec(0, 0, -24)), at, n) || n.z < 0.7f || InPool(at))
			return;
		Print& q = m_prints[m_print++ % MAX_PRINTS];
		q = Print();
		V3 fwd = Vec(cosf(fall.yaw), sinf(fall.yaw), 0);
		q.fwd = Unit(Sub(fwd, Mul(n, Dot(fwd, n))));
		q.n = n;
		q.at = Add(at, Mul(n, 0.14f + 0.004f * (m_print % 8)));
		q.born = now;
		q.strength = PrintStrength(f.steps);
		q.length = PrintLength(fall.speed, crouch);
		q.size = size;
		q.dry = f.dry;
		q.blood = f.blood;
		q.left = fall.left;
		q.open = weather.rain + weather.snowing > 0 && host->Sky(Add(at, Vec(0, 0, 4)));
		q.light = host->Light(Add(at, Vec(0, 0, 2)));
	}

	void EmitSpurt(V3 at, V3 out, V3 shot, float k, int blood, unsigned int seed)
	{
		Dice dice(seed ^ 0x7a11u);
		const V3 way = Unit(Add(Add(Mul(Unit(out), 0.85f), Mul(Unit(shot), -0.25f)), Vec(0, 0, 0.15f)));
		const int n = 4 + (int)(k * 6.0f);
		for (int i = 0; i < n; i++)
		{
			const V3 v = Add(Mul(way, dice.Range(45, 115) * (0.5f + 0.5f * k)), Vec(dice.Range(-16, 16), dice.Range(-16, 16), dice.Range(-6, 20)));
			AddDrop(Add(at, Mul(way, 1.0f)), v, dice.Range(0.4f, 0.65f + 0.35f * k), blood, i % 2 == 0);
			m_drops[(m_drop - 1) % MAX_DROPS].streak = true;
		}
		AddMist(Add(at, Mul(way, 2.0f)), Mul(way, dice.Range(20, 45)), 3.0f + 4.0f * k, blood);
	}

	// a thin smear on the floor from `from` to `to`
	void LayStreak(V3 from, V3 to, int blood, float strength, float wide)
	{
		const V3 mid = Mul(Add(from, to), 0.5f);
		V3 at, n;
		if (!host->Trace(Add(mid, Vec(0, 0, 8)), Add(mid, Vec(0, 0, -30)), at, n) || n.z < 0.7f || InPool(at))
			return;
		const V3 way = Sub(to, from), flat = Sub(way, Mul(n, Dot(way, n)));
		if (Len(flat) < 1.0f)
			return;
		Print& q = m_prints[m_print++ % MAX_PRINTS];
		q = Print();
		q.fwd = Unit(flat);
		q.n = n;
		q.at = Add(at, Mul(n, 0.16f));
		q.born = now;
		q.strength = strength;
		q.size = wide * 0.5f;
		q.length = Len(flat) / (2.0f * FOOT_LONG * q.size) * 0.9f;
		q.blood = (unsigned char)blood;
		q.smear = true;
		q.light = host->Light(Add(at, Vec(0, 0, 2)));
	}

	void LaySmear(const Pool& p, V3 from, V3 to, float size)
	{
		const V3 way = Sub(to, from);
		const V3 flat = Sub(way, Mul(p.n, Dot(way, p.n)));
		if (Len(flat) < 1.0f)
			return;
		Print& q = m_prints[m_print++ % MAX_PRINTS];
		q = Print();
		q.fwd = Unit(flat);
		q.n = p.n;
		const V3 mid = Mul(Add(from, to), 0.5f);
		q.at = Add(Sub(mid, Mul(p.n, Dot(Sub(mid, p.at), p.n))), Mul(p.n, 0.2f));
		q.born = now;
		q.strength = 0.75f;
		q.length = Len(flat) / (2.0f * FOOT_LONG * size) + 0.6f;
		q.size = size;
		q.dry = p.dry;
		q.blood = p.blood;
		q.smear = true;
		q.open = p.open;
		q.light = p.light;
	}

	Mark m_marks[MAX_MARKS];
	Stream m_streams[MAX_STREAMS];
	Pool m_pools[MAX_POOLS];
	Drop m_drops[MAX_DROPS];
	Lump m_lumps[MAX_LUMPS];
	struct Pulse
	{
		V3 at, out, shot;
		float strength, next;
		int left;
		unsigned char blood;
		unsigned int seed;
	};
	static const int MAX_PULSES = 8;
	Pulse m_pulses[MAX_PULSES];
	Print m_prints[MAX_PRINTS];
	Feet m_feet[MAX_FEET];
	unsigned int m_mark, m_big, m_small, m_stream, m_drop, m_lump, m_print, m_pulse;
	float m_lastDrip;
};
// The switches as the client's cvars give them (h9_gore.cpp): gore is cl_h9_gore, and 0 turns every part off; liquid is whether the
// renderer draws the pools as liquid this frame (h9_nr_bloodpools, h9_newrenderer, h9_nr_water) and needs cl_h9_gore_wade as well
inline void Switch(BloodShow& b, int gore, bool spurts, bool trails, bool footprints, bool wade, bool liquid)
{
	const bool on = gore >= 1;
	b.spurts = on && spurts;
	b.trails = on && trails;
	b.wade = on && wade;
	b.footprints = on && wade && footprints;
	b.liquid = on && wade && liquid;
}
} // namespace h9gore
