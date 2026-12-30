// The weather's client arithmetic without a game (h9_weather_calc.h): the message, the blend, the columns over a made-up town, the drops, the budgets, the fog.
#include "../h9_weather_calc.h"
#include "../h9_weather_screen_calc.h"

#include <stdio.h>
#include <vector>

using namespace wx;

static int bad = 0;
static void Check(const char* what, bool ok)
{
	printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
	bad += !ok;
}

// Boxes under a sky at 2000, over a ground at 0: houses, a bridge, a ship that comes, a pool.
struct Town : Tracer
{
	struct B { V3 lo, hi; };
	std::vector<B> boxes;
	float sky = 2000;
	bool Solid(const V3& p) const
	{
		if (p.z <= 0)
			return true;
		for (const B& b : boxes)
			if (p.x >= b.lo.x && p.x <= b.hi.x && p.y >= b.lo.y && p.y <= b.hi.y && p.z >= b.lo.z && p.z <= b.hi.z)
				return true;
		return false;
	}
	bool Trace(const V3& a, const V3& b, V3& hit, bool& isSky, bool& inside) override
	{
		if (Solid(a) || a.z >= sky)
		{
			inside = true;
			hit = a;
			return true;
		}
		const bool up = b.z > a.z;
		float z = up ? sky : 0.0f;
		isSky = up;
		for (const B& x : boxes)
		{
			if (a.x < x.lo.x || a.x > x.hi.x || a.y < x.lo.y || a.y > x.hi.y)
				continue;
			if (up && x.lo.z >= a.z && x.lo.z < z)
			{
				z = x.lo.z;
				isSky = false;
			}
			if (!up && x.hi.z <= a.z && x.hi.z > z)
				z = x.hi.z;
		}
		hit = V3(a.x, a.y, z);
		return true;
	}
	bool Water(const V3& p) override { return p.x > 600 && p.x < 900 && p.y > 600 && p.y < 900 && p.z < 40; }
};

// The town with brush entities the world's own traces do not know (as the engine's physents leave the hive's bay gates out): each is a box, traced
// as h9_weather.cpp traces a brush model. `blindDown`: a line going down does not meet them.
struct Port : Town
{
	std::vector<Brush> list;
	bool blindDown = false;
	static float Enter(const Brush& br, const V3& a, const V3& b, bool& in)
	{
		in = a.x >= br.lo.x && a.x <= br.hi.x && a.y >= br.lo.y && a.y <= br.hi.y && a.z >= br.lo.z && a.z <= br.hi.z;
		if (in)
			return 0;
		float t0 = 0, t1 = 1;
		const float A[3] = {a.x, a.y, a.z}, D[3] = {b.x - a.x, b.y - a.y, b.z - a.z}, LO[3] = {br.lo.x, br.lo.y, br.lo.z}, HI[3] = {br.hi.x, br.hi.y, br.hi.z};
		for (int k = 0; k < 3; k++)
		{
			if (fabsf(D[k]) < 1e-6f)
			{
				if (A[k] < LO[k] || A[k] > HI[k])
					return 1;
				continue;
			}
			float u = (LO[k] - A[k]) / D[k], v = (HI[k] - A[k]) / D[k];
			if (u > v)
			{
				const float s = u;
				u = v;
				v = s;
			}
			t0 = fmaxf(t0, u);
			t1 = fminf(t1, v);
			if (t0 > t1)
				return 1;
		}
		return t0;
	}
	bool Trace(const V3& a, const V3& b, V3& hit, bool& isSky, bool& inside) override
	{
		Town::Trace(a, b, hit, isSky, inside);
		if (inside)
			return true;
		const float whole = (b - a).Len();
		float frac = whole > 0 ? (hit - a).Len() / whole : 1.0f;
		const bool down = b.z < a.z;
		const int which = NearestBrush(list, a, b, frac, inside, [&](const Brush& br, float& f, bool& in) {
			f = down && blindDown ? 1.0f : Enter(br, a, b, in);
		});
		if (which < 0)
			return true;
		hit = inside ? a : a + (b - a) * frac;
		isSky = false;
		return true;
	}
};

