// The chase camera with a wall behind the vehicle and a ceiling over it: never inside the hull or the wall, no flicker, the seat only without room.
#include <stdio.h>
#include <stdlib.h>
#include <initializer_list>
#include "../h9_vehchase_calc.h"
using namespace h9chase;

static int s_bad;
#define CHECK(c, ...) do { if (!(c)) { s_bad++; printf("FAIL %s: ", #c); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Scene
{
	Box box;
	float c[3], want, wall, roof; // the wall `wall` behind the middle, the roof `roof` over the ground
	float Free(const float* w, float far_) const
	{
		float d = far_;
		if (w[0] < 0) d = fminf(d, wall / -w[0]);
		if (w[2] > 0) d = fminf(d, fmaxf(roof - c[2], 0.0f) / w[2]);
		if (w[2] < 0) d = fminf(d, c[2] / -w[2]);
		return d;
	}
};

static bool Frame(State& s, const Scene& q, float now, float pitch, float yaw, float eye[3])
{
	float way[3], at;
	if (!Step(s, 1, now, pitch, yaw, q.want, [&](const float* w, float f) { return q.Free(w, f); }, [&](const float* w) { return Exit(q.box, q.c, w); }, way, at))
		return false;
	for (int i = 0; i < 3; i++)
		eye[i] = q.c[i] + way[i] * at;
	return true;
}

static bool Inside(const Scene& q, const float* e)
{
	return fabsf(e[0]) < q.box.half[0] && fabsf(e[1]) < q.box.half[1] && e[2] < q.box.high;
}

int main()
{
	const struct { const char* name; float l, w, h; } types[] = {{"tank", 300, 170, 100}, {"apc", 300, 150, 108}, {"truck", 350, 126, 118}, {"buggy", 212, 108, 80}, {"arty", 360, 130, 125}};
	for (const auto& t : types)
	{
		Scene q;
		q.box = {{t.l / 2, t.w / 2}, 0, t.h + 42};
		q.c[0] = q.c[1] = 0, q.c[2] = fminf(t.h * 0.6f + 40, q.box.high);
		q.want = t.l * 1.6f;
		q.roof = 4096;
		printf("%s:", t.name);
		for (float wall : {900.f, 500.f, 350.f, 250.f, 200.f, 170.f, 140.f, 110.f, 70.f, 40.f})
		{
			q.wall = wall;
			for (float pitch : {-20.f, 0.f, 15.f, 60.f})
			{
				State s;
				float e[3];
				const bool ok = Frame(s, q, 1, pitch, 0, e);
				CHECK(ok, "%s wall %.0f", t.name, wall);
				CHECK(!ok || (!Inside(q, e) && e[0] > -wall && e[2] > 0), "%s wall %.0f pitch %.0f eye %.0f %.0f %.0f", t.name, wall, pitch, e[0], e[1], e[2]);
				if (ok && pitch == 0)
					printf(" %.0f>(%.0f,%.0f)", wall, e[0], e[2]);
			}
		}
		printf("\n");
		// a low roof and the wall: the seat; the roof alone: behind as ever
		q.wall = 60, q.roof = q.box.high + 5;
		State s;
		float e[3];
		CHECK(!Frame(s, q, 1, 0, 0, e), "%s in a corner", t.name);
		q.wall = 900;
		State s2;
		CHECK(Frame(s2, q, 1, 0, 0, e) && s2.lift == 0, "%s under a roof", t.name);
		// back out of the corner: the seat, then behind, once
		int flips = 0;
		bool was = false;
		for (int i = 0; i < 300; i++)
		{
			q.wall = 60 + i * 2.0f;
			const bool ok = Frame(s, q, 1 + i * 0.01f, 0, 0, e);
			CHECK(!ok || !Inside(q, e), "%s leaving at %.0f", t.name, q.wall);
			flips += ok != was, was = ok;
		}
		CHECK(was && flips == 1, "%s: %d changes", t.name, flips);
		// backing to the wall and away again, trembling by 3 units: never inside, and the height changes its way only once or twice
		q.roof = 4096;
		State m;
		float last = 0, before = 0, jump = 0;
		int turns = 0;
		for (int i = 0; i <= 1200; i++)
		{
			const float base = (float)(i < 600 ? 700 - i : i - 500);
			q.wall = base + (float)(rand() % 7 - 3);
			CHECK(Frame(m, q, 10 + i * 0.01f, 5, 0, e) && !Inside(q, e) && e[0] > -q.wall, "%s backing at %.0f: %.0f %.0f", t.name, q.wall, e[0], e[2]);
			const float d = m.goal - last;
			if (d != 0)
				turns += d * before < 0, before = d;
			if (i > 0)
				jump = fmaxf(jump, fabsf(m.lift - last));
			last = m.goal;
		}
		CHECK(turns <= 1, "%s: %d turns", t.name, turns);
		CHECK(m.lift == 0, "%s: comes back down, %.1f", t.name, m.lift);
		// standing at the edge with a trembling wall: it settles
		for (float edge = 60; edge < 400; edge += 9)
		{
			State k;
			int changes = 0;
			float g = -1;
			for (int i = 0; i < 400; i++)
			{
				q.wall = edge + (float)(rand() % 5 - 2);
				if (!Frame(k, q, 50 + i * 0.01f, 0, 0, e))
					changes += 100;
				changes += i > 0 && k.goal != g;
				g = k.goal;
			}
			CHECK(changes <= 3, "%s at %.0f: %d changes", t.name, edge, changes);
		}
	}
	printf(s_bad ? "%d failures\n" : "all right\n", s_bad);
	return s_bad != 0;
}