int main()
{

	printf("the map's own rain (MapFallsHere):\n");
	Check("no map rain: nothing yields", !MapFallsHere(0, true) && !MapFallsHere(0, false));
	Check("mode 0 (F_MAPFALLS): yields everywhere", MapFallsHere(F_MAPFALLS, false) && MapFallsHere(F_MAPFALLS, true));
	Check("mode 2 where the map's rain is seen: yields", MapFallsHere(F_MAPFALLS | F_MAPNEAR, true));
	Check("mode 2 where it is not: draws its own", !MapFallsHere(F_MAPFALLS | F_MAPNEAR, false));
	{
		OwnFalls few, many, edge;
		for (int i = 0; i < 50; i++)
		{
			few.Count(12);
			many.Count(150);
		}
		Check("a dozen drops of the map's own round the eye are no rain, 150 are", !few.here && many.here);
		for (int i = 0; i < 100; i++)
			edge.Count(60);
		for (int i = 0; i < 100; i++)
			edge.Count(30);
		const bool held = edge.here;
		for (int i = 0; i < 100; i++)
			edge.Count(5);
		Check("at the edge it holds, and lets go when the drops are gone", held && !edge.here);
	}
	Check("F_MAPNEAR alone is no map rain", !MapFallsHere(F_MAPNEAR, true));
	{
		// the flags past the eighth (F_STORMY) come in a 14th byte; F_MAPNEAR keeps the eighth, and a message of 13 has none past it
		const unsigned char b14[MSG_BYTES_MORE] = {SANDSTORM, 255, 255, 255, 84, 220, 0, 10, F_MATCH | F_MAPFALLS | F_MAPNEAR, 1, 0, 0, TINT_SAND, F_STORMY >> 8};
		const Message m14 = Decode(b14, MSG_BYTES_MORE), m13 = Decode(b14, MSG_BYTES);
		Check("F_STORMY and F_MAPNEAR are distinct bits, F_STORMY past the byte of eight", (F_STORMY & F_MAPNEAR) == 0 && F_STORMY > 255 && F_MAPNEAR < 256);
		Check("a 14-byte message brings F_STORMY beside F_MAPNEAR", m14.flags == (F_MATCH | F_MAPFALLS | F_MAPNEAR | F_STORMY) && !SandHeld(m14.flags) &&
			MapFallsHere(m14.flags, true) && !MapFallsHere(m14.flags, false));
		Check("a 13-byte message (an older plugin) has no F_STORMY", m13.flags == (F_MATCH | F_MAPFALLS | F_MAPNEAR) && SandHeld(m13.flags));
	}
	printf("the message\n");
	{
		const unsigned char b[MSG_BYTES] = {SNOW, 153, 255, 128, 64 - 7, 255, 64, 90, F_BREATH | F_MATCH, 9, 255, 51, 0};
		const Message m = Decode(b);
		Check("snow: amount, temperature, wind, time and flags come out as they went in", fabsf(m.to.snow - 0.6f) < 0.01f && m.to.rain == 0 && m.to.temp == -7 && fabsf(m.to.windX) < 0.1f &&
			fabsf(m.to.windY - 320) < 0.1f && m.seconds == 90 && m.flags == (F_BREATH | F_MATCH) && m.seed == 9 && m.lyingSnow == 1 && fabsf(m.lyingWater - 0.2f) < 0.01f);
		unsigned char o[MSG_BYTES] = {STORM, 255, 255, 255, 70, 9, 9, 3, F_OFF, 1, 255, 255, 5};
		{
			bool all = true;
			for (int a = 0; a < KINDS; a++)
				for (int c = 0; c < KINDS; c++)
					all = all && (Notice(a, c) != nullptr) == (a != c);
			Check("every turn of the weather has its words, and none when it stays", all);
			Check("it flashes as rain, snow or sand begins and as a storm comes up, not as it ends or eases", Flashes(CLEAR, DRIZZLE) && Flashes(RAIN, SNOW) && Flashes(FOG, SANDSTORM) &&
				Flashes(RAIN, STORM) && !Flashes(STORM, RAIN) && !Flashes(RAIN, OVERCAST) && !Flashes(DRIZZLE, RAIN) && !Flashes(CLEAR, FOG));
			Check("the flash comes up fast, fades and ends", FlashAt(-1) == 0 && FlashAt(0.25f) > 0.99f && FlashAt(1.0f) > FlashAt(2.0f) && FlashAt(3.0f) == 0);
		}
		Check("off: nothing falls, no cloud, no fog", Decode(o).to.rain == 0 && Decode(o).to.cover == 0 && Decode(o).to.fog == 0);
		State a, c;
		a.rain = 1;
		c.snow = 1;
		const State h = Blend(a, c, 0.5f);
		Check("rain turns into snow through half of each", h.rain == 0.5f && h.snow == 0.5f);

		unsigned char f[MSG_BYTES] = {FOG, 0, 255, 204, 74, 0, 0, 30, 0, 1, 0, 0, 5};
		const State red = Decode(f).to;
		float day[3] = {150, 150, 150}, night[3] = {10, 10, 10}, half[3] = {150, 150, 150}, own[3] = {150, 140, 130};
		Tint(red, 150, day);
		Tint(red, 10, night);
		Tint(Blend(State(), red, 0.5f), 150, half);
		Tint(m.to, 150, own);
		Check("a red fog is red by day, dark at night, half red half way", day[0] > 2 * day[1] && night[0] < 0.25f * day[0] && fabsf(half[0] - (150 + day[0]) / 2) < 0.1f);
		Check("without a given colour the fog keeps the sky's, and an unknown one counts as none", own[0] == 150 && own[1] == 140 && own[2] == 130 && (f[12] = 99, Decode(f).to.tinted == 0));

		unsigned char st[MSG_BYTES] = {STORM, 255, 255, 150, 80, 120, 0, 10, F_THUNDER, 1, 0, 200, 0};
		unsigned char bl[MSG_BYTES] = {BLIZZARD, 255, 255, 240, 50, 200, 0, 10, 0, 1, 255, 0, 0};
		unsigned char sd[MSG_BYTES] = {SANDSTORM, 255, 255, 255, 84, 220, 0, 10, 0, 1, 0, 0, TINT_SAND};
		unsigned char ac[MSG_BYTES] = {RAIN, 153, 255, 100, 76, 60, 0, 10, F_ACID, 1, 0, 120, TINT_ACID};
		float cs[3] = {150, 150, 150}, cb[3] = {150, 150, 150}, cd[3] = {150, 150, 150}, ca[3] = {150, 150, 150};
		Tint(Decode(st).to, 150, cs);
		Tint(Decode(bl).to, 150, cb);
		Tint(Decode(sd).to, 150, cd);
		Tint(Decode(ac).to, 150, ca);
		printf("  (fog by day, sky 150 grey: storm %.0f %.0f %.0f, blizzard %.0f %.0f %.0f, sandstorm %.0f %.0f %.0f, acid rain %.0f %.0f %.0f)\n", cs[0], cs[1], cs[2], cb[0], cb[1], cb[2],
			cd[0], cd[1], cd[2], ca[0], ca[1], ca[2]);
		Check("a storm's fog is grey, a blizzard's whiter, a sandstorm's yellow-orange, acid rain's green", fabsf(cs[0] - cs[2]) < 20 && cs[0] < 130 && cb[0] > 180 && cb[2] >= cb[0] &&
			cd[0] > cd[1] && cd[1] > cd[2] + 40 && ca[1] > ca[0] + 30 && ca[1] > ca[2] + 50);
		Check("acid rain is rain with its flag; an older message's rain is not", Decode(ac).to.rain > 0.5f && Decode(ac).to.acid == 1 && Decode(b).to.acid == 0 &&
			Decode(ac).kind == RAIN);
		Check("acid rain is told as it begins and as it ends, not while it stays", AcidNotice(0, F_ACID) != nullptr && AcidNotice(F_ACID, 0) != nullptr && AcidNotice(F_ACID, F_ACID) == nullptr &&
			AcidNotice(0, 0) == nullptr);
	}

	printf("a tall map (Rustwater: the sky at 10,240 over a valley floor near 0, client.dll item 280)\n");
	{
		// a tracer that honours a line's length: a line that ends short of the sky or the ground meets nothing
		struct Tall : Tracer
		{
			float sky = 10240, ground = 0;
			bool Trace(const V3& a, const V3& b, V3& hit, bool& isSky, bool& inside) override
			{
				inside = a.z <= ground || a.z >= sky;
				if (inside)
				{
					hit = a;
					return true;
				}
				const float end = b.z > a.z ? sky : ground;
				if ((b.z > a.z && b.z < end) || (b.z < a.z && b.z > end))
					return false; // the line ends in the air
				isSky = b.z > a.z;
				hit = V3(a.x, a.y, end);
				return true;
			}
			bool Water(const V3&) override { return false; }
		} tall;
		static Field f;
		f.Clear();
		const V3 eye(-15000, 9000, 64);
		for (int frames = 0; frames < 200; frames++)
			f.Update(eye, frames / 60.0f, 8, tall);
		const Cell* c = f.At(eye.x, eye.y);
		Check("the valley's columns reach the sky 10,240 up: it falls there", c != nullptr && c->open && f.Falls(V3(eye.x, eye.y, 40)) && c->top == 10240);
		Check("and down to the floor", c != nullptr && c->floor == 0);
		tall.sky = 32000;
		tall.ground = -32000;
		f.Clear();
		const V3 deep(30000, -30000, -31900);
		for (int frames = 0; frames < 200; frames++)
			f.Update(deep, frames / 60.0f, 8, tall);
		Check("a big world's floor to its ceiling (-32,000 to 32,000) is in reach", f.Falls(V3(deep.x, deep.y, -31950)));
		Check("REACH covers a big world's height", Field::REACH >= 65536.0f);
	}

	printf("the columns\n");
	{
		Town t;
		t.boxes.push_back({V3(-400, -400, 0), V3(-200, -200, 300)});   // a house, solid
		t.boxes.push_back({V3(100, -400, 200), V3(500, 400, 216)});    // a roof on nothing: dry under it
		static Field f;
		f.Clear();
		const V3 eye(20, 20, 64);
		int frames = 0, most = 0;
		for (; frames < 400; frames++)
		{
			const int before = f.traces;
			f.Update(eye, frames / 60.0f, 8, t);
			most = f.traces - before > most ? f.traces - before : most;
			if (f.At(eye.x + 1000, eye.y - 1000) && f.At(eye.x - 1000, eye.y + 900))
				break;
		}
		printf("  (all 1024 columns known after %d frames, at most %d traces a frame)\n", frames, most);
		Check("the trace budget holds: 8 columns a frame are at most 40 traces", most <= 40);
		Check("in the street it rains down to the ground", f.Falls(V3(20, 20, 5)) && f.At(20, 20)->floor == 0);
		Check("under the roof it is dry, on top of it it rains", !f.Falls(V3(300, 0, 100)) && !f.Falls(V3(300, 0, 190)) && f.Falls(V3(300, 0, 230)));
		Check("on the solid house it rains, in it it does not", f.Falls(V3(-300, -300, 310)) && !f.Falls(V3(-300, -300, 150)));
		Check("a drop shows in the open street, not where the next column is under a roof", f.Shows(V3(-32, 32, 50)) && f.Falls(V3(60, 0, 50)) && !f.Shows(V3(124, 0, 50)));
		{
			// a crate where a column's middle is, 24 high: the column's floor is its top, the ground beside it lies under that (a foot's print)
			Town c;
			c.boxes.push_back({V3(-40, 8, 0), V3(-24, 56, 24)});
			static Field h;
			h.Clear();
			for (int i = 0; i < 400; i++)
				h.Update(V3(20, 20, 64), i / 60.0f, 8, c);
			Check("a crate raises the floor of its column", h.At(-32, 32) != nullptr && h.At(-32, 32)->floor == 24);
			Check("a foot on the ground beside it is not in the dry without slack for a foot, and is with it", !h.Shows(V3(-10, 50, 4)) && h.Shows(V3(-10, 50, 4), 40.0f));
			Check("slack never lets a foot under a roof see the sky", !f.Shows(V3(300, 0, 100), 40.0f) && !f.Falls(V3(300, 0, 100), 40.0f));
		}
		Field::Near near[24];
		const int got = f.Nearest(V3(300, 0, 100), near, 24);
		Check("under the roof the nearest open column is the one over it, 116 units up", got == 24 && near[0].dist < 64 && near[0].under > 100 && near[0].under < 130);
		Check("over the sky there is none", !f.Falls(V3(20, 20, 2100)));
		Check("the pool's surface is where the rain lands", f.At(750, 750)->water && fabsf(f.At(750, 750)->floor - 40) < 0.5f);
		t.boxes.push_back({V3(-100, -100, 400), V3(200, 200, 500)}); // a ship comes to stand over the street
		int n = 0;
		while (n < 400 && f.Falls(V3(20, 20, 100)))
			f.Update(eye, 10 + n++ / 60.0f, 8, t);
		printf("  (the ship is noticed after %d frames, %.1f s at 60)\n", n, n / 60.0f);
		Check("under a ship that has come it turns dry within 3 seconds", !f.Falls(V3(20, 20, 100)) && n <= 180);
		const V3 in(300, 0, 100); // the camera goes under the roof: the columns found from there say the same
		static Field g;
		g.Clear();
		t.boxes.pop_back();
		for (int i = 0; i < 400; i++)
			g.Update(in, i / 60.0f, 8, t);
		Check("seen from under the roof: dry here, rain in the street", !g.Falls(V3(300, 0, 150)) && g.Falls(V3(20, 20, 100)));
	}

	printf("a roof door over a hangar\n");
	{
		// a roof at 800 to 840 with a hole of 400 over the hangar's middle; the door, a brush entity, closes the hole
		Port t;
		t.boxes.push_back({V3(-700, -700, 800), V3(-200, 700, 840)});
		t.boxes.push_back({V3(200, -700, 800), V3(700, 700, 840)});
		t.boxes.push_back({V3(-200, -700, 800), V3(200, -200, 840)});
		t.boxes.push_back({V3(-200, 200, 800), V3(200, 700, 840)});
		const V3 dlo(-210, -210, 790), dhi(210, 210, 850);
		const V3 eye(0, 0, 64), under(0, 0, 100), side(-150, 60, 100);
		static Field f;
		Brushes bs;
		int asked = 0;
		float now = 0, shift = 0, fog = -1, fogFirst = -1, fogQuarter = -1;
		int out = 0; // frames in a row the eye has been under the rain
		auto frame = [&](bool door) {
			bs.Begin(eye);
			if (door)
				bs.Note(1851, dlo + V3(shift, 0, 0), dhi + V3(shift, 0, 0), V3(shift, 0, 0), V3());
			bs.Moved(now, [&](const V3& lo, const V3& hi) {
				f.Again(lo, hi);
				asked++;
			});
			t.list = bs.List();
			f.Update(eye, now, 8, t);
			const float exposed = f.Falls(eye) ? 1.0f : 0.0f;
			fog = fog < 0 ? FogOpen(exposed) : Toward(fog, FogOpen(exposed), 1.0f / 60.0f, FOG_SECONDS);
			out = exposed > 0 ? out + 1 : 0;
			if (out == 1)
				fogFirst = fog;
			if (out == 15)
				fogQuarter = fog;
			now += 1.0f / 60.0f;
		};

		f.Clear();
		for (int i = 0; i < 300; i++)
			frame(false);
		Check("without the door in the list (the engine's physents full) the rain falls through the hole, as it did", f.Falls(under));
		f.Clear();
		bs.Clear();
		fog = -1;
		for (int i = 0; i < 300; i++)
			frame(true);
		Check("the closed door is a roof: dry under it, in the middle and near its edge", !f.Falls(under) && !f.Falls(side) && !f.Falls(eye));
		Check("on top of the closed door it rains", f.Falls(V3(0, 0, 900)));
		Check("out in the street beyond the hangar it rains", f.Falls(V3(900, 0, 100)));
		Check("covered, the weather's fog is a light haze at most", fog <= 0.15f);

		// the door slides 500 units over 2 seconds
		asked = 0;
		for (int i = 1; i <= 120; i++)
		{
			shift = 500.0f * i / 120.0f;
			frame(true);
		}
		const int whileMoving = asked;
		int n = 0;
		while (n < 600 && !f.Falls(under))
		{
			frame(true);
			n++;
		}
		printf("  (the door asked for its columns %d times as it moved; open rain under it %d frames after it stopped)\n", whileMoving, n);
		Check("a moving door has its columns found again every 0.3 s or so, not every frame", whileMoving >= 5 && whileMoving <= 9);
		Check("the door open: rain falls through the hole within a second of its stopping", n <= 60 && f.Falls(side));
		for (int i = 0; i < 180; i++)
			frame(true);
		printf("  (the fog: %.2f as the rain came in, %.2f a quarter second on, %.2f when the door has stood open 3 s)\n", fogFirst, fogQuarter, fog);
		Check("the fog comes in with the opening, over a second or two, not at once", fogFirst < 0.2f && fogQuarter > fogFirst && fogQuarter < 0.45f && fog > 0.9f);

		// and shut again
		for (int i = 1; i <= 120; i++)
		{
			shift = 500.0f - 500.0f * i / 120.0f;
			frame(true);
		}
		n = 0;
		while (n < 600 && f.Falls(under))
		{
			frame(true);
			n++;
		}
		for (int i = 0; i < 240; i++)
			frame(true);
		Check("shut again: dry under it within a second of its stopping, and the fog thins to a haze", n <= 60 && !f.Falls(under) && !f.Falls(side) && fog <= 0.15f);

		// a door the line from up there goes through still roofs what is under it
		static Field g;
		g.Clear();
		Port blind = t;
		blind.blindDown = true;
		for (int i = 0; i < 300; i++)
			g.Update(eye, i / 60.0f, 8, blind);
		Check("nothing falls below the roof the eye saw, even when the line from the sky goes through it", !g.Falls(under) && g.Falls(V3(900, 0, 100)));
		Check("the fog's share: full out under the sky, 0.12 inside", FogOpen(1) == 1.0f && fabsf(FogOpen(0) - FOG_INDOORS) < 1e-6f && FOG_INDOORS <= 0.15f);
	}

	printf("the drops\n");
	{
		const Fall rain = {420, 220, 330, 950, 0.25f, 0};
		const V3 e1(1000, -3000, 200), e2(1007, -3002, 200);
		int inBox = 1, still = 1, moved = 0;
		for (uint32_t i = 0; i < 600; i++)
		{
			const Drop a = DropAt(rain, 7, i, 1234.5, 100, 50, e1), b = DropAt(rain, 7, i, 1234.5, 100, 50, e2), c = DropAt(rain, 7, i, 1234.51, 100, 50, e1);
			if (fabsf(a.pos.x - e1.x) > 420.1f || fabsf(a.pos.y - e1.y) > 420.1f || a.pos.z < e1.z - 220.1f || a.pos.z > e1.z + 330.1f)
				inBox = 0;
			const bool crossed = fabsf(a.pos.x - b.pos.x) > 400 || fabsf(a.pos.y - b.pos.y) > 400;
			if (!crossed && (fabsf(a.pos.x - b.pos.x) > 0.02f || fabsf(a.pos.y - b.pos.y) > 0.02f || fabsf(a.pos.z - b.pos.z) > 0.02f))
				still = 0;
			const float fell = a.pos.z - c.pos.z;
			if (fell > 7 && fell < 12)
				moved++;
		}
		Check("every drop is in the box round the eye", inBox);
		Check("when the eye moves, the drops stay where they are in the world", still);
		Check("in a hundredth of a second they fall about 9 units", moved > 580);
		const Drop x = DropAt(rain, 7, 3, 99999.25, 5e6, -5e6, e1), y = DropAt(rain, 7, 3, 99999.25, 5e6, -5e6, e1);
		Check("the same seed and time have the same drops after a day of wind", x.pos.x == y.pos.x && x.pos.z == y.pos.z && fabsf(x.pos.x - e1.x) <= 420.1f);
		Check("never more than the most, a third at the low setting, none at 0", Count(650, 5.0f, 2) == 650 && Count(650, 1.0f, 1) == 195 && Count(650, 1.0f, 0) == 0 && Count(650, 0, 2) == 0);
	}

	printf("the fog\n");
	{
		const float grey[3] = {120, 125, 130};
		const FogLine m = WeatherFog(1, true, grey), r = WeatherFog(1, false, grey), none = WeatherFog(0, false, grey);
		printf("  (at its thickest: in a match %.0f%% at 1500 and %.0f%% at 3000; else %.0f%% at 700 and %.0f%% at 1500)\n", m.At(1500) * 100, m.At(3000) * 100, r.At(700) * 100, r.At(1500) * 100);
		Check("in a match at most a quarter at 1500 and a half at 3000", m.At(1500) <= 0.25f && m.At(3000) <= 0.5f);
		const float kinds[] = {0.8f, 0.30f, 0.58f, 0.95f, 0.46f};
		const char* names[] = {"fog", "rain", "storm", "blizzard", "acid rain"};
		bool seen = true, near = true;
		for (int k = 0; k < 5; k++)
		{
			const FogLine w = WeatherFog(kinds[k], false, grey);
			printf("  (%s, %.2f: %.0f%% at the eye, %.0f%% at 150, %.0f%% at 300, %.0f%% at 700, %.0f%% at 1200, all at %.0f)\n", names[k], kinds[k], w.At(0) * 100,
				w.At(150) * 100, w.At(300) * 100, w.At(700) * 100, w.At(1200) * 100, w.end);
			seen = seen && w.At(1200) >= 0.18f && w.At(150) >= 0.08f && w.At(0) > 0;
			near = near && w.At(100) <= 0.4f;
		}
		const FogLine sand = WeatherFog(1, false, grey, 1);
		printf("  (sandstorm: %.0f%% at the eye, %.0f%% at 150, %.0f%% at 700, all at %.0f)\n", sand.At(0) * 100, sand.At(150) * 100, sand.At(700) * 100, sand.end);
		Check("out of a match each fog is round the player already, clear at 150 units and more at 1200, and none is two fifths at 100", seen && near &&
			sand.At(100) <= 0.4f);
		Check("never all of it over less than FOG_NEAREST, nor nearer than 800 units", sand.end - sand.start >= FOG_NEAREST - 0.5f && r.end - r.start >= FOG_NEAREST - 0.5f &&
			sand.end > 800 && r.end > 800);
		Check("no weather fog: none", !none.On());
		// Strategy (F_STORMY): a sandstorm's fog is all there at about 2,000 units whatever its amount; without sand, or on another match map, a match's
		const FogLine st6 = WeatherFog(0.6f, true, grey, 1.0f, true), st9 = WeatherFog(0.95f, true, grey, 1.0f, true);
		const FogLine plain = WeatherFog(0.6f, true, grey, 1.0f), noSand = WeatherFog(0.6f, true, grey, 0.0f, true), half = WeatherFog(0.6f, true, grey, 0.5f, true);
		printf("  (Strategy sandstorm: all of it at %.0f (amount 0.6) and %.0f (0.95); another match's at %.0f)\n", st6.end, st9.end, plain.end);
		Check("a Strategy sandstorm: all of it between 1,500 and 2,500 units, none nearer than a match's 200", st6.end >= 1500 && st6.end <= 2500 &&
			st9.end >= 1500 && st9.end <= 2500 && st6.start == MATCH_FOG_START);
		Check("other match maps, and a Strategy map with no sand, keep a match's fog; half the sand is half way", plain.end > 9000 && noSand.end == plain.end &&
			half.end < plain.end && half.end > st6.end);
		Check("the sand is held back in a match but not in a Strategy one", SandHeld(F_MATCH) && !SandHeld(F_MATCH | F_STORMY) && !SandHeld(0) && !SandHeld(F_STORMY));
		FogLine own;
		own.start = 2048;
		own.end = 9000;
		own.color[0] = 204;
		const FogLine same = Both(own, none), both = Both(own, r);
		Check("the map's own fog is untouched without the weather's", same.start == own.start && same.end == own.end && same.color[0] == own.color[0]);
		Check("together they are thicker than either", both.At(3000) >= own.At(3000) && both.At(3000) >= r.At(3000) * 0.95f);
		Check("a map with 3 percent of its places under the sky has no weather fog, one with 22 has all", FogShare(0.03f) == 0 && FogShare(0.22f) == 1);
	}

	printf("the screen\n");
	{
		using namespace wxscreen;
		Check("more lands looking up than ahead, and least looking down", RainRate(0.6f, 0.9f, 0) > RainRate(0.6f, 0, 0) && RainRate(0.6f, 0, 0) > RainRate(0.6f, -0.9f, 0) &&
			RainRate(0.6f, -0.9f, 0) > 0);
		Check("nothing lands where nothing falls", RainRate(0, 1, 1) == 0 && SnowRate(0, 1, 1) == 0 && GritRate(0, 1) == 0);
		Check("into the wind more lands", RainRate(0.6f, 0, 1) > RainRate(0.6f, 0, -1) && GritRate(0.8f, 1) > 2 * GritRate(0.8f, -1));
		Check("nothing lands in the middle of the view, grit keeps to the edges", Keep(0.889f, 0.5f, 1.778f) == 0 && Keep(0.1f, 0.1f, 1.778f) == 1 &&
			Keep(0.889f, 0.62f, 1.778f, true) == 0 && Keep(0.05f, 0.95f, 1.778f, true) == 1);
		int small = 0;
		float biggest = 0;
		for (int i = 0; i < 1000; i++)
		{
			const float r = BeadRadius(0.6f, (i + 0.5f) / 1000.0f);
			small += r < 0.0025f ? 1 : 0;
			biggest = fmaxf(biggest, r);
		}
		printf("  (rain 0.6: %d of 1000 beads a fine mist, the biggest %.4f; a second of it looking ahead: %.1f, up: %.1f; heavy rain up: %.1f)\n", small, biggest,
			RainRate(0.6f, 0, 0), RainRate(0.6f, 0.9f, 0), RainRate(1, 0.9f, 0));
		Check("most beads are a fine mist, a few are larger, none runs as it lands", small > 600 && biggest > 0.005f && biggest < RUN_R);
		Check("a lens turns the picture over, a little magnified in the middle, squeezed at the edge", Bend(0) == 0 && Bend(0.3f) < 0 && Bend(0.3f) > -0.3f && Bend(1) < -1.5f);
		float gx, gy;
		Gravity(0, 1, gx, gy);
		const float level = gy;
		Gravity(0, 0.05f, gx, gy);
		Check("gravity pulls straight down the lens when the view is level, hardly at all looking up", level == 1 && gx == 0 && gy < 0.1f);
		Lens d;
		d.kind = BEAD;
		d.x = 0.5f;
		d.y = 0.2f;
		d.r = RUN_R * 1.5f;
		d.born = 10;
		d.life = 4;
		d.seed = 0.3f;
		bool down = true, ran = false, trail = false;
		float y = d.y, worst = 0;
		for (float t = 10; t < 20; t += 1.0f / 60.0f)
		{
			if (Gone(d, t, 1.78f))
				break;
			ran = Step(d, t, 1.0f / 60.0f, 0, 1, 0, 0) == 1 || ran;
			down = down && d.y >= y - 1e-6f;
			y = d.y;
			trail = trail || d.tn > 2;
			const float a = Alpha(d, t);
			worst = fmaxf(worst, a);
			if (!(a >= 0 && a <= 1) || !(d.x == d.x))
				down = false;
		}
		Check("a heavy bead holds, then runs only down when the view is level, leaving a wet trail", ran && down && trail && worst > 0.9f);
		Lens up;
		up.kind = BEAD;
		up.r = RUN_R * 1.5f;
		up.born = 0;
		up.life = 10;
		up.x = 0.5f;
		up.y = 0.5f;
		for (float t = 0; t < 4; t += 1.0f / 60.0f)
			Step(up, t, 1.0f / 60.0f, 0, 0.05f, 0, 0);
		Check("looking straight up a heavy bead stays where it is", !up.running && up.y == 0.5f);
		Lens a, b;
		a.r = 0.004f;
		b.r = 0.003f;
		b.x = 0.001f;
		Check("two beads that touch become one with the water of both", Touch(a, b) && (Merge(a, b), fabsf(a.r - 0.005f) < 1e-5f));
		Lens s;
		s.kind = FLAKE;
		s.born = 0;
		s.life = 3;
		Check("a flake melts", Melt(s, 0.1f) == 0 && Melt(s, 2.9f) == 1 && Melt(s, 1.6f) > 0 && Melt(s, 1.6f) < 1);
		Lens g;
		g.kind = GRIT;
		g.born = 0;
		g.life = 5;
		g.x = 0.1f;
		Step(g, 1, 0.1f, 0, 1, 1.0f, 0);
		Check("a quick turn wipes the grit off; the sand's haze builds slowly and only out in it", g.x > 0.2f && g.life < 2 && HazeTarget(1, 0) == 0 &&
			HazeTarget(1, 1) > 0.15f && HazeStep(0, 0.2f, 1.0f) < 0.05f && Blur(0.3f, 1) == 0 && Blur(1, 1) > 0.4f && Blur(1, 0) == 0);
	}

	printf("the clouds\n");
	{
		double thin = 0, half = 0, full = 0;
		float jump = 0;
		for (int i = 0; i < 4000; i++)
		{
			const float x = i * 0.037f, y = i * 0.011f;
			thin += Cloud(x, y, 0.1f, 3);
			half += Cloud(x, y, 0.5f, 3);
			full += Cloud(x, y, 1.0f, 3);
			jump = fmaxf(jump, fabsf(Cloud(x, y, 0.5f, 3) - Cloud(x + 0.01f, y, 0.5f, 3)));
		}
		printf("  (the sky is covered %.0f%%, %.0f%% and %.0f%% at a cover of 0.1, 0.5 and 1)\n", thin / 40, half / 40, full / 40);
		Check("more cover, more cloud: nearly none, patches, closed; and soft edges", thin / 4000 < 0.1 && half / 4000 > 0.2 && half / 4000 < 0.75 && full / 4000 > 0.93 && Cloud(1, 1, 0, 3) == 0 && jump < 0.15f);
	}

	printf("what falls is seen before the sky and before the ground\n");
	{
		float least = 1e9f, jump = 0, night = FlakeLum(15);
		for (int l = 0; l <= 255; l++)
		{
			if (l <= 125 || l >= 170) // between them it goes from brighter to darker
				least = fminf(least, fabsf(Clamp(FlakeLum((float)l), 0, 255) - l));
			jump = fmaxf(jump, l > 0 ? fabsf(FlakeLum((float)l) - FlakeLum((float)l - 1)) : 0);
		}
		Check("a flake is well apart from what is behind it, at night too, and no brighter than a dim grey there", least >= 75 && night >= 90 && night <= 110);
		Check("its brightness goes over smoothly", jump < 16);
		Check("over the horizon the sky counts, well under it the ground, and only the sky when the ground is not known",
			Behind(40, 200, 0.5f) == 40 && Behind(40, 200, -0.5f) == 200 && Behind(40, -1, -0.5f) == 40);
		Check("a streak is as it was over the horizon and on dark ground, and nearly all its dark tone on bright sand",
			RainMixBehind(0.3f, 60, 0.5f) == 0.3f && RainMixBehind(0.3f, 60, -0.5f) == 0.3f && fabsf(RainMixBehind(0.3f, 200, -0.5f) - 0.95f) < 1e-5f && RainMixBehind(0.3f, 200, 0.5f) == 0.3f);
		Check("... and it is less see-through and wider there, nowhere else, and never solid", RainAlphaBehind(0.42f, 200, -0.5f) > 0.7f && RainAlphaBehind(0.42f, 200, 0.5f) == 0.42f &&
			RainAlphaBehind(0.42f, 60, -0.5f) == 0.42f && RainAlphaBehind(0.8f, 200, -0.5f) == 0.9f && RainWidthBehind(200, -0.5f) > 1.25f && RainWidthBehind(60, -0.5f) == 1.0f);
	}

	printf("how rain reads\n");
	{
		float dark[3], bright[3], adark[3], abright[3];
		RainTone(30, 0, dark);
		RainTone(220, 0, bright);
		RainTone(30, 1, adark);
		RainTone(220, 1, abright);
		auto lum = [](const float c[3]) { return 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2]; };
		printf("  (tone lum: plain dark sky %.2f, bright %.2f; acid dark %.2f, bright %.2f)\n", lum(dark), lum(bright), lum(adark), lum(abright));
		Check("a light tone under a dark sky, a dark one under a bright sky", lum(dark) - 30 / 255.0f > 0.3f && 220 / 255.0f - lum(bright) > 0.3f);
		Check("a grey-blue: blue over red in plain rain", dark[2] > dark[0] + 0.1f && bright[2] > bright[0] + 0.1f);
		Check("acid rain is green on both and stays apart from plain rain", adark[1] > adark[0] + 0.12f && adark[1] > adark[2] + 0.15f && abright[1] > abright[2] + 0.1f &&
			fabsf(adark[2] - dark[2]) > 0.25f && adark[1] < 0.75f);
		bool steady = true;
		for (float l = 0; l < 255; l += 5)
		{
			float a[3], b[3];
			RainTone(l, 0, a);
			RainTone(l + 5, 0, b);
			steady = steady && fabsf(a[0] - b[0]) < 0.1f;
		}
		Check("the tone changes smoothly with the sky", steady);
		Check("the lift is as it was in a drizzle (0.5), slight for rain at 0.6 (0.3), back to 0.5 in a storm and smooth between; acid 0.15 more", RainMix(0.25f, 0) == 0.5f && RainMix(0.6f, 0) < 0.31f &&
			fabsf(RainMix(1, 0) - 0.5f) < 1e-5f && fabsf(RainMix(1, 1) - 0.65f) < 1e-5f && RainMix(0.6f, 1) > RainMix(0.6f, 0) && RainMix(0.8f, 0) > RainMix(0.6f, 0) && RainMix(0.8f, 0) < RainMix(1, 0));
		Check("the storm's extra starts at rain 0.6 and is full at 1", RainHeavy(0.6f) == 0 && RainHeavy(0.3f) == 0 && RainHeavy(1) == 1 && RainHeavy(0.8f) > 0.4f && RainHeavy(0.8f) < 0.6f);
		bool same = true;
		for (float r = 0.05f; r <= 0.6f; r += 0.05f)
		{
			const float old = 650.0f * (0.12f + 0.88f * r);
			same = same && fabsf(RAIN_MAX * RainShare(r, false) - old) < 0.5f && RainAlpha(r, false, 1) == 0.42f && RainLength(r, false) == 0.018f + 0.012f * r &&
				RainWidth(100, r, false, 1) == 0.35f + 100 * 0.0011f && RainSplashRate(r, 2) == 170.0f * r && RainLight(r) == 0.15f + 0.5f * Smooth(0, 0.6f, r) &&
				RainHeavyGain(r) == 0.65f && RainSheets(r, false) == 1 && RainLens(r) == 1 && RainSplashAlpha(r) == 0 && RainSplashBack(r) == 0;
		}
		Check("a drizzle and rain up to 0.6 have as many streaks, as long, thick, bright, as many splashes and as loud a sound as before", same);
		Check("a storm has more streaks, longer, thicker, brighter, more splashes, a louder downpour, a heavier lens", RAIN_MAX * RainShare(1, false) > RAIN_OLD_MAX * 1.1f &&
			RAIN_MAX * RainShare(1, false) <= RAIN_MAX + 0.5f && RainLength(1, false) > RainLength(1, true) && RainWidth(100, 1, false, 1) > RainWidth(100, 1, true, 1) &&
			RainAlpha(1, false, 1) > RainAlpha(1, true, 1) && RainSplashRate(1, 2) > 170.0f * 1.4f && RainHeavyGain(1) > 0.85f && RainLens(1) > 1.4f && RainSheets(1, false) > 1.3f &&
			RainSplashBack(1) > 100);
		bool fair = true;
		for (float r = 0.0f; r <= 1.0f; r += 0.05f)
			fair = fair && RAIN_MAX * RainShare(r, true) <= 650.0f * (0.12f + 0.88f * r) + 0.5f && RainAlpha(r, true, 1) <= 0.42f && RainLength(r, true) <= 0.03f &&
				RainWidth(100, r, true, 1) <= 0.35f + 100 * 0.0011f + 1e-6f && RainSheets(r, true) == 1;
		Check("in a match never more, brighter, longer or thicker than before, in a storm either", fair);
		Check("the storm costs at most a sixth more draws, the splash births stay at 4 a frame at 60 frames a second", RAIN_MAX <= RAIN_OLD_MAX * 7 / 6 && RainSplashRate(1, 2) / 60.0f <= 4.3f);
		Check("the player's setting scales the streaks within 0.5 and 1.5 and caps the alpha", RainAlpha(0.5f, false, 9) == RainAlpha(0.5f, false, 1.5f) && RainAlpha(0.5f, false, 0) == RainAlpha(0.5f, false, 0.5f) &&
			RainAlpha(1, false, 1.5f) <= 0.9f);
		Check("no rain, no splashes; fewer at the low level", RainSplashRate(0, 2) == 0 && RainSplashRate(1, 1) < RainSplashRate(1, 2));
		float fog[3] = {120, 126, 134}, afog[3] = {120, 126, 134}, sfog[3] = {120, 126, 134}, mist[3] = {120, 126, 134};
		RainFog(0.6f, 0, mist);
		RainFog(1, 0, fog);
		RainFog(1, 1, afog);
		RainFog(1, 0, sfog);
		Check("the fog is cooler in rain, darker in a storm, and acid rain's has no blue but is darker too", mist[2] / mist[0] > 134.0f / 120.0f && fog[1] < mist[1] && afog[0] < 120 && afog[0] > 100 &&
			afog[2] / afog[0] == 134.0f / 120.0f);
	}

	printf("thunder and breath\n");
	{
		int n = 0;
		double flash, last = 0;
		float delay, loud;
		int which, far = 1;
		for (double t = 0; t < 2400; t += 24)
			if (Thunder(5, t, flash, delay, loud, which))
			{
				n++;
				if (delay < 1.4f || loud > 0.7f || which < 1 || which > 3 || flash < last)
					far = 0;
				last = flash;
			}
		printf("  (%d in 40 minutes of storm)\n", n);
		Check("thunder comes about every 40 seconds, late and not loud", n > 40 && n < 80 && far);
		Check("breath shows from 8 degrees down, fully in the frost, and quicker at a run", BreathAt(9) == 0 && BreathAt(0) == 1 && BreathEvery(0) > BreathEvery(260));
	}
	printf("%s\n", bad ? "FAILED" : "ALL PASSED");
	return bad != 0;
}
